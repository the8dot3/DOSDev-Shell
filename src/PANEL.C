/* DS - the three columns: the folder above on the left, the folder you
 * are in in the middle, and what is selected on the right. Moving, going
 * in and up, typing to find, the drives (F2), a folder by name, and the
 * mouse over the columns, and which column has the focus: the file list,
 * or the preview while it is scrolled. File work on the shown folder
 * (marks, copy, move, delete) is in WORK.C.
 *
 * A folder is read once, when DS goes to it, and kept sorted in its List;
 * keys only move the cursor, and only the rows on the screen are drawn,
 * so a folder of thousands of entries costs no more per key than a small
 * one. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "DS.H"

List mid, left;
int panel_gen;
int panel_focus;
static char focus_path[TK_PATH];       /* the selection the preview got the focus on */

static int nfolders, nfiles;           /* in mid, counted when it is read */

/* Type to find: the letters typed, and when the last one came. */
static char find[64];
static int nfind;
static long find_ms;
#define FIND_MS 1000                   /* forgotten after this long without a key */

/* The columns' widths: on 80 columns 16, 31 and 33; a wider screen
 * shares its width in the same proportions (at 132: 26, 51 and 55), so
 * the names and the preview have more room. */
#define LEFT_W (tk_cols * 16 / 80)
#define MID_W  (tk_cols * 31 / 80)
#define CH_MARK 0x10                   /* the marker on the row you are on */
/* The column with the focus has a double frame, in a colour role that
 * differs from the frames' own in every theme. The double lines are the
 * cue that works in any colours (and on a monochrome screen); the colour
 * is a second one. TK has no role for it, and keeps DE's roles. */
#define A_ACTIVE TK_A_TYPE

static int list_rows(void)
{
    return TK_DESK_ROWS - 2;
}

/* ---- the focus ------------------------------------------------------------------------ */
/* The preview takes the focus only when it can scroll, and only for the
 * selection it took it on: when another entry is selected (a press in the
 * middle column, a folder gone into, a file deleted), the focus is the
 * list's again. */

static void give_focus(void)
{
    const TK_Entry *e = panel_sel();
    if (!e || !preview_ready(list_rows(), 1) || !preview_can_scroll())
        return;                        /* nothing to scroll: Tab does nothing */
    fs_join(mid.dir, e->name, focus_path);
    panel_focus = 1;
    nfind = 0;                         /* letters typed before are no longer a find */
}

/* The focus back to the list if the selection is no longer the one the
 * preview took it on. This is checked before each key and mouse event,
 * not only when DS draws: while keys are waiting nothing is drawn, and a
 * key that changed the selection (Enter into a folder, Edit > Mark, F2)
 * must not leave the keys after it going to the preview. */
static void focus_moved(void)
{
    char p[TK_PATH];
    const TK_Entry *e = panel_sel();
    if (!panel_focus)
        return;
    if (e)
        fs_join(mid.dir, e->name, p);
    if (!e || strcmp(p, focus_path))
        panel_focus = 0;
}

/* At each draw, also: the same file read again, that now fits. */
static void check_focus(void)
{
    focus_moved();
    if (panel_focus && preview_ready(list_rows(), 0) && !preview_can_scroll())
        panel_focus = 0;
}

/* ---- the lists ------------------------------------------------------------------------ */

static void set_list(List *l, const char *dir, TK_Entry *e, int n)
{
    free(l->e);
    free(l->mark);
    free(l->kind);
    snprintf(l->dir, sizeof l->dir, "%s", dir);
    l->e = e;
    l->n = n;
    l->cur = l->top = 0;
    l->mark = tk_alloc(NULL, n);
    memset(l->mark, 0, n);
    l->kind = tk_alloc(NULL, n);
    memset(l->kind, 0xFF, n);
}

/* An entry's kind, found the first time it is asked for: a folder's
 * means looking for its project.ini, so it is done only for the rows
 * drawn, and once. */
static int list_kind(List *l, int i)
{
    if (l->kind[i] == 0xFF)
        l->kind[i] = (unsigned char)kind_of(l->dir, &l->e[i]);
    return l->kind[i] & 0x3F;          /* (0x80, 0x40: read, and text: see panel_sel_kind) */
}

