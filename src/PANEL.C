/* DS - the three columns: the folder above on the left, the folder you
 * are in in the middle, and what is selected on the right. Moving, going
 * in and up, typing to find, the drives (F2), a folder by name, and the
 * mouse over the columns.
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

static int nfolders, nfiles;           /* in mid, counted when it is read */

/* Type to find: the letters typed, and when the last one came. */
static char find[64];
static int nfind;
static long find_ms;
#define FIND_MS 1000                   /* forgotten after this long without a key */

/* The columns' widths: on 80 columns 16, 31 and 33; a wider screen's
 * extra goes to the right column. */
#define LEFT_W 16
#define MID_W  31
#define CH_MARK 0x10                   /* the marker on the row you are on */

static int list_rows(void)
{
    return DESK_ROWS - 2;
}

/* ---- the lists ------------------------------------------------------------------------ */

static void set_list(List *l, const char *dir, Entry *e, int n)
{
    free(l->e);
    free(l->mark);
    free(l->kind);
    snprintf(l->dir, sizeof l->dir, "%s", dir);
    l->e = e;
    l->n = n;
    l->cur = l->top = 0;
    l->mark = xrealloc(NULL, n);
    memset(l->mark, 0, n);
    l->kind = xrealloc(NULL, n);
    memset(l->kind, 0xFF, n);
}

/* An entry's kind, found the first time it is asked for: a folder's
 * means looking for its project.ini, so it is done only for the rows
 * drawn, and once. */
static int list_kind(List *l, int i)
{
    if (l->kind[i] == 0xFF)
        l->kind[i] = (unsigned char)kind_of(l->dir, &l->e[i]);
    return l->kind[i];
}

/* The drives, as the left column shows them at a drive's root: "C:" ... */
static void drives_list(List *l)
{
    char letters[27];
    int n = fs_drives(letters), i;
    Entry *e = xrealloc(NULL, n * sizeof *e);
    memset(e, 0, n * sizeof *e);
    for (i = 0; i < n; i++) {
        e[i].name[0] = letters[i];
        e[i].name[1] = ':';
        e[i].attr = FA_DIR;
    }
    set_list(l, "", e, n);
}

/* The entry called name (without regard to case), or -1. */
static int index_of(const List *l, const char *name)
{
    int i;
    for (i = 0; i < l->n; i++)
        if (eq_nocase(l->e[i].name, name))
            return i;
    return -1;
}

static void select_name(List *l, const char *name)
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
    snprintf(out, DS_PATH, "%s", in);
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
    char d[DS_PATH], up[DS_PATH], here[3];
    Entry *e;
    int n, i;
    tidy(dir, d);
    if (fs_read(d, &e, &n, 0))
        return -1;
    set_list(&mid, d, e, n);
    nfolders = nfiles = 0;
    for (i = 0; i < n; i++) {
        if (e[i].attr & FA_DIR)
            nfolders++;
        else
            nfiles++;
    }
    if (fs_is_root(d)) {
        drives_list(&left);
        here[0] = d[0];
        here[1] = ':';
        here[2] = 0;
        select_name(&left, here);
    } else {
        fs_parent(d, up);
        if (fs_read(up, &e, &n, 0))
            set_list(&left, up, NULL, 0);
        else
            set_list(&left, up, e, n);
        select_name(&left, base_name(d));
    }
    nfind = 0;
    panel_gen++;
    return 0;
}

const Entry *panel_sel(void)
{
    return mid.n ? &mid.e[mid.cur] : NULL;
}

int panel_sel_kind(void)
{
    return mid.n ? list_kind(&mid, mid.cur) : -1;
}

void panel_reread(void)
{
    char d[DS_PATH], name[DS_PATH] = "";
    int top = mid.top;
    if (!mid.dir[0])
        return;
    snprintf(d, sizeof d, "%s", mid.dir);
    if (panel_sel())
        snprintf(name, sizeof name, "%s", panel_sel()->name);
    if (!panel_go(d)) {
        select_name(&mid, name);
        mid.top = top;                 /* panel_draw keeps the cursor in view */
        return;
    }
    while (!fs_is_root(d)) {           /* gone: the nearest folder above it */
        char gone[DS_PATH];
        snprintf(gone, sizeof gone, "%s", base_name(d));
        fs_parent(d, d);
        if (!panel_go(d)) {
            select_name(&mid, gone);
            return;
        }
    }
}

/* The selection to entry i, or the nearest there is. */
static void move_to(int i)
{
    if (i > mid.n - 1)
        i = mid.n - 1;
    if (i < 0)
        i = 0;
    mid.cur = i;
}

/* ---- going places --------------------------------------------------------------------- */

static void cant_read(const char *path)
{
    char s[DS_PATH + 100];
    snprintf(s, sizeof s, "%s can't be read. The drive may not be ready, or the folder may be gone.", path);
    ui_message("Can't read", s);
}

static int go(const char *path)
{
    if (!panel_go(path))
        return 0;
    cant_read(path);
    return -1;
}

