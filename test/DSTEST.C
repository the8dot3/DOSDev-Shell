/* DS tests: scripted keys against DS's own code, on Linux, with the
 * stand-in platform in HOSTPLAT.C.
 *   dstest [WORKDIR]
 *
 * The first part is the harness every test uses: keys() queues keys from a
 * script, start() runs DS on them, and row_text(), screen_has(),
 * screen_find() and attr_at() read the last screen DS showed. Then one
 * section of tests for each part of DS, each a function main() calls. */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <utime.h>
#include "DS.H"

extern int t_keys[], t_nkeys, t_kpos, t_extra, t_rows, t_cols, t_shift, t_batch;
extern unsigned short t_screen[], t_snap[];
extern int t_crow, t_ccol, t_cursor, t_shows, t_snapped;
extern int t_init_fail, t_inits, t_dones;
extern int t_pal_calls, t_pal_set, t_pal_restores;
extern unsigned char t_pal[48];
extern long t_ms;
extern char fs_test_root[DS_PATH], t_dir_fail[DS_PATH];
extern int t_dir_reads;

/* The script's own keys, which DS never sees (HOSTPLAT.C). */
#define T_SNAP 0x10000
#define T_WAIT 0x10001

static int passes, fails;
static char dir[512];                  /* a folder the tests may write in */

#define CHECK(cond, what) do { if (cond) passes++; else { fails++; printf("  FAIL  %s (line %d)\n", what, __LINE__); } } while (0)

/* ---- the harness ---------------------------------------------------------------- */

static void key(int k)
{
    if (t_nkeys >= 100000 - 4) {
        fprintf(stderr, "test: too many keys in one script\n");
        abort();
    }
    t_keys[t_nkeys++] = k;
}

/* Keys by name, as written in a script: <Enter>, <F1>, <Alt-X>,
 * <Ctrl-Shift-F> ... */
static const struct { const char *name; int key; } key_names[] = {
    { "Enter", DK_ENTER }, { "Esc", DK_ESC }, { "Tab", DK_TAB }, { "Bksp", DK_BACKSPACE },
    { "Space", ' ' }, { "Up", DK_UP }, { "Down", DK_DOWN }, { "Left", DK_LEFT }, { "Right", DK_RIGHT },
    { "Home", DK_HOME }, { "End", DK_END }, { "PgUp", DK_PGUP }, { "PgDn", DK_PGDN },
    { "Ins", DK_INS }, { "Del", DK_DEL }, { "F1", DK_F1 }, { "F2", DK_F2 }, { "F3", DK_F3 },
    { "F4", DK_F4 }, { "F5", DK_F5 }, { "F6", DK_F6 }, { "F7", DK_F7 }, { "F8", DK_F8 },
    { "F9", DK_F9 }, { "F10", DK_F10 }, { "F11", DK_F11 }, { "F12", DK_F12 },
    { "Snap", T_SNAP },                /* keep the screen showing now, for snap_has() */
};

/* One <...> name: modifiers first (Shift-, Ctrl-, Alt-), then a key name
 * or one character. A letter with Ctrl or Alt is a capital, as DOS.C
 * gives it. */
static int named_key(const char *s, int n)
{
    int mods = 0, i;
    for (;;) {
        if (n > 6 && !strncmp(s, "Shift-", 6)) { mods |= KM_SHIFT; s += 6; n -= 6; }
        else if (n > 5 && !strncmp(s, "Ctrl-", 5)) { mods |= KM_CTRL; s += 5; n -= 5; }
        else if (n > 4 && !strncmp(s, "Alt-", 4)) { mods |= KM_ALT; s += 4; n -= 4; }
        else break;
    }
    for (i = 0; i < (int)(sizeof key_names / sizeof key_names[0]); i++)
        if ((int)strlen(key_names[i].name) == n && !strncmp(s, key_names[i].name, n))
            return mods | key_names[i].key;
    if (n == 1) {
        int c = (unsigned char)s[0];
        if (mods & (KM_CTRL | KM_ALT) && c >= 'a' && c <= 'z')
            c -= 32;
        return mods | c;
    }
    fprintf(stderr, "test: no key is called <%.*s>\n", n, s);
    abort();
}

/* Queue keys: characters are typed as they are, "\n" is Enter, <Name> is
 * a key by name and "<<" is the character '<'. */
static void keys(const char *script)
{
    const char *s = script;
    while (*s) {
        if (s[0] == '<' && s[1] == '<') {
            key('<');
            s += 2;
        } else if (*s == '<') {
            const char *e = strchr(s, '>');
            if (!e || e == s + 1) {
                fprintf(stderr, "test: a key name in \"%s\" isn't closed\n", script);
                abort();
            }
            key(named_key(s + 1, (int)(e - s - 1)));
            s = e + 1;
        } else {
            key(*s == '\n' ? DK_ENTER : (unsigned char)*s);
            s++;
        }
    }
}

/* A mouse event, as the platform gives it. */
static void mouse_ev(int event, int row, int col)
{
    key(DK_MOUSE);
    key(event);
    key(row);
    key(col);
}

