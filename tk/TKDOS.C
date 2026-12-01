/* Part of TK, the DOSDev Toolkit. zlib licence: see LICENSE. */
/* TK - the DOS side, for DJGPP: the text screen, the keyboard, the mouse,
 * the colours, the character shapes and the number of lines, through the
 * PC BIOS (interrupts 10h and 16h), the VGA's registers and the mouse
 * driver (33h); DOS's critical errors; folders, drives and files; running
 * another program. It is the only file of TK that knows it runs on DOS:
 * it keeps the promises of the platform's calls in TK.H, and
 * host/TKHOST.C keeps the same ones on Linux.
 *
 * This file began as DS's DOS.C (DE's before it); see SHARED.md.
 *
 * Each BIOS or mouse call from protected mode is a trip to real mode and
 * back, which costs far more than the call itself, under DOSBox-X most of
 * all. So what can be read from the BIOS's own memory is read there (is a
 * key waiting, the Shift keys, the clock), and the screen is written only
 * where it changed. */
#include <crt0.h>
#include <ctype.h>
#include <dir.h>
#include <dpmi.h>
#include <errno.h>
#include <fcntl.h>                     /* _use_lfn */
#include <go32.h>
#include <io.h>
#include <limits.h>
#include <pc.h>
#include <sys/farptr.h>
#include <sys/movedata.h>
#include <sys/stat.h>
#include <sys/vfs.h>
#include <utime.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/exceptn.h>
#include "TK.H"

#define MAXCELLS (132 * 60)
static unsigned short user[MAXCELLS];  /* the DOS screen, as TK found it */
static int user_rows, user_cols, user_ok;
static unsigned short *shown;          /* what's on the screen now */
static int rows, cols, srow, scol, shape = -1, has_mouse, buttons, mrow = -1, mcol = -1;
static int has_wheel, wheel_left;      /* a wheel the driver reports, and steps not yet given */
static int crow = -1, ccol = -1;
static int mode;                       /* the BIOS video mode TK found, and keeps */
static int vga;                        /* 8 a colour VGA, 7 a mono one (INT 10h AX=1A00h), else 0 */
static int dac_reset;                  /* TK set a mode, which put the BIOS's colours in the DAC */
static int prow = -1, pcol = -1;       /* where the mouse was last said to be, for TK's pointer */
static int given;                      /* tk_plat_give: the program has the display */

/* The BIOS data area, at segment 40h. */
#define BIOS_SHIFT    0x417            /* Shift, Ctrl, Alt ... */
#define BIOS_KBD_HEAD 0x41A            /* the keyboard buffer: the next key */
#define BIOS_KBD_TAIL 0x41C            /* ... and where the next one goes */
#define BIOS_BREAK    0x471            /* bit 7: Ctrl+Break was pressed */
#define BIOS_TICKS    0x46C            /* timer ticks, 18.2 a second */
#define BIOS_MODE     0x449            /* the video mode */
#define BIOS_POINTS   0x485            /* the character height, in rows of dots */

static void bios(int vec, __dpmi_regs *r)
{
    r->x.ss = r->x.sp = 0;             /* the DPMI host gives the stack */
    __dpmi_int(vec, r);
}

static int mouse_call(int ax, int *bx, int *cx, int *dx)
{
    __dpmi_regs r;
    memset(&r, 0, sizeof r);
    r.x.ax = (unsigned short)ax;
    if (bx) r.x.bx = (unsigned short)*bx;
    if (cx) r.x.cx = (unsigned short)*cx;
    if (dx) r.x.dx = (unsigned short)*dx;
    bios(0x33, &r);
    if (bx) *bx = r.x.bx;
    if (cx) *cx = r.x.cx;
    if (dx) *dx = r.x.dx;
    return r.x.ax;
}

static void cursor_shape(int cx)
{
    __dpmi_regs r;
    memset(&r, 0, sizeof r);
    r.h.ah = 0x01;
    r.x.cx = (unsigned short)cx;
    bios(0x10, &r);
}

static void blink(int on)
{
    __dpmi_regs r;
    memset(&r, 0, sizeof r);
    r.x.ax = 0x1003;                   /* attribute bit 7: blink, or bright background */
    r.h.bl = (unsigned char)on;
    bios(0x10, &r);
}

/* ---- colours ------------------------------------------------------------------- */
/* The VGA's colour registers (its DAC) behind the 16 text colours: TK's
 * theme while TK has the screen, and what TK found after TK ends. */
static unsigned char pal_dac[16];      /* the DAC register each text colour shows */
static unsigned char pal_found[48];    /* their colours when TK first changed them (6-bit) */
static unsigned char pal_want[48];     /* TK's colours (8-bit), while it has some */
static int pal_known, pal_wanted, pal_shown;

/* Which DAC register each text colour uses: a mode set may change it. */
static void pal_map(void)
{
    __dpmi_regs r;
    int i;
    for (i = 0; i < 16; i++) {
        memset(&r, 0, sizeof r);
        r.x.ax = 0x1007;
        r.h.bl = (unsigned char)i;
        bios(0x10, &r);
        pal_dac[i] = r.h.bh;
    }
}

static void pal_learn(void)
{
    __dpmi_regs r;
    int i;
    pal_map();
    for (i = 0; i < 16; i++) {
        memset(&r, 0, sizeof r);
        r.x.ax = 0x1015;               /* what colour it holds */
        r.x.bx = pal_dac[i];
        bios(0x10, &r);
        pal_found[3 * i] = r.h.dh;
        pal_found[3 * i + 1] = r.h.ch;
        pal_found[3 * i + 2] = r.h.cl;
    }
    pal_known = 1;
}

static void dac_set(int reg, int red, int green, int blue)
{
    __dpmi_regs r;
    memset(&r, 0, sizeof r);
    r.x.ax = 0x1010;
    r.x.bx = (unsigned short)reg;
    r.h.dh = (unsigned char)red;
    r.h.ch = (unsigned char)green;
    r.h.cl = (unsigned char)blue;
    bios(0x10, &r);
}

/* TK's colours on the screen (on), or the ones it found (off): also after
 * TK set a mode, which gives the DAC the BIOS's colours. */
static void pal_show(int on)
{
    int i;
    if (on && pal_wanted) {
        if (!pal_known)
            pal_learn();
        for (i = 0; i < 16; i++)
            dac_set(pal_dac[i], pal_want[3 * i] >> 2, pal_want[3 * i + 1] >> 2, pal_want[3 * i + 2] >> 2);
        pal_shown = 1;
    } else if (!on && (pal_shown || dac_reset) && pal_known) {
        for (i = 0; i < 16; i++)
            dac_set(pal_dac[i], pal_found[3 * i], pal_found[3 * i + 1], pal_found[3 * i + 2]);
        pal_shown = dac_reset = 0;
    }
}