/* The drives, as the left column shows them at a drive's root: "C:" ... */
static void drives_list(List *l)
{
    char letters[27];
    int n = fs_drives(letters), i;
    TK_Entry *e = tk_alloc(NULL, n * sizeof *e);
    memset(e, 0, n * sizeof *e);
    for (i = 0; i < n; i++) {
        e[i].name[0] = letters[i];
        e[i].name[1] = ':';
        e[i].attr = TK_FA_DIR;
    }
    set_list(l, "", e, n);
}

/* The entry called name (without regard to case), or -1. */
static int index_of(const List *l, const char *name)
{
    int i;
    for (i = 0; i < l->n; i++)
        if (tk_eq_nocase(l->e[i].name, name))
            return i;
    return -1;
}

void panel_select(List *l, const char *name)
{
    int i = index_of(l, name);
    if (i >= 0)
        l->cur = i;
}

/* A path as DS keeps it: the drive letter in capitals, \ between names,
 * no \ at the end but a root's. */
static void tidy(const char *in, char *out)
{
    size_t n;
    char *s;
    snprintf(out, TK_PATH, "%s", in);
    for (s = out; *s; s++)
        if (*s == '/')
            *s = '\\';
    if (out[0] && out[1] == ':')
        out[0] = (char)toupper((unsigned char)out[0]);
    if (out[0] && out[1] == ':' && !out[2])
        strcat(out, "\\");
    n = strlen(out);
    while (n > 3 && out[n - 1] == '\\')
        out[--n] = 0;
}

int panel_go(const char *dir)
{
    char d[TK_PATH], up[TK_PATH], here[3];
    TK_Entry *e;
    int n, i;
    tidy(dir, d);
    if (fs_read(d, &e, &n, cfg_hidden))
        return -1;
    set_list(&mid, d, e, n);
    nfolders = nfiles = 0;
    for (i = 0; i < n; i++) {
        if (e[i].attr & TK_FA_DIR)
            nfolders++;
        else
            nfiles++;
    }
    if (fs_is_root(d)) {
        drives_list(&left);
        here[0] = d[0];
        here[1] = ':';
        here[2] = 0;
        panel_select(&left, here);
    } else {
        fs_parent(d, up);
        if (fs_read(up, &e, &n, cfg_hidden))
            set_list(&left, up, NULL, 0);
        else
            set_list(&left, up, e, n);
        panel_select(&left, tk_base_name(d));
    }
    nfind = 0;
    panel_gen++;
    return 0;
}

const TK_Entry *panel_sel(void)
{
    return mid.n ? &mid.e[mid.cur] : NULL;
}

/* The selected one's kind. A file of no kind DS knows by its name is read
 * (once: the answer is kept with the list, in two bits list_kind leaves
 * out, so the list still draws it by its name) to see whether it is
 * text: then the preview, the status row and Enter take it as text. */
#define K_SNIFFED 0x80
#define K_SNIFFED_TEXT 0x40
int panel_sel_kind(void)
{
    char p[TK_PATH];
    int k;
    if (!mid.n)
        return -1;
    k = list_kind(&mid, mid.cur);
    if (k != K_OTHER)
        return k;
    if (!(mid.kind[mid.cur] & K_SNIFFED)) {
        fs_join(mid.dir, mid.e[mid.cur].name, p);
        mid.kind[mid.cur] = (unsigned char)(K_OTHER | K_SNIFFED | (kind_is_text(p) ? K_SNIFFED_TEXT : 0));
    }
    return mid.kind[mid.cur] & K_SNIFFED_TEXT ? K_TEXT : K_OTHER;
}

/* The message for a folder or drive DS can't read. */
static void cant_read(const char *path)
{
    char s[TK_PATH + 100];
    snprintf(s, sizeof s, "%s can't be read. The drive may not be ready, or the folder may be gone.", path);
    tk_message("Can't read", s);
}

