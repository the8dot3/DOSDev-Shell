/* Part of TK, the DOSDev Toolkit. zlib licence: see LICENSE. */
/* TK on Linux, for tests: the stand-in platform, in place of TKDOS.C, and
 * the helpers of TKTEST.H. It plays keys from a script, keeps the last
 * screen shown, maps drives to folders, and counts what the program asked
 * of it, so a test can look at what happened. It began as DS's
 * test/HOSTPLAT.C and the harness of DS's test/DSTEST.C (SHARED.md). */
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <utime.h>
#include "TKTEST.H"

int t_passes, t_fails;

/* Two keys the program never sees: the script's own. */
#define T_SNAP 0x10000
#define T_WAIT 0x10001
#define T_MOVE 0x10002

#define MAXKEYS 100000
static int keyq[MAXKEYS];
int t_kpos, t_nkeys, t_extra;
int t_rows = 25, t_cols = 80;
int t_batch;
long t_ms;

unsigned short t_screen[132 * 60], t_snap[132 * 60];
int t_shows, t_snapped, t_cursor, t_crow, t_ccol;

int t_init_fail, t_inits, t_dones;
int t_pal_calls, t_pal_set, t_pal_restores;
unsigned char t_pal[48];
int t_shapes_ok, t_shape_calls, t_shape_n, t_shape_height, t_shape_dones, t_shapes_live;
unsigned char t_shape_codes[64], t_shape_dots[64 * 16];
int t_lines_ok = 1, t_lines_calls;
int t_report_fd = -1;
static int dos_rows = 25, dos_cols = 80;   /* the size the screen had at tk_plat_init */
static int own_rows, own_cols;         /* the size set with tk_plat_set_size; 0: DOS's */

static void report(const char *s)
{
    if (t_report_fd >= 0 && write(t_report_fd, s, 1) != 1)
        t_report_fd = -1;
}

/* ---- the script ------------------------------------------------------------- */

void t_key(int k)
{
    if (t_nkeys >= MAXKEYS) {
        fprintf(stderr, "test: too many keys in one script\n");
        abort();
    }
    keyq[t_nkeys++] = k;
}

static const struct { const char *name; int key; } key_names[] = {
    { "Enter", TK_ENTER }, { "Esc", TK_ESC }, { "Tab", TK_TAB }, { "Bksp", TK_BACKSPACE },
    { "Space", ' ' }, { "Up", TK_UP }, { "Down", TK_DOWN }, { "Left", TK_LEFT }, { "Right", TK_RIGHT },
    { "Home", TK_HOME }, { "End", TK_END }, { "PgUp", TK_PGUP }, { "PgDn", TK_PGDN },
    { "Ins", TK_INS }, { "Del", TK_DEL }, { "F1", TK_F1 }, { "F2", TK_F2 }, { "F3", TK_F3 },
    { "F4", TK_F4 }, { "F5", TK_F5 }, { "F6", TK_F6 }, { "F7", TK_F7 }, { "F8", TK_F8 },
    { "F9", TK_F9 }, { "F10", TK_F10 }, { "F11", TK_F11 }, { "F12", TK_F12 },
    { "Snap", T_SNAP },
};

/* One <...> name: Shift-, Ctrl-, Alt- first, then a name or a character.
 * A letter with Ctrl or Alt is a capital, as TKDOS.C gives it. */
static int named_key(const char *s, int n)
{
    int mods = 0, i;
    for (;;) {
        if (n > 6 && !strncmp(s, "Shift-", 6)) { mods |= TK_SHIFT; s += 6; n -= 6; }
        else if (n > 5 && !strncmp(s, "Ctrl-", 5)) { mods |= TK_CTRL; s += 5; n -= 5; }
        else if (n > 4 && !strncmp(s, "Alt-", 4)) { mods |= TK_ALT; s += 4; n -= 4; }
        else break;
    }
    for (i = 0; i < (int)(sizeof key_names / sizeof key_names[0]); i++)
        if ((int)strlen(key_names[i].name) == n && !strncmp(s, key_names[i].name, n))
            return mods | key_names[i].key;
    if (n == 1) {
        int c = (unsigned char)s[0];
        if ((mods & (TK_CTRL | TK_ALT)) && c >= 'a' && c <= 'z')
            c -= 32;
        return mods | c;
    }
    fprintf(stderr, "test: no key is called <%.*s>\n", n, s);
    abort();
}

