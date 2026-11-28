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
extern int t_file_opens, t_file_reads;
extern long t_file_bytes;
typedef struct { char cmd[256], dir[DS_PATH]; int flags; } TRun;
extern TRun t_runs[16];
extern int t_nruns, t_run_status, t_chdirs;
extern char t_chdir_last[DS_PATH], t_path[1024];
extern void (*t_run_hook)(const char *cmd);
extern int (*t_command_hook)(int cmd);     /* MAIN.C, in the tests: sees each command first */

/* The manual as DS has it built in: the same file UI.C includes. */
#include "MANUAL.H"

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

/* A step of the mouse wheel: dir -1 up, +1 down. */
static void wheel_ev(int row, int col, int dir)
{
    mouse_ev(M_WHEEL, row, col);
    key(dir);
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
    CHECK(screen_has(24, "Alt+X Exit"), "the key row says how to leave");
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
 *   D/TEXTS/ HUGE.TXT (1 MB, one line), README, RO.DAT (read-only),
 *            TAB.TXT, ZERO.TXT (a zero byte: not text)
 *   D/WIRE/  a DOSDev project: SRC/, MAIN.C, project.ini
 *   E/       (empty)
 * MAIN.C holds a C comment of three lines and a function; the other files
 * in PROJ are zero bytes. */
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

/* A file holding text, made up to size bytes with line ends. */
static void make_text(const char *rel, const char *text, long size, long mtime)
{
    FILE *f;
    long n = (long)strlen(text);
    make_file(rel, 0, 0);
    f = fopen(at(rel), "wb");
    if (!f) {
        perror(at(rel));
        exit(2);
    }
    fputs(text, f);
    for (; n < size; n++)
        fputc('\n', f);
    fclose(f);
    if (mtime) {
        struct utimbuf u;
        u.actime = u.modtime = (time_t)mtime;
        utime(at(rel), &u);
    }
}

#define MAIN_C_TEXT "/* MAIN.C: where it starts.\n * The second line of the comment.\n */\nint main(void)\n{\n\treturn 0;\n}\n"

static void make_tree(void)
{
    static const char *const dirs[] = {
        "C", "D", "D/PROJ", "D/PROJ/A_VERY_LONG_FOLDER_NAME", "D/PROJ/A_VERY_LONG_FOLDER_NAME/ANOTHER_LONG_NAME",
        "D/PROJ/EMPTY", "D/PROJ/LIBS", "D/PROJ/LOCKED", "D/BIG", "D/TEXTS", "D/WIRE", "D/WIRE/SRC", "E",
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
    make_text("D/PROJ/MAIN.C", MAIN_C_TEXT, 9214, t_today);
    make_file("D/PROJ/My notes.txt", 5, t_thisyear);
    make_file("D/PROJ/OLD.TXT", 10, t_lastyear);
    make_file("D/PROJ/README.TXT", 24 * 1024, t_thisyear);
    make_file("D/PROJ/.hidden", 3, t_thisyear);
    for (i = 0; i < 5000; i++) {
        snprintf(name, sizeof name, "D/BIG/F%04d.TXT", i);
        make_file(name, 0, 0);
    }
    {
        FILE *f = fopen(at("D/TEXTS/HUGE.TXT"), "wb");
        long k;
        if (!f) {
            perror(at("D/TEXTS/HUGE.TXT"));
            exit(2);
        }
        fputs("HUGE starts here ", f);
        for (k = 17; k < 1024L * 1024; k++)
            fputc('a' + (int)((k - 17) % 26), f);
        fclose(f);
    }
    make_text("D/TEXTS/README", "Read this first.\n", 0, 0);
    make_text("D/TEXTS/RO.DAT", "kept\n", 0, t_thisyear);
    chmod(at("D/TEXTS/RO.DAT"), 0444);
    make_text("D/TEXTS/TAB.TXT", "\tindented\nnot\n", 0, 0);
    make_text("D/TEXTS/ZERO.TXT", "abc", 0, 0);
    {
        FILE *f = fopen(at("D/TEXTS/ZERO.TXT"), "ab");
        if (f) {
            fputs("\001\002", f);
            fputc(0, f);
            fputs("def\n", f);
            fclose(f);
        }
    }
    make_text("D/WIRE/MAIN.C", "int x;\n", 0, 0);
    make_text("D/WIRE/project.ini",
              "# A DOSDev project\n[project]\nname = Wireframe demo\ntemplate = c-djgpp\n"
              "  build_on=dos\noutput = build/WIRE.EXE\n\n[other]\nname = not this one\n", 0, 0);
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
    CHECK(col_of(23, "Folder \xFA Enter goes in") == 1 && !screen_has(23, "bytes"),
          "...its left side says a folder is a folder, and what Enter does");
    CHECK(screen_has(24, "F2 Drives"), "the key row offers F2 for the drives");

    reset();
    start_in("D/PROJ", "<End><Alt-X>");
    CHECK(!strcmp(sel_name(), "README.TXT") && col_of(23, "Text \xFA 24,576 bytes \xFA Enter opens it in DE") == 1,
          "for a file the status row gives its kind, its size in bytes with commas, and what Enter does");
    reset();
    start_in("D/PROJ", "<End><Up><Up><Up><Up><Up><Up><Alt-X>");
    CHECK(!strcmp(sel_name(), "DATA.BIN") && col_of(23, "File \xFA 3,145,728 bytes ") == 1 && !screen_has(23, "Enter"),
          "...3,145,728 bytes; a file Enter only describes says nothing about Enter");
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
    start_in("D/PROJ", "<End><Right>\n<Esc><Alt-X>");     /* Enter: DE isn't on the PATH, a message */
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
    CHECK(snap_has(" C: ") && snap_has(" D: ") && snap_has(" E: "), "F2 lists the drives");
    CHECK(!snap_has("Your projects"), "...outside DOSDev, D: is listed plainly");
    reset();
    setenv("DOSDEV_THEME", "midnight", 1);
    start_in("D/PROJ", "<F2><Snap><Esc><Alt-X>");
    CHECK(snap_has(" D:  Your projects "), "...in DOSDev (DOSDEV_THEME set), D: is Your projects");
    unsetenv("DOSDEV_THEME");
    reset();
    setenv("DOSDEV_PALETTE", PAL_BORLAND, 1);
    start_in("D/PROJ", "<F2><Snap><Esc><Alt-X>");
    CHECK(snap_has(" D:  Your projects "), "...or DOSDEV_PALETTE set");
    unsetenv("DOSDEV_PALETTE");
    reset();
    start_in("D/PROJ", "<F2><Snap><Up>\n<Alt-X>");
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

/* ---- Task 3: what a file is, and the preview -------------------------------------- */
/* The right column on 80: its frame 47-79, its rows 2-21; a preview's text
 * starts at column 49 and is 29 wide. */
#define PV_COL 49
#define PV_W   29

static char *pv_row(int r)
{
    return cells(r, PV_COL, PV_W);
}

/* The first preview row holding s, or -1. */
static int pv_find(const char *s)
{
    int r;
    for (r = 2; r < 22; r++)
        if (strstr(pv_row(r), s))
            return r;
    return -1;
}

static void test_kinds(void)
{
    static const struct { const char *dir, *name; int attr, kind; const char *kname, *enter; } v[] = {
        { "D:\\PROJ", "MAIN.C", 0, K_SOURCE, "C source", "Enter opens it in DE" },
        { "D:\\PROJ", "main.c", 0, K_SOURCE, "C source", "Enter opens it in DE" },
        { "D:\\PROJ", "UTIL.H", 0, K_SOURCE, "C header", "Enter opens it in DE" },
        { "D:\\PROJ", "util.h", 0, K_SOURCE, "C header", "Enter opens it in DE" },
        { "D:\\PROJ", "VIEW.CPP", 0, K_SOURCE, "C++ source", "Enter opens it in DE" },
        { "D:\\PROJ", "view.hpp", 0, K_SOURCE, "C++ header", "Enter opens it in DE" },
        { "D:\\PROJ", "BOOT.ASM", 0, K_SOURCE, "Assembly source", "Enter opens it in DE" },
        { "D:\\PROJ", "macros.inc", 0, K_SOURCE, "Assembly source", "Enter opens it in DE" },
        { "D:\\PROJ", "start.s", 0, K_SOURCE, "Assembly source", "Enter opens it in DE" },
        { "D:\\PROJ", "GAME.PAS", 0, K_SOURCE, "Pascal source", "Enter opens it in DE" },
        { "D:\\PROJ", "unit.pp", 0, K_SOURCE, "Pascal source", "Enter opens it in DE" },
        { "D:\\PROJ", "DEMO.BAS", 0, K_SOURCE, "BASIC source", "Enter opens it in DE" },
        { "D:\\PROJ", "Makefile", 0, K_SOURCE, "Makefile", "Enter opens it in DE" },
        { "D:\\PROJ", "MAKEFILE", 0, K_SOURCE, "Makefile", "Enter opens it in DE" },
        { "D:\\PROJ", "rules.mak", 0, K_SOURCE, "Makefile", "Enter opens it in DE" },
        { "D:\\PROJ", "NOTES.TXT", 0, K_TEXT, "Text", "Enter opens it in DE" },
        { "D:\\PROJ", "notes.txt", 0, K_TEXT, "Text", "Enter opens it in DE" },
        { "D:\\PROJ", "DS.INI", 0, K_TEXT, "Text", "Enter opens it in DE" },
        { "D:\\PROJ", "file_id.diz", 0, K_TEXT, "Text", "Enter opens it in DE" },
        { "D:\\PROJ", "READ.ME", 0, K_TEXT, "Text", "Enter opens it in DE" },
        { "D:\\PROJ", "README", 0, K_TEXT, "Text", "Enter opens it in DE" },
        { "D:\\PROJ", "readme", 0, K_TEXT, "Text", "Enter opens it in DE" },
        { "D:\\PROJ", "LICENSE", 0, K_TEXT, "Text", "Enter opens it in DE" },
        { "D:\\PROJ", "Copying", 0, K_TEXT, "Text", "Enter opens it in DE" },
        { "D:\\PROJ", "DS.EXE", 0, K_PROGRAM, "Program", "Enter runs it" },
        { "D:\\PROJ", "tool.com", 0, K_PROGRAM, "Program", "Enter runs it" },
        { "D:\\PROJ", "BUILD.BAT", 0, K_BATCH, "Batch file", "Enter asks: run or edit" },
        { "D:\\PROJ", "run.bat", 0, K_BATCH, "Batch file", "Enter asks: run or edit" },
        { "D:\\PROJ", "DATA.BIN", 0, K_OTHER, "File", "" },
        { "D:\\PROJ", "notes.doc", 0, K_OTHER, "File", "" },
        { "D:\\PROJ", "README.OLD", 0, K_OTHER, "File", "" },
        { "D:\\PROJ", "C", 0, K_OTHER, "File", "" },
        { "D:\\PROJ", "LIBS", FA_DIR, K_FOLDER, "Folder", "Enter goes in" },
        { "D:\\PROJ", "src.c", FA_DIR, K_FOLDER, "Folder", "Enter goes in" },
        { "D:\\", "WIRE", FA_DIR, K_PROJECT, "DOSDev project", "Enter goes in" },
        { "", "C:", FA_DIR, K_DRIVE, "Drive", "Enter goes in" },
    };
    static const int enter[K_COUNT] = { E_ENTER, E_ENTER, E_EDIT, E_EDIT, E_RUN, E_ASK, E_SHOW, E_ENTER };
    int i, ok;
    char what[200];
    puts("What a file is");
    reset();
    for (i = 0; i < (int)(sizeof v / sizeof v[0]); i++) {
        Entry e;
        int k;
        memset(&e, 0, sizeof e);
        snprintf(e.name, sizeof e.name, "%s", v[i].name);
        e.attr = (unsigned char)v[i].attr;
        k = kind_of(v[i].dir, &e);
        snprintf(what, sizeof what, "%s: \"%s\", \"%s\"", v[i].name, v[i].kname, v[i].enter);
        CHECK(k == v[i].kind && !strcmp(kind_name(k, e.name), v[i].kname) && !strcmp(kind_enter_text(k), v[i].enter), what);
    }
    for (i = 0, ok = 1; i < K_COUNT; i++)
        if (kind_enter(i) != enter[i])
            ok = 0;
    CHECK(ok, "kind_enter: folders, projects and drives go in; source and text edit; programs run; batch files ask; others show");
    CHECK(!strcmp(kind_enter_text(K_OTHER), "") && kind_enter(K_OTHER) == E_SHOW, "a file of no known kind: Enter shows what it is");
}

static void test_status_kind(void)
{
    puts("The status row says what a file is");
    reset();
    start_in("D/PROJ", "ma<Esc><Alt-X>");
    CHECK(!strcmp(sel_name(), "MAIN.C") && col_of(23, "C source \xFA 9,214 bytes \xFA Enter opens it in DE") == 1,
          "MAIN.C, 9,214 bytes: C source \xFA 9,214 bytes \xFA Enter opens it in DE");
    reset();
    start_in("D", "<End><Alt-X>");
    CHECK(!strcmp(sel_name(), "WIRE") && col_of(23, "DOSDev project \xFA Enter goes in") == 1,
          "a folder holding project.ini is a DOSDev project");
    CHECK(char_at(mid_row("WIRE"), 18) == 0x10 && char_at(mid_row("WIRE"), 19) == ' ', "...with a folder's plain icon");
    reset();
    start_in("D/PROJ/A_VERY_LONG_FOLDER_NAME/ANOTHER_LONG_NAME", "<Alt-X>");
    CHECK(col_of(23, "Text \xFA 1 byte \xFA") == 1, "one byte is \"1 byte\"");
}

static void test_preview_text(void)
{
    int r, c;
    puts("The preview of a source or text file");
    reset();
    start_in("D/PROJ", "ma<Esc><Alt-X>");
    CHECK(col_of(1, " MAIN.C ") == 48, "the preview's title is the selected name");
    CHECK(!strcmp(pv_row(2), "/* MAIN.C: where it starts.") && col_of(2, "/* MAIN.C") == PV_COL,
          "a C file's preview starts with its first line");
    CHECK(attr_at(2, PV_COL) == attr[A_COMMENT] && attr_at(2, PV_COL + 10) == attr[A_COMMENT],
          "...its comment in the comment colour");
    CHECK(!strcmp(pv_row(3), " * The second line of the com"), "...then the lines after it, cut to the column");
    CHECK(attr_at(3, PV_COL + 3) == attr[A_COMMENT], "...a comment's next line is still a comment");
    CHECK(!strcmp(pv_row(5), "int main(void)") && attr_at(5, PV_COL) == attr[A_TYPE] && attr_at(5, PV_COL + 4) == attr[A_TEXT],
          "...and after the comment ends, a type in the type colour");
    CHECK(!strcmp(pv_row(7), "    return 0;") && attr_at(7, PV_COL + 4) == attr[A_KEYWORD], "...a tab is 4 spaces");
    CHECK(char_at(3, 78) == ' ' && char_at(3, 79) == CH_V, "...and a long line stops before the frame");

    reset();
    start_in("D/TEXTS", "t<Esc><Alt-X>");
    CHECK(!strcmp(sel_name(), "TAB.TXT") && !strcmp(pv_row(2), "    indented") && !strcmp(pv_row(3), "not"),
          "a tab at the start of a line expands to 4 spaces");
    for (c = PV_COL, r = 1; c < PV_COL + 4; c++)
        if (char_at(2, c) != ' ' || attr_at(2, c) != attr[A_TEXT])
            r = 0;
    CHECK(r && attr_at(2, PV_COL + 4) == attr[A_TEXT], "...drawn as blanks; plain text keeps the text colour");
    reset();
    start_in("D/TEXTS", "rea<Esc><Alt-X>");
    CHECK(!strcmp(sel_name(), "README") && !strcmp(pv_row(2), "Read this first.") && !strcmp(pv_row(3), ""),
          "a file called README is text and previewed");
}

static void test_preview_limits(void)
{
    int i, opens;
    char script[4000];
    puts("What a preview reads");
    reset();
    t_file_reads = 0;
    t_file_bytes = 0;
    start_in("D/TEXTS", "<Alt-X>");
    CHECK(!strcmp(sel_name(), "HUGE.TXT") && !strncmp(pv_row(2), "HUGE starts here abcdefghijkl", 29),
          "a 1 MB text file of one line previews its start, cut to the column");
    CHECK(t_file_reads == 1 && t_file_bytes == 65536, "...reading 64 KB of it, no more, once");

    reset();
    t_file_reads = 0;
    t_file_bytes = 0;
    start_in("D/PROJ", "ma<Esc><F2><Esc><F2><Esc><Alt-X>");
    CHECK(t_file_reads == 1, "drawing the same selection again (under a dialog, twice) doesn't read the file again");
    CHECK(t_file_bytes == 4096, "...and a file is read in pieces, only until the column's lines are there");

    reset();
    t_file_reads = 0;
    t_file_opens = 0;
    start_in("D/BIG", "<Alt-X>");
    opens = t_file_opens;
    /* four folders on the left, and BIG and D:\ for the project F9 would build */
    CHECK(t_file_reads == 1 && opens == 4 + 2 + 1,
          "DS in BIG reads the file selected, and looks once in each folder on the left, and at and above BIG, for project.ini");
    reset();
    strcpy(script, "");
    for (i = 0; i < 30; i++)
        strcat(script, "<Down>");
    strcat(script, "<Alt-X>");
    t_file_reads = 0;
    t_file_opens = 0;
    start_in("D/BIG", script);
    /* F0000.TXT is still kept from the last start; the four folders on
     * the left, and BIG and D:\, are looked at again, as the lists are
     * read again */
    CHECK(!strcmp(sel_name(), "F0030.TXT") && t_file_reads == 30 && t_file_opens == 4 + 2 + 30,
          "holding Down across 30 files reads each newly selected file once, and nothing else");
    reset();
    t_file_reads = 0;
    t_batch = 1;
    start_in("D/BIG", script);
    CHECK(t_file_reads == 0, "when the keys come faster than DS draws, no file is read until they stop");

    reset();
    keys("x");
    t_batch = 1;
    t_file_reads = 0;
    mid.cur = 7;
    panel_draw();
    CHECK(t_file_reads == 0 && !strcmp(cells(2, 48, 31), ""), "a new selection while a key waits: the preview is left blank");
    t_batch = 0;
    panel_draw();
    panel_draw();
    CHECK(t_file_reads == 1, "...and read once the keys stop, then not again");
    t_nkeys = t_kpos = 0;
}

static void test_preview_facts(void)
{
    char s[64];
    struct tm *tm;
    time_t t;
    puts("The preview of other files");
    reset();
    t_file_reads = 0;
    start_in("D/PROJ", "da<Esc><Alt-X>");
    t = (time_t)t_thisyear;
    tm = localtime(&t);
    strftime(s, sizeof s, "%Y-%m-%d %H:%M", tm);
    CHECK(!strcmp(sel_name(), "DATA.BIN") && !strcmp(pv_row(2), "File") && !strcmp(pv_row(3), "3,145,728 bytes"),
          "a file of no known kind: its kind and its size in bytes");
    CHECK(!strcmp(pv_row(4), s), "...its date and time");
    CHECK(!strcmp(pv_row(5), "") && t_file_reads == 0, "...no attributes when it has none; and it isn't read");
    reset();
    start_in("D/TEXTS", "ro<Esc><Alt-X>");
    CHECK(!strcmp(sel_name(), "RO.DAT") && !strcmp(pv_row(5), "read-only"), "attributes in words: read-only");
    reset();
    start_in("D/TEXTS", "z<Esc><Alt-X>");
    CHECK(!strcmp(sel_name(), "ZERO.TXT") && !strcmp(pv_row(2), "Text") && !strcmp(pv_row(3), "10 bytes"),
          "a .TXT with a zero byte in its first 512: the facts");
    CHECK(pv_find("abc") < 0 && pv_find("isn't text") > 3, "...not its bytes, and that it isn't text");
    reset();
    start_in("D/PROJ", "gf<Esc><Alt-X>");
    CHECK(!strcmp(sel_name(), "GFX.C") && !strcmp(pv_row(2), "C source") && pv_find("isn't text") > 0,
          "...a C file of zero bytes too");
}

static void test_preview_folders(void)
{
    puts("The preview of a folder or project");
    reset();
    start_in("D/PROJ", "<Alt-X>");
    CHECK(!strcmp(sel_name(), "A_VERY_LONG_") && !strcmp(pv_row(2), "\x10 ANOTHER_LONG_NAME"),
          "a folder's preview lists its entries, a folder with its icon");
    reset();
    start_in("D/PROJ", "li<Esc><Alt-X>");
    CHECK(!strcmp(cells(2, PV_COL, PV_W), "  UTIL.C"), "...a file with its (blank) icon");
    reset();
    start_in("D/PROJ", "<Down><Alt-X>");
    CHECK(!strcmp(sel_name(), "EMPTY") && !strcmp(pv_row(2), "(empty)"), "an empty folder: (empty)");
    reset();
    strcpy(t_dir_fail, "D:\\PROJ\\LOCKED");
    start_in("D/PROJ", "lo<Esc><Alt-X>");
    CHECK(!strcmp(sel_name(), "LOCKED") && !strcmp(pv_row(2), "(can't be read)"), "a folder that can't be read: (can't be read)");
    t_dir_fail[0] = 0;
    reset();
    start_in("D", "<Alt-X>");
    CHECK(!strcmp(sel_name(), "BIG") && !strcmp(pv_row(2), "  F0000.TXT") && !strcmp(pv_row(20), "  F0018.TXT")
          && !strcmp(pv_row(21), "and 4,981 more"), "a folder longer than the column: as many as fit, then how many more");
    reset();
    start_in("D", "<End><Alt-X>");
    CHECK(!strcmp(pv_row(2), "DOSDev project") && attr_at(2, PV_COL) == attr[A_KEYWORD], "a project's preview says it is one");
    CHECK(!strcmp(pv_row(3), "Name      Wireframe demo") && !strcmp(pv_row(4), "Output    build/WIRE.EXE")
          && !strcmp(pv_row(5), "Template  c-djgpp"), "...then name, output and template from its project.ini");
    CHECK(pv_find("not this one") < 0, "...only from its [project] section");
    CHECK(!strcmp(pv_row(7), "\x10 SRC") && !strcmp(pv_row(8), "  MAIN.C") && !strcmp(pv_row(9), "  project.ini"),
          "...then its entries");
}


/* ---- Task 4: opening things ------------------------------------------------------- */
/* More of the tree, made for these tests:
 *   C/DOSDEV/DE.EXE    DE, on the PATH (t_path) when a test wants it
 *   D/RUNS/            not a project: BUILD.BAT, DATA.BIN, GONE.TXT,
 *                      MAIN.C, MAIN.EXE, My notes.txt, a name of 123
 *                      characters (Q...) and one of 128 (Z...)
 *   D/BATP/            a project built on Linux, with a BUILD.BAT; SRC/
 *   D/DOSP/            a project built in DOS with wmake (and a BUILD.BAT); SRC/
 *   D/NOBP/            a project built on Linux, without a BUILD.BAT */
static char name_q[200], name_z[200];

static void make_runs(void)
{
    static const char *const dirs[] = { "C/DOSDEV", "D/RUNS", "D/BATP", "D/BATP/SRC", "D/DOSP", "D/DOSP/SRC", "D/NOBP" };
    char p[300];
    int i;
    for (i = 0; i < (int)(sizeof dirs / sizeof dirs[0]); i++)
        mkdir(at(dirs[i]), 0755);
    make_file("C/DOSDEV/DE.EXE", 100, 0);
    make_text("D/RUNS/BUILD.BAT", "@ECHO OFF\r\nECHO hello\r\n", 0, 0);
    make_file("D/RUNS/DATA.BIN", 3, 0);
    make_file("D/RUNS/GONE.TXT", 1, 0);
    make_text("D/RUNS/MAIN.C", "int x;\n", 0, 0);
    make_file("D/RUNS/MAIN.EXE", 2000, 0);
    make_file("D/RUNS/My notes.txt", 5, 0);
    memset(name_q, 'Q', 119);
    strcpy(name_q + 119, ".TXT");
    memset(name_z, 'Z', 124);
    strcpy(name_z + 124, ".TXT");
    snprintf(p, sizeof p, "D/RUNS/%s", name_q);
    make_file(p, 1, 0);
    snprintf(p, sizeof p, "D/RUNS/%s", name_z);
    make_file(p, 1, 0);
    make_text("D/BATP/project.ini", "[project]\nname = Batch built\nbuild_on = linux\nbuild = make\n", 0, 0);
    make_text("D/BATP/BUILD.BAT", "@ECHO OFF\r\n", 0, 0);
    make_text("D/BATP/SRC/X.C", "int x;\n", 0, 0);
    make_text("D/DOSP/project.ini", "[project]\nname = DOS built\nbuild_on = dos\nbuild = wmake\n", 0, 0);
    make_text("D/DOSP/BUILD.BAT", "@ECHO OFF\r\n", 0, 0);
    make_text("D/DOSP/SRC/X.C", "int x;\n", 0, 0);
    make_text("D/NOBP/project.ini", "[project]\nbuild_on = linux\nbuild = make\n", 0, 0);
}

static void run_reset(void)
{
    reset();
    t_nruns = t_run_status = t_chdirs = 0;
    t_chdir_last[0] = 0;
    t_run_hook = NULL;
    strcpy(t_path, "C:\\DOS;C:\\DOSDEV");
}

/* Was run i this command, with these flags, in this folder? */
static int ran(int i, const char *cmd, int flags, const char *in)
{
    return i < t_nruns && !strcmp(t_runs[i].cmd, cmd) && t_runs[i].flags == flags && !strcmp(t_runs[i].dir, in);
}

static void hook_delete(const char *cmd)
{
    (void)cmd;
    unlink(at("D/RUNS/GONE.TXT"));
}

static void hook_50_rows(const char *cmd)
{
    (void)cmd;
    t_rows = 50;
}

static void test_ask(void)
{
    int r, a, b, n, i, left_edge, right_edge;
    puts("A question with buttons");
    reset();
    scr_init();
    theme_set(0);
    keys("e");
    CHECK(ui_ask("Batch file", "Run it?", "~R~un|~E~dit|Cancel") == 1, "a button's hot letter chooses it");
    keys("<Right><Right>\n");
    CHECK(ui_ask("Batch file", "Run it?", "~R~un|~E~dit|Cancel") == 2, "Right moves to the next button; Enter takes it");
    keys("<Esc>");
    CHECK(ui_ask("Batch file", "Run it?", "~R~un|~E~dit|Cancel") == -1, "Esc answers -1");
    keys("");
    ui_ask("Wide", "Three wide buttons.", "~A~lpha button one|~B~ravo button two|~C~harlie button three");
    r = screen_find(" Alpha button one ");
    a = r > 0 ? col_of(r, " Alpha button one ") : -1;
    b = r > 0 ? col_of(r, " Charlie button three ") : -1;
    left_edge = right_edge = -1;
    for (i = 0, n = 0; r > 0 && i < 80; i++)
        if (char_at(r, i) == CH_VV) {
            n++;
            if (left_edge < 0)
                left_edge = i;
            right_edge = i;
        }
    CHECK(r > 0 && a > 0 && b > a && n == 2 && left_edge < a && right_edge > b + 21,
          "three wide buttons fit inside the box, the frame on both sides of the row");
    CHECK(r > 0 && left_edge < a - 1 && right_edge > b + 22 && (a - left_edge) - (right_edge - (b + 21)) <= 1
          && (a - left_edge) - (right_edge - (b + 21)) >= -1, "...with the row in the middle");
    t_nkeys = t_kpos = t_extra = 0;
}

static void test_open(void)
{
    puts("Enter and F4 open things");
    run_reset();
    start_in("D/RUNS", "ma\n<Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "DE MAIN.C", 0, "D:\\RUNS"), "Enter on MAIN.C: DE MAIN.C, no pause, after going to its folder");
    run_reset();
    start_in("D/RUNS", "my\n<Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "DE \"My notes.txt\"", 0, "D:\\RUNS"), "...a name with a space is passed in double quotes");
    run_reset();
    strcpy(t_path, "C:\\DOS");
    start_in("D/RUNS", "ma\n<Snap>\n<Alt-X>");
    CHECK(t_nruns == 0 && snap_has("DE isn't on the PATH, so there is nothing to open") && snap_has("this with."),
          "no DE on the PATH: a message, and nothing is run");
    run_reset();
    start_in("D/RUNS", "main.e\n<Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "MAIN.EXE", PR_PAUSE, "D:\\RUNS"), "Enter on MAIN.EXE runs it, with a pause after");
    run_reset();
    start_in("D/RUNS", "bu\n<Snap>r<Alt-X>");
    CHECK(snap_has(" Batch file ") && snap_has(" Run ") && snap_has(" Edit ") && snap_has(" Cancel "),
          "Enter on BUILD.BAT asks: Run, Edit or Cancel");
    CHECK(t_nruns == 1 && ran(0, "BUILD.BAT", PR_PAUSE, "D:\\RUNS"), "...R runs it, with a pause after");
    run_reset();
    start_in("D/RUNS", "bu\ne<Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "DE BUILD.BAT", 0, "D:\\RUNS"), "...E opens it in DE");
    run_reset();
    start_in("D/RUNS", "bu\n<Esc><Alt-X>");
    CHECK(t_nruns == 0, "...Esc does nothing");
    run_reset();
    start_in("D/RUNS", "da\n<Snap>\n<Alt-X>");
    CHECK(t_nruns == 0 && snap_has("DATA.BIN") && snap_has("File, 3 bytes") && snap_has("F4 opens it in DE"),
          "Enter on a file of no known kind: its kind and size, and that F4 opens it in DE");
    run_reset();
    start_in("D/RUNS", "da<F4><Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "DE DATA.BIN", 0, "D:\\RUNS"), "F4 opens any file in DE");
    run_reset();
    start_in("D/RUNS", "main.e<F4><Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "DE MAIN.EXE", 0, "D:\\RUNS"), "...a program too");
    run_reset();
    start_in("D", "bat<F4><Snap>\n<Alt-X>");
    CHECK(t_nruns == 0 && snap_has("BATP is a folder."), "F4 on a folder: a message, nothing run");
    run_reset();
    start_in("D", "bat\n<Alt-X>");
    CHECK(t_nruns == 0 && screen_has(1, " D:\\BATP "), "Enter on a folder still goes in");
    run_reset();
    start_in("D/RUNS", "q\n<Alt-X>");
    CHECK(t_nruns == 1 && strlen(t_runs[0].cmd) == CMD_MAX && !strncmp(t_runs[0].cmd, "DE QQQ", 6),
          "a command of 126 characters is run");
    run_reset();
    start_in("D/RUNS", "z\n<Snap>\n<Alt-X>");
    CHECK(t_nruns == 0 && snap_has("too long"), "...one of 131 is not: a message instead of a command cut short");
    CHECK(!strcmp(t_chdir_last, "D:\\RUNS"), "Alt+X leaves DOS in the shown folder");
    run_reset();
    start_in("D/RUNS", "<Left><Alt-X>");
    CHECK(t_nruns == 0 && !strcmp(t_chdir_last, "D:\\"), "...wherever DS went to");
    run_reset();
    t_run_status = -1;
    start_in("D/RUNS", "main.e\n<Snap>\n<Alt-X>");
    CHECK(t_nruns == 1 && snap_has("MAIN.EXE couldn't be run."), "a program that can't be started: a message");
}

static void test_after_run(void)
{
    int i, gone = 1;
    puts("After a program");
    run_reset();
    t_run_hook = hook_delete;
    start_in("D/RUNS", "main.e\n<Alt-X>");
    for (i = 0; i < mid.n; i++)
        if (!strcmp(mid.e[i].name, "GONE.TXT"))
            gone = 0;
    CHECK(t_nruns == 1 && gone && mid_row("GONE.TXT") < 0, "a file the program deleted is gone from the list");
    CHECK(!strcmp(sel_name(), "MAIN.EXE"), "...and the selection stays on the same name");
    run_reset();
    t_run_hook = hook_50_rows;
    start_in("D/RUNS", "main.e\n<Alt-X>");
    CHECK(SR == 50 && screen_has(49, "F1 Help") && screen_has(48, "folders,") && char_at(47, 16) == CH_BL,
          "a program that leaves 50 rows: DS reads the size again and draws on all of them");
    t_rows = 25;
}

static void test_build(void)
{
    puts("F9 builds the project");
    run_reset();
    start_in("D/BATP/SRC", "<F9><Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "BUILD.BAT", PR_PAUSE, "D:\\BATP"),
          "in a project's folder, built on Linux: its BUILD.BAT, run in the project's folder, with a pause");
    CHECK(screen_has(24, "F9 Build") && screen_has(24, "F4 Edit") && screen_has(24, "Enter Open"),
          "...and the key row has F9 Build, as well as F4 Edit and Enter Open");
    run_reset();
    start_in("D/DOSP/SRC", "<F9><Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "wmake", PR_PAUSE, "D:\\DOSP"), "build_on = dos and build = wmake: wmake");
    run_reset();
    start_in("D", "dos<F9><Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "wmake", PR_PAUSE, "D:\\DOSP"), "a project folder selected: that project");
    run_reset();
    start_in("D/RUNS", "<F9><Snap>\n<Alt-X>");
    CHECK(t_nruns == 0 && snap_has("This isn't inside a DOSDev project."), "outside a project: a message");
    CHECK(!screen_has(24, "F9") && screen_has(24, "F4 Edit"), "...and no F9 on the key row");
    run_reset();
    start_in("D/NOBP", "<F9><Snap>\n<Alt-X>");
    CHECK(t_nruns == 0 && snap_has("BUILD.BAT"), "a project with no DOS build and no BUILD.BAT: a message");
}


/* ---- Task 5: menus, the mouse and the manual -------------------------------------- */

/* Read the screen kept by <Snap> (or when the keys ran out) as the last
 * one shown, so row_text() and the rest look at it. */
static void use_snap(void)
{
    memcpy(t_screen, t_snap, sizeof t_snap[0] * 132 * 60);
}

/* The commands DS was given, in order, as do_command saw them. The hook
 * keeps them from being done, but for C_EXIT, so a script still ends. */
static int cmds[64], ncmds;

static int record_command(int cmd)
{
    if (ncmds < 64)
        cmds[ncmds++] = cmd;
    return cmd != C_EXIT;
}

/* The command a script of keys leads to, with the hook on. */
static int command_of(const char *script)
{
    char s[200];
    reset();
    ncmds = 0;
    t_command_hook = record_command;
    snprintf(s, sizeof s, "%s<Esc><Alt-X>", script);
    start_in("D/PROJ", s);
    t_command_hook = NULL;
    return ncmds > 0 ? cmds[0] : -1;
}

static void test_menus(void)
{
    int r, c;
    puts("The menu bar and its menus");
    reset();
    start_in("D/PROJ", "<Alt-V><Snap><Esc><Alt-X>");
    CHECK(snap_has(" 50 lines ") && snap_has(" Icons ") && snap_has(" Hidden files ") && snap_has(" Read the folder again "),
          "Alt+V opens View, with its four items");
    CHECK(snap_has("Ctrl+R"), "...each with its key at the right");
    CHECK(screen_has(1, " D:\\PROJ "), "Esc closes it, and DS is as it was");

    reset();
    start_in("D/PROJ", "<Alt-F><Snap><Esc><Alt-X>");
    use_snap();
    r = screen_find("Exit ");
    c = r > 0 ? col_of(r, "Exit ") : -1;
    CHECK(r > 0 && screen_has(r, "Alt+X") && col_of(r, "Alt+X") > c + 10, "File > Exit shows Alt+X at its right");
    r = screen_find("Open ");
    CHECK(r > 0 && screen_has(r, "Enter") && screen_find("Build project") > r && screen_has(screen_find("Build project"), "F9"),
          "...Open shows Enter, Build project F9");
    CHECK(screen_find("New folder") > 0 && screen_has(screen_find("New folder"), "F7")
          && screen_has(screen_find("Rename"), "F6") && screen_has(screen_find("Delete"), "F8"),
          "...New folder F7, Rename F6, Delete F8");

    reset();
    start_in("D/PROJ", "<F10><Snap><Esc><Alt-X>");
    use_snap();
    c = col_of(0, "File");
    CHECK(c > 0 && attr_at(0, c) != attr[A_MENU] && attr_at(0, c) != attr[A_MENUHOT] && !snap_has("Build project"),
          "F10 lights File on the bar, and opens no menu yet");
    reset();
    start_in("D/PROJ", "<F10><Right><Right><Enter><Enter><Alt-X>");
    CHECK(col_of(1, " D:\\ ") == 17 && !strcmp(sel_name(), "PROJ"), "F10, Right, Right, Enter opens Go; Enter takes Up, and DS goes up");
    run_reset();
    start_in("D/PROJ", "<F10><Enter><Up><Enter>");
    CHECK(t_extra == 0 && !strcmp(t_chdir_last, "D:\\PROJ"), "F10, Enter, Up, Enter is File > Exit: DS ends, in the shown folder");
    reset();
    start_in("D/PROJ", "<Alt-F><Right><Snap><Esc><Alt-X>");
    CHECK(snap_has("Drop what is being carried"), "Right in an open menu opens the next one");
    reset();
    start_in("D/PROJ", "<Alt-G><Snap><Esc><Alt-X>");
    CHECK(!snap_has("Your projects") && snap_has(" Up ") && snap_has(" C: ") && snap_has(" E: ")
          && snap_has("Go to a folder by name"), "Go lists Up, each drive, and Go to a folder by name");
    reset();
    setenv("DOSDEV_THEME", "midnight", 1);
    start_in("D/PROJ", "<Alt-G><Snap><Esc><Alt-X>");
    CHECK(snap_has(" Your projects "), "...and Your projects, in DOSDev");
    unsetenv("DOSDEV_THEME");
    reset();
    start_in("D/PROJ", "<Alt-H><Snap><Esc><Alt-X>");
    CHECK(snap_has("The manual") && snap_has("The keys"), "Help: The manual and The keys");
    reset();
    start_in("D/PROJ", "<F10><Left><Enter><Snap><Esc><Alt-X>");
    CHECK(snap_has(" About DS ") && snap_has(" DOS prompt "), "the system menu: About DS and DOS prompt");
    reset();
    start_in("D/PROJ", "<Alt-F>n<Alt-E>c<Alt-V>i<Alt-X>");
    CHECK(t_extra == 0 && screen_has(1, " D:\\PROJ "), "an item whose work comes later does nothing, and shows nothing");
}

static void test_commands(void)
{
    static const struct { const char *keys; int cmd; } v[] = {
        { "<Alt-F>o", C_OPEN }, { "<Alt-F>e", C_EDIT }, { "<Alt-F>r", C_RUN }, { "<Alt-F>b", C_BUILD },
        { "<Alt-F>n", C_NEWDIR }, { "<Alt-F>m", C_RENAME }, { "<Alt-F>d", C_DELETE }, { "<Alt-F>x", C_EXIT },
        { "<Alt-E>m", C_MARK }, { "<Alt-E>a", C_MARKALL }, { "<Alt-E>c", C_COPY }, { "<Alt-E>t", C_CUT },
        { "<Alt-E>p", C_PASTE }, { "<Alt-E>d", C_DROP },
        { "<Alt-G>u", C_UP }, { "<Alt-G>c", C_DRIVE + 2 }, { "<Alt-G>d", C_DRIVE + 3 }, { "<Alt-G>e", C_DRIVE + 4 },
        { "<Alt-G>g", C_GOTO },
        { "<Alt-V>5", C_LINES50 }, { "<Alt-V>i", C_ICONS }, { "<Alt-V>h", C_HIDDEN }, { "<Alt-V>r", C_REREAD },
        { "<Alt-H>m", C_MANUAL }, { "<Alt-H>k", C_KEYS },
        { "<F10><Left><Enter>a", C_ABOUT }, { "<F10><Left><Enter>d", C_SHELL },
        { "<F10><Enter><Up><Enter>", C_EXIT }, { "<F10><Right><Right><Enter><Enter>", C_UP },
        { "<Alt-G><Down><Down><Enter>", C_DRIVE + 3 }, { "<Alt-H><End><Enter>", C_KEYS },
        /* the keys beside the items */
        { "gf\n", C_OPEN }, { "<F4>", C_EDIT }, { "<F9>", C_BUILD }, { "<F7>", C_NEWDIR }, { "<F6>", C_RENAME },
        { "<F8>", C_DELETE }, { "<Space>", C_MARK }, { "<Ctrl-C>", C_COPY }, { "<Ctrl-X>", C_CUT },
        { "<Ctrl-V>", C_PASTE }, { "<Ctrl-R>", C_REREAD }, { "<F1>", C_MANUAL },
    };
    char what[200];
    int i, got;
    puts("Every menu item gives its command");
    for (i = 0; i < (int)(sizeof v / sizeof v[0]); i++) {
        got = command_of(v[i].keys);
        snprintf(what, sizeof what, "%s gives command %d (got %d)", v[i].keys, v[i].cmd, got);
        CHECK(got == v[i].cmd, what);
    }
    setenv("DOSDEV_THEME", "midnight", 1);
    got = command_of("<Alt-G>y");
    CHECK(got == C_PROJECTS, "<Alt-G>y gives C_PROJECTS, in DOSDev");
    unsetenv("DOSDEV_THEME");
    got = command_of("<Alt-G>y");
    CHECK(got == C_EXIT, "...and outside DOSDev there is no such item");
    got = command_of("<Alt-X>");
    CHECK(got == C_EXIT, "Alt+X gives C_EXIT");
}

/* Before Read the folder again: a new file in D:\PROJ. */
static int hook_new_file(int cmd)
{
    if (cmd == C_REREAD)
        make_file("D/PROJ/AAA.TXT", 1, 0);
    return 0;
}

static void test_command_work(void)
{
    puts("What the commands do");
    reset();
    start_in("D/PROJ", "<Alt-G>c<Alt-X>");
    CHECK(col_of(1, " C:\\ ") == 17, "Go > C: goes to drive C:");
    reset();
    setenv("DOSDEV_THEME", "midnight", 1);
    start_in("D/PROJ/LIBS", "<Alt-G>y<Alt-X>");
    unsetenv("DOSDEV_THEME");
    CHECK(col_of(1, " D:\\ ") == 17, "Go > Your projects goes to D:\\");
    reset();
    start_in("D/TEXTS", "<Alt-G>gD:\\PROJ\n<Alt-X>");
    CHECK(screen_has(1, " D:\\PROJ ") && col_of(1, " D:\\PROJ ") == 17, "Go to a folder by name: D:\\PROJ typed, DS goes there");
    reset();
    start_in("D/TEXTS", "<Alt-G>g<Snap><Esc><Alt-X>");
    CHECK(snap_has("Go to a folder") && snap_has("D:\\TEXTS"), "...the box shows the folder DS is in, to be typed over");
    reset();
    start_in("D/TEXTS", "<Alt-G>gD:\\NOPE\n<Snap>\n<Alt-X>");
    CHECK(snap_has("D:\\NOPE can't be read.") && screen_has(1, " D:\\TEXTS "), "...a folder that isn't there: a message, and DS stays");
    reset();
    start_in("D/PROJ", "<Alt-G>gLIBS\n<Alt-X>");
    CHECK(screen_has(1, " D:\\PROJ\\LIBS "), "...a name alone is taken from the shown folder");
    reset();
    start_in("D/PROJ/LIBS", "<Alt-G>g..\n<Alt-X>");
    CHECK(screen_has(1, " D:\\PROJ ") && !screen_has(1, "LIBS "), "...and .. is the folder above");
    reset();
    start_in("D/PROJ/LIBS", "<Alt-G>g\\TEXTS\n<Alt-X>");
    CHECK(screen_has(1, " D:\\TEXTS "), "...a path from \\ is on the shown drive");
    reset();
    start_in("D/PROJ", "<Alt-G>gd:/texts/<Esc><Alt-X>");
    CHECK(screen_has(1, " D:\\PROJ "), "...Esc goes nowhere");
    reset();
    start_in("D/PROJ", "<Alt-G>g d:/TEXTS/ \n<Alt-X>");
    CHECK(screen_has(1, " D:\\TEXTS "), "...spaces around it, a small drive letter, / and a \\ at the end are fine");

    reset();
    start_in("D/PROJ", "<F10><Left><Enter>a<Snap>\n<Alt-X>");
    CHECK(snap_has(" About DS ") && snap_has("DOSDev Shell 0.1") && snap_has("GNU General Public License"),
          "About DS: its name, version and licence");
    run_reset();
    unsetenv("COMSPEC");
    start_in("D/PROJ", "<F10><Left><Enter>d<Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "COMMAND.COM", PR_SHELL, "D:\\PROJ"), "DOS prompt: COMMAND.COM, in the shown folder, saying how to come back");
    run_reset();
    setenv("COMSPEC", "C:\\FDOS\\BIN\\COMMAND.COM", 1);
    start_in("D/PROJ", "<F10><Left><Enter>d<Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "C:\\FDOS\\BIN\\COMMAND.COM", PR_SHELL, "D:\\PROJ"), "...or COMSPEC, when it is set");
    unsetenv("COMSPEC");
    run_reset();
    start_in("D/RUNS", "bu<Alt-F>r<Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "BUILD.BAT", PR_PAUSE, "D:\\RUNS"), "File > Run on a batch file runs it, with no question");
    run_reset();
    start_in("D/RUNS", "main.e<Alt-F>r<Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "MAIN.EXE", PR_PAUSE, "D:\\RUNS"), "...on a program, runs it");
    run_reset();
    start_in("D/RUNS", "ma<Alt-F>r<Snap>\n<Alt-X>");
    CHECK(t_nruns == 0 && snap_has("MAIN.C isn't a program"), "...on anything else, a message");
    run_reset();
    start_in("D/RUNS", "ma<Alt-F>o<Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "DE MAIN.C", 0, "D:\\RUNS"), "File > Open is Enter");
    run_reset();
    start_in("D", "bat<Alt-F>o<Alt-X>");
    CHECK(t_nruns == 0 && screen_has(1, " D:\\BATP "), "...on a folder, it goes in");
    run_reset();
    start_in("D/RUNS", "da<Alt-F>e<Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "DE DATA.BIN", 0, "D:\\RUNS"), "File > Edit is F4");
    run_reset();
    start_in("D/BATP/SRC", "<Alt-F>b<Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "BUILD.BAT", PR_PAUSE, "D:\\BATP"), "File > Build project is F9");
    run_reset();
    start_in("D/RUNS", "<Alt-F>x");
    CHECK(t_extra == 0 && !strcmp(t_chdir_last, "D:\\RUNS"), "File > Exit ends DS in the shown folder");
    reset();
    t_command_hook = hook_new_file;
    start_in("D/PROJ", "<End><Ctrl-R><Alt-X>");
    t_command_hook = NULL;
    unlink(at("D/PROJ/AAA.TXT"));
    CHECK(mid_row("AAA.TXT") > 0 && !strcmp(sel_name(), "README.TXT"), "Ctrl+R reads the folder again, keeping the selection");
}

static void test_input(void)
{
    char b[20];
    int r;
    puts("A line to type");
    reset();
    scr_init();
    theme_set(0);
    strcpy(b, "D:\\OLD");
    keys("new\n");
    CHECK(ui_input("Go", "Folder:", b, sizeof b) == 0 && !strcmp(b, "new"), "the first character typed replaces what was shown; Enter: 0");
    strcpy(b, "D:\\OLD");
    keys("<End>X<Left><Left><Bksp>\n");
    CHECK(ui_input("Go", "Folder:", b, sizeof b) == 0 && !strcmp(b, "D:\\ODX"), "...after a key that moves, typing edits it");
    strcpy(b, "abc");
    keys("<Esc>");
    CHECK(ui_input("Go", "Folder:", b, sizeof b) == -1, "Esc: -1");
    strcpy(b, "");
    keys("0123456789012345678901234\n");
    CHECK(ui_input("Go", "Folder:", b, sizeof b) == 0 && strlen(b) == sizeof b - 1, "it holds no more than max - 1 characters");
    strcpy(b, "here");
    keys("");
    ui_input("Go to", "Type a folder:", b, sizeof b);
    r = screen_find("Type a folder:");
    CHECK(r > 0 && screen_has(r + 1, "here") && screen_has(r - 2, " Go to "), "the title on the frame, the label, then the line");
    CHECK(t_cursor == 1 && t_crow == r + 1, "...and the cursor is on the line");
    t_nkeys = t_kpos = t_extra = 0;
}

static void test_double(void)
{
    int a, b, c, d, e;
    puts("Double presses");
    reset();
    a = mouse_press(5, 5);
    b = mouse_press(5, 5);
    c = mouse_press(5, 5);
    t_ms += 500;
    d = mouse_press(5, 5);
    e = mouse_press(5, 6);
    CHECK(a == M_PRESS && b == M_DOUBLE, "a second press on the same cell soon after is a double press");
    CHECK(c == M_PRESS, "...a third is a single press again");
    CHECK(d == M_PRESS, "...one 400 ms or more after is single");
    CHECK(e == M_PRESS, "...and so is one on another cell");
    t_ms += 1000;
}

static void test_mouse(void)
{
    int r, i;
    puts("The mouse");
    reset();
    start_in("D/PROJ", "<Alt-X>");
    r = mid_row("GFX.C");
    reset();
    mouse_ev(M_PRESS, r, 25);
    mouse_ev(M_RELEASE, r, 25);
    start_in("D/PROJ", "<Alt-X>");
    CHECK(!strcmp(sel_name(), "GFX.C") && screen_has(1, " D:\\PROJ "), "a press on GFX.C's row selects it");
    reset();
    mouse_ev(M_PRESS, 4, 25);
    mouse_ev(M_PRESS, 4, 25);
    start_in("D/PROJ", "<Alt-X>");
    CHECK(screen_has(1, " D:\\PROJ\\LIBS "), "a double press on a folder goes in");
    reset();
    mouse_ev(M_PRESS, 4, 25);
    wait_ms(600);
    mouse_ev(M_PRESS, 4, 25);
    start_in("D/PROJ", "<Alt-X>");
    CHECK(screen_has(1, " D:\\PROJ ") && !strcmp(sel_name(), "LIBS"), "...two presses far apart only select it");
    run_reset();
    start_in("D/RUNS", "<Alt-X>");
    r = mid_row("MAIN.C");
    run_reset();
    mouse_ev(M_PRESS, r, 25);
    mouse_ev(M_PRESS, r, 25);
    start_in("D/RUNS", "<Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "DE MAIN.C", 0, "D:\\RUNS"), "a double press on a file opens it, as Enter");
    reset();
    mouse_ev(M_PRESS, 20, 25);
    start_in("D/PROJ", "<Alt-X>");
    CHECK(!strcmp(sel_name(), "A_VERY_LONG_"), "a press below the last entry does nothing");

    reset();
    wheel_ev(10, 25, 1);
    start_in("D/BIG", "<Alt-X>");
    CHECK(!strcmp(cells(2, MID_NAME, 12), "F0003.TXT") && !strcmp(sel_name(), "F0003.TXT"),
          "the wheel down scrolls BIG by 3 rows (the selection kept in view)");
    reset();
    wheel_ev(10, 25, 1);
    wheel_ev(10, 25, 1);
    wheel_ev(10, 25, -1);
    start_in("D/BIG", "<Alt-X>");
    CHECK(!strcmp(cells(2, MID_NAME, 12), "F0003.TXT"), "...and up by 3");
    reset();
    wheel_ev(10, 25, -1);
    start_in("D/BIG", "<Down><Down><Alt-X>");
    CHECK(!strcmp(cells(2, MID_NAME, 12), "F0000.TXT") && !strcmp(sel_name(), "F0002.TXT"), "...not past the top");
    reset();
    wheel_ev(10, 60, 1);
    start_in("D/BIG", "<Alt-X>");
    CHECK(!strcmp(cells(2, MID_NAME, 12), "F0000.TXT"), "...only over the middle column");

    reset();
    mouse_ev(M_PRESS, 21, 46);
    start_in("D/BIG", "<Alt-X>");
    CHECK(!strcmp(sel_name(), "F0020.TXT"), "a press on the scroll bar's down arrow is PgDn");
    reset();
    keys("<End>");
    mouse_ev(M_PRESS, 2, 46);
    start_in("D/BIG", "<Alt-X>");
    CHECK(!strcmp(sel_name(), "F4979.TXT"), "...on its up arrow, PgUp");
    reset();
    mouse_ev(M_PRESS, 20, 46);
    start_in("D/BIG", "<Alt-X>");
    CHECK(!strcmp(sel_name(), "F4999.TXT"), "...on the track's last cell, the end");
    reset();
    keys("<End>");
    mouse_ev(M_PRESS, 3, 46);
    start_in("D/BIG", "<Alt-X>");
    CHECK(!strcmp(sel_name(), "F0000.TXT"), "...on its first, the start");
    reset();
    mouse_ev(M_PRESS, 11, 46);
    mouse_ev(M_DRAG, 12, 46);
    start_in("D/BIG", "<Alt-X>");
    i = atoi(sel_name() + 1);
    CHECK(i > 2300 && i < 2800, "...between, a place in proportion, and dragging on it jumps there");

    reset();
    start_in("D/PROJ/LIBS", "<Alt-X>");
    for (r = 2, i = -1; r < 22; r++)
        if (!strcmp(cells(r, LEFT_NAME, 11), "EMPTY"))
            i = r;
    reset();
    mouse_ev(M_PRESS, i, 6);
    start_in("D/PROJ/LIBS", "<Alt-X>");
    CHECK(i > 0 && screen_has(1, " D:\\PROJ ") && !strcmp(sel_name(), "EMPTY"),
          "a press in the left column goes up, with that entry selected");
    reset();
    keys("<Bksp>");
    mouse_ev(M_PRESS, 2, 6);
    start_in("D/PROJ", "<Alt-X>");
    CHECK(col_of(1, " C:\\ ") == 17, "...at a root, a press on a drive goes to it");
    reset();
    mouse_ev(M_PRESS, 5, 60);
    start_in("D/PROJ", "<Alt-X>");
    CHECK(screen_has(1, " D:\\PROJ ") && !strcmp(sel_name(), "A_VERY_LONG_"), "a press in the right column does nothing");

    reset();
    start_in("D/PROJ", "<Alt-X>");
    i = col_of(0, "Go");
    reset();
    mouse_ev(M_PRESS, 0, i);
    mouse_ev(M_RELEASE, 0, i);
    keys("<Snap>");
    mouse_ev(M_PRESS, 2, i + 2);
    mouse_ev(M_RELEASE, 2, i + 2);
    start_in("D/PROJ", "<Alt-X>");
    CHECK(snap_has("Go to a folder by name") && col_of(1, " D:\\ ") == 17,
          "a press on Go in the bar opens it; a press and release on Up goes up");
    reset();
    start_in("D/PROJ", "<Alt-X>");
    i = col_of(24, "F1 Help");
    reset();
    mouse_ev(M_PRESS, 24, i + 1);
    start_in("D/PROJ", "<Snap><Esc><Alt-X>");
    CHECK(snap_has(MANUAL[0]), "a press on F1 Help in the key row opens the manual");
    reset();
    start_in("D/PROJ", "<Alt-X>");
    i = col_of(24, "Alt+X Exit");
    run_reset();
    mouse_ev(M_PRESS, 24, i + 2);
    start_in("D/RUNS", "");
    CHECK(t_extra == 0 && !strcmp(t_chdir_last, "D:\\RUNS"), "...and on Alt+X Exit, DS ends");
    reset();
    keys("<F2>");
    mouse_ev(M_PRESS, 5, 22);              /* the list's third row: E: */
    start_in("D/PROJ", "<Alt-X>");
    CHECK(col_of(1, " E:\\ ") == 17, "a press on a drive in the F2 list goes to it");
}

/* The manual: DS.TXT, built into DS. */
static char ds_txt[600];

static int topic_line(const char *title)
{
    int i;
    for (i = 0; MANUAL[i]; i++)
        if (!strcmp(MANUAL[i], title) && MANUAL[i + 1] && MANUAL[i + 1][0] == '-')
            return i;
    return -1;
}

static void test_manual(void)
{
    static const char *const row_keys[] = { "F1", "Enter", "F2", "F4", "F9", "F10", "Alt+X" };
    char line[300];
    FILE *f;
    int i, same = 1, wide = 0, t, ok, k;
    puts("The manual");
    f = fopen(ds_txt, "rb");
    for (i = 0; f && fgets(line, sizeof line, f); i++) {
        size_t n = strlen(line);
        while (n && (line[n - 1] == '\n' || line[n - 1] == '\r'))
            line[--n] = 0;
        if (!MANUAL[i] || strcmp(MANUAL[i], line))
            same = 0;
        if (n > 78)
            wide = 1;
        for (k = 0; line[k]; k++)
            if ((unsigned char)line[k] < 32 || (unsigned char)line[k] > 126)
                wide = 1;
    }
    CHECK(f && same && !MANUAL[i], "src/MANUAL.H is DS.TXT as it is now (make makes it)");
    CHECK(f && !wide, "DS.TXT is plain text of at most 78 columns");
    if (f)
        fclose(f);

    reset();
    start_in("D/PROJ", "<F1><Snap><Esc><Alt-X>");
    CHECK(snap_has(MANUAL[0]), "F1 shows the manual, its first line at the top");
    CHECK(screen_has(1, " D:\\PROJ ") && screen_find(MANUAL[0]) < 0, "...and Esc goes back to the columns");
    for (i = 0; MANUAL[i] && !(MANUAL[i + 1] && MANUAL[i + 1][0] == '-' && MANUAL[i][0]); i++)
        ;
    snprintf(line, sizeof line, " %s  (1 of", MANUAL[i] ? MANUAL[i] : "?");
    reset();
    start_in("D/PROJ", "<F1>\n<Snap><Esc><Esc><Alt-X>");
    CHECK(MANUAL[i] && snap_has(line), "Enter on the first topic in the contents shows it");
    reset();
    start_in("D/PROJ", "<Alt-H>k<Snap><Esc><Esc><Alt-X>");
    CHECK(topic_line("The keys") > 0 && snap_has(" The keys "), "Help > The keys opens the manual at its keys");

    t = topic_line("The keys");
    for (i = 0, ok = t > 0; ok && i < (int)(sizeof row_keys / sizeof row_keys[0]); i++) {
        int j, found = 0, n = (int)strlen(row_keys[i]);
        for (j = t + 2; MANUAL[j] && !(MANUAL[j + 1] && MANUAL[j + 1][0] == '-' && MANUAL[j][0]); j++)
            if (!strncmp(MANUAL[j], "  ", 2) && !strncmp(MANUAL[j] + 2, row_keys[i], n)
                && (MANUAL[j][2 + n] == ' ' || MANUAL[j][2 + n] == ','))
                found = 1;
        if (!found) {
            printf("  (the keys table has no line for %s)\n", row_keys[i]);
            ok = 0;
        }
    }
    reset();
    start_in("D/BATP", "<Alt-X>");
    for (i = 0; ok && i < (int)(sizeof row_keys / sizeof row_keys[0]); i++)
        if (!screen_has(24, row_keys[i]))
            ok = 0;
    CHECK(ok, "the manual's keys table names every key the key row shows");
}

int main(int argc, char **argv)
{
    t_rows = 25;
    t_cols = 80;
    snprintf(dir, sizeof dir, "%s", argc > 1 ? argv[1] : "/tmp/dstest");
    snprintf(ds_txt, sizeof ds_txt, "%s", argc > 2 ? argv[2] : "DS.TXT");
    unsetenv("DOSDEV_THEME");          /* DS outside DOSDev, unless a test says */
    unsetenv("DOSDEV_PALETTE");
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
    test_kinds();
    test_status_kind();
    test_preview_text();
    test_preview_limits();
    test_preview_facts();
    test_preview_folders();
    make_runs();
    test_ask();
    test_open();
    test_after_run();
    test_build();
    test_menus();
    test_commands();
    test_command_work();
    test_input();
    test_double();
    test_mouse();
    test_manual();
    printf("\n%d passed, %d failed\n", passes, fails);
    return fails != 0;
}