void panel_reread(void)
{
    char d[TK_PATH], name[TK_PATH] = "";
    TK_Entry *marked;
    int top = mid.top, nmarked = 0, i, j, ok;
    if (!mid.dir[0])
        return;
    snprintf(d, sizeof d, "%s", mid.dir);
    if (panel_sel())
        snprintf(name, sizeof name, "%s", panel_sel()->name);
    for (i = 0; i < mid.n; i++)        /* the marks stay on the names still there */
        nmarked += mid.mark[i] != 0;
    marked = tk_alloc(NULL, nmarked * sizeof *marked);
    for (i = j = 0; i < mid.n; i++)
        if (mid.mark[i])
            marked[j++] = mid.e[i];
    ok = !panel_go(d);
    if (ok) {
        int k;
        panel_select(&mid, name);
        mid.top = top;                 /* panel_draw keeps the cursor in view */
        /* The marked ones and the new list are in the same order
         * (fs_order), so one pass along both finds each marked name in
         * the new list, as two sorted card piles are matched: the one
         * that comes first in the order steps on. A name now of another
         * kind (a file where a folder was) is another entry: no mark. */
        for (i = k = 0; i < mid.n && k < nmarked;) {
            int c = fs_order(&mid.e[i], &marked[k]);
            if (c < 0)
                i++;
            else if (c > 0)
                k++;
            else {
                mid.mark[i++] = 1;
                k++;
            }
        }
    }
    free(marked);
    if (ok)
        return;
    while (!fs_is_root(d)) {           /* gone: the nearest folder above it */
        char gone[TK_PATH];
        snprintf(gone, sizeof gone, "%s", tk_base_name(d));
        fs_parent(d, d);
        if (!panel_go(d)) {
            panel_select(&mid, gone);
            return;
        }
    }
    cant_read(mid.dir);                /* not even the root: the old list stays, and DS says why */
}

void panel_move(int i)
{
    if (i > mid.n - 1)
        i = mid.n - 1;
    if (i < 0)
        i = 0;
    mid.cur = i;
}

/* ---- going places --------------------------------------------------------------------- */

static int go(const char *path)
{
    if (!panel_go(path))
        return 0;
    cant_read(path);
    return -1;
}

static void go_in(void)
{
    const TK_Entry *e = panel_sel();
    char p[TK_PATH];
    if (!e || !(e->attr & TK_FA_DIR))
        return;
    fs_join(mid.dir, e->name, p);
    go(p);
}

void panel_up(void)
{
    char up[TK_PATH], name[TK_PATH];
    if (!mid.dir[0] || fs_is_root(mid.dir))
        return;
    fs_parent(mid.dir, up);
    snprintf(name, sizeof name, "%s", tk_base_name(mid.dir));
    if (!go(up))
        panel_select(&mid, name);
}

/* ---- the mouse ------------------------------------------------------------------------ */
/* Where the columns are on the screen: a column's list rows start a row
 * below its frame's top; the middle one's scroll bar is on its right
 * edge. */

/* Scroll the middle column by d rows, the selection kept in view. */
static void scroll_by(int d)
{
    int rows = list_rows();
    mid.top += d;
    if (mid.top > mid.n - rows)
        mid.top = mid.n - rows;
    if (mid.top < 0)
        mid.top = 0;
    if (mid.cur < mid.top)
        mid.cur = mid.top;
    if (mid.cur > mid.top + rows - 1)
        mid.cur = mid.top + rows - 1;
    if (mid.cur > mid.n - 1)
        mid.cur = mid.n - 1;
    if (mid.cur < 0)
        mid.cur = 0;
}

static int own_press = -1;             /* tk_mouse_presses at the last single press on a row of the middle column */