void tk_plat_palette(const unsigned char rgb[48])
{
    if (rgb) {
        memcpy(pal_want, rgb, 48);
        pal_wanted = 1;
        pal_show(1);
    } else {
        pal_wanted = 0;
        pal_show(0);
    }
}

static int vesa_now(void);

/* Keep the DOS screen as it is now, to put back later: when TK starts,
 * and after a program ran (its last screen). Only a text mode's: the
 * BIOS's own (modes 0-3, 7) or a VESA text mode (108h-10Ch). */
static void keep_user_screen(void)
{
    int text_mode = _farpeekb(_dos_ds, BIOS_MODE) & 0x7F, v = vesa_now();
    user_rows = ScreenRows();
    user_cols = ScreenCols();
    user_ok = (text_mode <= 3 || text_mode == 7 || (v >= 0x108 && v <= 0x10C)) && user_rows * user_cols <= MAXCELLS;
    if (user_ok)
        ScreenRetrieve(user);
    ScreenGetCursor(&srow, &scol);
}

/* The kept screen back. If it was kept at another size (a program left
 * 50 lines, and DOS has 25), as much of it as fits: its rows down to the
 * cursor's, its columns from the left. A screen not kept (a graphics
 * mode): a clean one. */
static void put_user_screen(void)
{
    int r = ScreenRows(), c = ScreenCols(), top, i, w;
    static unsigned short fit[MAXCELLS];
    if (!user_ok || r * c > MAXCELLS) {
        ScreenClear();
        ScreenSetCursor(0, 0);
        return;
    }
    if (user_rows == r && user_cols == c) {
        ScreenUpdate(user);
        ScreenSetCursor(srow, scol);
        return;
    }
    top = srow - (r - 1);              /* the cursor's row on the last row */
    if (top < 0)
        top = 0;
    if (top > user_rows - 1)
        top = user_rows - 1;
    w = user_cols < c ? user_cols : c;
    for (i = 0; i < r * c; i++)
        fit[i] = 0x0720;               /* a blank, light grey on black */
    for (i = 0; i < r && top + i < user_rows; i++)
        memcpy(fit + i * c, user + (top + i) * user_cols, (size_t)w * 2);
    ScreenUpdate(fit);
    ScreenSetCursor(srow - top < r ? srow - top : r - 1, scol < c ? scol : c - 1);
}

/* ---- character shapes ------------------------------------------------------------ */
/* On a VGA, the text font is in plane 2 of the video memory: 32 bytes for
 * each of the 256 characters, of which the first height are its rows.
 * TK reads the shapes there (to put them back exactly) by mapping plane 2
 * at A0000h for a moment; it gives the new ones through the BIOS (INT 10h
 * AX=1100h: load a user font, without changing the screen's layout). A
 * mode set, or the BIOS's 8x8 font for 50 lines, loads the BIOS's own
 * shapes, so after one nothing of TK's is left to put back. */
#define MAXSHAPES 32
static unsigned char sh_codes[MAXSHAPES], sh_orig[MAXSHAPES * 16];
static int sh_n, sh_height, sh_live;   /* sh_live: TK's shapes are in the font now */

static int text_mode(void)
{
    int m = _farpeekb(_dos_ds, BIOS_MODE) & 0x7F;
    return m == 2 || m == 3 || m == 7;
}

/* Plane 2 at A0000h (on), or the text memory back as it was (off); with
 * interrupts held off between the two, so nothing writes to the text
 * memory while it isn't there. The values are the VGA's for text modes. */
static int plane2(int on, int ints)
{
    if (on) {
        ints = __dpmi_get_and_disable_virtual_interrupt_state();
        outportw(0x3C4, 0x0100);       /* sequencer: hold (synchronous reset) */
        outportw(0x3C4, 0x0402);       /* write plane 2 only */
        outportw(0x3C4, 0x0704);       /* sequential, not odd/even */
        outportw(0x3C4, 0x0300);       /* run again */
        outportw(0x3CE, 0x0204);       /* graphics controller: read plane 2 */
        outportw(0x3CE, 0x0005);       /* not odd/even */
        outportw(0x3CE, 0x0406);       /* the planes at A0000h */
        return ints;
    }
    outportw(0x3C4, 0x0100);
    outportw(0x3C4, 0x0302);           /* planes 0 and 1: characters and colours */
    outportw(0x3C4, 0x0304);           /* odd/even */
    outportw(0x3C4, 0x0300);
    outportw(0x3CE, 0x0004);
    outportw(0x3CE, 0x1005);
    outportw(0x3CE, vga == 7 ? 0x0A06 : 0x0E06);   /* text memory at B0000h or B8000h */
    __dpmi_get_and_set_virtual_interrupt_state(ints);
    return ints;
}

/* Is the first font (block 0) the one shown? Another (a 512-character
 * font) is left alone. */
static int font_block_0(void)
{
    outportb(0x3C4, 0x03);             /* sequencer: character map select */
    return (inportb(0x3C5) & 0x3F) == 0;
}

static void font_get(const unsigned char *codes, int n, int height, unsigned char *out)
{
    int i, ints = plane2(1, 0);
    for (i = 0; i < n; i++)
        dosmemget(0xA0000UL + codes[i] * 32UL, height, out + i * height);
    plane2(0, ints);
}

static void font_put(int code, const unsigned char *rows_of_dots, int height)
{
    __dpmi_regs r;
    dosmemput(rows_of_dots, height, __tb);
    memset(&r, 0, sizeof r);
    r.x.ax = 0x1100;
    r.h.bh = (unsigned char)height;
    r.h.bl = 0;                        /* font block 0 */
    r.x.cx = 1;
    r.x.dx = (unsigned short)code;
    r.x.es = (unsigned short)(__tb >> 4);
    r.x.bp = (unsigned short)(__tb & 15);
    bios(0x10, &r);
}

int tk_plat_shapes(const unsigned char *codes, const unsigned char *dots, int n, int height)
{
    int i;
    if (!vga || n < 1 || n > MAXSHAPES || (height != 8 && height != 16) || !text_mode()
        || _farpeekw(_dos_ds, BIOS_POINTS) != height || !font_block_0())
        return -1;
    if (sh_live && (n != sh_n || height != sh_height || memcmp(codes, sh_codes, n)))
        tk_plat_shapes_done();
    if (!sh_live) {                    /* what they were, before TK's first change */
        font_get(codes, n, height, sh_orig);
        memcpy(sh_codes, codes, n);
        sh_n = n;
        sh_height = height;
    }
    /* Set before the first shape is written, not after the last: a crash
     * part way through still finds sh_live set, so tk_plat_shapes_done puts
     * back the originals, which are saved by now. */
    sh_live = 1;
    for (i = 0; i < n; i++)
        font_put(codes[i], dots + i * height, height);
    return 0;
}

void tk_plat_shapes_done(void)
{
    int i;
    if (!sh_live)
        return;
    sh_live = 0;
    if (_farpeekw(_dos_ds, BIOS_POINTS) != sh_height)
        return;                        /* another font since: the BIOS's own shapes */
    for (i = 0; i < sh_n; i++)
        font_put(sh_codes[i], sh_orig + i * sh_height, sh_height);
}