static void go_in(void)
{
    const Entry *e = panel_sel();
    char p[DS_PATH];
    if (!e || !(e->attr & FA_DIR))
        return;
    fs_join(mid.dir, e->name, p);
    go(p);
}

void panel_up(void)
{
    char up[DS_PATH], name[DS_PATH];
    if (!mid.dir[0] || fs_is_root(mid.dir))
        return;
    fs_parent(mid.dir, up);
    snprintf(name, sizeof name, "%s", base_name(mid.dir));
    if (!go(up))
        select_name(&mid, name);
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

int panel_mouse(void)
{
    int rows = list_rows(), r0 = DESK_TOP + 1, row = mouse.row - r0, col = mouse.col;
    int bar = LEFT_W + MID_W - 1, pressed = M_PRESSED(mouse.event);
    if (mouse.row < DESK_TOP || mouse.row >= DESK_TOP + DESK_ROWS)
        return 0;
    if (col >= LEFT_W && col < LEFT_W + MID_W) {
        nfind = 0;
        if (mouse.event == M_WHEEL) {
            scroll_by(3 * mouse.wheel);
            return 1;
        }
        if (col == bar && mid.n > rows && row >= 0 && row < rows) {
            /* the scroll bar: its arrows a page, its track a place in proportion */
            if (pressed && row == 0)
                move_to(mid.cur - rows);
            else if (pressed && row == rows - 1)
                move_to(mid.cur + rows);
            else if ((pressed || mouse.event == M_DRAG) && row > 0 && row < rows - 1)
                move_to(rows > 3 ? (int)((long)(row - 1) * (mid.n - 1) / (rows - 3)) : 0);
            return 1;                  /* panel_draw brings the selection into view */
        }
        if (!pressed || row < 0 || row >= rows || col == LEFT_W || col >= bar || mid.top + row >= mid.n)
            return 1;
        mid.cur = mid.top + row;
        return mouse.event == M_DOUBLE ? 2 : 1;
    }
    if (col < LEFT_W) {
        /* the folder above: a press there goes up to it, with that entry selected */
        char name[DS_PATH];
        if (mouse.event != M_PRESS || row < 0 || row >= rows || col == 0 || col == LEFT_W - 1
            || left.top + row >= left.n)
            return 1;
        snprintf(name, sizeof name, "%s", left.e[left.top + row].name);
        if (!left.dir[0])
            panel_drive(name[0]);      /* at a root: the drives */
        else if (!go(left.dir))
            select_name(&mid, name);
        return 1;
    }
    return 1;                          /* the preview: nothing yet */
}

void panel_drive(int letter)
{
    char p[DS_PATH], root[4];
    plat_drive_dir(letter, p);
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
    int n = fs_drives(letters), i, sel = 0, k, dosdev = in_dosdev();
    for (i = 0; i < n; i++) {
        snprintf(items[i], sizeof items[i], "%c:%s", letters[i], dosdev && letters[i] == 'D' ? "  Your projects" : "");
        v[i] = items[i];
        if (letters[i] == mid.dir[0])
            sel = i;
    }
    if (!n)
        return;
    k = ui_list("Drives", v, n, sel, DESK_TOP + 1, LEFT_W + 2);
    if (k >= 0)
        panel_drive(letters[k]);
}

/* A typed path made whole: from the shown folder when it isn't, with "."
 * and ".." taken out, / as \, and no spaces around it. */
static void whole_path(const char *in, char *out)
{
    char t[DS_PATH], *s, *part, *next;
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
        snprintf(out, DS_PATH, "%c:\\", toupper((unsigned char)t[0]));
    else if (mid.dir[0])
        snprintf(out, DS_PATH, t[0] == '\\' ? "%.2s\\" : "%s", mid.dir);
    else
        snprintf(out, DS_PATH, "C:\\");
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
            char q[DS_PATH];
            fs_join(out, part, q);
            snprintf(out, DS_PATH, "%s", q);
        }
    }
}