int panel_mouse(void)
{
    int rows = list_rows(), r0 = TK_DESK_TOP + 1, row = tk_mouse.row - r0, col = tk_mouse.col;
    int bar = LEFT_W + MID_W - 1, pressed = M_PRESSED(tk_mouse.event), open;
    if (tk_mouse.row < TK_DESK_TOP || tk_mouse.row >= TK_DESK_TOP + TK_DESK_ROWS)
        return 0;
    focus_moved();
    if (col >= LEFT_W && col < LEFT_W + MID_W) {
        nfind = 0;
        if (pressed)
            panel_focus = 0;
        if (tk_mouse.event == TK_WHEEL) {
            scroll_by(3 * tk_mouse.wheel);
            return 1;
        }
        if (col == bar && mid.n > rows && row >= 0 && row < rows) {
            /* the scroll bar: its arrows a page, its track a place in proportion */
            if (pressed && row == 0)
                panel_move(mid.cur - rows);
            else if (pressed && row == rows - 1)
                panel_move(mid.cur + rows);
            else if ((pressed || tk_mouse.event == TK_DRAG) && row > 0 && row < rows - 1)
                panel_move(rows > 3 ? (int)((long)(row - 1) * (mid.n - 1) / (rows - 3)) : 0);
            return 1;                  /* panel_draw brings the selection into view */
        }
        if (!pressed || row < 0 || row >= rows || col == LEFT_W || col >= bar || mid.top + row >= mid.n)
            return 1;
        /* A double press opens the row only if its first press was a
         * press here, on this row, so the row was selected already. When
         * the first press answered a box that has closed since (Delete,
         * say), the second lands on whatever row is under it now: that
         * row is selected, and nothing is opened. */
        open = tk_mouse.event == TK_DOUBLE && mid.cur == mid.top + row && own_press == tk_mouse_presses - 1;
        mid.cur = mid.top + row;
        if (tk_mouse.event == TK_PRESS)
            own_press = tk_mouse_presses;
        return open ? 2 : 1;
    }
    if (col < LEFT_W) {
        /* the folder above: a press there goes up to it, with that entry selected */
        char name[TK_PATH];
        if (tk_mouse.event != TK_PRESS || row < 0 || row >= rows || col == 0 || col == LEFT_W - 1
            || left.top + row >= left.n)
            return 1;
        snprintf(name, sizeof name, "%s", left.e[left.top + row].name);
        if (!left.dir[0])
            panel_drive(name[0]);      /* at a root: the drives */
        else if (!go(left.dir))
            panel_select(&mid, name);
        return 1;
    }
    /* The preview: the wheel scrolls it, 3 lines a step; a press gives it
     * the focus, when it can scroll; its scroll bar works as the middle
     * one's, in lines. */
    {
        int bar = tk_cols - 1, page = rows > 2 ? rows - 1 : 1;
        if (tk_mouse.event == TK_WHEEL) {
            if (preview_can_scroll())
                preview_to(preview_top() + 3 * tk_mouse.wheel);
            return 1;
        }
        if ((!pressed && tk_mouse.event != TK_DRAG) || row < 0 || row >= rows || !preview_can_scroll())
            return 1;
        if (pressed)
            give_focus();
        if (col == bar) {
            if (pressed && row == 0)
                preview_to(preview_top() - page);
            else if (pressed && row == rows - 1)
                preview_to(preview_top() + page);
            else if (row > 0 && row < rows - 1)
                preview_to(rows > 3 ? (int)((long)(row - 1) * (preview_lines() - rows) / (rows - 3)) : 0);
        }
        return 1;
    }
}

void panel_drive(int letter)
{
    char p[TK_PATH], root[4];
    tk_drive_dir(letter, p);
    snprintf(root, sizeof root, "%c:\\", letter);
    if (!panel_go(p) || (strcmp(p, root) && !panel_go(root)))
        return;
    cant_read(root);
}

/* F2: the drives in a short list; Enter goes to the drive's current
 * folder, or its root if that can't be read. In DOSDev, D: is "Your
 * projects". */
static void pick_drive(void)
{
    char letters[27], items[26][24];
    const char *v[26];
    int n = fs_drives(letters), i, sel = 0, k, dosdev = tk_in_dosdev();
    for (i = 0; i < n; i++) {
        snprintf(items[i], sizeof items[i], "%c:%s", letters[i], dosdev && letters[i] == 'D' ? "  Your projects" : "");
        v[i] = items[i];
        if (letters[i] == mid.dir[0])
            sel = i;
    }
    if (!n)
        return;
    k = tk_pick("Drives", v, n, sel, TK_DESK_TOP + 1, LEFT_W + 2);
    if (k >= 0)
        panel_drive(letters[k]);
}

/* A typed path made whole: from the shown folder when it isn't, with "."
 * and ".." taken out, / as \, and no spaces around it. */