void t_keys(const char *script)
{
    const char *s = script;
    while (*s) {
        if (s[0] == '<' && s[1] == '<') {
            t_key('<');
            s += 2;
        } else if (*s == '<') {
            const char *e = strchr(s, '>');
            if (!e || e == s + 1) {
                fprintf(stderr, "test: a key name in \"%s\" isn't closed\n", script);
                abort();
            }
            t_key(named_key(s + 1, (int)(e - s - 1)));
            s = e + 1;
        } else {
            t_key(*s == '\n' ? TK_ENTER : (unsigned char)*s);
            s++;
        }
    }
}

void t_mouse(int event, int row, int col)
{
    t_key(TK_MOUSE);
    t_key(event);
    t_key(row);
    t_key(col);
}

void t_wheel(int row, int col, int dir)
{
    t_mouse(TK_WHEEL, row, col);
    t_key(dir);
}

void t_move(int row, int col)
{
    t_key(T_MOVE);
    t_key(row);
    t_key(col);
}

void t_wait(int ms)
{
    t_key(T_WAIT);
    t_key(ms);
}

void t_reset(void)
{
    t_nkeys = t_kpos = t_extra = t_snapped = 0;
    t_shows = t_inits = t_dones = t_init_fail = t_batch = 0;
    t_pal_calls = t_pal_set = t_pal_restores = 0;
    t_shapes_ok = 0;
    t_shape_calls = t_shape_n = t_shape_height = t_shape_dones = t_shapes_live = 0;
    t_lines_ok = 1;
    t_lines_calls = 0;
    t_report_fd = -1;
    t_dir_fail[0] = 0;
    t_nruns = t_run_status = 0;
    t_chdir_last[0] = 0;
    t_run_hook = NULL;
    t_rename_fail = 0;
    t_size_fail = 0;
    t_given = 0;
    t_rows = 25;
    t_cols = 80;
    t_ms += 1000;
    memset(t_screen, 0, sizeof t_screen);
    memset(t_snap, 0, sizeof t_snap);
}

/* ---- the screen ------------------------------------------------------------- */

char *t_row(int r)
{
    static char s[200];
    int i;
    for (i = 0; i < t_cols; i++)
        s[i] = (char)(t_screen[r * t_cols + i] & 0xFF);
    s[t_cols] = 0;
    return s;
}

int t_has(int r, const char *s)
{
    return r >= 0 && r < t_rows && strstr(t_row(r), s) != NULL;
}

int t_find(const char *s)
{
    int r;
    for (r = 0; r < t_rows; r++)
        if (t_has(r, s))
            return r;
    return -1;
}

int t_col(int r, const char *s)
{
    char *t, *p;
    if (r < 0 || r >= t_rows)
        return -1;
    t = t_row(r);
    p = strstr(t, s);
    return p ? (int)(p - t) : -1;
}

int t_char(int r, int c) { return t_screen[r * t_cols + c] & 0xFF; }
int t_attr(int r, int c) { return t_screen[r * t_cols + c] >> 8; }

int t_snap_has(const char *s)
{
    char t[200];
    int r, i;
    if (!t_snapped)
        return 0;
    for (r = 0; r < t_rows; r++) {
        for (i = 0; i < t_cols; i++)
            t[i] = (char)(t_snap[r * t_cols + i] & 0xFF);
        t[t_cols] = 0;
        if (strstr(t, s))
            return 1;
    }
    return 0;
}

void t_use_snap(void)
{
    memcpy(t_screen, t_snap, sizeof t_screen);
}

/* ---- the platform: the screen, keys, colours, shapes, lines -------------------- */

int tk_plat_init(void)
{
    t_inits++;
    dos_rows = t_rows;
    dos_cols = t_cols;
    own_rows = own_cols = 0;
    return t_init_fail ? -1 : 0;
}

