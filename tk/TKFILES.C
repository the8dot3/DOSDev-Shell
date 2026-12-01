/* Part of TK, the DOSDev Toolkit. zlib licence: see LICENSE. */
/* TK - paths, reading a folder, the drives, files, and the file picker.
 * It is plain C: the platform (TKDOS.C, or host/TKHOST.C) reads a folder
 * an entry at a time, and this file keeps, filters and sorts them.
 *
 * A path is DOS's: a drive letter, a colon and names joined by \. A
 * drive's root is "D:\"; no other path ends in \.
 *
 * This file began as DS's FS.C; the file picker is new. See SHARED.md. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "TK.H"

/* ---- paths ------------------------------------------------------------------------ */

int tk_is_root(const char *path)
{
    return path[0] && path[1] == ':' && (path[2] == '\\' || path[2] == '/') && !path[3];
}

void tk_parent(const char *path, char *out)
{
    char *s;
    if (out != path)
        snprintf(out, TK_PATH, "%s", path);
    if (tk_is_root(out))
        return;
    s = strrchr(out, '\\');
    if (!s)
        return;
    if (s == out + 2 && out[1] == ':')
        s[1] = 0;                      /* D:\A -> D:\ */
    else
        *s = 0;
}

int tk_join(const char *dir, const char *name, char *out)
{
    size_t n = strlen(dir);
    int sep = n && dir[n - 1] != '\\' && dir[n - 1] != '/';
    int len = snprintf(out, TK_PATH, "%s%s%s", dir, sep ? "\\" : "", name);
    return len < 0 || len >= TK_PATH ? -1 : 0;
}

const char *tk_base_name(const char *path)
{
    const char *a = strrchr(path, '/'), *b = strrchr(path, '\\'), *c = strrchr(path, ':');
    const char *p = path;
    if (a && a + 1 > p) p = a + 1;
    if (b && b + 1 > p) p = b + 1;
    if (c && c + 1 > p) p = c + 1;
    return p;
}

/* ---- reading a folder ---------------------------------------------------------------- */

typedef struct { TK_Entry *v; int n, cap, flags; } Gather;

static int gather(const TK_Entry *e, void *ctx)
{
    Gather *g = ctx;
    if (!(g->flags & TK_DIR_HIDDEN) && (e->attr & TK_FA_HIDDEN))
        return 0;
    if ((g->flags & TK_DIR_FILES) && (e->attr & TK_FA_DIR))
        return 0;
    if (g->n == g->cap) {
        g->cap = g->cap ? g->cap * 2 : 64;
        g->v = tk_alloc(g->v, g->cap * sizeof *g->v);
    }
    g->v[g->n++] = *e;
    return 0;
}

/* Folders first, then names without regard to case; two names the same
 * but for case in the order of their characters, so the order is always
 * the same. */
static int entry_cmp(const void *a, const void *b)
{
    const TK_Entry *x = a, *y = b;
    const unsigned char *s = (const unsigned char *)x->name, *t = (const unsigned char *)y->name;
    int dx = (x->attr & TK_FA_DIR) != 0, dy = (y->attr & TK_FA_DIR) != 0;
    if (dx != dy)
        return dy - dx;
    for (; *s && toupper(*s) == toupper(*t); s++, t++)
        ;
    if (toupper(*s) != toupper(*t))
        return toupper(*s) - toupper(*t);
    return strcmp(x->name, y->name);
}

int tk_dir_read(const char *dir, TK_Entry **out, int *n, int flags)
{
    Gather g = { NULL, 0, 0, 0 };
    g.flags = flags;
    *out = NULL;
    *n = 0;
    if (tk_plat_dir(dir, gather, &g)) {
        free(g.v);
        return -1;
    }
    if (g.n)
        qsort(g.v, g.n, sizeof *g.v, entry_cmp);
    *out = g.v;
    *n = g.n;
    return 0;
}

/* ---- the platform's calls, for programs --------------------------------------------------- */

