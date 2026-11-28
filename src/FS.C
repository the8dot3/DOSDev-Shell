/* DS - the file system layer: paths, reading a folder, the drives, and
 * the start of a file. It is plain C; the platform (DOS.C, or the tests'
 * stand-in) reads a folder, an entry at a time, and this file keeps,
 * filters and sorts them. Files are read with C's stdio.
 *
 * A path is DOS's: a drive letter, a colon and names joined by \. A
 * drive's root is "D:\"; no other path ends in \. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "DS.H"

/* ---- paths ------------------------------------------------------------------------ */

int fs_is_root(const char *path)
{
    return path[0] && path[1] == ':' && (path[2] == '\\' || path[2] == '/') && !path[3];
}

void fs_parent(const char *path, char *out)
{
    char *s;
    if (out != path)
        snprintf(out, DS_PATH, "%s", path);
    if (fs_is_root(out))
        return;
    s = strrchr(out, '\\');
    if (!s)
        return;
    if (s == out + 2 && out[1] == ':')
        s[1] = 0;                       /* D:\A -> D:\ */
    else
        *s = 0;
}

/* dir and name as one path, cut off where DS_PATH ends. */
void fs_join(const char *dir, const char *name, char *out)
{
    size_t n = strlen(dir);
    int sep = n && dir[n - 1] != '\\' && dir[n - 1] != '/';
    snprintf(out, DS_PATH, "%s%s%s", dir, sep ? "\\" : "", name);
}

/* ---- reading a folder ---------------------------------------------------------------- */

typedef struct { Entry *v; int n, cap, hidden; } Gather;

static int gather(const Entry *e, void *ctx)
{
    Gather *g = ctx;
    if (!g->hidden && (e->attr & FA_HIDDEN))
        return 0;
    if (g->n == g->cap) {
        g->cap = g->cap ? g->cap * 2 : 64;
        g->v = xrealloc(g->v, g->cap * sizeof *g->v);
    }
    g->v[g->n++] = *e;
    return 0;
}

/* Folders first, then names without regard to case; names the same but
 * for case in the order of their characters, so the order is always the
 * same. */
static int entry_cmp(const void *a, const void *b)
{
    const Entry *x = a, *y = b;
    const unsigned char *s = (const unsigned char *)x->name, *t = (const unsigned char *)y->name;
    int dx = (x->attr & FA_DIR) != 0, dy = (y->attr & FA_DIR) != 0;
    if (dx != dy)
        return dy - dx;
    for (; *s && toupper(*s) == toupper(*t); s++, t++)
        ;
    if (toupper(*s) != toupper(*t))
        return toupper(*s) - toupper(*t);
    return strcmp(x->name, y->name);
}

int fs_read(const char *dir, Entry **out, int *n, int hidden)
{
    Gather g = { NULL, 0, 0, 0 };
    g.hidden = hidden;
    *out = NULL;
    *n = 0;
    if (plat_dir(dir, gather, &g)) {
        free(g.v);
        return -1;
    }
    if (g.n)
        qsort(g.v, g.n, sizeof *g.v, entry_cmp);
    *out = g.v;
    *n = g.n;
    return 0;
}

static int first_only(const Entry *e, void *ctx)
{
    (void)e;
    (void)ctx;
    return 1;
}

int fs_ready(const char *path)
{
    return plat_dir(path, first_only, NULL) == 0;
}

int fs_drives(char *letters)
{
    return plat_drives(letters);
}

/* ---- files -------------------------------------------------------------------------- */
/* Plain stdio: on DOS a DS path is the file's name. The tests open the
 * host's file for it instead (test/HOSTPLAT.C), and count what is read. */
#ifdef DS_TEST
FILE *t_fopen(const char *path);
extern int t_file_reads;
extern long t_file_bytes;
#define open_file(p) t_fopen(p)
#else
#define open_file(p) fopen((p), "rb")
#endif

#define PIECE 4096                      /* fs_load reads this much at a time */

long fs_load(const char *path, char *buf, long max, int lines)
{
    FILE *f = open_file(path);
    long n = 0;
    int ends = 0;
    if (!f)
        return -1;
#ifdef DS_TEST
    t_file_reads++;
#endif
    while (n < max && (!lines || ends < lines)) {
        size_t want = max - n < PIECE ? (size_t)(max - n) : PIECE, got = fread(buf + n, 1, want, f), i;
#ifdef DS_TEST
        t_file_bytes += (long)got;
#endif
        for (i = 0; i < got; i++)
            if (buf[n + i] == '\n')
                ends++;
        n += (long)got;
        if (got < want)
            break;
    }
    fclose(f);
    return n;
}

int fs_exists(const char *path)
{
    FILE *f = open_file(path);
    if (!f)
        return 0;
    fclose(f);
    return 1;
}
