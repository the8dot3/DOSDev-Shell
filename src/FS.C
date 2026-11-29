/* DS - its own calls for folders and files, over TK's: paths, reading a
 * folder, the drives, the start of a file, .ini values, and the calls the
 * file work (OPS.C) makes. TK (tk/TKFILES.C) does the work, through its
 * platform: TKDOS.C on DOS, tk/host/TKHOST.C in the tests, which maps a
 * drive to a folder. What is DS's here: the order folders are sorted in
 * (fs_order, which the panels need too), reading the start of a file,
 * fs_rename's rule never to write over anything, and the tests' fault
 * hooks (DS_TEST).
 *
 * A path is DOS's: a drive letter, a colon and names joined by \. A
 * drive's root is "D:\"; no other path ends in \. */
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "DS.H"

/* ---- paths ------------------------------------------------------------------------ */

int fs_is_root(const char *path)
{
    return tk_is_root(path);
}

void fs_parent(const char *path, char *out)
{
    tk_parent(path, out);
}

/* dir and name as one path, cut off where TK_PATH ends, as DS always did:
 * a path so long can't be opened, and says so where it is used. */
void fs_join(const char *dir, const char *name, char *out)
{
    tk_join(dir, name, out);
}

/* ---- reading a folder ---------------------------------------------------------------- */

/* Folders first, then names without regard to case. TK's tk_dir_read
 * sorts so too, breaking ties by the names' characters. */
int fs_order(const TK_Entry *x, const TK_Entry *y)
{
    const unsigned char *s = (const unsigned char *)x->name, *t = (const unsigned char *)y->name;
    int dx = (x->attr & TK_FA_DIR) != 0, dy = (y->attr & TK_FA_DIR) != 0;
    if (dx != dy)
        return dy - dx;
    for (; *s && toupper(*s) == toupper(*t); s++, t++)
        ;
    return toupper(*s) - toupper(*t);
}

int fs_read(const char *dir, TK_Entry **out, int *n, int hidden)
{
    return tk_dir_read(dir, out, n, hidden ? TK_DIR_HIDDEN : 0);
}

static int first_only(const TK_Entry *e, void *ctx)
{
    (void)e;
    (void)ctx;
    return 1;
}

int fs_ready(const char *path)
{
    return tk_plat_dir(path, first_only, NULL) == 0;
}

int fs_drives(char *letters)
{
    return tk_drives(letters);
}

/* ---- files -------------------------------------------------------------------------- */
/* Through tk_fopen: on DOS a DS path is the file's name; in the tests the
 * stand-in opens the host's file for it. The tests count what fs_load
 * reads. */
#ifdef DS_TEST
int t_file_reads;
long t_file_bytes;
#endif
#define open_file(p) tk_fopen((p), "rb")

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
    char *buf = tk_alloc(NULL, INI_MAX + 1), *line, *next;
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
                in = tk_eq_nocase(trim(s + 1), section);
            continue;
        }
        if (!in || !(eq = strchr(s, '=')))
            continue;
        *eq = 0;
        if (tk_eq_nocase(trim(s), key)) { /* the last line for the key is the one that counts */
            snprintf(out, n, "%s", trim(eq + 1));
            found = 1;
        }
    }
    free(buf);
    return found;
}

/* ---- the file work's calls (OPS.C) ------------------------------------------------- */

void *fs_open(const char *path, const char *mode)
{
    return tk_fopen(path, mode);
}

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

/* rename() on DJGPP, as on Linux, removes a file that has the new name
 * already. DS never wants that: whatever is there is kept, and this fails
 * (with errno, which OPS.C turns into a sentence). */
int fs_rename(const char *from, const char *to)
{
    TK_Entry e;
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
    errno = 0;
    if (tk_plat_rename(from, to)) {
        if (!errno)
            errno = EACCES;
        return -1;
    }
    return 0;
}

int fs_remove(const char *path)
{
#ifdef DS_TEST
    if (test_fail(&fs_test_remove_fail_at))
        return -1;
#endif
    return tk_remove(path);
}

int fs_mkdir(const char *path)
{
    return tk_mkdir(path);
}

int fs_rmdir(const char *path)
{
#ifdef DS_TEST
    if (test_fail(&fs_test_rmdir_fail_at))
        return -1;
#endif
    return tk_rmdir(path);
}

int fs_set_time(const char *path, long mtime) { return tk_set_time(path, mtime); }
int fs_stat(const char *path, TK_Entry *e) { return tk_stat(path, e); }
int fs_set_attr(const char *path, int attr) { return tk_set_attr(path, attr & FA_SPECIAL); }
long long fs_free(const char *path) { return tk_free(path); }
int fs_long_names(const char *path) { return tk_long_names(path); }
int fs_true_name(const char *path, char *out) { return tk_true_name(path, out); }

int fs_attr(const char *path)
{
    TK_Entry e;
    return tk_stat(path, &e) ? -1 : e.attr;
}

int fs_same_drive(const char *a, const char *b)
{
    return a[0] && a[1] == ':' && b[0] && b[1] == ':' && toupper((unsigned char)a[0]) == toupper((unsigned char)b[0]);
}