/* A VGA? INT 10h AX=1A00h answers AL=1Ah, and the display in BL. */
static int find_vga(void)
{
    __dpmi_regs r;
    memset(&r, 0, sizeof r);
    r.x.ax = 0x1A00;
    bios(0x10, &r);
    return r.h.al == 0x1A && (r.h.bl == 7 || r.h.bl == 8) ? r.h.bl : 0;
}

/* ---- the screen's size -----------------------------------------------------------
 * A text screen's size is counted in characters. A VGA shows 80 columns
 * in 400 scan lines (or 350): with its 8 by 16 font that is 25 rows, with
 * the 8 by 8 font 50 rows (43 in 350 lines). A card with a VESA BIOS may
 * have text modes of its own (108h is 80 by 60; 109h to 10Ch are 132
 * columns by 25, 43, 50 and 60): it lists the ones it has. This is DE
 * 0.8.1's code (SHARED.md). */
static int dos_rows, dos_cols, dos_font, dos_vesa;   /* the screen DOS had */
static int own_rows, own_cols;         /* the program's own size; 0: DOS's */
static int changed;                    /* the card is in TK's mode, not DOS's */
static TK_Size found[12];
static int found_mode[12], nfound = -1;   /* 3: the VGA's, 100h and up: VESA's, -1: DOS's own */

/* A VGA text mode: so many scan lines, then a font of 8, 14 or 16 lines. */
static void vga_text(int vmode, int lines, int font)
{
    __dpmi_regs r;
    memset(&r, 0, sizeof r);
    r.h.ah = 0x12;
    r.h.bl = 0x30;                     /* the scan lines the next mode set gives */
    r.h.al = (unsigned char)(lines <= 200 ? 0 : lines <= 350 ? 1 : 2);
    bios(0x10, &r);
    memset(&r, 0, sizeof r);
    r.h.al = (unsigned char)(vmode & 0x7F);   /* AH 0: set the mode */
    bios(0x10, &r);
    memset(&r, 0, sizeof r);
    r.x.ax = font == 8 ? 0x1112 : font == 14 ? 0x1111 : 0x1114;   /* the BIOS's font of that height */
    bios(0x10, &r);
}

static int vesa_set(int vmode)
{
    __dpmi_regs r;
    memset(&r, 0, sizeof r);
    r.x.ax = 0x4F02;
    r.x.bx = (unsigned short)vmode;
    bios(0x10, &r);
    return r.x.ax == 0x004F;
}

static int vesa_now(void)             /* the VESA mode now, or 0 */
{
    __dpmi_regs r;
    memset(&r, 0, sizeof r);
    r.x.ax = 0x4F03;
    bios(0x10, &r);
    return r.x.ax == 0x004F && (r.x.bx & 0x3FFF) >= 0x100 ? r.x.bx & 0x3FFF : 0;
}

static void add_size(int r, int c, int vmode, const char *how)
{
    if (nfound < (int)(sizeof found / sizeof found[0]) && r * c <= MAXCELLS) {
        found[nfound].rows = r;
        found[nfound].cols = c;
        snprintf(found[nfound].how, sizeof found[0].how, "%s", how);
        found_mode[nfound++] = vmode;
    }
}

/* What this display offers: the VGA's three sizes, and the VESA text modes
 * the card lists (INT 10h 4F00h) and says it can show (4F01h). */
static void find_sizes(void)
{
    static const struct { int vmode, rows, cols; } vesa[] = {
        { 0x108, 60, 80 }, { 0x109, 25, 132 }, { 0x10A, 43, 132 }, { 0x10B, 50, 132 }, { 0x10C, 60, 132 } };
    unsigned short list[256];
    unsigned char info[20];
    __dpmi_regs r;
    unsigned long at;
    int n = 0, i, k, dos_listed = 0;
    nfound = 0;
    if (vga && (mode & 0x7F) == 3) {
        add_size(25, 80, 3, "VGA, the 8 by 16 font");
        add_size(43, 80, 3, "VGA, 8 by 8 font, 350 lines");
        add_size(50, 80, 3, "VGA, 8 by 8 font, 400 lines");
    }
    memset(info, 0, sizeof info);
    dosmemput(info, 4, __tb);
    memset(&r, 0, sizeof r);
    r.x.ax = 0x4F00;                   /* the VESA BIOS: is there one, and its modes */
    r.x.es = (unsigned short)(__tb >> 4);
    r.x.di = (unsigned short)(__tb & 15);
    bios(0x10, &r);
    if (r.x.ax == 0x004F) {
        dosmemget(__tb, 18, info);
        if (!memcmp(info, "VESA", 4)) {
            /* the list is a far pointer, segment:offset; read it before
             * 4F01h writes over the transfer buffer, where it may be */
            at = (unsigned long)(info[16] | info[17] << 8) * 16 + (info[14] | info[15] << 8);
            while (n < 255 && (list[n] = _farpeekw(_dos_ds, at + 2 * n)) != 0xFFFF)
                n++;
        }
    }
    for (i = 0; i < (int)(sizeof vesa / sizeof vesa[0]); i++)
        for (k = 0; k < n; k++)
            if (list[k] == vesa[i].vmode) {
                memset(&r, 0, sizeof r);
                r.x.ax = 0x4F01;       /* about this mode */
                r.x.cx = (unsigned short)vesa[i].vmode;
                r.x.es = (unsigned short)(__tb >> 4);
                r.x.di = (unsigned short)(__tb & 15);
                bios(0x10, &r);
                dosmemget(__tb, 2, info);
                /* bit 0: the card can show it now; bit 4 clear: text */
                if (r.x.ax == 0x004F && (info[0] & 1) && !(info[0] & 0x10)) {
                    char how[40];
                    snprintf(how, sizeof how, "VESA text mode %Xh", vesa[i].vmode);
                    add_size(vesa[i].rows, vesa[i].cols, vesa[i].vmode, how);
                }
                break;
            }
    for (i = 0; i < nfound; i++)
        if (found[i].rows == dos_rows && found[i].cols == dos_cols)
            dos_listed = 1;
    if (!dos_listed && nfound < (int)(sizeof found / sizeof found[0])) {
        memmove(found + 1, found, nfound * sizeof found[0]);
        memmove(found_mode + 1, found_mode, nfound * sizeof found_mode[0]);
        found[0].rows = dos_rows;
        found[0].cols = dos_cols;
        snprintf(found[0].how, sizeof found[0].how, "as DOS had it");
        found_mode[0] = -1;
        nfound++;
    }
}

/* A mode set loses the program's shapes and loads the VGA's own colours. */
static void mode_was_set(void)
{
    sh_live = 0;
    dac_reset = 1;
    pal_map();
}