void tk_plat_done(void)
{
    t_dones++;
    t_rows = dos_rows;                 /* as TKDOS.C: DOS's own size back */
    t_cols = dos_cols;
    report("D");
}

int tk_plat_rows(void) { return t_rows; }
int tk_plat_cols(void) { return t_cols; }

/* A clock that moves on 50 ms each time it is read. */
long tk_plat_ms(void) { return t_ms += 50; }

int tk_plat_pending(void) { return t_batch && t_kpos < t_nkeys; }

/* The next key in the queue, past the script's own, if it is waiting;
 * a mouse event is not a key it can see. */
int tk_plat_peek(void)
{
    int i;
    while (t_kpos < t_nkeys && keyq[t_kpos] == T_MOVE && t_batch) {   /* as TKDOS.C: the pointer follows */
        tk_pointer(keyq[t_kpos + 1], keyq[t_kpos + 2]);
        t_kpos += 3;
    }
    i = t_kpos;
    if (!t_batch)
        return TK_NONE;
    while (i < t_nkeys && (keyq[i] == T_SNAP || keyq[i] == T_WAIT || keyq[i] == T_MOVE))
        i += keyq[i] == T_WAIT ? 2 : keyq[i] == T_MOVE ? 3 : 1;
    return i < t_nkeys && keyq[i] != TK_MOUSE ? keyq[i] : TK_NONE;
}

int t_cell_writes;

void tk_plat_cell(int row, int col, unsigned short cell)
{
    if (row < 0 || row >= t_rows || col < 0 || col >= t_cols)
        return;
    t_screen[row * t_cols + col] = cell;
    t_cell_writes++;
}

void tk_plat_show(const unsigned short *cells, int row, int col, int cursor)
{
    memcpy(t_screen, cells, (size_t)t_rows * t_cols * sizeof *cells);
    t_shows++;
    t_crow = row;
    t_ccol = col;
    t_cursor = cursor;
}

/* A mouse event in the queue is TK_MOUSE, then its event, row and column,
 * and for TK_WHEEL its direction. */
int tk_plat_key(void)
{
    while (t_kpos < t_nkeys) {
        int k = keyq[t_kpos++];
        if (k == T_SNAP) {
            memcpy(t_snap, t_screen, sizeof t_snap);
            t_snapped = 1;
            continue;
        }
        if (k == T_WAIT) {
            t_ms += keyq[t_kpos++];
            continue;
        }
        if (k == T_MOVE) {             /* as TKDOS.C: the pointer follows, no event */
            int r = keyq[t_kpos++], c = keyq[t_kpos++];
            tk_pointer(r, c);
            continue;
        }
        if (k == TK_MOUSE) {
            tk_mouse.event = keyq[t_kpos++];
            tk_mouse.row = keyq[t_kpos++];
            tk_mouse.col = keyq[t_kpos++];
            tk_pointer(tk_mouse.row, tk_mouse.col);
            tk_mouse.wheel = tk_mouse.event == TK_WHEEL ? keyq[t_kpos++] : 0;
            if (tk_mouse.event == TK_PRESS)
                tk_mouse.event = tk_mouse_press(tk_mouse.row, tk_mouse.col);
        }
        return k;
    }
    if (!t_extra) {
        memcpy(t_snap, t_screen, sizeof t_snap);
        t_snapped = 1;
    }
    if (++t_extra > 2000) {
        fprintf(stderr, "test: the program kept asking for keys after the script ended\n");
        abort();
    }
    return TK_ESC;
}

void tk_plat_palette(const unsigned char rgb[48])
{
    t_pal_calls++;
    if (rgb) {
        memcpy(t_pal, rgb, 48);
        t_pal_set = 1;
    } else {
        t_pal_set = 0;
        t_pal_restores++;
        report("P");
    }
}

/* The display takes shapes only when a test says so (t_shapes_ok). */
int tk_plat_shapes(const unsigned char *codes, const unsigned char *dots, int n, int height)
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

void tk_plat_shapes_done(void)
{
    t_shape_dones++;
    t_shapes_live = 0;
    report("S");
}