int panel_visit(const char *path)
{
    char p[DS_PATH];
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
    find_ms = plat_ms();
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
    if (nfind && plat_ms() - find_ms > FIND_MS)
        nfind = 0;
    if (k > ' ' && k < 256) {          /* Space marks (a later task): never found */
        find_key(k);
        return 1;
    }
    if (k == DK_BACKSPACE && nfind) {
        find[--nfind] = 0;
        find_ms = plat_ms();
        if (nfind)
            move_to(find_first());
        return 1;
    }
    nfind = 0;
    switch (k) {
    case DK_UP: move_to(mid.cur - 1); break;
    case DK_DOWN: move_to(mid.cur + 1); break;
    case DK_PGUP: move_to(mid.cur - rows); break;
    case DK_PGDN: move_to(mid.cur + rows); break;
    case DK_HOME: move_to(0); break;
    case DK_END: move_to(mid.n - 1); break;
    case DK_RIGHT:
    case DK_ENTER:
        if (!panel_sel() || !(panel_sel()->attr & FA_DIR))
            return 0;
        go_in();
        break;
    case DK_LEFT:
    case DK_BACKSPACE: panel_up(); break;
    case DK_F2: pick_drive(); break;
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
    int max = w - 4, n = (int)strlen(s), a = attr[A_TITLE];
    if (max < 4 || !s[0])
        return;
    put(r, c + 1, ' ', a);
    if (n > max) {
        text(r, c + 2, "...", a, 3);
        text(r, c + 5, s + n - (max - 3), a, max - 3);
        n = max;
    } else
        text(r, c + 2, s, a, n);
    put(r, c + 2 + n, ' ', a);
}

/* A scroll bar on a column's right edge, as DE draws one: arrows at the
 * ends, the thumb where the top row is in the list. */
static void scroll_bar(int r, int c, int h, const List *l)
{
    int i, pos, rows = h;
    put(r, c, CH_UP, attr[A_SCROLL]);
    put(r + h - 1, c, CH_DOWN, attr[A_SCROLL]);
    for (i = r + 1; i < r + h - 1; i++)
        put(i, c, CH_TRACK, attr[A_SCROLL]);
    if (h > 3 && l->n > rows) {
        pos = (int)((long)(h - 3) * l->top / (l->n - rows));
        put(r + 1 + pos, c, CH_THUMB, attr[A_SCROLL]);
    }
}

/* One column: frame, title and the rows in view. In the middle column a
 * row also has the size and date, and the cursor is the highlight bar;
 * in the left one the cursor is the folder you are in. */
static void column(List *l, int r, int c, int h, int w, int middle, const char *name)
{
    int rows = h - 2, iw = w - 2, nw = middle ? iw - 17 : iw - 3, i;
    time_t now = time(NULL);
    struct tm tnow, *tp = localtime(&now);
    if (tp)
        tnow = *tp;
    fill(r + 1, c + 1, rows, iw, ' ', attr[A_TEXT]);
    border(r, c, h, w, attr[A_FRAME], 0);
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
        text(r + 1, c + 4, "(empty)", attr[A_TEXT], nw);
    for (i = 0; i < rows && l->top + i < l->n; i++) {
        int k = l->top + i, rr = r + 1 + i, x = c + 1, a = attr[A_TEXT];
        const Entry *e = &l->e[k];
        if (k == l->cur)
            a = attr[middle ? A_LISTSEL : A_SELECT];
        else if (l->mark[k])
            a = attr[A_SELECT];
        fill(rr, x, 1, iw, ' ', a);
        if (k == l->cur)
            put(rr, x, CH_MARK, a);
        kind_icon(rr, x + 1, list_kind(l, k), a);
        text(rr, x + 3, e->name, a, nw);
        if (middle) {
            char s[24];
            if (!(e->attr & FA_DIR)) {
                size_text(e->size, s, sizeof s);
                text(rr, x + iw - 8 - (int)strlen(s), s, a, 5);
            }
            date_text(e->mtime, tp ? &tnow : NULL, s, sizeof s);
            text(rr, x + iw - (int)strlen(s), s, a, 6);
        }
    }
    if (l->n > rows)
        scroll_bar(r + 1, c + w - 1, rows, l);
}

void panel_draw(void)
{
    int r = DESK_TOP, h = DESK_ROWS, rc = LEFT_W + MID_W, rw = SC - rc;
    const Entry *e = panel_sel();
    column(&left, r, 0, h, LEFT_W, 0, !mid.dir[0] ? "" : left.dir[0] ? left.dir : "Drives");
    column(&mid, r, LEFT_W, h, MID_W, 1, mid.dir);
    fill(r + 1, rc + 1, h - 2, rw - 2, ' ', attr[A_TEXT]);
    border(r, rc, h, rw, attr[A_FRAME], 0);
    title(r, rc, rw, e ? e->name : "");
    preview_draw(r + 1, rc + 1, h - 2, rw - 2);
}

/* Left: what the selection is, its size in bytes (not for a folder) and
 * what Enter does with it, "C source \xFA 9,214 bytes \xFA Enter opens it
 * in DE"; or the find text. Right: the folder's counts. */
void panel_status(void)
{
    char l[DS_PATH + 48], r[64], n[32];
    const Entry *e = panel_sel();
    if (nfind)
        snprintf(l, sizeof l, "Find: %s", find);
    else if (!e)
        l[0] = 0;
    else {
        int k = panel_sel_kind();
        size_t len = (size_t)snprintf(l, sizeof l, "%s", kind_name(k, e->name));
        if (!(e->attr & FA_DIR)) {
            commas(e->size, n);
            len += (size_t)snprintf(l + len, sizeof l - len, " \xFA %s byte%s", n, e->size == 1 ? "" : "s");
        }
        if (kind_enter_text(k)[0])
            snprintf(l + len, sizeof l - len, " \xFA %s", kind_enter_text(k));
    }
    snprintf(r, sizeof r, "%d folder%s, %d file%s", nfolders, nfolders == 1 ? "" : "s", nfiles, nfiles == 1 ? "" : "s");
    ui_status(l, mid.dir[0] ? r : "");
}