/* Move the clock on by ms milliseconds before the next key. */
static void wait_ms(int ms)
{
    key(T_WAIT);
    key(ms);
}

/* Forget what the last script left: keys, counts, the screen. */
static void reset(void)
{
    t_nkeys = t_kpos = t_extra = t_snapped = 0;
    t_shows = t_inits = t_dones = 0;
    t_pal_calls = t_pal_set = t_pal_restores = 0;
    t_init_fail = t_batch = t_shift = 0;
    t_dir_fail[0] = 0;
    memset(t_screen, 0, 132 * 60 * sizeof t_screen[0]);
}

/* Run DS from its start on the keys queued (the script should end with
 * <Alt-X>); returns its exit status. */
static int start(const char *script)
{
    static char name[] = "DS.EXE";
    char *argv[] = { name, NULL };
    int st;
    keys(script);
    st = ds_main(1, argv);
    t_nkeys = t_kpos = t_extra = 0;
    return st;
}

/* A row of the last screen shown, as text. */
static char *row_text(int r)
{
    static char s[200];
    int i;
    for (i = 0; i < t_cols; i++)
        s[i] = (char)(t_screen[r * t_cols + i] & 0xFF);
    s[t_cols] = 0;
    return s;
}

static int screen_has(int r, const char *s)
{
    return r >= 0 && r < t_rows && strstr(row_text(r), s) != NULL;
}

/* The first row holding s, or -1. */
static int screen_find(const char *s)
{
    int r;
    for (r = 0; r < t_rows; r++)
        if (screen_has(r, s))
            return r;
    return -1;
}

/* Where s starts on a row, or -1. */
static int col_of(int r, const char *s)
{
    char *t = row_text(r), *p = strstr(t, s);
    return p ? (int)(p - t) : -1;
}

static int char_at(int r, int c) { return t_screen[r * t_cols + c] & 0xFF; }
static int attr_at(int r, int c) { return t_screen[r * t_cols + c] >> 8; }

/* The same on the screen that was showing when the keys ran out. */
static int snap_has(const char *s)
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

/* ---- Task 1: starting, the frame, leaving -------------------------------------- */

#define PAL_MIDNIGHT "1013182e34408fb5737f9fc09a35408e6f8fa0704a98a3b64c566a5e81aca3be8c88c0d0d08770b48eadf3d58feceff4"
#define PAL_BORLAND  "0000000000aa00aa0000aaaaaa0000aa00aaaa5500aaaaaa5555555555ff55ff5555ffffff5555ff55ffffff55ffffff"