/* The sizes a display like DOSBox-X's S3 offers. Without t_lines_ok, only
 * the size the screen had (as a display that can't change). */
static const TK_Size host_sizes[] = {
    { 25, 80, "VGA, the 8 by 16 font" }, { 43, 80, "VGA, 8 by 8 font, 350 lines" }, { 50, 80, "VGA, 8 by 8 font, 400 lines" },
    { 60, 80, "VESA text mode 108h" }, { 25, 132, "VESA text mode 109h" }, { 43, 132, "VESA text mode 10Ah" },
    { 50, 132, "VESA text mode 10Bh" }, { 60, 132, "VESA text mode 10Ch" },
};
int t_size_fail;

int tk_plat_sizes(TK_Size *out, int max)
{
    int n = 0, i, listed = 0;
    if (t_lines_ok)
        for (i = 0; i < (int)(sizeof host_sizes / sizeof host_sizes[0]); i++)
            if (host_sizes[i].rows == dos_rows && host_sizes[i].cols == dos_cols)
                listed = 1;
    if (!listed && n < max) {
        out[n].rows = dos_rows;
        out[n].cols = dos_cols;
        snprintf(out[n].how, sizeof out[n].how, "as DOS had it");
        n++;
    }
    for (i = 0; t_lines_ok && i < (int)(sizeof host_sizes / sizeof host_sizes[0]) && n < max; i++)
        out[n++] = host_sizes[i];
    return n;
}

/* As TKDOS.C: a size not offered changes nothing; a change that fails
 * (t_size_fail) leaves DOS's own size; a change of size puts the
 * display's own shapes back. */
int tk_plat_set_size(int cols, int rows)
{
    TK_Size v[16];
    int n = tk_plat_sizes(v, 16), i, ok = -1;
    t_lines_calls++;
    if (!cols && !rows) {              /* DOS's own */
        cols = dos_cols;
        rows = dos_rows;
    }
    for (i = 0; i < n; i++)
        if (v[i].rows == rows && v[i].cols == cols)
            ok = 0;
    if (ok)
        return -1;
    if (t_size_fail) {
        t_size_fail = 0;
        rows = dos_rows;
        cols = dos_cols;
        ok = -1;
    }
    if (rows != t_rows || cols != t_cols)
        t_shapes_live = 0;
    t_rows = rows;
    t_cols = cols;
    own_rows = rows == dos_rows && cols == dos_cols ? 0 : rows;
    own_cols = own_rows ? cols : 0;
    return ok;
}

/* ---- folders and files --------------------------------------------------------- */

char t_root[TK_PATH];
char t_dir_fail[TK_PATH];
int t_dir_reads, t_file_opens, t_chdirs;   /* calls counted: folders read, files opened, chdirs */

int t_host(const char *p, char *out, size_t size)
{
    size_t i, n;
    if (!isalpha((unsigned char)p[0]) || p[1] != ':')
        return -1;
    n = (size_t)snprintf(out, size, "%s/%c%s", t_root, toupper((unsigned char)p[0]), p + 2);
    for (i = strlen(t_root); i < n && i < size; i++)
        if (out[i] == '\\')
            out[i] = '/';
    return 0;
}

/* A name starting with a dot is hidden; one nobody may write is read-only. */
static int host_entry(const char *full, const char *name, TK_Entry *e)
{
    struct stat st, lst;
    int link;
    if (lstat(full, &lst))
        return -1;
    link = S_ISLNK(lst.st_mode);
    if (stat(full, &st))
        st = lst;
    memset(e, 0, sizeof *e);
    snprintf(e->name, sizeof e->name, "%s", name);
    e->size = S_ISDIR(st.st_mode) ? 0 : (long)st.st_size;
    e->mtime = (long)st.st_mtime;
    e->attr = (S_ISDIR(st.st_mode) ? TK_FA_DIR : 0) | (name[0] == '.' ? TK_FA_HIDDEN : 0)
              | ((st.st_mode & 0222) ? 0 : TK_FA_RDONLY) | (link ? TK_FA_LINK : 0);
    return 0;
}

