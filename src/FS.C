/* DS - the file system layer: paths, reading a folder, the drives, and
 * the start of a file. It is plain C; the platform (DOS.C, or the tests'
 * stand-in) reads a folder, an entry at a time, and this file keeps,
 * filters and sorts them. Files are read with C's stdio.
 *
 * A path is DOS's: a drive letter, a colon and names joined by \. A
 * drive's root is "D:\"; no other path ends in \.
 *
 * At the end are the calls the file work (OPS.C) makes: C's own, which
 * DJGPP has as Linux does, and the platform's for attributes and free
 * space. */
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utime.h>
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

/* Folders first, then names without regard to case. */
int fs_order(const Entry *x, const Entry *y)
{
    const unsigned char *s = (const unsigned char *)x->name, *t = (const unsigned char *)y->name;
    int dx = (x->attr & FA_DIR) != 0, dy = (y->attr & FA_DIR) != 0;
    if (dx != dy)
        return dy - dx;
    for (; *s && toupper(*s) == toupper(*t); s++, t++)
        ;
    return toupper(*s) - toupper(*t);
}

/* fs_order, for qsort; names the same but for case in the order of their
 * characters, so the order is always the same. */
static int entry_cmp(const void *a, const void *b)
{
    const Entry *x = a, *y = b;
    int d = fs_order(x, y);
    return d ? d : strcmp(x->name, y->name);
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

/* ---- .ini files ------------------------------------------------------------------- */

/* A line, or a part of one, without spaces, tabs or a CR around it. */
static char *trim(char *s)
{
    char *end;
    while (*s == ' ' || *s == '\t')
        s++;
    end = s + strlen(s);
    while (end > s && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r'))
        *--end = 0;
    return s;
}

int ini_value(const char *path, const char *section, const char *key, char *out, int n)
{
    char *buf = xrealloc(NULL, INI_MAX + 1), *line, *next;
    long got = fs_load(path, buf, INI_MAX, 0);
    int in = section == NULL, found = 0;
    out[0] = 0;
    buf[got > 0 ? got : 0] = 0;
    for (line = buf; line; line = next) {
        char *eq, *s;
        next = strchr(line, '\n');
        if (next)
            *next++ = 0;
        s = trim(line);
        if (!*s || *s == '#' || *s == ';')
            continue;
        if (*s == '[') {               /* a section starts: is it the one asked for? */
            char *close = strchr(s, ']');
            if (close)
                *close = 0;
            if (section)
                in = eq_nocase(trim(s + 1), section);
            continue;
        }
        if (!in || !(eq = strchr(s, '=')))
            continue;
        *eq = 0;
        if (eq_nocase(trim(s), key)) { /* the last line for the key is the one that counts */
            snprintf(out, n, "%s", trim(eq + 1));
            found = 1;
        }
    }
    free(buf);
    return found;
}

/* ---- the file work's calls (OPS.C) ------------------------------------------------- */
/* C's own calls, which DJGPP has as Linux does. On DOS a DS path is the
 * name they take; the tests give them the host's file for it instead. */
#ifdef DS_TEST
int t_host(const char *path, char *out);   /* HOSTPLAT.C: 0, or -1 for a path with no drive */
#define HOST(p, buf) (t_host((p), (buf)) ? "" : (buf))
#else
#define HOST(p, buf) (p)
#endif

void *fs_open(const char *path, const char *mode)
{
    char h[DS_PATH + 64];
    (void)h;
    return fopen(HOST(path, h), mode);
}

/* rename() on DJGPP, as on Linux, removes a file that has the new name
 * already. DS never wants that: whatever is there is kept, and this
 * fails. */
#ifdef DS_TEST
/* The tests make a rename, remove or rmdir fail, to see what DS does
 * then: the Nth call from when the number was set (1 the next one); for
 * renames, so many in a row. */
int fs_test_rename_fail_at, fs_test_rename_fails, fs_test_remove_fail_at, fs_test_rmdir_fail_at;

static int test_fail(int *at)
{
    if (*at <= 0)
        return 0;
    if (--*at)
        return 0;
    errno = EACCES;
    return 1;
}
#endif

int fs_rename(const char *from, const char *to)
{
    char h1[DS_PATH + 64], h2[DS_PATH + 64];
    Entry e;
    (void)h1;
    (void)h2;
    if (!fs_stat(to, &e)) {
        errno = EEXIST;
        return -1;
    }
#ifdef DS_TEST
    if (fs_test_rename_fail_at > 0 && --fs_test_rename_fail_at == 0) {
        if (--fs_test_rename_fails > 0)
            fs_test_rename_fail_at = 1;   /* and the next one too */
        errno = EACCES;
        return -1;
    }
#endif
    return rename(HOST(from, h1), HOST(to, h2));
}

int fs_remove(const char *path)
{
    char h[DS_PATH + 64];
    (void)h;
#ifdef DS_TEST
    if (test_fail(&fs_test_remove_fail_at))
        return -1;
#endif
    return remove(HOST(path, h));
}

int fs_mkdir(const char *path)
{
    char h[DS_PATH + 64];
    (void)h;
    return mkdir(HOST(path, h), 0777);
}

int fs_rmdir(const char *path)
{
    char h[DS_PATH + 64];
    (void)h;
#ifdef DS_TEST
    if (test_fail(&fs_test_rmdir_fail_at))
        return -1;
#endif
    return rmdir(HOST(path, h));
}

int fs_set_time(const char *path, long mtime)
{
    char h[DS_PATH + 64];
    struct utimbuf u;
    (void)h;
    u.actime = u.modtime = (time_t)mtime;
    return utime(HOST(path, h), &u);
}

int fs_stat(const char *path, Entry *e)
{
    return plat_stat(path, e);
}

int fs_attr(const char *path)
{
    Entry e;
    return plat_stat(path, &e) ? -1 : e.attr;
}

int fs_set_attr(const char *path, int attr)
{
    return plat_set_attr(path, attr & FA_SPECIAL);
}

long long fs_free(const char *path)
{
    return plat_free(path);
}

int fs_same_drive(const char *a, const char *b)
{
    return a[0] && a[1] == ':' && b[0] && b[1] == ':' && toupper((unsigned char)a[0]) == toupper((unsigned char)b[0]);
}

int fs_long_names(const char *path)
{
    return plat_long_names(path);
}

int fs_true_name(const char *path, char *out)
{
    if (!plat_true_name(path, out))
        return 0;
    snprintf(out, DS_PATH, "%s", path);
    return -1;
}
