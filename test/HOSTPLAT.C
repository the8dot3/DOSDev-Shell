/* DS tests: a platform for Linux, in place of DOS.C. It plays keys from a
 * script, keeps the last screen shown, and counts the calls DS makes, so
 * the tests can look at what DS did. */
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "DS.H"

Mouse mouse;

/* Two keys DS never sees: the script's own. T_SNAP keeps the screen
 * showing then in t_snap; T_WAIT moves the clock on by the number that
 * follows it, in milliseconds. */
#define T_SNAP 0x10000
#define T_WAIT 0x10001

/* The keys to play: DSTEST.C fills these in. */
int t_keys[100000], t_nkeys, t_kpos, t_extra;
int t_rows = 25, t_cols = 80, t_shift;
int t_batch;                           /* keys come faster than drawing: all are waiting */
long t_ms;

/* The screen: the last one shown, and the one showing when the keys ran
 * out (a dialog still open, waiting). */
unsigned short t_screen[132 * 60], t_snap[132 * 60];
int t_crow, t_ccol, t_cursor, t_shows, t_snapped;

/* Calls counted. */
int t_init_fail;                       /* plat_init says the screen is too small */
int t_inits, t_dones;
int t_pal_calls, t_pal_set, t_pal_restores;
unsigned char t_pal[48];

/* The colours DS asked for: every call counted, the last set kept. */
void plat_palette(const unsigned char rgb[48])
{
    t_pal_calls++;
    if (rgb) {
        memcpy(t_pal, rgb, 48);
        t_pal_set = 1;
    } else {
        t_pal_set = 0;
        t_pal_restores++;
    }
}

/* The lines DS last set, as DOS.C's want_lines: after a program, the
 * screen goes back to them (0: DS never set any). */
static int t_want_lines;

int plat_init(void)
{
    t_inits++;
    t_want_lines = 0;                  /* as DOS.C: none set yet when DS starts */
    return t_init_fail;
}

/* Character shapes and lines. t_shapes_ok says whether the display can
 * take shapes (it can't, unless a test says so). Each call is counted;
 * the last shapes given are kept, and t_shapes_live says whether they are
 * on the screen now. A change of lines puts the display's own shapes back,
 * as on a VGA. t_report_fd, when a test sets it, hears "S" for each
 * plat_shapes_done and "D" for plat_done: a test that crashes DS in a
 * child process reads what was put back. */
int t_shapes_ok, t_shape_calls, t_shape_n, t_shape_height, t_shape_dones, t_shapes_live;
unsigned char t_shape_codes[64], t_shape_dots[64 * 16];
int t_lines_ok = 1, t_lines_calls;
int t_report_fd = -1;

static void report(const char *s)
{
    if (t_report_fd >= 0 && write(t_report_fd, s, 1) != 1)
        t_report_fd = -1;
}

int plat_shapes(const unsigned char *codes, const unsigned char *dots, int n, int height)
{
    t_shape_calls++;
    t_shape_n = n;
    t_shape_height = height;
    if (!t_shapes_ok || n < 1 || n > 64 || (height != 16 && height != 8))
        return -1;
    memcpy(t_shape_codes, codes, n);
    memcpy(t_shape_dots, dots, (size_t)n * height);
    t_shapes_live = 1;
    return 0;
}

void plat_shapes_done(void)
{
    t_shape_dones++;
    t_shapes_live = 0;
    report("S");
}

int plat_lines(int lines)
{
    t_lines_calls++;
    if (t_lines_ok && (lines == 25 || lines == 50)) {
        if (lines != t_rows)
            t_shapes_live = 0;
        t_rows = lines;
        t_want_lines = lines;
    }
    return t_rows;
}

void plat_done(void)
{
    t_dones++;
    report("D");
}
int plat_rows(void) { return t_rows; }
int plat_cols(void) { return t_cols; }
int plat_shift(void) { return t_shift; }

/* A clock that moves on 50 ms each time it's read. */
long plat_ms(void) { return t_ms += 50; }

int plat_pending(void) { return t_batch && t_kpos < t_nkeys; }

void plat_show(const unsigned short *cells, int row, int col, int cursor)
{
    memcpy(t_screen, cells, t_rows * t_cols * sizeof *cells);
    t_shows++;
    t_crow = row;
    t_ccol = col;
    t_cursor = cursor;
}

/* A mouse event is DK_MOUSE followed by its event, row and column, and for
 * M_WHEEL its direction (-1 or +1). A press goes through mouse_press, as
 * on DOS, so two quick ones on a cell are M_DOUBLE. When the script has
 * run out, Esc closes whatever is still open; a program that keeps asking
 * after that is stuck, and the tests stop. */
