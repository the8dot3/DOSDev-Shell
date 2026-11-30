/* Part of TK, the DOSDev Toolkit. zlib licence: see LICENSE. */
/* TK - the screen: an array of cells drawn into and then shown at once,
 * the colour roles and themes, and character shapes. A cell is a
 * character and its colour (an attribute: foreground + background * 16),
 * as in the PC's text-mode video memory.
 *
 * This file began as DS's SCREEN.C (itself DE's); see SHARED.md. */
#include <stdlib.h>
#include <string.h>
#include "TK.H"

int tk_rows, tk_cols;
unsigned short *tk_cells;
unsigned char tk_attr[TK_A_COUNT];
int tk_theme;

const char *const tk_theme_name[TK_NTHEMES] = { "Follow DOSDev", "Borland blue", "Midnight", "Paper", "Solar" };
const char *const tk_theme_id[TK_NTHEMES] = { "follow", "borland", "midnight", "paper", "solar" };

/* ---- colours ------------------------------------------------------------------- */
/* What each role is drawn in: one row per kind of palette, in the order of
 * the TK_A_ roles in TK.H. Borland blue is the PC's own colours; a dark
 * palette (Midnight, Solar) takes the same roles but red dialog hot keys,
 * which stay readable on its grays; Paper's windows are the page. These
 * are DE's and DS's rows, unchanged. */
enum { ROW_BORLAND, ROW_DARK, ROW_LIGHT };
static const unsigned char role_rows[3][TK_A_COUNT] = {
    /* text  kw    type  comm  str   num   pre   sym   sel   match gut   gutc  frame title scrl */
    { 0x1E, 0x1F, 0x1B, 0x17, 0x1A, 0x1D, 0x1C, 0x1E, 0x30, 0x2F, 0x13, 0x1F, 0x1F, 0x1F, 0x31,
    /* menu  mhot  msel  mshot stat  skey  dlg   dfrm  dhot  input btn   btnsl list  lstsl help  hhead err   ghost merr  mwarn */
      0x70, 0x74, 0x20, 0x24, 0x70, 0x74, 0x70, 0x7F, 0x7E, 0x1F, 0x20, 0x2F, 0x30, 0x2F, 0x30, 0x3F, 0x4F, 0x19, 0x4F, 0x6E,
    /* mark1 mark2 mark3 (0.2) */
      0x1B, 0x1A, 0x1D },
    { 0x1E, 0x1F, 0x1B, 0x17, 0x1A, 0x1D, 0x1C, 0x1E, 0x30, 0x2F, 0x13, 0x1F, 0x1F, 0x1F, 0x31,
      0x70, 0x74, 0x20, 0x24, 0x70, 0x74, 0x70, 0x7F, 0x74, 0x1F, 0x20, 0x2F, 0x30, 0x2F, 0x30, 0x3F, 0x4F, 0x19, 0x4F, 0x60,
      0x1B, 0x1A, 0x1D },
    { 0x1E, 0x1F, 0x1B, 0x18, 0x1A, 0x1D, 0x1C, 0x1E, 0x30, 0x2F, 0x18, 0x1F, 0x1F, 0x1F, 0x38,
      0x70, 0x74, 0x20, 0x24, 0x70, 0x74, 0x70, 0x7F, 0x74, 0x1F, 0x20, 0x2F, 0x30, 0x2F, 0x30, 0x3F, 0x41, 0x17, 0x41, 0x6E,
      0x1B, 0x1A, 0x1D },
};

/* The palettes of DOSDev's themes, as 0xRRGGBB, colour 0 first. They must
 * match DOSDev's own (DE's and DS's are the same). */
static const unsigned long palettes[3][16] = {
    { /* MIDNIGHT */ 0x101318, 0x2e3440, 0x8fb573, 0x7f9fc0, 0x9a3540, 0x8e6f8f, 0xa0704a, 0x98a3b6,
      0x4c566a, 0x5e81ac, 0xa3be8c, 0x88c0d0, 0xd08770, 0xb48ead, 0xf3d58f, 0xeceff4 },
    { /* PAPER */ 0x1a1a1a, 0xf4f1e8, 0x7fb069, 0xa9c3dc, 0xc0392b, 0x7a3e9d, 0xc98a2b, 0xb3b0a6,
      0x5f5c55, 0xb8c2cc, 0x2e7d32, 0x1f6f8b, 0xb03a2e, 0x6a3d9a, 0x202020, 0x1f3b70 },
    { /* SOLAR */ 0x00141a, 0x002b36, 0x859900, 0x7f969c, 0xa8201d, 0xd33682, 0xb58900, 0x8c9c9c,
      0x4a5d63, 0x268bd2, 0x9cb300, 0x2aa198, 0xcb4b16, 0x6c71c4, 0xe3b341, 0xfdf6e3 },
};