/* DOS's own size and font back, if TK changed them. If DOS's own VESA
 * mode is refused, the VGA's text mode 3 at 25 lines: never the mode
 * byte a VESA mode leaves, which may be a graphics mode's. */
static void size_back(void)
{
    if (!changed)
        return;
    changed = 0;
    if (!dos_vesa || !vesa_set(dos_vesa)) {
        int m = mode & 0x7F;
        if (!dos_vesa && (m <= 3 || m == 7))
            vga_text(mode, dos_rows * dos_font, dos_font);
        else
            vga_text(3, 400, 16);
    }
    mode_was_set();
}

/* The program's own size, if one was chosen: 0 if the screen is that now.
 * If the card won't, DOS's size is put back and the choice forgotten. */
static int size_own(void)
{
    int i;
    if (!own_rows || changed)
        return 0;
    for (i = 0; i < nfound; i++)
        if (found[i].rows == own_rows && found[i].cols == own_cols && found_mode[i] > 0) {
            if (!pal_known)
                pal_learn();           /* DOS's colours, before a mode set loses them */
            changed = 1;
            if (found_mode[i] >= 0x100) {
                if (!vesa_set(found_mode[i]))
                    break;
            } else
                vga_text(3, own_rows == 43 ? 350 : 400, own_rows == 25 ? 16 : 8);
            mode_was_set();
            if (ScreenRows() == own_rows && ScreenCols() == own_cols)
                return 0;
            break;
        }
    size_back();
    own_rows = own_cols = 0;
    return -1;
}

int tk_plat_sizes(TK_Size *out, int max)
{
    int i;
    if (nfound < 0)
        find_sizes();
    for (i = 0; i < nfound && i < max; i++)
        out[i] = found[i];
    return i;
}

static void take_screen(void);

int tk_plat_set_size(int c, int r)
{
    int i, ok = -1;
    if (nfound < 0)
        find_sizes();
    if (!c && !r) {                    /* DOS's own */
        c = dos_cols;
        r = dos_rows;
    }
    for (i = 0; i < nfound; i++)
        if (found[i].rows == r && found[i].cols == c)
            ok = 0;
    if (ok)
        return -1;
    own_rows = own_cols = 0;
    size_back();
    if (r != dos_rows || c != dos_cols) {
        own_rows = r;
        own_cols = c;
        ok = size_own();
    }
    take_screen();                     /* whatever happened: the size the card has now */
    return ok;
}

/* TK's screen, from nothing: when TK starts, after a size change, and
 * after a program ran. The program's own size again first. */
static void take_screen(void)
{
    size_own();
    rows = ScreenRows();
    cols = ScreenCols();
    free(shown);
    shown = malloc(rows * cols * 2);   /* what TK never draws: the first show writes it all */
    if (shown)
        memset(shown, 0xFF, rows * cols * 2);
    shape = crow = ccol = -1;
    blink(0);
    pal_show(1);
    has_mouse = (mouse_call(0, NULL, NULL, NULL) & 0xFFFF) == 0xFFFF;
    has_wheel = wheel_left = 0;
    if (has_mouse) {
        /* CuteMouse's wheel: function 11h answers 574Dh ("WM") when the
         * driver has it, and CX bit 0 when the mouse has a wheel; from
         * then on function 3 gives the wheel's steps in BH. Other drivers
         * don't answer, and the wheel is never reported. */
        int bx = 0, cx = 0, dx = 0;
        has_wheel = (mouse_call(0x11, &bx, &cx, &dx) & 0xFFFF) == 0x574D && (cx & 1);
        /* The whole screen, eight virtual pixels to a cell across and
         * down, whatever the driver takes the mode to be (it may not know
         * a VESA one). */
        cx = 0;
        dx = cols * 8 - 1;
        mouse_call(7, NULL, &cx, &dx);
        cx = 0;
        dx = rows * 8 - 1;
        mouse_call(8, NULL, &cx, &dx);
        /* The driver's own pointer stays hidden (a reset hides it): it
         * draws one only in the BIOS's text modes, not in VESA ones, so
         * TK draws its own in every size (tk_pointer, TKSCREEN.C). */
    }
    buttons = 0;
    prow = pcol = -1;
    tk_pointer_lost();
}

/* ---- DOS's critical errors -------------------------------------------------------- */
/* When a drive isn't ready (a floppy drive with no disk in it), DOS calls
 * interrupt 24h, whose usual handler asks "Abort, Retry, Fail?" over TK's
 * screen. While TK has the screen, a handler of its own answers instead:
 * Fail, so the call that met the error just fails (Ignore if DOS doesn't
 * allow Fail for that call). It is real-mode code, in DOS memory:
 *     test ah, 08h ; jnz fail ; test ah, 20h ; jnz ignore
 *     fail: mov al, 3 ; iret
 *     ignore: mov al, 0 ; iret
 * tk_plat_done puts DOS's own back; and DOS itself puts back the vector
 * it found when the program ends, in any way. */
static const unsigned char crit_code[16] = {
    0xF6, 0xC4, 0x08, 0x75, 0x05, 0xF6, 0xC4, 0x20, 0x75, 0x03, 0xB0, 0x03, 0xCF, 0xB0, 0x00, 0xCF,
};
static __dpmi_raddr crit_old;
static int crit_seg = -1, crit_on;

static void crit_install(void)
{
    __dpmi_raddr a;
    int sel;
    if (crit_on)
        return;
    if (crit_seg < 0) {
        int seg = __dpmi_allocate_dos_memory(1, &sel);
        if (seg == -1)
            return;
        crit_seg = seg;
        dosmemput(crit_code, sizeof crit_code, (unsigned long)seg * 16);
    }
    if (__dpmi_get_real_mode_interrupt_vector(0x24, &crit_old))
        return;
    a.segment = (unsigned short)crit_seg;
    a.offset16 = 0;
    if (!__dpmi_set_real_mode_interrupt_vector(0x24, &a))
        crit_on = 1;
}

/* DOS's own handler back: when TK gives up the screen, and while a
 * program TK starts runs, which should see DOS's usual question. */
static void crit_remove(void)
{
    if (crit_on) {
        __dpmi_set_real_mode_interrupt_vector(0x24, &crit_old);
        crit_on = 0;
    }
}

/* Ctrl+C and Ctrl+Break are keys while TK has the screen: DJGPP is told
 * not to turn them into SIGINT (and TKMAIN.C ignores SIGINT as well). */
static int ctrl_c_was = 1;

int tk_plat_init(void)
{
    if (ScreenRows() < 25 || ScreenCols() < 80)
        return -1;
    mode = _farpeekb(_dos_ds, BIOS_MODE);
    vga = find_vga();
    dos_rows = ScreenRows();
    dos_cols = ScreenCols();
    dos_font = _farpeekw(_dos_ds, BIOS_POINTS);
    dos_vesa = vesa_now();
    own_rows = own_cols = changed = given = 0;
    nfound = -1;
    if (vga && !pal_known)
        pal_learn();                   /* DOS's colours, before any mode set loses them */
    keep_user_screen();
    crit_install();
    ctrl_c_was = __djgpp_set_ctrl_c(0);
    take_screen();
    return 0;
}