static void whole_path(const char *in, char *out)
{
    char t[TK_PATH], *s, *part, *next;
    size_t n;
    while (*in == ' ')
        in++;
    snprintf(t, sizeof t, "%s", in);
    n = strlen(t);
    while (n && t[n - 1] == ' ')
        t[--n] = 0;
    for (s = t; *s; s++)
        if (*s == '/')
            *s = '\\';
    if (isalpha((unsigned char)t[0]) && t[1] == ':')
        snprintf(out, TK_PATH, "%c:\\", toupper((unsigned char)t[0]));
    else if (mid.dir[0])
        snprintf(out, TK_PATH, t[0] == '\\' ? "%.2s\\" : "%s", mid.dir);
    else
        snprintf(out, TK_PATH, "C:\\");
    part = isalpha((unsigned char)t[0]) && t[1] == ':' ? t + 2 : t;
    for (; part; part = next) {
        next = strchr(part, '\\');
        if (next)
            *next++ = 0;
        if (!part[0] || !strcmp(part, "."))
            continue;
        if (!strcmp(part, "..")) {
            fs_parent(out, out);
        } else {
            char q[TK_PATH];
            fs_join(out, part, q);
            snprintf(out, TK_PATH, "%s", q);
        }
    }
}

int panel_visit(const char *path)
{
    char p[TK_PATH];
    whole_path(path, p);
    return go(p);
}

/* ---- keys ----------------------------------------------------------------------------- */

static int starts_nocase(const char *name, const char *s)
{
    for (; *s; s++, name++)
        if (toupper((unsigned char)*name) != toupper((unsigned char)*s))
            return 0;
    return 1;
}

/* The find text as it is now: the first name starting with it. */
static int find_first(void)
{
    int i;
    for (i = 0; i < mid.n; i++)
        if (starts_nocase(mid.e[i].name, find))
            return i;
    return -1;
}

/* A letter typed: added to the find text if some name starts with that. */
static void find_key(int k)
{
    int i;
    find_ms = tk_ms();
    if (nfind >= (int)sizeof find - 1)
        return;
    find[nfind] = (char)k;
    find[nfind + 1] = 0;
    i = find_first();
    if (i < 0) {
        find[nfind] = 0;
        return;
    }
    nfind++;
    mid.cur = i;
}

int panel_key(int k)
{
    int rows = list_rows();
    focus_moved();
    if (panel_focus) {
        /* The preview has the focus: the keys that move scroll it, and
         * the list's own keys (letters to find, Space, Backspace, Right)
         * do nothing. Enter, F2 and the rest act as from the list. */
        if (k == TK_TAB || k == TK_LEFT || k == TK_ESC) {
            panel_focus = 0;
            return 1;
        }
        if (preview_key(k) || (k >= ' ' && k < 256) || k == TK_BACKSPACE || k == TK_RIGHT)
            return 1;
    }
    if (nfind && tk_ms() - find_ms > FIND_MS)
        nfind = 0;
    if (k > ' ' && k < 256) {          /* Space marks (C_MARK): never found */
        find_key(k);
        return 1;
    }
    if (k == TK_BACKSPACE && nfind) {
        find[--nfind] = 0;
        find_ms = tk_ms();
        if (nfind)
            panel_move(find_first());
        return 1;
    }
    nfind = 0;
    switch (k) {
    case TK_TAB: give_focus(); break;
    case TK_UP: panel_move(mid.cur - 1); break;
    case TK_DOWN: panel_move(mid.cur + 1); break;
    case TK_PGUP: panel_move(mid.cur - rows); break;
    case TK_PGDN: panel_move(mid.cur + rows); break;
    case TK_HOME: panel_move(0); break;
    case TK_END: panel_move(mid.n - 1); break;
    case TK_RIGHT:
    case TK_ENTER:
        if (!panel_sel() || !(panel_sel()->attr & TK_FA_DIR))
            return 0;
        go_in();
        break;
    case TK_LEFT:
    case TK_BACKSPACE: panel_up(); break;
    case TK_F2: pick_drive(); break;
    default: return 0;
    }
    return 1;
}

/* ---- drawing -------------------------------------------------------------------------- */

/* A size in a few characters: 212, 24 K, 3 M, 2 G. */
static void size_text(long s, char *out, size_t n)
{
    long k = s / 1024 + (s % 1024 >= 512), m = s / 1048576 + (s % 1048576 >= 524288);
    if (s < 1000)
        snprintf(out, n, "%ld", s);
    else if (k < 1000)
        snprintf(out, n, "%ld K", k);
    else if (m < 1000)
        snprintf(out, n, "%ld M", m);
    else
        snprintf(out, n, "%ld G", s / 1073741824 + (s % 1073741824 >= 536870912));
}