/* The PC's own colours: following a DOSDev in Borland blue changes nothing. */
static const unsigned char cga[48] = {
    0, 0, 0, 0, 0, 170, 0, 170, 0, 0, 170, 170, 170, 0, 0, 170, 0, 170, 170, 85, 0, 170, 170, 170,
    85, 85, 85, 85, 85, 255, 85, 255, 85, 85, 255, 255, 255, 85, 85, 255, 85, 255, 255, 255, 85, 255, 255, 255,
};

static int pal_on;                     /* TK has set colours of its own */

static int hexval(int c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/* DOSDEV_PALETTE, set by DOSDev in DOS: 96 hex digits, R G B of each of
 * the 16 colours. Anything else is not used. */
static int dosdev_palette(unsigned char rgb[48])
{
    const char *s = getenv("DOSDEV_PALETTE");
    int i;
    if (!s || strlen(s) != 96)
        return 0;
    for (i = 0; i < 48; i++) {
        int h = hexval(s[2 * i]), l = hexval(s[2 * i + 1]);
        if (h < 0 || l < 0)
            return 0;
        rgb[i] = (unsigned char)(h * 16 + l);
    }
    return 1;
}

int tk_in_dosdev(void)
{
    const char *t = getenv("DOSDEV_THEME"), *p = getenv("DOSDEV_PALETTE");
    return (t && t[0]) || (p && p[0]);
}

/* Is the window background (colour 1) light? Brightness squared stands
 * in for the screen's gamma well enough for this. */
static int light(const unsigned char rgb[48])
{
    long r = rgb[3], g = rgb[4], b = rgb[5];
    return 2126 * r * r + 7152 * g * g + 722 * b * b > 5000L * 255 * 255;
}

static void use_palette(const unsigned char *rgb)
{
    if (rgb) {
        tk_plat_palette(rgb);
        pal_on = 1;
    } else if (pal_on) {
        tk_plat_palette(NULL);
        pal_on = 0;
    }
}

void tk_theme_set(int t)
{
    unsigned char rgb[48];
    const unsigned char *pal = NULL;
    int i, row = ROW_BORLAND;
    if (t < 0 || t >= TK_NTHEMES)
        t = 0;
    tk_theme = t;
    if (t == 0) {
        if (dosdev_palette(rgb) && memcmp(rgb, cga, 48))
            pal = rgb;
    } else if (t >= 2) {
        for (i = 0; i < 16; i++) {
            rgb[3 * i] = (unsigned char)(palettes[t - 2][i] >> 16);
            rgb[3 * i + 1] = (unsigned char)(palettes[t - 2][i] >> 8);
            rgb[3 * i + 2] = (unsigned char)palettes[t - 2][i];
        }
        pal = rgb;
    }
    if (pal)
        row = light(pal) ? ROW_LIGHT : ROW_DARK;
    memcpy(tk_attr, role_rows[row], TK_A_COUNT);
    use_palette(pal);
}

/* ---- character shapes ------------------------------------------------------------ */
/* TK keeps the program's shapes, so it can give them again after anything
 * that puts the display's own back (a change of lines, another program).
 * is_code says which characters are the program's while they are shown;
 * tk_safe draws those as '.'. */
#define MAXSHAPES 32
static unsigned char sh_codes[MAXSHAPES], sh_16[MAXSHAPES * 16], sh_8[MAXSHAPES * 8];
static int sh_n, sh_on, has_16, has_8;    /* has_: the program gave shapes of that height */
int tk_given;                          /* tk_screen_give: the program has the display (TKMAIN.C) */
static unsigned char is_code[256];

/* The kept shapes for the screen's height; none for a height the program
 * gave none for (then the display's own, put back if TK's were on). */
static int give_shapes(void)
{
    int height = tk_rows > 30 ? 8 : 16, i;   /* the 8 by 8 font above 30 rows */
    memset(is_code, 0, sizeof is_code);
    if (!(height == 16 ? has_16 : has_8)) {
        if (sh_on)
            tk_plat_shapes_done();
        sh_on = 0;
        return -1;
    }
    sh_on = sh_n > 0 && !tk_plat_shapes(sh_codes, height == 16 ? sh_16 : sh_8, sh_n, height);
    for (i = 0; sh_on && i < sh_n; i++)
        is_code[sh_codes[i]] = 1;
    return sh_on ? 0 : -1;
}

int tk_shapes(const unsigned char *codes, int n, const unsigned char *dots16, const unsigned char *dots8)
{
    int height = tk_rows > 30 ? 8 : 16;
    if (n < 1 || n > MAXSHAPES || (!dots16 && !dots8)) {
        tk_shapes_off();
        return -1;
    }
    memcpy(sh_codes, codes, n);
    has_16 = dots16 != NULL;
    has_8 = dots8 != NULL;
    if (has_16)
        memcpy(sh_16, dots16, (size_t)n * 16);
    if (has_8)
        memcpy(sh_8, dots8, (size_t)n * 8);
    sh_n = n;
    (void)height;
    return give_shapes();              /* not now: kept, for a size that allows them */
}

void tk_shapes_off(void)
{
    sh_n = sh_on = has_16 = has_8 = 0;
    memset(is_code, 0, sizeof is_code);
    tk_plat_shapes_done();
}

int tk_shapes_on(void)
{
    return sh_on;
}

int tk_safe(int ch)
{
    return is_code[ch & 0xFF] ? '.' : ch;
}

/* The shapes and the colours TK found, back: when TK gives up the
 * screen, in any way (TKMAIN.C). The program's shapes are forgotten. */
void tk_screen_done(void)
{
    sh_n = sh_on = has_16 = has_8 = 0;    /* the next tk_init starts with none */
    memset(is_code, 0, sizeof is_code);
    tk_plat_shapes_done();
    use_palette(NULL);
}

/* ---- the cells, and drawing into them ---------------------------------------------- */

void tk_screen_again(void)
{
    tk_rows = tk_plat_rows();
    tk_cols = tk_plat_cols();
    free(tk_cells);
    tk_cells = tk_alloc(NULL, (size_t)tk_rows * tk_cols * sizeof *tk_cells);
    tk_fill(0, 0, tk_rows, tk_cols, ' ', 0x07);
    tk_pointer_lost();                 /* a new screen: the mouse will say where it is */
    if (sh_n)
        give_shapes();
}

void tk_cells_free(void)
{
    free(tk_cells);
    tk_cells = NULL;
}

void tk_put(int r, int c, int ch, int a)
{
    if (r >= 0 && r < tk_rows && c >= 0 && c < tk_cols)
        tk_cells[r * tk_cols + c] = (unsigned short)((ch & 0xFF) | (a & 0xFF) << 8);
}

int tk_text(int r, int c, const char *s, int a, int w)
{
    int i;
    for (i = 0; s[i] && (w < 0 || i < w); i++)
        tk_put(r, c + i, tk_safe((unsigned char)s[i]), a);
    return i;
}

int tk_hot(int r, int c, const char *s, int a, int ha)
{
    int n = 0, on = 0;
    for (; *s; s++) {
        if (*s == '~') {
            on = !on;
            continue;
        }
        tk_put(r, c + n++, tk_safe((unsigned char)*s), on ? ha : a);
    }
    return n;
}

int tk_hotlen(const char *s)
{
    int n = 0;
    for (; *s; s++)
        if (*s != '~')
            n++;
    return n;
}

int tk_hotkey(const char *s)
{
    const char *p = strchr(s, '~');
    if (!p || !p[1])
        return 0;
    return p[1] >= 'a' && p[1] <= 'z' ? p[1] - 32 : (unsigned char)p[1];
}

void tk_fill(int r, int c, int h, int w, int ch, int a)
{
    unsigned short cell = (unsigned short)((ch & 0xFF) | (a & 0xFF) << 8);
    int i, j;
    if (r < 0) { h += r; r = 0; }
    if (c < 0) { w += c; c = 0; }
    if (r + h > tk_rows) h = tk_rows - r;
    if (c + w > tk_cols) w = tk_cols - c;
    for (i = 0; i < h; i++) {
        unsigned short *p = tk_cells + (r + i) * tk_cols + c;
        for (j = 0; j < w; j++)
            p[j] = cell;
    }
}

void tk_box(int r, int c, int h, int w, int a, int dbl)
{
    tk_fill(r, c, h, w, ' ', a);
    tk_border(r, c, h, w, a, dbl);
}

void tk_border(int r, int c, int h, int w, int a, int dbl)
{
    int i;
    int hz = dbl ? TK_CH_HH : TK_CH_H, vt = dbl ? TK_CH_VV : TK_CH_V;
    for (i = 1; i < w - 1; i++) {
        tk_put(r, c + i, hz, a);
        tk_put(r + h - 1, c + i, hz, a);
    }
    for (i = 1; i < h - 1; i++) {
        tk_put(r + i, c, vt, a);
        tk_put(r + i, c + w - 1, vt, a);
    }
    tk_put(r, c, dbl ? TK_CH_TLL : TK_CH_TL, a);
    tk_put(r, c + w - 1, dbl ? TK_CH_TRR : TK_CH_TR, a);
    tk_put(r + h - 1, c, dbl ? TK_CH_BLL : TK_CH_BL, a);
    tk_put(r + h - 1, c + w - 1, dbl ? TK_CH_BRR : TK_CH_BR, a);
}

/* Dim one cell: its character kept, its colour dark gray on black. */
static void dim(int r, int c)
{
    if (r >= 0 && r < tk_rows && c >= 0 && c < tk_cols)
        tk_cells[r * tk_cols + c] = (unsigned short)((tk_cells[r * tk_cols + c] & 0xFF) | 0x0800);
}

/* The shadow under a box: two columns to its right (from its second row
 * to the row below it), and the row below it (from its third column). */
void tk_shadow(int r, int c, int h, int w)
{
    int i;
    for (i = 1; i <= h; i++) {
        dim(r + i, c + w);
        dim(r + i, c + w + 1);
    }
    for (i = 2; i < w; i++)
        dim(r + h, c + i);
}

void tk_window(int r, int c, int h, int w, const char *title, int focus)
{
    int n = (int)strlen(title) + 2;
    tk_fill(r + 1, c + 1, h - 2, w - 2, ' ', tk_attr[TK_A_TEXT]);
    tk_border(r, c, h, w, tk_attr[TK_A_FRAME], focus);
    if (title[0] && n > w - 4)
        n = w - 4;
    if (title[0] && n > 2) {
        int x = c + (w - n) / 2;
        tk_put(r, x, ' ', tk_attr[TK_A_TITLE]);
        tk_text(r, x + 1, title, tk_attr[TK_A_TITLE], n - 2);
        tk_put(r, x + n - 1, ' ', tk_attr[TK_A_TITLE]);
    }
}

void tk_window_foot(int r, int c, int h, int w, const char *text)
{
    int n = (int)strlen(text) + 2, x;
    if (n > w - 4)
        n = w - 4;
    if (!text[0] || n <= 2)
        return;
    x = c + (w - n) / 2;
    tk_put(r + h - 1, x, ' ', tk_attr[TK_A_TITLE]);
    tk_text(r + h - 1, x + 1, text, tk_attr[TK_A_TITLE], n - 2);
    tk_put(r + h - 1, x + n - 1, ' ', tk_attr[TK_A_TITLE]);
}

/* ---- the mouse pointer --------------------------------------------------------------
 * TK draws it itself, in every screen size: the mouse driver draws its
 * text pointer only in the BIOS's own text modes, not in a VESA one, so
 * the driver's stays hidden. It looks as the driver's does: the cell's
 * colours swapped (AND 77FFh, XOR 7700h, the driver's own masks). It is
 * never in tk_cells, which stay what the program drew: tk_show puts it on
 * the copy that goes to the screen, and a move writes just two cells,
 * the one left, from tk_cells, and the one reached. As DE 0.8.1 does. */
static int ptr_r = -1, ptr_c = -1;

static unsigned short pointer_look(unsigned short cell)
{
    return (unsigned short)((cell & 0x77FF) ^ 0x7700);
}

static int pointer_at(void)            /* its place in tk_cells, or -1 */
{
    return tk_cells && ptr_r >= 0 && ptr_r < tk_rows && ptr_c >= 0 && ptr_c < tk_cols ? ptr_r * tk_cols + ptr_c : -1;
}

void tk_pointer(int row, int col)
{
    int at = pointer_at();
    if (tk_given)
        return;                        /* the program has the display: no pointer */
    if (row == ptr_r && col == ptr_c)
        return;
    if (at >= 0)
        tk_plat_cell(ptr_r, ptr_c, tk_cells[at]);   /* what was under it */
    ptr_r = row;
    ptr_c = col;
    if ((at = pointer_at()) >= 0)
        tk_plat_cell(row, col, pointer_look(tk_cells[at]));
}

void tk_pointer_lost(void)
{
    ptr_r = ptr_c = -1;
}

void tk_show(int row, int col, int cursor)
{
    int at = pointer_at();
    unsigned short under = 0;
    if (tk_given)
        return;
    if (at >= 0) {
        under = tk_cells[at];
        tk_cells[at] = pointer_look(under);   /* on the copy shown only... */
    }
    tk_plat_show(tk_cells, row, col, cursor);
    if (at >= 0)
        tk_cells[at] = under;                 /* ...and tk_cells are the program's again */
}