/* Give the screen back to DOS, as it was: the shapes, DOS's own size and
 * font, the colours, the cursor, and what DOS showed. The driver's mouse
 * pointer stays hidden, as the reset left it; TK's own is gone with TK's
 * screen. If the screen is not in DOS's mode and size now (the program
 * set a mode of its own after tk_screen_give, then crashed or ended),
 * DOS's mode is set again whatever TK thinks it left. */
static void give_screen(void)
{
    tk_plat_shapes_done();
    if (_farpeekb(_dos_ds, BIOS_MODE) != mode || ScreenRows() != dos_rows || ScreenCols() != dos_cols)
        changed = 1;
    size_back();
    blink(1);
    pal_show(0);
    cursor_shape(0x0607);
    put_user_screen();
}

/* Nothing is freed here: this is called on a crash too, when the heap
 * may be damaged. take_screen frees the old copy when TK starts again. */
/* Keys left in the BIOS's buffer, and the BIOS's note of a Ctrl+Break,
 * are the program's, not DOS's: let go, so the prompt after the program
 * neither takes a key typed for the program nor answers "^C" to a
 * Ctrl+C (Copy) the program had. */
static void keys_clear(void)
{
    int ints = __dpmi_get_and_disable_virtual_interrupt_state();
    _farpokew(_dos_ds, BIOS_KBD_HEAD, _farpeekw(_dos_ds, BIOS_KBD_TAIL));
    _farpokeb(_dos_ds, BIOS_BREAK, (unsigned char)(_farpeekb(_dos_ds, BIOS_BREAK) & 0x7F));
    __dpmi_get_and_set_virtual_interrupt_state(ints);
}

void tk_plat_done(void)
{
    crit_remove();
    give_screen();
    __djgpp_set_ctrl_c(ctrl_c_was);
    keys_clear();
}

int tk_plat_rows(void) { return rows; }
int tk_plat_cols(void) { return cols; }

/* Only the rows that changed are written. (TK's mouse pointer is in the
 * cells given; the driver's is never shown, so there is no hiding it.) */
void tk_plat_show(const unsigned short *cells, int row, int col, int cursor)
{
    int r, n = cols * 2;
    for (r = 0; r < rows; r++) {
        const unsigned short *line = cells + r * cols;
        if (shown && !memcmp(shown + r * cols, line, n))
            continue;
        ScreenUpdateLine(line, r);
        if (shown)
            memcpy(shown + r * cols, line, n);
    }
    if (cursor != shape) {
        cursor_shape(cursor == 0 ? 0x2000 : cursor == 2 ? 0x0007 : 0x0607);
        shape = cursor;
    }
    if (cursor && (row != crow || col != ccol)) {
        ScreenSetCursor(row, col);
        crow = row;
        ccol = col;
    }
}

/* One cell, straight into the text screen's memory: TK's pointer as it
 * moves, and the cell it leaves. */
void tk_plat_cell(int row, int col, unsigned short cell)
{
    if (row < 0 || row >= rows || col < 0 || col >= cols)
        return;
    _farpokew(_dos_ds, ScreenPrimary + 2 * (row * cols + col), cell);
    if (shown)
        shown[row * cols + col] = cell;
}

/* What INT 16h AH=12h would say about Shift and Ctrl, read straight from
 * the BIOS's memory. */
static int shift_flags(void)
{
    return _farpeekb(_dos_ds, BIOS_SHIFT);
}

static int key_waiting(void)
{
    return _farpeekw(_dos_ds, BIOS_KBD_HEAD) != _farpeekw(_dos_ds, BIOS_KBD_TAIL);
}

long tk_plat_ms(void)
{
    return (long)(_farpeekl(_dos_ds, BIOS_TICKS) * 54.9254);
}

/* The Alt key's letters, by scan code. */
static int alt_letter(int scan)
{
    static const char row1[] = "QWERTYUIOP", row2[] = "ASDFGHJKL", row3[] = "ZXCVBNM", digits[] = "1234567890";
    if (scan >= 0x10 && scan <= 0x19) return row1[scan - 0x10];
    if (scan >= 0x1E && scan <= 0x26) return row2[scan - 0x1E];
    if (scan >= 0x2C && scan <= 0x32) return row3[scan - 0x2C];
    if (scan >= 0x78 && scan <= 0x81) return digits[scan - 0x78];
    switch (scan) {
    case 0x27: return ';';
    case 0x28: return '\'';
    case 0x33: return ',';
    case 0x34: return '.';
    case 0x35: return '/';
    case 0x82: return '-';
    case 0x83: return '=';
    }
    return 0;
}

/* A BIOS keystroke (scan code << 8 | character) as one of TK's keys. */
static int translate(int ax)
{
    int scan = (ax >> 8) & 0xFF, ch = ax & 0xFF, f = shift_flags();
    int shift = (f & 3) ? TK_SHIFT : 0;
    if (ch == 0 || (ch == 0xE0 && scan != 0)) {
        int a;
        switch (scan) {
        case 0x48: return TK_UP | shift;
        case 0x50: return TK_DOWN | shift;
        case 0x4B: return TK_LEFT | shift;
        case 0x4D: return TK_RIGHT | shift;
        case 0x47: return TK_HOME | shift;
        case 0x4F: return TK_END | shift;
        case 0x49: return TK_PGUP | shift;
        case 0x51: return TK_PGDN | shift;
        case 0x52: return TK_INS | shift;
        case 0x53: return TK_DEL | shift;
        case 0x8D: return TK_CTRL | TK_UP | shift;
        case 0x91: return TK_CTRL | TK_DOWN | shift;
        case 0x73: return TK_CTRL | TK_LEFT | shift;
        case 0x74: return TK_CTRL | TK_RIGHT | shift;
        case 0x77: return TK_CTRL | TK_HOME | shift;
        case 0x75: return TK_CTRL | TK_END | shift;
        case 0x84: return TK_CTRL | TK_PGUP | shift;
        case 0x76: return TK_CTRL | TK_PGDN | shift;
        case 0x92: return TK_CTRL | TK_INS;
        case 0x93: return TK_CTRL | TK_DEL;
        case 0x98: return TK_ALT | TK_UP;
        case 0xA0: return TK_ALT | TK_DOWN;
        case 0x9B: return TK_ALT | TK_LEFT;
        case 0x9D: return TK_ALT | TK_RIGHT;
        case 0x0F: return TK_SHIFT | TK_TAB;
        case 0x94: return TK_CTRL | TK_TAB;
        case 0x0E: return TK_ALT | TK_BACKSPACE;
        case 0x1C: case 0xA6: return TK_ALT | TK_ENTER;
        case 0x85: return TK_F11;
        case 0x86: return TK_F12;
        case 0x87: return TK_SHIFT | TK_F11;
        case 0x88: return TK_SHIFT | TK_F12;
        case 0x89: return TK_CTRL | TK_F11;
        case 0x8A: return TK_CTRL | TK_F12;
        case 0x8B: return TK_ALT | TK_F11;
        case 0x8C: return TK_ALT | TK_F12;
        }
        if (scan >= 0x3B && scan <= 0x44) return TK_F1 + scan - 0x3B;
        if (scan >= 0x54 && scan <= 0x5D) return TK_SHIFT | (TK_F1 + scan - 0x54);
        if (scan >= 0x5E && scan <= 0x67) return TK_CTRL | (TK_F1 + scan - 0x5E);
        if (scan >= 0x68 && scan <= 0x71) return TK_ALT | (TK_F1 + scan - 0x68);
        a = alt_letter(scan);
        return a ? TK_ALT | a : TK_NONE;
    }
    if (ch == 8 && scan == 0x0E) return TK_BACKSPACE;
    if (ch == 0x7F && scan == 0x0E) return TK_CTRL | TK_BACKSPACE;
    if (ch == 9 && scan == 0x0F) return TK_TAB;
    if (ch == 13 && (scan == 0x1C || scan == 0xE0)) return TK_ENTER;
    if (ch == 10 && (scan == 0x1C || scan == 0xE0)) return TK_CTRL | TK_ENTER;
    if (ch == 27 && scan == 0x01) return TK_ESC;
    if (ch < 32) return TK_CTRL | ('@' + ch) | shift;     /* Ctrl-A is 1 */
    if (ch == ' ' && (f & 4)) return TK_CTRL | ' ';         /* Ctrl-Space */
    return ch;
}