int tk_plat_dir(const char *dir, int (*each)(const TK_Entry *e, void *ctx), void *ctx)
{
    char path[TK_PATH + 64], full[2 * TK_PATH + 64];
    DIR *d;
    struct dirent *de;
    t_dir_reads++;
    if (t_dir_fail[0] && tk_eq_nocase(dir, t_dir_fail))
        return -1;
    if (t_host(dir, path, sizeof path) || !(d = opendir(path)))
        return -1;
    while ((de = readdir(d)) != NULL) {
        TK_Entry e;
        if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, "..") || strlen(de->d_name) >= TK_PATH)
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

int tk_plat_stat(const char *path, TK_Entry *e)
{
    char p[TK_PATH + 64];
    if (t_host(path, p, sizeof p))
        return -1;
    return host_entry(p, tk_base_name(path), e);
}

int tk_plat_drives(char *letters)
{
    char path[TK_PATH + 8];
    struct stat st;
    int n = 0, c;
    for (c = 'A'; c <= 'Z'; c++) {
        snprintf(path, sizeof path, "%s/%c", t_root, c);
        if (!stat(path, &st) && S_ISDIR(st.st_mode))
            letters[n++] = (char)c;
    }
    letters[n] = 0;
    return n;
}

/* The process's own folder, if it is inside a drive; else C:\. */
void tk_plat_cwd(char *out)
{
    char cwd[4096];
    size_t n = strlen(t_root);
    strcpy(out, "C:\\");
    if (!n || !getcwd(cwd, sizeof cwd) || strncmp(cwd, t_root, n) || cwd[n] != '/'
        || !isupper((unsigned char)cwd[n + 1]) || (cwd[n + 2] && cwd[n + 2] != '/'))
        return;
    snprintf(out, TK_PATH, "%c:\\%s", cwd[n + 1], cwd[n + 2] ? cwd + n + 3 : "");
    for (; *out; out++)
        if (*out == '/')
            *out = '\\';
}

char t_chdir_last[TK_PATH];

int tk_plat_chdir(const char *path)
{
    char p[TK_PATH + 64];
    t_chdirs++;
    snprintf(t_chdir_last, sizeof t_chdir_last, "%s", path);
    if (t_host(path, p, sizeof p) || chdir(p))
        return -1;
    return 0;
}

FILE *tk_plat_fopen(const char *path, const char *mode)
{
    char p[TK_PATH + 64];
    t_file_opens++;
    return t_host(path, p, sizeof p) ? NULL : fopen(p, mode);
}

int tk_plat_remove(const char *path)
{
    char p[TK_PATH + 64];
    return t_host(path, p, sizeof p) || remove(p) ? -1 : 0;
}

int t_rename_fail;

int tk_plat_rename(const char *from, const char *to)
{
    char p[TK_PATH + 64], q[TK_PATH + 64];
    if (t_rename_fail) {
        t_rename_fail = 0;
        return -1;
    }
    return t_host(from, p, sizeof p) || t_host(to, q, sizeof q) || rename(p, q) ? -1 : 0;
}

/* ---- the file work's calls ---------------------------------------------------- */

long long t_free = -1;
int t_lfn = 1, t_true_name_off;
char t_path[1024];

int tk_plat_mkdir(const char *path)
{
    char p[TK_PATH + 64];
    return t_host(path, p, sizeof p) || mkdir(p, 0777) ? -1 : 0;
}

int tk_plat_rmdir(const char *path)
{
    char p[TK_PATH + 64];
    return t_host(path, p, sizeof p) || rmdir(p) ? -1 : 0;
}

int tk_plat_set_time(const char *path, long mtime)
{
    char p[TK_PATH + 64];
    struct utimbuf u;
    u.actime = u.modtime = (time_t)mtime;
    return t_host(path, p, sizeof p) || utime(p, &u) ? -1 : 0;
}

/* Read-only is "nobody may write"; hidden is a name's dot, so it can't be
 * set here; system has no meaning on the host. */
int tk_plat_set_attr(const char *path, int a)
{
    char p[TK_PATH + 64];
    struct stat st;
    if (t_host(path, p, sizeof p) || stat(p, &st))
        return -1;
    return chmod(p, (a & TK_FA_RDONLY) ? (st.st_mode & 07555) : (st.st_mode | 0200)) ? -1 : 0;
}