int plat_key(void)
{
    while (t_kpos < t_nkeys) {
        int k = t_keys[t_kpos++];
        if (k == T_SNAP) {
            memcpy(t_snap, t_screen, sizeof t_snap);
            t_snapped = 1;
            continue;
        }
        if (k == T_WAIT) {
            t_ms += t_keys[t_kpos++];
            continue;
        }
        if (k == DK_MOUSE) {
            mouse.event = t_keys[t_kpos++];
            mouse.row = t_keys[t_kpos++];
            mouse.col = t_keys[t_kpos++];
            mouse.wheel = mouse.event == M_WHEEL ? t_keys[t_kpos++] : 0;
            if (mouse.event == M_PRESS)
                mouse.event = mouse_press(mouse.row, mouse.col);
        }
        return k;
    }
    if (!t_extra) {
        memcpy(t_snap, t_screen, sizeof t_snap);
        t_snapped = 1;
    }
    if (++t_extra > 2000) {
        fprintf(stderr, "test: DS kept asking for keys after the script ended\n");
        abort();
    }
    return DK_ESC;
}

/* ---- folders and drives ------------------------------------------------------- */
/* A drive is a folder: with fs_test_root "/tmp/t", C:\X is /tmp/t/C/X. */
char fs_test_root[DS_PATH];
char t_dir_fail[DS_PATH];              /* a folder plat_dir says it can't read */
int t_dir_reads;                       /* plat_dir calls */

/* The host's path for a DS path; -1 if it has no drive. */
static int host_path(const char *p, char *out, size_t size)
{
    size_t i, n;
    if (!isalpha((unsigned char)p[0]) || p[1] != ':')
        return -1;
    n = (size_t)snprintf(out, size, "%s/%c%s", fs_test_root, toupper((unsigned char)p[0]), p + 2);
    for (i = strlen(fs_test_root); i < n && i < size; i++)
        if (out[i] == '\\')
            out[i] = '/';
    return 0;
}

/* An entry for the host's file at full: a link is FA_LINK, with FA_DIR
 * if it leads to a folder; the rest is what it leads to. A name starting
 * with a dot is hidden; one nobody may write is read-only. */
static int host_entry(const char *full, const char *name, Entry *e)
{
    struct stat st, lst;
    int link;
    if (lstat(full, &lst))
        return -1;
    link = S_ISLNK(lst.st_mode);
    if (stat(full, &st))
        st = lst;                      /* a link that leads nowhere */
    memset(e, 0, sizeof *e);
    snprintf(e->name, sizeof e->name, "%s", name);
    e->size = S_ISDIR(st.st_mode) ? 0 : (long)st.st_size;
    e->mtime = (long)st.st_mtime;
    e->attr = (S_ISDIR(st.st_mode) ? FA_DIR : 0) | (name[0] == '.' ? FA_HIDDEN : 0)
              | ((st.st_mode & 0222) ? 0 : FA_RDONLY) | (link ? FA_LINK : 0);
    return 0;
}

int plat_dir(const char *dir, int (*each)(const Entry *e, void *ctx), void *ctx)
{
    char path[DS_PATH + 64], full[2 * DS_PATH + 64];
    DIR *d;
    struct dirent *de;
    t_dir_reads++;
    if (t_dir_fail[0] && eq_nocase(dir, t_dir_fail))
        return -1;
    if (host_path(dir, path, sizeof path) || !(d = opendir(path)))
        return -1;
    while ((de = readdir(d)) != NULL) {
        Entry e;
        if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, "..") || strlen(de->d_name) >= DS_PATH)
            continue;
        snprintf(full, sizeof full, "%s/%s", path, de->d_name);
        if (host_entry(full, de->d_name, &e))
            continue;
        if (each(&e, ctx))
            break;
    }
    closedir(d);
    return 0;
}

int plat_drives(char *letters)
{
    char path[DS_PATH + 8];
    struct stat st;
    int n = 0, c;
    for (c = 'A'; c <= 'Z'; c++) {
        snprintf(path, sizeof path, "%s/%c", fs_test_root, c);
        if (!stat(path, &st) && S_ISDIR(st.st_mode))
            letters[n++] = (char)c;
    }
    letters[n] = 0;
    return n;
}

/* The process's own folder, if it is inside a drive; else C:\. */
void plat_cwd(char *out)
{
    char cwd[4096];
    size_t n = strlen(fs_test_root);
    strcpy(out, "C:\\");
    if (!n || !getcwd(cwd, sizeof cwd) || strncmp(cwd, fs_test_root, n) || cwd[n] != '/'
        || !isupper((unsigned char)cwd[n + 1]) || (cwd[n + 2] && cwd[n + 2] != '/'))
        return;
    snprintf(out, DS_PATH, "%c:\\%s", cwd[n + 1], cwd[n + 2] ? cwd + n + 3 : "");
    for (; *out; out++)
        if (*out == '/')
            *out = '\\';
}

/* The current folder on the drive DS starts on; a root on the others. */
void plat_drive_dir(int letter, char *out)
{
    plat_cwd(out);
    if (toupper(out[0]) != toupper(letter))
        snprintf(out, DS_PATH, "%c:\\", toupper(letter));
}