/* Is a key waiting that TK will act on? The main loop draws only when
 * none is, so keys that come faster than the screen can be drawn are all
 * taken first, and holding a key down never runs on after it's let go. */
/* The mouse's place, and the wheel's steps kept for tk_plat_key; TK's
 * pointer follows if it moved. Returns the buttons (bit 0: the left). */
static int mouse_poll(int *row, int *col)
{
    int b = 0, x = 0, y = 0;
    mouse_call(3, &b, &x, &y);
    if (has_wheel)
        wheel_left += (signed char)(b >> 8);   /* down is positive */
    *row = y / 8;
    *col = x / 8;
    if (*row > rows - 1) *row = rows - 1;
    if (*col > cols - 1) *col = cols - 1;
    if (*row != prow || *col != pcol) {
        prow = *row;                   /* it moved: TK's pointer follows, two cells written */
        pcol = *col;
        tk_pointer(*row, *col);
    }
    return b & 0xFF;
}

/* The first key in the BIOS's buffer that is one of TK's, left there,
 * past any that are not (Ctrl+Break's 0000h); TK_NONE if none is. The
 * buffer is a ring of 16 words at 41Eh-43Dh. While a long job looks for
 * keys this way, TK's pointer still follows the mouse. */
int tk_plat_peek(void)
{
    unsigned head = _farpeekw(_dos_ds, BIOS_KBD_HEAD), tail = _farpeekw(_dos_ds, BIOS_KBD_TAIL), k;
    int n;
    if (has_mouse && !given) {
        int r, c;
        mouse_poll(&r, &c);
    }
    for (n = 0; head != tail && n < 16; n++) {
        k = _farpeekw(_dos_ds, 0x400 + head);
        if ((k & 0xFF) == 0xF0 && (k >> 8))
            k &= 0xFF00;               /* as INT 16h AH=10h gives it */
        if (translate(k) != TK_NONE)
            return translate(k);
        head = head + 2 >= 0x3E ? 0x1E : head + 2;
    }
    return TK_NONE;
}

/* (Wheel steps not yet given count as waiting too: the screen is drawn
 * once for a turn of the wheel, not once for each step of it.) */
int tk_plat_pending(void)
{
    return wheel_left != 0 || tk_plat_peek() != TK_NONE;
}

int tk_plat_key(void)
{
    for (;;) {
        __dpmi_regs r;
        if (key_waiting()) {
            int k;
            memset(&r, 0, sizeof r);
            r.h.ah = 0x10;             /* read it, extended keys too */
            bios(0x16, &r);
            k = translate(r.x.ax);
            if (k != TK_NONE)
                return k;
            continue;
        }
        if (has_mouse) {
            int row, col, b = mouse_poll(&row, &col);
            tk_mouse.wheel = 0;
            if ((b & 1) != (buttons & 1)) {
                buttons = b;
                mrow = row;
                mcol = col;
                tk_mouse.row = row;
                tk_mouse.col = col;
                tk_mouse.event = (b & 1) ? tk_mouse_press(row, col) : TK_RELEASE;
                return TK_MOUSE;
            }
            if ((b & 1) && (row != mrow || col != mcol)) {
                mrow = row;
                mcol = col;
                tk_mouse.row = row;
                tk_mouse.col = col;
                tk_mouse.event = TK_DRAG;
                return TK_MOUSE;
            }
            if (wheel_left) {          /* one step at a time */
                tk_mouse.row = row;
                tk_mouse.col = col;
                tk_mouse.event = TK_WHEEL;
                tk_mouse.wheel = wheel_left > 0 ? 1 : -1;
                wheel_left -= tk_mouse.wheel;
                return TK_MOUSE;
            }
        }
        __dpmi_yield();                /* let DOSBox-X rest while nothing happens */
    }
}

/* ---- running programs ----------------------------------------------------------- */

/* A key, after the ones typed while the program ran (they were for it). */
static void wait_key(void)
{
    __dpmi_regs r;
    while (key_waiting()) {
        memset(&r, 0, sizeof r);
        r.h.ah = 0x10;
        bios(0x16, &r);
    }
    memset(&r, 0, sizeof r);
    r.h.ah = 0x10;
    bios(0x16, &r);
}

/* Leave TK's screen to a program: the screen as DOS had it, with DOS's
 * character shapes, number of lines, colours, cursor and blinking, no
 * mouse pointer, and DOS's own critical-error handler. */
static void leave_screen(void)
{
    crit_remove();
    give_screen();
}

/* Back from a program: TK's text mode if the program changed it, TK's
 * number of lines, the screen's size read again, TK's colours, mouse and
 * handler. take_screen forgets what was shown, so the next show writes
 * every cell. TK gives its character shapes again itself (tk_screen_again). */
static void come_back(void)
{
    if (_farpeekb(_dos_ds, BIOS_MODE) != mode || ScreenRows() != dos_rows || ScreenCols() != dos_cols) {
        if (!pal_known)
            pal_learn();
        changed = 1;                   /* the program left another mode or size: DOS's again, */
        size_back();                   /* then the program's own (take_screen) */
    }
    take_screen();
    crit_install();
}

/* The display for the program itself (tk_screen_give): as for another
 * program, but TK's critical-error handler stays, as the program still
 * runs. And back (tk_screen_take): as after another program. */