/* today, Nov 27, or a year. */
static void date_text(long t, const struct tm *now, char *out, size_t n)
{
    static const char *const months[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    time_t tt = (time_t)t;
    struct tm *p = localtime(&tt);
    if (!p || !now)
        out[0] = 0;
    else if (p->tm_year == now->tm_year && p->tm_yday == now->tm_yday)
        snprintf(out, n, "today");
    else if (p->tm_year == now->tm_year)
        snprintf(out, n, "%s %2d", months[p->tm_mon], p->tm_mday);
    else
        snprintf(out, n, "%d", p->tm_year + 1900);
}

/* A title on a frame: " text ", cut from the left with ... when long. */
static void title(int r, int c, int w, const char *s)
{
    int max = w - 4, n = (int)strlen(s), a = tk_attr[TK_A_TITLE];
    if (max < 4 || !s[0])
        return;
    tk_put(r, c + 1, ' ', a);
    if (n > max) {
        tk_text(r, c + 2, "...", a, 3);
        tk_text(r, c + 5, s + n - (max - 3), a, max - 3);
        n = max;
    } else
        tk_text(r, c + 2, s, a, n);
    tk_put(r, c + 2 + n, ' ', a);
}

/* A scroll bar on a column's right edge: arrows at the ends, a clear
 * track between them, and the thumb where the top row is in the list.
 * The thumb is a row high but moves by half rows: at a half-way place it
 * is the lower half of one cell (DCh) over the upper half of the next
 * (DFh); else a whole block (DBh). These are among the codes whose ninth
 * dot column repeats the eighth, so the thumb is as wide as its cell. */
#define CH_BLOCK 0xDB
#define CH_LOWER 0xDC
#define CH_UPPER 0xDF

static void scroll_bar(int r, int c, int h, int n, int top)
{
    int i, rows = h, a = tk_attr[TK_A_SCROLL];
    long span, pos;
    tk_put(r, c, CH_UP, a);
    tk_put(r + h - 1, c, CH_DOWN, a);
    for (i = r + 1; i < r + h - 1; i++)
        tk_put(i, c, ' ', a);
    if (h > 3 && n > rows) {
        span = 2L * (h - 2) - 2;       /* the half rows the thumb's top can be at */
        pos = (span * top + (n - rows) / 2) / (n - rows);
        if (pos % 2 == 0)
            tk_put(r + 1 + (int)(pos / 2), c, CH_BLOCK, a);
        else {
            tk_put(r + 1 + (int)(pos / 2), c, CH_LOWER, a);
            tk_put(r + 2 + (int)(pos / 2), c, CH_UPPER, a);
        }
    }
}

/* One column: frame, title and the rows in view. In the middle column a
 * row also has the size and date, and the cursor is the highlight bar;
 * in the left one the cursor is the folder you are in. focus: the frame
 * is double, in A_ACTIVE. In the middle column without the focus (the
 * preview has it), the cursor is its marker alone, without the bar, so
 * the lit bar is never where the keys are not. */
static void column(List *l, int r, int c, int h, int w, int middle, const char *name, int focus)
{
    int rows = h - 2, iw = w - 2, nw = middle ? iw - 17 : iw - 3, i;
    time_t now = time(NULL);
    struct tm tnow, *tp = localtime(&now);
    if (tp)
        tnow = *tp;
    tk_fill(r + 1, c + 1, rows, iw, ' ', tk_attr[TK_A_TEXT]);
    tk_border(r, c, h, w, tk_attr[focus ? A_ACTIVE : TK_A_FRAME], focus);
    title(r, c, w, name);
    if (l->cur >= l->n)
        l->cur = l->n ? l->n - 1 : 0;
    if (l->cur < l->top)
        l->top = l->cur;
    if (l->cur >= l->top + rows)
        l->top = l->cur - rows + 1;
    if (l->top > l->n - rows)
        l->top = l->n - rows;
    if (l->top < 0)
        l->top = 0;
    if (!l->n && middle && l->dir[0])
        tk_text(r + 1, c + 4, "(empty)", tk_attr[TK_A_TEXT], nw);
    for (i = 0; i < rows && l->top + i < l->n; i++) {
        int k = l->top + i, rr = r + 1 + i, x = c + 1, a = tk_attr[TK_A_TEXT];
        const TK_Entry *e = &l->e[k];
        if (k == l->cur && (!middle || focus))
            a = tk_attr[middle ? TK_A_LISTSEL : TK_A_SELECT];
        else if (l->mark[k])
            a = tk_attr[TK_A_SELECT];
        else
            a = kind_attr(list_kind(l, k));
        tk_fill(rr, x, 1, iw, ' ', a);
        if (k == l->cur)
            tk_put(rr, x, CH_MARK, a);
        icon_put(rr, x + 1, list_kind(l, k), a);
        tk_text(rr, x + 3, e->name, a, nw);
        if (middle) {
            char s[24];
            if (!(e->attr & TK_FA_DIR)) {
                size_text(e->size, s, sizeof s);
                tk_text(rr, x + iw - 8 - (int)strlen(s), s, a, 5);
            }
            date_text(e->mtime, tp ? &tnow : NULL, s, sizeof s);
            tk_text(rr, x + iw - (int)strlen(s), s, a, 6);
        }
    }
    if (l->n > rows)
        scroll_bar(r + 1, c + w - 1, rows, l->n, l->top);
}

/* The column with the focus has a double frame in A_ACTIVE: the middle
 * one, or the right one while the preview is scrolled. The preview has a
 * scroll bar on its right edge when it holds more than fits. */
void panel_draw(void)
{
    int r = TK_DESK_TOP, h = TK_DESK_ROWS, rc = LEFT_W + MID_W, rw = tk_cols - rc, top, n;
    const TK_Entry *e = panel_sel();
    check_focus();
    column(&left, r, 0, h, LEFT_W, 0, !mid.dir[0] ? "" : left.dir[0] ? left.dir : "Drives", 0);
    column(&mid, r, LEFT_W, h, MID_W, 1, mid.dir, !panel_focus);
    tk_fill(r + 1, rc + 1, h - 2, rw - 2, ' ', tk_attr[TK_A_TEXT]);
    tk_border(r, rc, h, rw, tk_attr[panel_focus ? A_ACTIVE : TK_A_FRAME], panel_focus);
    title(r, rc, rw, e ? e->name : "");
    preview_draw(r + 1, rc + 1, h - 2, rw - 2);
    if (preview_bar(&top, &n))
        scroll_bar(r + 1, rc + rw - 1, h - 2, n, top);
}

/* Left: what the selection is, its size in bytes (not for a folder) and
 * what Enter does with it, "C source \xFA 9,214 bytes \xFA Enter opens it
 * in DE"; or the find text. Right: the folder's counts. */
static char note[48];

void panel_note(const char *s)
{
    snprintf(note, sizeof note, "%s", s ? s : "");
}

void panel_status(void)
{
    char l[TK_PATH + 48], r[64], n[32];
    const TK_Entry *e = panel_sel();
    int move, ncarry = work_carrying(&move);
    if (nfind)
        snprintf(l, sizeof l, "Find: %s", find);
    else if (!e)
        l[0] = 0;
    else {
        int k = panel_sel_kind();
        size_t len = (size_t)snprintf(l, sizeof l, "%s", kind_name_of(k, e));
        if (!(e->attr & TK_FA_DIR)) {
            tk_commas(e->size, n);
            len += (size_t)snprintf(l + len, sizeof l - len, " " S_DOT " %s byte%s", n, e->size == 1 ? "" : "s");
        }
        if (kind_enter_text(k)[0])
            snprintf(l + len, sizeof l - len, " " S_DOT " %s", kind_enter_text(k));
    }
    if (note[0])
        snprintf(r, sizeof r, "%s", note);
    else if (ncarry)
        snprintf(r, sizeof r, "Carrying %d to %s", ncarry, move ? "move" : "copy");
    else {
        int m = work_marked(), len = 0;
        if (m)
            len = snprintf(r, sizeof r, "%d marked " S_DOT " ", m);
        snprintf(r + len, sizeof r - len, "%d folder%s, %d file%s", nfolders, nfolders == 1 ? "" : "s", nfiles, nfiles == 1 ? "" : "s");
    }
    tk_status(l, mid.dir[0] ? r : "");
}