/* ---- files ------------------------------------------------------------------- */
/* FS.C opens files with this in the tests (on DOS, with fopen): the host's
 * file for a DS path. It counts the files opened; FS.C counts the reads of
 * fs_load and the bytes they read. */
int t_file_opens, t_file_reads;
long t_file_bytes;

FILE *t_fopen(const char *path)
{
    char p[DS_PATH + 64];
    t_file_opens++;
    if (host_path(path, p, sizeof p))
        return NULL;
    return fopen(p, "rb");
}

/* ---- the file work's calls ------------------------------------------------------ */
/* FS.C gives C's calls the host's path for a DS path through t_host.
 * Free space is what t_free says (-1: unknown), and long names work
 * unless t_lfn is 0. */
long long t_free = -1;
int t_lfn = 1;

int t_host(const char *path, char *out)
{
    return host_path(path, out, DS_PATH + 64);
}

int plat_stat(const char *path, Entry *e)
{
    char p[DS_PATH + 64];
    if (host_path(path, p, sizeof p))
        return -1;
    return host_entry(p, base_name(path), e);
}

int plat_set_attr(const char *path, int a)
{
    char p[DS_PATH + 64];
    struct stat st;
    if (host_path(path, p, sizeof p) || stat(p, &st))
        return -1;
    return chmod(p, (a & FA_RDONLY) ? (st.st_mode & 07555) : (st.st_mode | 0200));
}

/* The host's own full name for the folder, through realpath: links and
 * "..", followed. */
int t_true_name_off;                   /* as a drive whose true names DOS can't give */

int plat_true_name(const char *path, char *out)
{
    char p[DS_PATH + 64], r[4096];
    if (t_true_name_off || host_path(path, p, sizeof p) || !realpath(p, r) || strlen(r) >= DS_PATH)
        return -1;
    memcpy(out, r, strlen(r) + 1);
    return 0;
}

long long plat_free(const char *path)
{
    (void)path;
    return t_free;
}

int plat_long_names(const char *path)
{
    (void)path;
    return t_lfn;
}

/* ---- running programs ------------------------------------------------------------ */
/* Nothing runs: each command is kept in t_runs, with its flags and the
 * folder the last plat_chdir went to, for the tests to read. A test can
 * have something happen while it "runs" (t_run_hook: delete a file, change
 * the screen's size), and can say what it returns. */
typedef struct { char cmd[256], dir[DS_PATH]; int flags, shapes_live; } TRun;
TRun t_runs[16];
int t_nruns, t_run_status, t_chdirs;
char t_chdir_last[DS_PATH];
void (*t_run_hook)(const char *cmd);
char t_path[1024];                     /* DOS's PATH, as DS paths: "C:\DOSDEV;D:\TOOLS" */

int plat_run(const char *cmd, int flags)
{
    if (t_nruns < 16) {
        snprintf(t_runs[t_nruns].cmd, sizeof t_runs[t_nruns].cmd, "%s", cmd);
        snprintf(t_runs[t_nruns].dir, sizeof t_runs[t_nruns].dir, "%s", t_chdir_last);
        t_runs[t_nruns].flags = flags;
        t_runs[t_nruns].shapes_live = t_shapes_live;   /* DS should have put the shapes back */
    }
    t_nruns++;
    if (t_run_hook)
        t_run_hook(cmd);
    t_shapes_live = 0;                 /* as on DOS: a program leaves the display's own shapes */
    if (t_want_lines && t_rows != t_want_lines)
        t_rows = t_want_lines;         /* as DOS.C's come_back: DS's lines again */
    return t_run_status;
}

/* The host's own folder goes there too, so plat_cwd agrees. */
int plat_chdir(const char *path)
{
    char p[DS_PATH + 64];
    t_chdirs++;
    snprintf(t_chdir_last, sizeof t_chdir_last, "%s", path);
    if (host_path(path, p, sizeof p) || chdir(p))
        return -1;
    return 0;
}

int plat_which(const char *program, char *out)
{
    static const char *const exts[] = { ".COM", ".EXE", ".BAT" };
    const char *s = t_path;
    while (*s) {
        const char *end = strchr(s, ';');
        int n = end ? (int)(end - s) : (int)strlen(s), i;
        for (i = 0; i < 3 && n > 0 && n < DS_PATH - 20; i++) {
            char d[DS_PATH], name[DS_PATH], p[DS_PATH], h[DS_PATH + 64];
            struct stat st;
            snprintf(d, sizeof d, "%.*s", n, s);
            snprintf(name, sizeof name, "%.200s%s", program, exts[i]);
            fs_join(d, name, p);
            if (!host_path(p, h, sizeof h) && !stat(h, &st) && S_ISREG(st.st_mode)) {
                snprintf(out, DS_PATH, "%s", p);
                return 1;
            }
        }
        s += end ? n + 1 : n;
    }
    out[0] = 0;
    return 0;
}