void tk_plat_give(void)
{
    give_screen();
    given = 1;
}

void tk_plat_take(void)
{
    given = 0;
    come_back();
}

int tk_plat_run(const char *cmd, int flags)
{
    int st;
    if (strlen(cmd) > TK_CMD_MAX)
        return -1;
    leave_screen();
    if (flags & TK_EXEC_SHELL)
        fputs("\r\nType EXIT to come back.\r\n", stdout);
    fflush(stdout);
    st = system(cmd);
    keep_user_screen();                /* what DOS shows when TK gives up the screen: the program's last one */
    if (flags & TK_EXEC_PAUSE) {
        fputs("\r\nPress a key to go back.", stdout);
        fflush(stdout);
        wait_key();
    }
    come_back();
    return st;
}

/* The drive is made current first (setdisk), then the folder on it. */
int tk_plat_chdir(const char *path)
{
    int d;
    if (!isalpha((unsigned char)path[0]) || path[1] != ':')
        return -1;
    d = toupper((unsigned char)path[0]) - 'A';
    setdisk(d);
    if (getdisk() != d)
        return -1;
    return chdir(path) ? -1 : 0;
}

/* ---- folders and drives ---------------------------------------------------------- */
/* DJGPP's findfirst and findnext give long names where DOS has them
 * (Windows 9x, DOSLFN, DOSBox-X), and 8.3 names elsewhere; one call each
 * gives an entry's name, size, date and attributes. */
#define DOS_RDONLY 0x01
#define DOS_HIDDEN 0x02
#define DOS_SYSTEM 0x04
#define DOS_DIREC  0x10
#define DOS_ARCH   0x20

/* A DOS date and time as the C library's time. */
static long dos_time(unsigned short d, unsigned short t)
{
    struct tm tm;
    memset(&tm, 0, sizeof tm);
    tm.tm_year = ((d >> 9) & 0x7F) + 80;
    tm.tm_mon = ((d >> 5) & 15) - 1;
    tm.tm_mday = d & 31;
    tm.tm_hour = t >> 11;
    tm.tm_min = (t >> 5) & 63;
    tm.tm_sec = (t & 31) * 2;
    tm.tm_isdst = -1;
    return (long)mktime(&tm);
}

/* Can the drive be read? Its free space, which DOS can't give for a
 * drive that doesn't exist or isn't ready (AX = FFFFh). */
static int drive_ok(int letter)
{
    __dpmi_regs r;
    memset(&r, 0, sizeof r);
    r.h.ah = 0x36;
    r.h.dl = (unsigned char)(toupper(letter) - 'A' + 1);
    bios(0x21, &r);
    return r.x.ax != 0xFFFF;
}

/* A search stopped before its end: with long names, DOS keeps a handle
 * open for it until it is closed (AX=71A1h). */
static void find_close(struct ffblk *f)
{
    __dpmi_regs r;
    if (memcmp(f->lfn_magic, "LFN32", 6))
        return;
    memset(&r, 0, sizeof r);
    r.x.ax = 0x71A1;
    r.x.bx = (unsigned short)f->lfn_handle;
    bios(0x21, &r);
}

int tk_plat_dir(const char *dir, int (*each)(const TK_Entry *e, void *ctx), void *ctx)
{
    char pat[TK_PATH];
    struct ffblk f;
    TK_Entry e;
    if (tk_join(dir, "*.*", pat))
        return -1;
    /* An empty root has no . and .., so it finds nothing at all; that
     * is no error if the drive itself can be read. */
    if (findfirst(pat, &f, DOS_RDONLY | DOS_HIDDEN | DOS_SYSTEM | DOS_DIREC | DOS_ARCH))
        return tk_is_root(dir) && drive_ok(dir[0]) ? 0 : -1;
    do {
        if (!strcmp(f.ff_name, ".") || !strcmp(f.ff_name, ".."))
            continue;
        memset(&e, 0, sizeof e);
        snprintf(e.name, sizeof e.name, "%s", f.ff_name);
        e.size = f.ff_fsize > (unsigned long)LONG_MAX ? LONG_MAX : (long)f.ff_fsize;
        e.mtime = dos_time(f.ff_fdate, f.ff_ftime);
        e.attr = (f.ff_attrib & DOS_DIREC ? TK_FA_DIR : 0) | (f.ff_attrib & DOS_RDONLY ? TK_FA_RDONLY : 0)
                 | (f.ff_attrib & DOS_HIDDEN ? TK_FA_HIDDEN : 0) | (f.ff_attrib & DOS_SYSTEM ? TK_FA_SYSTEM : 0);
        if (f.ff_attrib & DOS_DIREC)
            e.size = 0;
        if (each(&e, ctx)) {
            find_close(&f);
            return 0;
        }
    } while (!findnext(&f));
    return 0;
}

/* The drives DOS has: C: to Z: are those DOS lets TK make current (that
 * doesn't touch the disk); A: likewise, B: only when the BIOS says there
 * are two floppy drives, as on one DOS makes B: a second name for A: and
 * asks for a disk to be swapped. */
int tk_plat_drives(char *letters)
{
    int n = 0, d, cur = getdisk(), eq = _farpeekw(_dos_ds, 0x410);
    int floppies = (eq & 1) ? ((eq >> 6) & 3) + 1 : 0;
    for (d = 0; d < 26; d++) {
        if (d == 1 && floppies < 2)
            continue;
        setdisk(d);
        if (getdisk() == d)
            letters[n++] = (char)('A' + d);
    }
    setdisk(cur);
    letters[n] = 0;
    return n;
}

/* A path as DJGPP's _fixpath makes it ("c:/djgpp/bin"), as TK keeps it
 * ("C:\DJGPP\BIN"). Without the flag, _fixpath gives 8.3 names in small
 * letters; with it, as they are on the disk, as findfirst does. */
static void fixed(const char *in, char *out)
{
    char buf[TK_PATH];                 /* _fixpath writes at most FILENAME_MAX, 260 */
    int keep = _crt0_startup_flags;
    size_t n;
    char *s;
    _crt0_startup_flags |= _CRT0_FLAG_PRESERVE_FILENAME_CASE;
    _fixpath(in, buf);
    _crt0_startup_flags = keep;
    snprintf(out, TK_PATH, "%s", buf);
    for (s = out; *s; s++)
        if (*s == '/')
            *s = '\\';
    if (out[0] && out[1] == ':')
        out[0] = (char)toupper((unsigned char)out[0]);
    n = strlen(out);
    if (n == 2 && out[1] == ':')
        strcat(out, "\\");
    while (n > 3 && out[n - 1] == '\\')
        out[--n] = 0;
}

void tk_plat_cwd(char *out)
{
    fixed(".", out);
}

/* ---- one entry, and files ------------------------------------------------------------ */
/* One entry by its path: findfirst on the name itself. A root has no
 * entry of its own, so it is a folder if its drive can be read. DOS has
 * no links. */