int tk_stat(const char *path, TK_Entry *e) { return tk_plat_stat(path, e); }
int tk_drives(char *letters) { return tk_plat_drives(letters); }
void tk_cwd(char *out) { tk_plat_cwd(out); }
int tk_chdir(const char *path) { return tk_plat_chdir(path); }
FILE *tk_fopen(const char *path, const char *mode) { return tk_plat_fopen(path, mode); }
int tk_remove(const char *path) { return tk_plat_remove(path); }
int tk_mkdir(const char *path) { return tk_plat_mkdir(path); }
int tk_rmdir(const char *path) { return tk_plat_rmdir(path); }
int tk_set_time(const char *path, long mtime) { return tk_plat_set_time(path, mtime); }
int tk_set_attr(const char *path, int attr) { return tk_plat_set_attr(path, attr & (TK_FA_RDONLY | TK_FA_HIDDEN | TK_FA_SYSTEM)); }
long long tk_free(const char *path) { return tk_plat_free(path); }
int tk_long_names(const char *path) { return tk_plat_long_names(path); }
void tk_drive_dir(int letter, char *out) { tk_plat_drive_dir(letter, out); }
int tk_which(const char *program, char *out) { return tk_plat_which(program, out); }

void tk_rescan(const char *path)
{
    if (tk_in_dosdev() && isalpha((unsigned char)path[0]) && path[1] == ':')
        tk_plat_rescan(toupper((unsigned char)path[0]));
}

int tk_true_name(const char *path, char *out)
{
    if (!tk_plat_true_name(path, out))
        return 0;
    snprintf(out, TK_PATH, "%s", path);
    return -1;
}

/* C's rename, on DOS as on Linux, can remove a file that has the new name
 * already. TK never does that: whatever is there is kept, and this fails. */
int tk_rename(const char *from, const char *to)
{
    TK_Entry e;
    if (!tk_plat_stat(to, &e))
        return -1;
    return tk_plat_rename(from, to);
}

/* ---- the file picker ------------------------------------------------------------------------ */
/* A box with the folder's path, a list (TK_List) and two buttons. The
 * list's first item is "..", up a folder; at a drive's root it leads to
 * the drives, listed as "C:" ... Each step reads the folder again. */

typedef struct {
    char here[TK_PATH];                /* the folder shown; empty: the drives */
    TK_Entry *e;
    int n;
    char drives[27];
    int flags;                         /* tk_dir_read's: TK_DIR_HIDDEN, or 0 */
} Picker;

static const char *pick_label(int i, void *ctx)
{
    static char s[TK_PATH + 2];
    Picker *p = ctx;
    if (!p->here[0])
        snprintf(s, sizeof s, "%c:", p->drives[i]);
    else if (i == 0)
        snprintf(s, sizeof s, "..");
    else
        snprintf(s, sizeof s, "%s%s", p->e[i - 1].name, (p->e[i - 1].attr & TK_FA_DIR) ? "\\" : "");
    return s;
}

/* The picker shows folder dir, or the drives (dir NULL), with the entry
 * called lit (if any) selected, else the first after "..". 0, or -1 if
 * the folder can't be read (nothing changes then). */
static int pick_go(Picker *p, TK_List *l, const char *dir, const char *lit)
{
    TK_Entry *e;
    int n, i;
    if (!dir) {
        free(p->e);
        p->e = NULL;
        p->n = 0;
        p->here[0] = 0;
        l->n = tk_drives(p->drives);
        l->cur = l->top = 0;
        for (i = 0; lit && i < l->n; i++)
            if (toupper((unsigned char)lit[0]) == p->drives[i])
                l->cur = i;
        return 0;
    }
    if (tk_dir_read(dir, &e, &n, p->flags))
        return -1;
    free(p->e);
    p->e = e;
    p->n = n;
    snprintf(p->here, sizeof p->here, "%s", dir);
    l->n = n + 1;
    l->top = 0;
    l->cur = n ? 1 : 0;
    for (i = 0; lit && i < n; i++)
        if (tk_eq_nocase(e[i].name, lit))
            l->cur = i + 1;
    return 0;
}