static int hexval(int c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

static int pal_is(const char *hex)
{
    int i;
    for (i = 0; i < 48; i++)
        if (t_pal[i] != hexval(hex[2 * i]) * 16 + hexval(hex[2 * i + 1]))
            return 0;
    return 1;
}

static void test_start(void)
{
    int st, r, c, blank;
    puts("Starting, the frame, leaving");
    reset();
    unsetenv("DOSDEV_PALETTE");
    st = start("<Alt-X>");
    CHECK(st == 0, "Alt+X ends DS with exit status 0");
    CHECK(t_inits == 1 && t_dones == 1, "the screen is taken once and given back once");
    CHECK(SR == 25 && SC == 80, "DS uses the 80x25 screen it was given");
    CHECK(t_shows >= 1, "the frame is shown before the first key");
    CHECK(screen_has(0, " File  Edit  Go  View  Help"), "row 0 is the menu bar");
    CHECK(char_at(0, 1) == 0xF0, "the menu bar starts with the system mark");
    c = col_of(0, "File");
    CHECK(c > 0 && attr_at(0, c) == attr[A_MENUHOT] && attr_at(0, c + 1) == attr[A_MENU],
          "a menu's hot letter has its own colour");
    CHECK(screen_has(24, "F1 Help"), "the last row holds the keys, F1 Help first");
    c = col_of(24, "F1 Help");
    CHECK(c >= 0 && attr_at(24, c) == attr[A_STATUSKEY] && attr_at(24, c + 3) == attr[A_STATUS],
          "a key is drawn in the key colour, what it does in the row's");
    CHECK(screen_has(24, "Alt-X Exit"), "the key row says how to leave");
    CHECK(attr_at(23, 0) == attr[A_STATUS], "the row above it is the status row");
    blank = 1;
    for (r = 1; r < 23; r++)
        for (c = 0; c < 80; c++)
            if (attr_at(r, c) == attr[A_MENU] || attr_at(r, c) == attr[A_STATUS])
                blank = 0;
    CHECK(blank && char_at(1, 0) == CH_TL && char_at(22, 79) == CH_BR,
          "between them is the desktop, with the columns in the theme's colours");

    reset();
    st = start("abc<Down><F5><Esc><Alt-X>");
    CHECK(st == 0 && t_extra == 0, "after other keys, Alt+X still ends it");

    reset();
    t_init_fail = 1;
    st = start("");
    CHECK(st == 1, "a screen too small: DS says so and ends with status 1");
    CHECK(t_shows == 0 && t_pal_calls == 0 && t_dones == 0, "...without drawing or changing colours");
}

static void test_palette(void)
{
    char bad[97];
    puts("DOSDev's colours");
    reset();
    unsetenv("DOSDEV_PALETTE");
    start("<Alt-X>");
    CHECK(t_pal_calls == 0, "with no DOSDEV_PALETTE the colours are never changed");

    reset();
    setenv("DOSDEV_PALETTE", PAL_MIDNIGHT, 1);
    start("<Alt-X>");
    CHECK(t_pal_calls == 2, "a valid DOSDEV_PALETTE: two calls in all");
    CHECK(t_pal_restores == 1 && !t_pal_set, "...the colours are put back once, at the end");
    CHECK(pal_is(PAL_MIDNIGHT), "...and were set once, at the start, to DOSDev's");

    reset();
    setenv("DOSDEV_PALETTE", PAL_BORLAND, 1);
    start("<Alt-X>");
    CHECK(t_pal_calls == 0, "DOSDev in Borland blue: the PC's own colours are left alone");

    reset();
    setenv("DOSDEV_PALETTE", "12345", 1);
    start("<Alt-X>");
    CHECK(t_pal_calls == 0, "a DOSDEV_PALETTE too short is not used");
    reset();
    setenv("DOSDEV_PALETTE", PAL_MIDNIGHT "0", 1);
    start("<Alt-X>");
    CHECK(t_pal_calls == 0, "...nor one too long");
    reset();
    strcpy(bad, PAL_MIDNIGHT);
    bad[40] = 'g';
    setenv("DOSDEV_PALETTE", bad, 1);
    start("<Alt-X>");
    CHECK(t_pal_calls == 0, "...nor one with a character that isn't a hex digit");
    unsetenv("DOSDEV_PALETTE");
}

static void test_ui_rows(void)
{
    int c;
    puts("The status row and the key row");
    reset();
    scr_init();
    theme_set(0);
    ui_status("MAIN.C", "3 folders, 12 files");
    ui_keys("F1 Help|Enter Open|Alt-X Exit");
    show(0, 0, 0);
    CHECK(col_of(23, "MAIN.C") == 1, "the status row's left text starts at column 1");
    c = col_of(23, "3 folders, 12 files");
    CHECK(c >= 0 && c + (int)strlen("3 folders, 12 files") == 79, "...its right text ends one column from the edge");
    CHECK(screen_has(24, "F1 Help") && screen_has(24, "Enter Open") && screen_has(24, "Alt-X Exit"),
          "each key in the spec is on the key row");
    c = col_of(24, "Enter Open");
    CHECK(c > 0 && attr_at(24, c) == attr[A_STATUSKEY] && attr_at(24, c + 4) == attr[A_STATUSKEY]
          && attr_at(24, c + 6) == attr[A_STATUS], "...the key in the key colour, up to the space");

    ui_keys("F1 Help|F2 Drives|F3 View|F4 Edit|F5 Copy|F6 Rename|F7 New folder|F8 Delete|F9 Build|F10 Menu|Alt-X Exit");
    show(0, 0, 0);
    CHECK(char_at(24, 79) == ' ' && !screen_has(24, "Alt-X") && screen_has(24, "F1 Help"),
          "keys that don't fit are left out whole, not cut");
    ui_status("a left text far too long to fit beside the right text on one row of eighty columns", "right side");
    show(0, 0, 0);
    CHECK(screen_has(23, "right side") && char_at(23, 79) == ' ', "a long left text never covers the right one");
    {
        char wide[100];
        memset(wide, 'R', 90);
        wide[78] = 0;
        ui_status("LEFT", wide);
        show(0, 0, 0);
        CHECK(!screen_has(23, "LEFT") && col_of(23, wide) == 1, "a right text of 78 characters: the left one gives way");
        wide[78] = 'R';
        wide[90] = 0;
        ui_status("LEFT", wide);
        show(0, 0, 0);
        CHECK(!screen_has(23, "LEFT") && char_at(23, 1) == 'R' && char_at(23, 78) == 'R' && char_at(23, 79) == ' ',
              "...and one longer than the row is cut, from column 1");
    }
}

static void test_message(void)
{
    int r, n;
    puts("The message box");
    reset();
    scr_init();
    theme_set(0);
    keys("<Enter>");
    n = ui_message("About", "DOSDev Shell 0.1");
    CHECK(n == 0, "Enter closes the message, answering 0");
    r = screen_find("DOSDev Shell 0.1");
    CHECK(r > 0 && r < 23, "the text is in the middle of the screen");
    CHECK(screen_has(r - 2, " About "), "...the title above it, on the frame");
    CHECK(screen_find(" OK ") > r, "...and an OK button below it");
    CHECK(screen_has(0, " File  Edit  Go  View  Help"), "DS is drawn beneath it");

    reset();
    keys("<Esc>");
    CHECK(ui_message("Note", "Esc") == -1, "Esc closes it, answering -1");
    reset();
    mouse_ev(M_PRESS, 1, 1);
    keys("x<Enter>");
    CHECK(ui_message("Note", "Other keys and presses outside do nothing") == 0 && t_kpos == t_nkeys,
          "other keys and presses outside it leave it open");

    reset();
    keys("");
    ui_message("Long", "This message is long enough that it has to be wrapped onto more than one line of the box, at the spaces between its words.");
    CHECK(t_snapped && snap_has("This message is long enough") && snap_has("between its words."),
          "a long text is shown whole, while the box waits for a key");
    r = screen_find("This message is long enough");
    CHECK(r > 0 && screen_find("between its words.") > r, "...wrapped onto more than one line");
    CHECK(!screen_has(r, "words."), "...at the spaces between words");
    t_nkeys = t_kpos = t_extra = 0;
}


/* ---- Task 2: the file system layer and the three columns ------------------------- */
/* The tree, under <dir>/root, each top folder a drive:
 *   C/AUTOEXEC.BAT
 *   D/PROJ/  A_VERY_LONG_FOLDER_NAME/ANOTHER_LONG_NAME/X.TXT, EMPTY/,
 *            LIBS/UTIL.C, LOCKED/, DATA.BIN (3 MB), GFX.C (212, this
 *            year), lower.c, MAIN.C (9,214, today), My notes.txt,
 *            OLD.TXT (last year), README.TXT (24 K), .hidden
 *   D/BIG/   F0000.TXT ... F4999.TXT
 *   E/       (empty) */
static char root[200];
static long t_today, t_thisyear, t_lastyear;
static char thisyear_text[8], lastyear_text[8];

static char *at(const char *rel)
{
    static char p[2][900];
    static int i;
    i = !i;
    snprintf(p[i], sizeof p[i], "%s/%s", root, rel);
    return p[i];
}

static void make_file(const char *rel, long size, long mtime)
{
    int fd = open(at(rel), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0 || ftruncate(fd, size)) {
        perror(at(rel));
        exit(2);
    }
    close(fd);
    if (mtime) {
        struct utimbuf u;
        u.actime = u.modtime = (time_t)mtime;
        utime(at(rel), &u);
    }
}

static void make_tree(void)
{
    static const char *const dirs[] = {
        "C", "D", "D/PROJ", "D/PROJ/A_VERY_LONG_FOLDER_NAME", "D/PROJ/A_VERY_LONG_FOLDER_NAME/ANOTHER_LONG_NAME",
        "D/PROJ/EMPTY", "D/PROJ/LIBS", "D/PROJ/LOCKED", "D/BIG", "E",
    };
    static const char *const months[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    time_t now = time(NULL);
    struct tm tm = *localtime(&now);
    char name[32];
    int i;
    snprintf(root, sizeof root, "%.150s/root", dir);
    {
        char cmd[300];
        snprintf(cmd, sizeof cmd, "rm -rf '%s'", root);
        if (system(cmd))
            fprintf(stderr, "test: couldn't clear %s\n", root);
    }
    mkdir(root, 0755);
    for (i = 0; i < (int)(sizeof dirs / sizeof dirs[0]); i++)
        mkdir(at(dirs[i]), 0755);
    t_today = (long)now;
    tm.tm_mon = 0;                     /* this year, not today: 2 or 3 January at noon */
    tm.tm_mday = tm.tm_yday == 1 ? 3 : 2;
    tm.tm_hour = 12;
    tm.tm_min = tm.tm_sec = 0;
    tm.tm_isdst = -1;
    t_thisyear = (long)mktime(&tm);
    snprintf(thisyear_text, sizeof thisyear_text, "%s %2d", months[0], tm.tm_mday);
    tm.tm_year--;                      /* last year, 1 June */
    tm.tm_mon = 5;
    tm.tm_mday = 1;
    tm.tm_isdst = -1;
    t_lastyear = (long)mktime(&tm);
    snprintf(lastyear_text, sizeof lastyear_text, "%d", tm.tm_year + 1900);
    make_file("C/AUTOEXEC.BAT", 40, 0);
    make_file("D/PROJ/A_VERY_LONG_FOLDER_NAME/ANOTHER_LONG_NAME/X.TXT", 1, 0);
    make_file("D/PROJ/LIBS/UTIL.C", 100, 0);
    make_file("D/PROJ/DATA.BIN", 3L * 1024 * 1024, t_thisyear);
    make_file("D/PROJ/GFX.C", 212, t_thisyear);
    make_file("D/PROJ/lower.c", 1, t_thisyear);
    make_file("D/PROJ/MAIN.C", 9214, t_today);
    make_file("D/PROJ/My notes.txt", 5, t_thisyear);
    make_file("D/PROJ/OLD.TXT", 10, t_lastyear);
    make_file("D/PROJ/README.TXT", 24 * 1024, t_thisyear);
    make_file("D/PROJ/.hidden", 3, t_thisyear);
    for (i = 0; i < 5000; i++) {
        snprintf(name, sizeof name, "D/BIG/F%04d.TXT", i);
        make_file(name, 0, 0);
    }
    snprintf(fs_test_root, sizeof fs_test_root, "%s", root);
}

/* Start DS in a folder of the tree (DS starts in the current folder). */
static void start_in(const char *rel, const char *script)
{
    if (chdir(at(rel))) {
        perror(at(rel));
        exit(2);
    }
    start(script);
}

/* The columns on 80: left 0-15, middle 16-46, right 47-79. A list's rows
 * start on row 2. In the middle, a row is a marker (17), the icon cell
 * (18-19), the name (20-31), the size (33-37) and the date (40-45). */
#define MID_NAME 20
#define LEFT_NAME 4

/* The text of a row's cells c to c + w - 1, spaces at the end cut. */
static char *cells(int r, int c, int w)
{
    static char s[200];
    int i;
    for (i = 0; i < w; i++)
        s[i] = (char)char_at(r, c + i);
    s[w] = 0;
    while (w > 0 && s[w - 1] == ' ')
        s[--w] = 0;
    return s;
}

/* The row the middle column's highlight bar is on, or -1. */
static int sel_row(void)
{
    int r;
    for (r = 2; r < 22; r++)
        if (attr_at(r, MID_NAME) == attr[A_LISTSEL])
            return r;
    return -1;
}

static const char *sel_name(void)
{
    int r = sel_row();
    return r < 0 ? "" : cells(r, MID_NAME, 12);
}

/* The middle row that shows name, or -1. */
static int mid_row(const char *name)
{
    int r;
    for (r = 2; r < 22; r++)
        if (!strcmp(cells(r, MID_NAME, 12), name))
            return r;
    return -1;
}

static void test_fs(void)
{
    static const char *const order[] = {
        "A_VERY_LONG_FOLDER_NAME", "EMPTY", "LIBS", "LOCKED", "DATA.BIN", "GFX.C", "lower.c", "MAIN.C",
        "My notes.txt", "OLD.TXT", "README.TXT",
    };
    Entry *e = NULL;
    char s[DS_PATH], letters[27];
    int n = -1, i, ok, st;
    puts("The file system layer");
    reset();
    fs_parent("D:\\A\\B", s);
    CHECK(!strcmp(s, "D:\\A"), "fs_parent: D:\\A\\B is in D:\\A");
    fs_parent("D:\\A", s);
    CHECK(!strcmp(s, "D:\\"), "...D:\\A is in D:\\");
    fs_parent("D:\\", s);
    CHECK(!strcmp(s, "D:\\"), "...and a root gives itself");
    fs_join("D:\\", "X", s);
    CHECK(!strcmp(s, "D:\\X"), "fs_join on a root adds no second \\");
    fs_join("D:\\A", "My notes.txt", s);
    CHECK(!strcmp(s, "D:\\A\\My notes.txt"), "...and puts one between a folder and a name");
    CHECK(fs_is_root("D:\\") && !fs_is_root("D:\\A") && !fs_is_root(""), "fs_is_root knows a root");
    CHECK(fs_drives(letters) == 3 && !strcmp(letters, "CDE"), "fs_drives gives the drives that exist: CDE");
    CHECK(fs_ready("D:\\PROJ") && fs_ready("E:\\"), "fs_ready: a folder, and an empty drive, can be read");
    CHECK(!fs_ready("D:\\NOPE") && !fs_ready("F:\\"), "...a missing folder or drive can't");
    strcpy(t_dir_fail, "D:\\PROJ\\LOCKED");
    CHECK(!fs_ready("D:\\PROJ\\LOCKED"), "...nor one that can't be read");

    st = fs_read("D:\\PROJ", &e, &n, 0);
    ok = st == 0 && n == 11;
    for (i = 0; ok && i < 11; i++)
        if (strcmp(e[i].name, order[i]))
            ok = 0;
    CHECK(ok, "fs_read sorts folders first, then names without regard to case");
    ok = st == 0 && n == 11;
    for (i = 0; ok && i < 11; i++) {
        if (!strcmp(e[i].name, "MAIN.C") && (e[i].size != 9214 || e[i].attr != 0 || e[i].mtime != t_today))
            ok = 0;
        if (!strcmp(e[i].name, "LIBS") && e[i].attr != FA_DIR)
            ok = 0;
        if (!strcmp(e[i].name, "OLD.TXT") && e[i].mtime != t_lastyear)
            ok = 0;
    }
    CHECK(ok, "...with each entry's size, time and attributes");
    free(e);
    st = fs_read("D:\\PROJ", &e, &n, 1);
    CHECK(st == 0 && n == 12 && !strcmp(e[4].name, ".hidden") && e[4].attr == FA_HIDDEN,
          "hidden entries (a name starting with a dot) only when asked for");
    free(e);
    e = (Entry *)1;
    st = fs_read("D:\\NOPE", &e, &n, 0);
    CHECK(st == -1 && e == NULL && n == 0, "a folder that isn't there: -1, and no entries");
    e = (Entry *)1;
    st = fs_read("D:\\PROJ\\LOCKED", &e, &n, 0);
    CHECK(st == -1 && e == NULL && n == 0, "...nor one that can't be read");
    st = fs_read("E:\\", &e, &n, 0);
    CHECK(st == 0 && n == 0, "an empty drive is read as empty");
    free(e);
    st = fs_read("D:\\BIG", &e, &n, 0);
    CHECK(st == 0 && n == 5000 && !strcmp(e[0].name, "F0000.TXT") && !strcmp(e[4999].name, "F4999.TXT"),
          "a folder of 5,000 entries is read whole, in order");
    free(e);
    t_dir_fail[0] = 0;
}

static void test_columns(void)
{
    int r, c;
    char s[100];
    puts("The three columns");
    reset();
    start_in("D/PROJ", "<Alt-X>");
    CHECK(screen_has(1, " D:\\PROJ ") && col_of(1, " D:\\PROJ ") == 17, "DS starts in the current folder: its path is the middle title");
    CHECK(char_at(1, 0) == CH_TL && char_at(1, 15) == CH_TR && char_at(1, 16) == CH_TL && char_at(1, 46) == CH_TR
          && char_at(1, 47) == CH_TL && char_at(1, 79) == CH_TR && char_at(22, 46) == CH_BR,
          "on 80 columns the columns are 16, 31 and 33 wide, down to the status row");
    CHECK(col_of(1, " D:\\ ") == 1, "the left column's title is the folder above");
    r = -1;
    for (c = 2; c < 22; c++)
        if (!strcmp(cells(c, LEFT_NAME, 11), "PROJ"))
            r = c;
    CHECK(r > 0 && char_at(r, 1) == 0x10 && attr_at(r, LEFT_NAME) == attr[A_SELECT],
          "...it lists that folder, marking the folder you are in");
    CHECK(r > 0 && !strcmp(cells(r - 1, LEFT_NAME, 11), "BIG"), "...in its sorted place");
    CHECK(sel_row() == 2 && !strcmp(sel_name(), "A_VERY_LONG_"), "the first entry is selected; a long name is cut to the column");
    CHECK(col_of(1, " A_VERY_LONG_FOLDER_NAME ") == 48, "the right column's title is the selected name");
    CHECK(char_at(2, 17) == 0x10 && attr_at(2, 45) == attr[A_LISTSEL], "the highlight bar spans the row, with a marker");
    for (r = 2, c = 0; r < 13; r++)
        if (cells(r, MID_NAME, 12)[0])
            c++;
    CHECK(c == 11 && mid_row(".hidden") < 0, "the middle column lists the folder, without hidden names");
    CHECK(mid_row("LIBS") == 4 && mid_row("DATA.BIN") == 6 && mid_row("lower.c") == 8 && mid_row("README.TXT") == 12,
          "...folders first, then names without regard to case");
    r = mid_row("MAIN.C");
    CHECK(r > 0 && !strcmp(cells(r, 33, 13), "  9 K   today"), "a size in K, and today's date as \"today\"");
    r = mid_row("GFX.C");
    snprintf(s, sizeof s, "  212  %6s", thisyear_text);
    CHECK(r > 0 && !strcmp(cells(r, 33, 13), s), "a size under 1,000 in bytes; a date this year as month and day");
    r = mid_row("README.TXT");
    CHECK(r > 0 && !strcmp(cells(r, 33, 5), " 24 K"), "24,576 bytes is 24 K");
    r = mid_row("DATA.BIN");
    CHECK(r > 0 && !strcmp(cells(r, 33, 5), "  3 M"), "3 MB is 3 M");
    r = mid_row("OLD.TXT");
    snprintf(s, sizeof s, "%6s", lastyear_text);
    CHECK(r > 0 && !strcmp(cells(r, 40, 6), s), "a date in another year is the year");
    r = mid_row("LIBS");
    CHECK(r > 0 && !strcmp(cells(r, 32, 6), "") && cells(r, 40, 6)[0], "a folder shows no size");
    CHECK(char_at(4, 18) == 0x10 && char_at(6, 18) == ' ', "the icon cell: a folder's plain mark, a file's spaces");
    CHECK(screen_has(23, "4 folders, 7 files") && col_of(23, "4 folders, 7 files") + 18 == 79,
          "the status row's right side counts folders and files");
    CHECK(col_of(23, "A_VERY_LONG_FOLDER_NAME") == 1 && !screen_has(23, "bytes"), "...its left side names a folder");
    CHECK(screen_has(24, "F2 Drives"), "the key row offers F2 for the drives");

    reset();
    start_in("D/PROJ", "<End><Alt-X>");
    CHECK(!strcmp(sel_name(), "README.TXT") && screen_has(23, "README.TXT \xFA 24,576 bytes"),
          "for a file the status row gives its size in bytes, with commas");
    reset();
    start_in("D/PROJ", "<End><Up><Up><Up><Up><Up><Up><Alt-X>");
    CHECK(!strcmp(sel_name(), "DATA.BIN") && screen_has(23, "DATA.BIN \xFA 3,145,728 bytes"), "...3,145,728 bytes");
    reset();
    start_in("D/PROJ/LIBS", "<Alt-X>");
    CHECK(screen_has(23, "0 folders, 1 file") && !screen_has(23, "1 files"), "one file is \"1 file\"");
}

static void test_moving(void)
{
    puts("Moving through folders");
    reset();
    start_in("D/PROJ", "<Down><Down><Right><Snap><Left><Alt-X>");
    CHECK(snap_has(" D:\\PROJ\\LIBS ") && snap_has("UTIL.C"), "Right on a folder goes in");
    CHECK(screen_has(1, " D:\\PROJ ") && !strcmp(sel_name(), "LIBS"), "Left comes back, with that folder selected");
    reset();
    start_in("D/PROJ", "<Down><Down>\n<Snap><Bksp><Alt-X>");
    CHECK(snap_has(" D:\\PROJ\\LIBS ") && screen_has(1, " D:\\PROJ ") && !strcmp(sel_name(), "LIBS"),
          "Enter goes in too, and Backspace comes back");
    reset();
    start_in("D/PROJ", "<Bksp><Alt-X>");
    CHECK(col_of(1, " D:\\ ") == 17 && !strcmp(sel_name(), "PROJ") && col_of(1, " Drives ") == 1,
          "up to a drive's root: the left column lists the drives");
    CHECK(!strcmp(cells(3, LEFT_NAME, 11), "D:") && char_at(3, 1) == 0x10, "...marking the drive you are on");
    reset();
    start_in("D/PROJ", "<Bksp><Left><Bksp><Alt-X>");
    CHECK(col_of(1, " D:\\ ") == 17 && !strcmp(sel_name(), "PROJ"), "at a root, Left and Backspace stay");
    reset();
    start_in("D/PROJ", "<End><Right>\n<Alt-X>");
    CHECK(screen_has(1, " D:\\PROJ ") && !strcmp(sel_name(), "README.TXT"), "Right and Enter on a file don't leave the folder");

    reset();
    start_in("D/PROJ", "<Down>\n<Alt-X>");
    CHECK(screen_has(1, " D:\\PROJ\\EMPTY ") && screen_has(2, "(empty)"),
          "an empty folder shows (empty)");
    CHECK(screen_has(23, "0 folders, 0 files") && sel_row() < 0, "...counts nothing and has nothing selected");
    reset();
    start_in("D/PROJ", "<Down>\n<Down><End><PgDn><Home><PgUp>x<Left><Alt-X>");
    CHECK(screen_has(1, " D:\\PROJ ") && !strcmp(sel_name(), "EMPTY"), "...the keys do nothing there, and Left still works");

    reset();
    start_in("D/PROJ/A_VERY_LONG_FOLDER_NAME/ANOTHER_LONG_NAME", "<Alt-X>");
    CHECK(!strcmp(cells(1, 17, 29), " ...R_NAME\\ANOTHER_LONG_NAME") && char_at(1, 45) == ' ' && char_at(1, 46) == CH_TR,
          "a title longer than its frame is cut from the left, starting with ...");
    CHECK(!strcmp(cells(1, 1, 13), " ...LDER_NAME") && char_at(1, 14) == ' ' && char_at(1, 15) == CH_TR,
          "...in the left column too");

    reset();
    strcpy(t_dir_fail, "D:\\PROJ\\LOCKED");
    start_in("D/PROJ", "<Down><Down><Down><Right><Snap>\n<Alt-X>");
    CHECK(snap_has("D:\\PROJ\\LOCKED can't be read."), "a folder that can't be read: a message says so");
    CHECK(screen_has(1, " D:\\PROJ ") && !strcmp(sel_name(), "LOCKED") && screen_has(23, "4 folders, 7 files"),
          "...and the lists are as they were");
}

static void test_find(void)
{
    puts("Typing to find");
    reset();
    start_in("D/PROJ", "ma<Alt-X>");
    CHECK(!strcmp(sel_name(), "MAIN.C") && col_of(23, "Find: ma") == 1, "typing ma selects MAIN.C; the status row shows it");
    reset();
    start_in("D/PROJ", "MY<Alt-X>");
    CHECK(!strcmp(sel_name(), "My notes.txt"), "...without regard to case");
    reset();
    keys("ma");
    wait_ms(1100);
    start_in("D/PROJ", "g<Alt-X>");
    CHECK(!strcmp(sel_name(), "GFX.C") && screen_has(23, "Find: g "), "after a second without a key the find text is forgotten");
    reset();
    keys("ma");
    wait_ms(1100);
    start_in("D/PROJ", "m<Alt-X>");
    CHECK(!strcmp(sel_name(), "MAIN.C") && screen_has(23, "Find: m ") && !screen_has(23, "Find: mam"),
          "...so m starts a new find");
    reset();
    start_in("D/PROJ", "ma<Down><Alt-X>");
    CHECK(!strcmp(sel_name(), "My notes.txt") && !screen_has(23, "Find:"), "any other key forgets it, and does its work");
    reset();
    start_in("D/PROJ", "m<Space><Alt-X>");
    CHECK(!screen_has(23, "Find:"), "...Space too: a find text never holds a space");
    reset();
    start_in("D/PROJ", "mq<Alt-X>");
    CHECK(!strcmp(sel_name(), "MAIN.C") && screen_has(23, "Find: m "), "a letter that matches nothing isn't added");
    reset();
    start_in("D/PROJ", "my<Bksp><Alt-X>");
    CHECK(!strcmp(sel_name(), "MAIN.C") && screen_has(23, "Find: m "), "Backspace takes the last letter off the find text");
    reset();
    start_in("D/PROJ", "my<Bksp><Bksp><Alt-X>");
    CHECK(screen_has(1, " D:\\PROJ ") && !screen_has(23, "Find:"), "...and the last one ends it, staying in the folder");
    reset();
    start_in("D/PROJ", "my<Bksp><Bksp><Bksp><Alt-X>");
    CHECK(col_of(1, " D:\\ ") == 17, "...then Backspace goes up again");
}

static void test_big(void)
{
    int reads, i;
    char script[2000];
    puts("A folder of 5,000 files");
    reset();
    t_dir_reads = 0;
    start_in("D/BIG", "<Alt-X>");
    reads = t_dir_reads;
    CHECK(!strcmp(sel_name(), "F0000.TXT") && char_at(2, 46) == CH_UP && char_at(21, 46) == CH_DOWN && char_at(3, 46) == CH_THUMB,
          "it opens at the top, the scroll bar's thumb at the top");
    CHECK(screen_has(23, "0 folders, 5000 files"), "...and counts its files");
    reset();
    start_in("D/BIG", "<End><Alt-X>");
    CHECK(!strcmp(sel_name(), "F4999.TXT") && sel_row() == 21, "End selects the last name, on the last row");
    CHECK(char_at(20, 46) == CH_THUMB && char_at(3, 46) == CH_TRACK, "...and the thumb is at the bottom");
    reset();
    start_in("D/BIG", "<PgDn><Alt-X>");
    CHECK(!strcmp(sel_name(), "F0020.TXT") && sel_row() == 21, "PgDn moves a page of rows");
    reset();
    start_in("D/BIG", "<End><PgUp><Home><PgDn><Up><Alt-X>");
    CHECK(!strcmp(sel_name(), "F0019.TXT"), "PgUp, Home, PgDn and Up");
    reset();
    strcpy(script, "<End>");
    for (i = 0; i < 300; i++)
        strcat(script, "<Up>");
    strcat(script, "f4<Alt-X>");
    t_dir_reads = 0;
    start_in("D/BIG", script);
    CHECK(t_dir_reads == reads && !strcmp(sel_name(), "F4000.TXT"), "moving and finding never read the folder again");
    CHECK(reads == 2, "...which was read once, with the folder above it");
}

static void test_reread(void)
{
    puts("Reading the folder again");
    reset();
    start_in("D/PROJ", "<End><Alt-X>");
    make_file("D/PROJ/AAA.TXT", 1, 0);
    panel_reread();
    CHECK(mid.n == 12 && panel_sel() && !strcmp(panel_sel()->name, "README.TXT") && !strcmp(mid.e[4].name, "AAA.TXT"),
          "panel_reread sees a new file and keeps the selection by name");
    unlink(at("D/PROJ/AAA.TXT"));
    mkdir(at("D/PROJ/LIBS/GONE"), 0755);
    reset();
    start_in("D/PROJ/LIBS/GONE", "<Alt-X>");
    rmdir(at("D/PROJ/LIBS/GONE"));
    panel_reread();
    CHECK(!strcmp(mid.dir, "D:\\PROJ\\LIBS") && !strcmp(left.dir, "D:\\PROJ"), "...and goes up when the folder is gone");
    if (chdir(at("D/PROJ")))
        perror(at("D/PROJ"));
}

static void test_drives(void)
{
    puts("The drives (F2)");
    reset();
    start_in("D/PROJ", "<F2><Snap><Up>\n<Alt-X>");
    CHECK(snap_has(" C: ") && snap_has(" D:  Your projects ") && snap_has(" E: "), "F2 lists the drives");
    CHECK(col_of(1, " C:\\ ") == 17 && col_of(1, " Drives ") == 1, "Enter on C: goes to C:\\");
    CHECK(!strcmp(cells(2, LEFT_NAME, 11), "C:") && char_at(2, 1) == 0x10, "...and the drives are on the left");
    reset();
    start_in("D/PROJ", "<F2><Esc><Alt-X>");
    CHECK(screen_has(1, " D:\\PROJ "), "Esc closes the list and goes nowhere");
    reset();
    start_in("D/PROJ", "<Bksp><F2>\n<Alt-X>");
    CHECK(screen_has(1, " D:\\PROJ ") && !strcmp(sel_name(), "A_VERY_LONG_"), "Enter on a drive goes to its current folder");
    reset();
    strcpy(t_dir_fail, "E:\\");
    start_in("D/PROJ", "<F2><Down>\n<Snap>\n<Alt-X>");
    CHECK(snap_has("E:\\ can't be read."), "a drive that isn't ready: a message");
    CHECK(screen_has(1, " D:\\PROJ "), "...and DS stays where it was");
}

int main(int argc, char **argv)
{
    t_rows = 25;
    t_cols = 80;
    snprintf(dir, sizeof dir, "%s", argc > 1 ? argv[1] : "/tmp/dstest");
    mkdir(dir, 0755);
    make_tree();
    if (chdir(at("D/PROJ")))
        return 2;
    test_start();
    test_palette();
    test_ui_rows();
    test_message();
    test_fs();
    test_columns();
    test_moving();
    test_find();
    test_big();
    test_reread();
    test_drives();
    printf("\n%d passed, %d failed\n", passes, fails);
    return fails != 0;
}