int tk_plat_stat(const char *path, TK_Entry *e)
{
    struct ffblk f;
    memset(e, 0, sizeof *e);
    if (tk_is_root(path)) {
        e->attr = TK_FA_DIR;
        return drive_ok(path[0]) ? 0 : -1;
    }
    if (strpbrk(path, "*?") || findfirst(path, &f, DOS_RDONLY | DOS_HIDDEN | DOS_SYSTEM | DOS_DIREC | DOS_ARCH))
        return -1;
    find_close(&f);
    snprintf(e->name, sizeof e->name, "%s", f.ff_name);
    e->size = f.ff_attrib & DOS_DIREC ? 0 : f.ff_fsize > (unsigned long)LONG_MAX ? LONG_MAX : (long)f.ff_fsize;
    e->mtime = dos_time(f.ff_fdate, f.ff_ftime);
    e->attr = (f.ff_attrib & DOS_DIREC ? TK_FA_DIR : 0) | (f.ff_attrib & DOS_RDONLY ? TK_FA_RDONLY : 0)
              | (f.ff_attrib & DOS_HIDDEN ? TK_FA_HIDDEN : 0) | (f.ff_attrib & DOS_SYSTEM ? TK_FA_SYSTEM : 0);
    return 0;
}


/* On DOS a TK path is the file's own name, so these are C's own calls. */
FILE *tk_plat_fopen(const char *path, const char *how) { return fopen(path, how); }
int tk_plat_remove(const char *path) { return remove(path) ? -1 : 0; }
int tk_plat_rename(const char *from, const char *to) { return rename(from, to) ? -1 : 0; }

/* ---- the file work's calls (DS's, from its DOS.C) ----------------------------------- */

void tk_plat_rescan(int letter)
{
    char cmd[32];
    int st;
    snprintf(cmd, sizeof cmd, "RESCAN %c: /Q >NUL", toupper(letter));
    st = system(cmd);                  /* DOSBox-X's own command: tried, about 20 ms at 486 speed */
    (void)st;                          /* (if it fails, the folder is read as it is) */
}

void tk_plat_say(const char *line)
{
    printf("%s\n", line);
    fflush(stdout);
}

/* A folder, by DOS's own call: 7139h where long names are on, else 39h.
 * Not C's mkdir: DJGPP's sets the new folder's attributes after making
 * it, and DOSBox-X keeps the attributes of a folder on a mounted host
 * folder in a file of its own beside it, .DBLOCALFILE_ATR_NAME, which
 * then shows on the host (in a project's git status, say). */
int tk_plat_mkdir(const char *path)
{
    __dpmi_regs r;
    size_t n = strlen(path) + 1;
    int lfn = _use_lfn(path);
    if (n > TK_PATH) {
        errno = ENAMETOOLONG;
        return -1;
    }
    dosmemput(path, n, __tb);
    for (;;) {
        TK_Entry e;
        memset(&r, 0, sizeof r);
        r.x.ax = lfn ? 0x7139 : 0x3900;
        r.x.flags = 1;                 /* carry set: a DOS without 7139h leaves it so, with AX 7100h */
        r.x.ds = (unsigned short)(__tb >> 4);
        r.x.dx = (unsigned short)(__tb & 15);
        bios(0x21, &r);
        if (lfn && (r.x.flags & 1) && r.x.ax == 0x7100) {   /* no long-name calls after all */
            lfn = 0;
            continue;
        }
        if (!(r.x.flags & 1))
            return 0;
        /* DOS says "access denied" (5) both for a name that is there and
         * for a full root folder or a read-only disk: look which */
        if (r.x.ax == 2 || r.x.ax == 3)
            errno = ENOENT;
        else if (r.x.ax == 0x50 || ((r.x.ax == 5) && !tk_plat_stat(path, &e)))
            errno = EEXIST;
        else
            errno = EACCES;
        return -1;
    }
}
int tk_plat_rmdir(const char *path) { return rmdir(path) ? -1 : 0; }

int tk_plat_set_time(const char *path, long mtime)
{
    struct utimbuf u;
    u.actime = u.modtime = (time_t)mtime;
    return utime(path, &u) ? -1 : 0;
}

/* DOS's read-only, hidden and system bits; the archive bit (and a
 * folder's) are kept as they are. */
int tk_plat_set_attr(const char *path, int a)
{
    int now = _chmod(path, 0);
    if (now < 0)
        return -1;
    now &= ~(DOS_RDONLY | DOS_HIDDEN | DOS_SYSTEM | DOS_DIREC);
    now |= (a & TK_FA_RDONLY ? DOS_RDONLY : 0) | (a & TK_FA_HIDDEN ? DOS_HIDDEN : 0) | (a & TK_FA_SYSTEM ? DOS_SYSTEM : 0);
    return _chmod(path, 1, now) < 0 ? -1 : 0;
}

/* statfs asks DOS (with FAT32's call where there is one). */
long long tk_plat_free(const char *path)
{
    struct statfs st;
    char root[4];
    snprintf(root, sizeof root, "%c:\\", path[0]);
    if (statfs(root, &st) || st.f_bsize <= 0)
        return -1;
    return (long long)st.f_bavail * st.f_bsize;
}

int tk_plat_long_names(const char *path)
{
    return _use_lfn(path) != 0;
}

/* The drive's own name for a path: _truename_sfn follows SUBST and JOIN
 * and gives the short names, so "D:\MY PROJECTS" and "D:\MYPROJ~1" are
 * one. Only a path that exists has one. */
int tk_plat_true_name(const char *path, char *out)
{
    char buf[FILENAME_MAX + 1];
    if (!_truename_sfn(path, buf) || strlen(buf) >= TK_PATH)
        return -1;
    memcpy(out, buf, strlen(buf) + 1);
    return 0;
}

void tk_plat_drive_dir(int letter, char *out)
{
    char in[4];
    in[0] = (char)letter;
    in[1] = ':';
    in[2] = '.';
    in[3] = 0;
    fixed(in, out);
}

int tk_plat_which(const char *program, char *out)
{
    static const char *const exts[] = { ".COM", ".EXE", ".BAT" };
    const char *s = getenv("PATH");
    char d[TK_PATH], name[TK_PATH], p[TK_PATH];
    int i;
    out[0] = 0;
    if (!s)
        return 0;
    while (*s) {
        const char *end = strchr(s, ';');
        int n = end ? (int)(end - s) : (int)strlen(s);
        if (n > 0 && n < TK_PATH - 20) {
            snprintf(d, sizeof d, "%.*s", n, s);
            for (i = 0; i < 3; i++) {
                snprintf(name, sizeof name, "%.200s%s", program, exts[i]);
                if (!tk_join(d, name, p) && !access(p, F_OK)) {
                    snprintf(out, TK_PATH, "%s", p);
                    return 1;
                }
            }
        }
        s += end ? n + 1 : n;
    }
    return 0;
}