/* Up a folder, the one left lit; from a root, the drives. */
static void pick_up(Picker *p, TK_List *l)
{
    char up[TK_PATH], name[TK_PATH];
    if (!p->here[0])
        return;
    if (tk_is_root(p->here)) {
        pick_go(p, l, NULL, p->here);
        return;
    }
    snprintf(name, sizeof name, "%s", tk_base_name(p->here));
    tk_parent(p->here, up);
    pick_go(p, l, up, name);
}

int tk_pick_file(const char *title, const char *dir, char *out, int flags)
{
    Picker p;
    TK_List l;
    char path[TK_PATH], root[4];
    /* rows 2 to tk_rows - 4, so its shadow ends above the status row, as the manual's */
    int w = tk_cols - 12 > 66 ? 66 : tk_cols - 12, h = tk_rows - 5, r = 2, c = (tk_cols - w) / 2, k, i;
    int bx = c + w / 2 - 11, act;
    memset(&p, 0, sizeof p);
    memset(&l, 0, sizeof l);
    p.flags = flags & TK_DIR_HIDDEN;
    if (dir && dir[0])
        snprintf(path, sizeof path, "%s", dir);
    else
        tk_cwd(path);
    /* the folder; if it can't be read, its drive's root; else the drives */
    if (pick_go(&p, &l, path, NULL)) {
        snprintf(root, sizeof root, "%c:\\", path[0]);
        if (!isalpha((unsigned char)path[0]) || pick_go(&p, &l, root, NULL))
            pick_go(&p, &l, NULL, NULL);
    }
    for (;;) {
        tk_paint();
        tk_frame(r, c, h, w, title);
        tk_text(r + 2, c + 3, p.here[0] ? p.here : "Drives", tk_attr[TK_A_DIALOG], w - 6);
        tk_list_draw(&l, r + 3, c + 3, h - 7, w - 6, pick_label, &p, 1);
        tk_button(r + h - 3, bx, "   Open   ", 1);
        tk_button(r + h - 3, bx + 12, "  Cancel  ", 0);
        tk_show(0, 0, 0);
        k = tk_plat_key();
        act = 0;
        if (k == TK_ESC)
            break;
        if (k == TK_BACKSPACE) {
            pick_up(&p, &l);
            continue;
        }
        if (k == TK_MOUSE && tk_mouse.event == TK_PRESS && tk_mouse.row == r + h - 3) {
            if (tk_mouse.col >= bx + 12 && tk_mouse.col < bx + 24)
                break;
            if (tk_mouse.col >= bx && tk_mouse.col < bx + 12)
                act = 1;
        }
        if (!act && tk_list_key(&l, k) == TK_CHOSEN)
            act = 1;
        if (!act && k > ' ' && k < 256 && l.n) {
            /* a letter: the next item starting with it, round from the end */
            for (i = 1; i <= l.n; i++) {
                int at = (l.cur + i) % l.n;
                if (toupper((unsigned char)pick_label(at, &p)[0]) == toupper(k)) {
                    l.cur = at;
                    break;
                }
            }
            continue;
        }
        if (!act || !l.n)
            continue;
        if (!p.here[0]) {                      /* a drive: its root */
            snprintf(root, sizeof root, "%c:\\", p.drives[l.cur]);
            if (pick_go(&p, &l, root, NULL)) {
                snprintf(path, sizeof path, "%s can't be read.", root);
                tk_message(title, path);
            }
        } else if (l.cur == 0)
            pick_up(&p, &l);
        else {
            const TK_Entry *e = &p.e[l.cur - 1];
            if (tk_join(p.here, e->name, path)) {
                char msg[TK_PATH + 80];
                snprintf(msg, sizeof msg, "The path of %.40s is too long: TK takes paths of up to %d characters.",
                         e->name, TK_PATH - 1);
                tk_message(title, msg);
                continue;
            }
            if (!(e->attr & TK_FA_DIR)) {
                snprintf(out, TK_PATH, "%s", path);
                free(p.e);
                return 0;
            }
            if (pick_go(&p, &l, path, NULL)) {
                char msg[TK_PATH + 20];
                snprintf(msg, sizeof msg, "%s can't be read.", path);
                tk_message(title, msg);
            }
        }
    }
    free(p.e);
    return -1;
}