long long tk_plat_free(const char *path)
{
    (void)path;
    return t_free;
}

int tk_plat_long_names(const char *path)
{
    (void)path;
    return t_lfn;
}

/* The host's own full name for the path, through realpath: links and
 * "..", followed. */
int tk_plat_true_name(const char *path, char *out)
{
    char p[TK_PATH + 64], r[4096];
    if (t_true_name_off || t_host(path, p, sizeof p) || !realpath(p, r) || strlen(r) >= TK_PATH)
        return -1;
    memcpy(out, r, strlen(r) + 1);
    return 0;
}

/* The current folder on the drive the process is in; a root on others. */
void tk_plat_drive_dir(int letter, char *out)
{
    tk_plat_cwd(out);
    if (toupper((unsigned char)out[0]) != toupper(letter))
        snprintf(out, TK_PATH, "%c:\\", toupper(letter));
}

int tk_plat_which(const char *program, char *out)
{
    static const char *const exts[] = { ".COM", ".EXE", ".BAT" };
    const char *s = t_path;
    while (*s) {
        const char *end = strchr(s, ';');
        int n = end ? (int)(end - s) : (int)strlen(s), i;
        for (i = 0; i < 3 && n > 0 && n < TK_PATH - 20; i++) {
            char d[TK_PATH], name[TK_PATH], p[TK_PATH], h[TK_PATH + 64];
            struct stat st;
            snprintf(d, sizeof d, "%.*s", n, s);
            snprintf(name, sizeof name, "%.200s%s", program, exts[i]);
            if (tk_join(d, name, p))
                continue;
            if (!t_host(p, h, sizeof h) && !stat(h, &st) && S_ISREG(st.st_mode)) {
                snprintf(out, TK_PATH, "%s", p);
                return 1;
            }
        }
        s += end ? n + 1 : n;
    }
    out[0] = 0;
    return 0;
}

/* ---- running programs ------------------------------------------------------------ */

T_Run t_runs[16];
int t_nruns, t_run_status;
void (*t_run_hook)(const char *cmd);

/* As TKDOS.C: the display to the program at DOS's own size, and back at
 * the program's own, whatever was left. */
int t_given;

void tk_plat_give(void)
{
    t_shapes_live = 0;
    t_rows = dos_rows;
    t_cols = dos_cols;
    t_given = 1;
}

void tk_plat_take(void)
{
    t_given = 0;
    t_rows = own_rows ? own_rows : dos_rows;
    t_cols = own_cols ? own_cols : dos_cols;
}

char t_said[200];
int t_rescans;
char t_rescan_drive;

void tk_plat_rescan(int letter)
{
    t_rescans++;
    t_rescan_drive = (char)letter;
}

void tk_plat_say(const char *line)
{
    snprintf(t_said, sizeof t_said, "%s", line);
}

int tk_plat_run(const char *cmd, int flags)
{
    if (strlen(cmd) > TK_CMD_MAX)
        return -1;
    if (t_nruns < 16) {
        snprintf(t_runs[t_nruns].cmd, sizeof t_runs[t_nruns].cmd, "%s", cmd);
        snprintf(t_runs[t_nruns].dir, sizeof t_runs[t_nruns].dir, "%s", t_chdir_last);
        t_runs[t_nruns].flags = flags;
        t_runs[t_nruns].shapes_live = t_shapes_live;
        snprintf(t_runs[t_nruns].back, sizeof t_runs[t_nruns].back, "%s",
                 getenv("DOSDEV_BACK") ? getenv("DOSDEV_BACK") : "(unset)");
    }
    t_nruns++;
    if (t_run_hook)
        t_run_hook(cmd);
    t_shapes_live = 0;                 /* as on DOS: a program leaves the display's own shapes */
    t_rows = own_rows ? own_rows : dos_rows;   /* as TKDOS.C: the program's size again, */
    t_cols = own_cols ? own_cols : dos_cols;   /* whatever the program left */
    return t_run_status;
}
