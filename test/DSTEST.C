/* DS tests: scripted keys against DS's own code, on Linux, with TK's
 * stand-in platform (tk/host/TKHOST.C) in place of TKDOS.C.
 *   dstest [WORKDIR]
 *
 * The first part is the harness every test uses: keys() queues keys from a
 * script, start() runs DS on them, and row_text(), screen_has(),
 * screen_find() and attr_at() read the last screen DS showed. They are
 * DS 0.2's names, kept so the tests read as before, for TK's helpers
 * (tk/host/TKTEST.H): t_keys, t_row, t_has ... Then one section of tests
 * for each part of DS, each a function main() calls. */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <utime.h>
#include "DS.H"
#include "DLTK.H"
#include "host/TKTEST.H"

extern int (*t_command_hook)(int cmd);     /* MAIN.C, in the tests: sees each command first */
extern const char *t_key_row(int i);       /* MAIN.C, in the tests: the key row's item i, or NULL */
extern const TK_App *t_ds_app(void);       /* MAIN.C, in the tests: DS's menus, key row and drawing */
extern int t_icons_shown;                  /* MAIN.C, in the tests: the last screen drawn had the icons
                                            * (TK lets the shapes go when DS ends; DS 0.2's icons_on stayed) */

/* The manual as DS has it built in: the same file MAIN.C includes. */
#include "MANUAL.H"

#define passes t_passes
#define fails t_fails
static char dir[512];                  /* a folder the tests may write in */

/* ---- the harness ---------------------------------------------------------------- */

static void keys(const char *script) { t_keys(script); }
static void mouse_ev(int event, int row, int col) { t_mouse(event, row, col); }
static void wait_ms(int ms) { t_wait(ms); }
static void wheel_ev(int row, int col, int dir) { t_wheel(row, col, dir); }

/* Forget what the last script left: keys, counts, the screen. (Not
 * t_reset: the clock and the screen's size go on as the tests set them.) */
static void reset(void)
{
    t_nkeys = t_kpos = t_extra = t_snapped = 0;
    t_shows = t_inits = t_dones = 0;
    t_pal_calls = t_pal_set = t_pal_restores = 0;
    t_init_fail = t_batch = 0;
    t_shapes_ok = 0;                   /* Task 7's tests say when the display takes shapes */
    t_dir_fail[0] = 0;
    memset(t_screen, 0, 132 * 60 * sizeof t_screen[0]);
    t_cols = 80;                       /* DOS's 80 columns, unless a test says otherwise */
}

/* DS 0.2 kept its cells after it ended; TK lets them go. Tests that go on
 * calling DS's code after it ended get cells again, holding the last
 * screen shown, without counting as taking the screen. */
static void keep_cells(void)
{
    if (!tk_cells) {
        tk_cells = tk_alloc(NULL, (size_t)tk_rows * tk_cols * sizeof *tk_cells);
        memcpy(tk_cells, t_screen, (size_t)tk_rows * tk_cols * sizeof *tk_cells);
    }
}

/* View > Screen size: DS 0.2's View > 50 lines was one item; DS 0.3's
 * picks from TK's list: DOSDev's or DOS's first, then the display's sizes
 * (on TK's stand-in: 80x25, 80x43, 80x50, 80x60, 132x25, 132x43, 132x50,
 * 132x60). */
#define TO50 "<Alt-V>s<Home><Down><Down><Down>\n"
#define TO25 "<Alt-V>s<Home><Down>\n"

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
    keep_cells();
    return st;
}

/* TK's screen with DS's menus, key row and drawing, but no folder read
 * (DS 0.2: scr_init and theme_set alone), for the tests of the dialogs
 * and rows on their own. */
static void ui_open(void)
{
    tk_done();
    tk_init(t_ds_app());
}


/* The key row from a spec such as "F1 Help|Enter Open|Alt-X Exit", drawn
 * by TK as DS 0.2's ui_keys drew it. */
static void ui_keys(const char *spec)
{
    static TK_KeyItem items[16];
    static char texts[16][32];
    static TK_App rows_app;
    int n = 0;
    const char *s = spec;
    while (*s && n < 15) {
        const char *end = strchr(s, '|');
        int len = end ? (int)(end - s) : (int)strlen(s);
        snprintf(texts[n], sizeof texts[n], "%.*s", len, s);
        items[n].text = texts[n];
        items[n].key = 0;
        items[n].shown = NULL;
        n++;
        s += end ? len + 1 : len;
    }
    items[n].text = NULL;
    rows_app.keys = items;
    tk_done();
    tk_init(&rows_app);
    tk_paint();
}
static int screen_has(int r, const char *s) { return t_has(r, s); }
static int screen_find(const char *s) { return t_find(s); }
static int col_of(int r, const char *s) { return t_col(r, s); }
static int char_at(int r, int c) { return t_char(r, c); }
static int attr_at(int r, int c) { return t_attr(r, c); }
static int snap_has(const char *s) { return t_snap_has(s); }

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
    CHECK(tk_rows == 25 && tk_cols == 80, "DS uses the 80x25 screen it was given");
    CHECK(t_shows >= 1, "the frame is shown before the first key");
    CHECK(screen_has(0, " File  Edit  Go  View  Help"), "row 0 is the menu bar");
    CHECK(char_at(0, 1) == 0xF0, "the menu bar starts with the system mark");
    c = col_of(0, "File");
    CHECK(c > 0 && attr_at(0, c) == tk_attr[TK_A_MENUHOT] && attr_at(0, c + 1) == tk_attr[TK_A_MENU],
          "a menu's hot letter has its own colour");
    CHECK(screen_has(24, "F1 Help"), "the last row holds the keys, F1 Help first");
    c = col_of(24, "F1 Help");
    CHECK(c >= 0 && attr_at(24, c) == tk_attr[TK_A_STATUSKEY] && attr_at(24, c + 3) == tk_attr[TK_A_STATUS],
          "a key is drawn in the key colour, what it does in the row's");
    CHECK(screen_has(24, "Alt+X Exit"), "the key row says how to leave");
    CHECK(attr_at(23, 0) == tk_attr[TK_A_STATUS], "the row above it is the status row");
    blank = 1;
    for (r = 1; r < 23; r++)
        for (c = 0; c < 80; c++)
            if (attr_at(r, c) == tk_attr[TK_A_MENU] || attr_at(r, c) == tk_attr[TK_A_STATUS])
                blank = 0;
    CHECK(blank && char_at(1, 0) == TK_CH_TL && char_at(22, 79) == TK_CH_BR,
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
    ui_keys("F1 Help|Enter Open|Alt-X Exit");
    tk_status("MAIN.C", "3 folders, 12 files");
    tk_show(0, 0, 0);
    CHECK(col_of(23, "MAIN.C") == 1, "the status row's left text starts at column 1");
    c = col_of(23, "3 folders, 12 files");
    CHECK(c >= 0 && c + (int)strlen("3 folders, 12 files") == 79, "...its right text ends one column from the edge");
    CHECK(screen_has(24, "F1 Help") && screen_has(24, "Enter Open") && screen_has(24, "Alt-X Exit"),
          "each key in the spec is on the key row");
    c = col_of(24, "Enter Open");
    CHECK(c > 0 && attr_at(24, c) == tk_attr[TK_A_STATUSKEY] && attr_at(24, c + 4) == tk_attr[TK_A_STATUSKEY]
          && attr_at(24, c + 6) == tk_attr[TK_A_STATUS], "...the key in the key colour, up to the space");

    ui_keys("F1 Help|F2 Drives|F3 View|F4 Edit|F5 Copy|F6 Rename|F7 New folder|F8 Delete|F9 Build|F10 Menu|Alt-X Exit");
    tk_show(0, 0, 0);
    CHECK(char_at(24, 79) == ' ' && !screen_has(24, "Alt-X") && screen_has(24, "F1 Help"),
          "keys that don't fit are left out whole, not cut");
    tk_status("a left text far too long to fit beside the right text on one row of eighty columns", "right side");
    tk_show(0, 0, 0);
    CHECK(screen_has(23, "right side") && char_at(23, 79) == ' ', "a long left text never covers the right one");
    {
        char wide[100];
        memset(wide, 'R', 90);
        wide[78] = 0;
        tk_status("LEFT", wide);
        tk_show(0, 0, 0);
        CHECK(!screen_has(23, "LEFT") && col_of(23, wide) == 1, "a right text of 78 characters: the left one gives way");
        wide[78] = 'R';
        wide[90] = 0;
        tk_status("LEFT", wide);
        tk_show(0, 0, 0);
        CHECK(!screen_has(23, "LEFT") && char_at(23, 1) == 'R' && char_at(23, 78) == 'R' && char_at(23, 79) == ' ',
              "...and one longer than the row is cut, from column 1");
    }
}

static void test_message(void)
{
    int r, n;
    puts("The message box");
    reset();
    ui_open();
    keys("<Enter>");
    n = tk_message("About", "DOSDev Shell 0.1");
    CHECK(n == 0, "Enter closes the message, answering 0");
    r = screen_find("DOSDev Shell 0.1");
    CHECK(r > 0 && r < 23, "the text is in the middle of the screen");
    CHECK(screen_has(r - 2, " About "), "...the title above it, on the frame");
    CHECK(screen_find(" OK ") > r, "...and an OK button below it");
    CHECK(screen_has(0, " File  Edit  Go  View  Help"), "DS is drawn beneath it");

    reset();
    keys("<Esc>");
    CHECK(tk_message("Note", "Esc") == -1, "Esc closes it, answering -1");
    reset();
    mouse_ev(TK_PRESS, 1, 1);
    keys("x<Enter>");
    CHECK(tk_message("Note", "Other keys and presses outside do nothing") == 0 && t_kpos == t_nkeys,
          "other keys and presses outside it leave it open");

    reset();
    keys("");
    tk_message("Long", "This message is long enough that it has to be wrapped onto more than one line of the box, at the spaces between its words.");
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
    make_text("D/TEXTS/RO.DAT", "kept\n", 0, 0);
    {                                  /* a zero byte: not text (DS 0.4.1 reads an unknown kind) */
        FILE *f = fopen(at("D/TEXTS/RO.DAT"), "ab");
        struct utimbuf u;
        if (f) {
            fputc(0, f);
            fclose(f);
        }
        u.actime = u.modtime = (time_t)t_thisyear;
        utime(at("D/TEXTS/RO.DAT"), &u);
    }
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
    snprintf(t_root, sizeof t_root, "%s", root);
}

/* Start DS in a folder of the tree (DS starts in the current folder). */
static int start(const char *script);

/* start_in, and DS's exit status. */
static int start_in_st(const char *rel, const char *script)
{
    if (chdir(at(rel))) {
        perror(at(rel));
        exit(2);
    }
    return start(script);
}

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
        if (attr_at(r, MID_NAME) == tk_attr[TK_A_LISTSEL])
            return r;
    for (r = 2; r < 22; r++)           /* the preview has the focus: the marker alone */
        if (char_at(r, 17) == 0x10)
            return r;
    return -1;
}

/* Is the middle column's highlight bar lit (the list has the focus)? */
static int bar_lit(void)
{
    int r;
    for (r = 2; r < 22; r++)
        if (attr_at(r, MID_NAME) == tk_attr[TK_A_LISTSEL])
            return 1;
    return 0;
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
    TK_Entry *e = NULL;
    char s[TK_PATH], letters[27];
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
        if (!strcmp(e[i].name, "LIBS") && e[i].attr != TK_FA_DIR)
            ok = 0;
        if (!strcmp(e[i].name, "OLD.TXT") && e[i].mtime != t_lastyear)
            ok = 0;
    }
    CHECK(ok, "...with each entry's size, time and attributes");
    free(e);
    st = fs_read("D:\\PROJ", &e, &n, 1);
    CHECK(st == 0 && n == 12 && !strcmp(e[4].name, ".hidden") && e[4].attr == TK_FA_HIDDEN,
          "hidden entries (a name starting with a dot) only when asked for");
    free(e);
    e = (TK_Entry *)1;
    st = fs_read("D:\\NOPE", &e, &n, 0);
    CHECK(st == -1 && e == NULL && n == 0, "a folder that isn't there: -1, and no entries");
    e = (TK_Entry *)1;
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
    /* the middle column has the focus at first: its frame is double */
    CHECK(char_at(1, 0) == TK_CH_TL && char_at(1, 15) == TK_CH_TR && char_at(1, 16) == TK_CH_TLL && char_at(1, 46) == TK_CH_TRR
          && char_at(1, 47) == TK_CH_TL && char_at(1, 79) == TK_CH_TR && char_at(22, 46) == TK_CH_BRR,
          "on 80 columns the columns are 16, 31 and 33 wide, down to the status row");
    CHECK(col_of(1, " D:\\ ") == 1, "the left column's title is the folder above");
    r = -1;
    for (c = 2; c < 22; c++)
        if (!strcmp(cells(c, LEFT_NAME, 11), "PROJ"))
            r = c;
    CHECK(r > 0 && char_at(r, 1) == 0x10 && attr_at(r, LEFT_NAME) == tk_attr[TK_A_SELECT],
          "...it lists that folder, marking the folder you are in");
    CHECK(r > 0 && !strcmp(cells(r - 1, LEFT_NAME, 11), "BIG"), "...in its sorted place");
    CHECK(sel_row() == 2 && !strcmp(sel_name(), "A_VERY_LONG_"), "the first entry is selected; a long name is cut to the column");
    CHECK(col_of(1, " A_VERY_LONG_FOLDER_NAME ") == 48, "the right column's title is the selected name");
    CHECK(char_at(2, 17) == 0x10 && attr_at(2, 45) == tk_attr[TK_A_LISTSEL], "the highlight bar spans the row, with a marker");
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
          "for a file the status row gives its kind, its size in bytes with tk_commas, and what Enter does");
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
    CHECK(!strcmp(cells(1, 17, 29), " ...R_NAME\\ANOTHER_LONG_NAME") && char_at(1, 45) == ' ' && char_at(1, 46) == TK_CH_TRR,
          "a title longer than its frame is cut from the left, starting with ...");
    CHECK(!strcmp(cells(1, 1, 13), " ...LDER_NAME") && char_at(1, 14) == ' ' && char_at(1, 15) == TK_CH_TR,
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
    CHECK(!strcmp(sel_name(), "F0000.TXT") && char_at(2, 46) == CH_UP && char_at(21, 46) == CH_DOWN && char_at(3, 46) == 0xDB,
          "it opens at the top, the scroll bar's thumb at the top");
    CHECK(screen_has(23, "0 folders, 5000 files"), "...and counts its files");
    reset();
    start_in("D/BIG", "<End><Alt-X>");
    CHECK(!strcmp(sel_name(), "F4999.TXT") && sel_row() == 21, "End selects the last name, on the last row");
    CHECK(char_at(20, 46) == 0xDB && char_at(3, 46) == ' ', "...and the thumb is at the bottom");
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
    reset();
    start_in("E", "<Alt-X>");
    strcpy(t_dir_fail, "E:\\");
    t_snapped = 0;
    panel_reread();
    t_dir_fail[0] = 0;
    t_nkeys = t_kpos = t_extra = 0;
    CHECK(snap_has("E:\\ can't be read.") && !strcmp(mid.dir, "E:\\"),
          "...and when nothing at all can be read, not even the root: it says so, and keeps what it showed");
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
        { "D:\\PROJ", "shape.cxx", 0, K_SOURCE, "C++ source", "Enter opens it in DE" },
        { "D:\\PROJ", "SHAPE.CC", 0, K_SOURCE, "C++ source", "Enter opens it in DE" },
        { "D:\\PROJ", "shape.hh", 0, K_SOURCE, "C++ header", "Enter opens it in DE" },
        { "D:\\PROJ", "SHAPE.HXX", 0, K_SOURCE, "C++ header", "Enter opens it in DE" },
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
        { "D:\\PROJ", "a. c", 0, K_OTHER, "File", "" },     /* an extension with a space is none of DS's */
        { "D:\\PROJ", "x.C H", 0, K_OTHER, "File", "" },
        { "D:\\PROJ", "LIBS", TK_FA_DIR, K_FOLDER, "Folder", "Enter goes in" },
        { "D:\\PROJ", "src.c", TK_FA_DIR, K_FOLDER, "Folder", "Enter goes in" },
        { "D:\\", "WIRE", TK_FA_DIR, K_PROJECT, "DOSDev project", "Enter goes in" },
        { "", "C:", TK_FA_DIR, K_DRIVE, "Drive", "Enter goes in" },
    };
    /* one for each kind: a kind added to KIND.C fails the check below until it is added here */
    static const int enter[] = { E_ENTER, E_ENTER, E_EDIT, E_EDIT, E_RUN, E_ASK, E_SHOW, E_ENTER };
    int i, ok;
    char what[200];
    puts("What a file is");
    reset();
    CHECK(sizeof enter / sizeof enter[0] == K_COUNT, "the test knows what Enter does for every kind (K_COUNT of them)");
    for (i = 0; i < (int)(sizeof v / sizeof v[0]); i++) {
        TK_Entry e;
        int k;
        memset(&e, 0, sizeof e);
        snprintf(e.name, sizeof e.name, "%s", v[i].name);
        e.attr = (unsigned char)v[i].attr;
        k = kind_of(v[i].dir, &e);
        snprintf(what, sizeof what, "%s: \"%s\", \"%s\"", v[i].name, v[i].kname, v[i].enter);
        CHECK(k == v[i].kind && !strcmp(kind_name(k, e.name), v[i].kname) && !strcmp(kind_enter_text(k), v[i].enter), what);
    }
    for (i = 0, ok = 1; i < K_COUNT && i < (int)(sizeof enter / sizeof enter[0]); i++)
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
    CHECK(attr_at(2, PV_COL) == tk_attr[TK_A_COMMENT] && attr_at(2, PV_COL + 10) == tk_attr[TK_A_COMMENT],
          "...its comment in the comment colour");
    CHECK(!strcmp(pv_row(3), " * The second line of the com"), "...then the lines after it, cut to the column");
    CHECK(attr_at(3, PV_COL + 3) == tk_attr[TK_A_COMMENT], "...a comment's next line is still a comment");
    CHECK(!strcmp(pv_row(5), "int main(void)") && attr_at(5, PV_COL) == tk_attr[TK_A_TYPE] && attr_at(5, PV_COL + 4) == tk_attr[TK_A_TEXT],
          "...and after the comment ends, a type in the type colour");
    CHECK(!strcmp(pv_row(7), "    return 0;") && attr_at(7, PV_COL + 4) == tk_attr[TK_A_KEYWORD], "...a tab is 4 spaces");
    CHECK(char_at(3, 78) == ' ' && attr_at(3, 79) == tk_attr[TK_A_SCROLL],
          "...and a long line stops before the column's edge (here its scroll bar: MAIN.C is longer than the column)");

    reset();
    start_in("D/TEXTS", "t<Esc><Alt-X>");
    CHECK(!strcmp(sel_name(), "TAB.TXT") && !strcmp(pv_row(2), "    indented") && !strcmp(pv_row(3), "not"),
          "a tab at the start of a line expands to 4 spaces");
    for (c = PV_COL, r = 1; c < PV_COL + 4; c++)
        if (char_at(2, c) != ' ' || attr_at(2, c) != tk_attr[TK_A_TEXT])
            r = 0;
    CHECK(r && attr_at(2, PV_COL + 4) == tk_attr[TK_A_TEXT], "...drawn as blanks; plain text keeps the text colour");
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
    /* F0000.TXT is read again, as each start reads the lists again
     * (panel_gen), and so are the four folders on the left, and BIG and
     * D:\; then F0001.TXT to F0030.TXT once each */
    CHECK(!strcmp(sel_name(), "F0030.TXT") && t_file_reads == 31 && t_file_opens == 4 + 2 + 31,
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
    t_file_bytes = 0;
    start_in("D/PROJ", "da<Esc><Alt-X>");
    t = (time_t)t_thisyear;
    tm = localtime(&t);
    strftime(s, sizeof s, "%Y-%m-%d %H:%M", tm);
    CHECK(!strcmp(sel_name(), "DATA.BIN") && !strcmp(pv_row(2), "File") && !strcmp(pv_row(3), "3,145,728 bytes"),
          "a file of no known kind: its kind and its size in bytes");
    CHECK(!strcmp(pv_row(4), s), "...its date and time");
    CHECK(!strcmp(pv_row(5), "") && t_file_reads == 1 && t_file_bytes <= 512,
          "...no attributes when it has none; and only its first 512 bytes are read, to see it isn't text");
    reset();
    start_in("D/TEXTS", "ro<Esc><Alt-X>");
    CHECK(!strcmp(sel_name(), "RO.DAT") && !strcmp(pv_row(5), "read-only"), "attributes in words: read-only");
    {
        char w[64];
        attr_words(TK_FA_RDONLY | TK_FA_HIDDEN | TK_FA_SYSTEM, "a system file", w, sizeof w);
        CHECK(!strcmp(w, "read-only, hidden and a system file"), "...all three: \"read-only, hidden and a system file\"");
        attr_words(TK_FA_HIDDEN | TK_FA_SYSTEM | TK_FA_DIR, "system", w, sizeof w);
        CHECK(!strcmp(w, "hidden and system"), "...two: \"hidden and system\"; TK_FA_DIR isn't one of them");
        attr_words(TK_FA_DIR, "system", w, sizeof w);
        CHECK(!w[0], "...none: empty");
    }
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
    {
        /* On FAT a folder's date doesn't change when a file is added in
         * it, so reading the list again must read the preview again too. */
        struct stat st;
        struct utimbuf u;
        stat(at("D/PROJ/EMPTY"), &st);
        make_text("D/PROJ/EMPTY/NEW.TXT", "new", 0, 0);
        u.actime = u.modtime = st.st_mtime;
        utime(at("D/PROJ/EMPTY"), &u);
        panel_reread();
        ds_paint();
        tk_show(0, 0, 0);
        CHECK(!strcmp(sel_name(), "EMPTY") && !strcmp(pv_row(2), "  NEW.TXT"),
              "...a file added in it, the folder's date the same: read again, the preview shows it");
        unlink(at("D/PROJ/EMPTY/NEW.TXT"));
        utime(at("D/PROJ/EMPTY"), &u);
    }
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
    CHECK(!strcmp(pv_row(2), "DOSDev project") && attr_at(2, PV_COL) == tk_attr[TK_A_KEYWORD], "a project's preview says it is one");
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

extern int t_lines_ok;                 /* HOSTPLAT.C: can the display's lines be set? */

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
    ui_open();
    keys("e");
    CHECK(tk_ask("Batch file", "Run it?", "~R~un|~E~dit|Cancel", 0) == 1, "a button's hot letter chooses it");
    keys("<Right><Right>\n");
    CHECK(tk_ask("Batch file", "Run it?", "~R~un|~E~dit|Cancel", 0) == 2, "Right moves to the next button; Enter takes it");
    keys("<Esc>");
    CHECK(tk_ask("Batch file", "Run it?", "~R~un|~E~dit|Cancel", 0) == -1, "Esc answers -1");
    keys("");
    tk_ask("Wide", "Three wide buttons.", "~A~lpha button one|~B~ravo button two|~C~harlie button three", 0);
    r = screen_find(" Alpha button one ");
    a = r > 0 ? col_of(r, " Alpha button one ") : -1;
    b = r > 0 ? col_of(r, " Charlie button three ") : -1;
    left_edge = right_edge = -1;
    for (i = 0, n = 0; r > 0 && i < 80; i++)
        if (char_at(r, i) == TK_CH_VV) {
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
    t_lines_ok = 0;                    /* a display whose lines DS can't set */
    start_in("D/RUNS", "main.e\n<Alt-X>");
    /* DS 0.3: TK puts back the size it had before the program, whatever the
     * program left (DS 0.2 drew on the program's 50 rows where it couldn't
     * set lines); then DS draws on all of its rows. */
    CHECK(tk_rows == 25 && screen_has(24, "F1 Help") && screen_has(23, "folders,") && char_at(22, 16) == TK_CH_BLL,
          "a program that leaves 50 rows: TK puts back DS's size, and DS draws on all of its rows");
    t_lines_ok = 1;
    t_rows = 25;
    run_reset();
    t_run_hook = hook_50_rows;
    start_in("D/RUNS", "main.e\n<Alt-X>");
    CHECK(tk_rows == 25 && t_rows == 25 && screen_has(24, "F1 Help"),
          "...where DS can set them, it puts back its own 25 (as DS.INI says), not the program's 50");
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
/* TK gives DOS its own size back when DS ends (DS 0.2 left its own):
 * the checks of the last screen DS drew read it at DS's size. */
static void last_screen(void)
{
    t_rows = tk_rows;
    t_cols = tk_cols;
}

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
    CHECK(snap_has(" Screen size... ") && snap_has(" Icons ") && snap_has(" Hidden files ") && snap_has(" Read the folder again "),
          "Alt+V opens View, with its four items");
    CHECK(snap_has("Ctrl+R"), "...each with its key at the right");
    CHECK(screen_has(1, " D:\\PROJ "), "Esc closes it, and DS is as it was");
    CHECK(command_of("<Alt-F><End>\n") == C_EXIT && command_of("<Alt-F><Down><End><Home>\n") == C_OPEN,
          "in a menu, End lights the last item and Home the first");
    CHECK(command_of("<Alt-F><Up>\n") == C_EXIT && command_of("<Alt-F><End><Down>\n") == C_OPEN
          && command_of("<Alt-F><Down><Down><Down><Down><Down><Down>\n") == C_NEWDIR,
          "...Up from the first goes round to the last, Down from the last to the first, and Down passes over a line");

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
    CHECK(c > 0 && attr_at(0, c) != tk_attr[TK_A_MENU] && attr_at(0, c) != tk_attr[TK_A_MENUHOT] && !snap_has("Build project"),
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
        { "<Alt-V>s", C_SIZE }, { "<Alt-V>i", C_ICONS }, { "<Alt-V>h", C_HIDDEN }, { "<Alt-V>r", C_REREAD },
        { "<Alt-H>m", C_MANUAL }, { "<Alt-H>k", C_KEYS },
        { "<F10><Left><Enter>a", C_ABOUT }, { "<F10><Left><Enter>d", C_SHELL },
        { "<F10><Enter><Up><Enter>", C_EXIT }, { "<F10><Right><Right><Enter><Enter>", C_UP },
        { "<Alt-G><Down><Down><Enter>", C_DRIVE + 3 }, { "<Alt-H><End><Enter>", C_LEARNER }, { "<Alt-H>l", C_LEARNER }, { "<Alt-L>", C_LEARNER },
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
    CHECK(snap_has(" About DS ") && snap_has("DOSDev Shell 0.6.0") && snap_has("GNU General Public License"),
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
    ui_open();
    strcpy(b, "D:\\OLD");
    keys("new\n");
    CHECK(tk_input("Go", "Folder:", b, sizeof b) == 0 && !strcmp(b, "new"), "the first character typed replaces what was shown; Enter: 0");
    strcpy(b, "D:\\OLD");
    keys("<End>X<Left><Left><Bksp>\n");
    CHECK(tk_input("Go", "Folder:", b, sizeof b) == 0 && !strcmp(b, "D:\\ODX"), "...after a key that moves, typing edits it");
    strcpy(b, "abc");
    keys("<Esc>");
    CHECK(tk_input("Go", "Folder:", b, sizeof b) == -1, "Esc: -1");
    strcpy(b, "");
    keys("0123456789012345678901234\n");
    CHECK(tk_input("Go", "Folder:", b, sizeof b) == 0 && strlen(b) == sizeof b - 1, "it holds no more than max - 1 characters");
    strcpy(b, "here");
    keys("");
    tk_input("Go to", "Type a folder:", b, sizeof b);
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
    a = tk_mouse_press(5, 5);
    b = tk_mouse_press(5, 5);
    c = tk_mouse_press(5, 5);
    t_ms += 500;
    d = tk_mouse_press(5, 5);
    e = tk_mouse_press(5, 6);
    CHECK(a == TK_PRESS && b == TK_DOUBLE, "a second press on the same cell soon after is a double press");
    CHECK(c == TK_PRESS, "...a third is a single press again");
    CHECK(d == TK_PRESS, "...one 400 ms or more after is single");
    CHECK(e == TK_PRESS, "...and so is one on another cell");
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
    mouse_ev(TK_PRESS, r, 25);
    mouse_ev(TK_RELEASE, r, 25);
    start_in("D/PROJ", "<Alt-X>");
    CHECK(!strcmp(sel_name(), "GFX.C") && screen_has(1, " D:\\PROJ "), "a press on GFX.C's row selects it");
    reset();
    mouse_ev(TK_PRESS, 4, 25);
    mouse_ev(TK_PRESS, 4, 25);
    start_in("D/PROJ", "<Alt-X>");
    CHECK(screen_has(1, " D:\\PROJ\\LIBS "), "a double press on a folder goes in");
    reset();
    mouse_ev(TK_PRESS, 4, 25);
    wait_ms(600);
    mouse_ev(TK_PRESS, 4, 25);
    start_in("D/PROJ", "<Alt-X>");
    CHECK(screen_has(1, " D:\\PROJ ") && !strcmp(sel_name(), "LIBS"), "...two presses far apart only select it");
    run_reset();
    start_in("D/RUNS", "<Alt-X>");
    r = mid_row("MAIN.C");
    run_reset();
    wait_ms(1000);                         /* not a double press with the last script's press */
    mouse_ev(TK_PRESS, r, 25);
    mouse_ev(TK_PRESS, r, 25);
    start_in("D/RUNS", "<Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "DE MAIN.C", 0, "D:\\RUNS"), "a double press on a file opens it, as Enter");
    reset();
    mouse_ev(TK_PRESS, 20, 25);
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
    mouse_ev(TK_PRESS, 21, 46);
    start_in("D/BIG", "<Alt-X>");
    CHECK(!strcmp(sel_name(), "F0020.TXT"), "a press on the scroll bar's down arrow is PgDn");
    reset();
    keys("<End>");
    mouse_ev(TK_PRESS, 2, 46);
    start_in("D/BIG", "<Alt-X>");
    CHECK(!strcmp(sel_name(), "F4979.TXT"), "...on its up arrow, PgUp");
    reset();
    mouse_ev(TK_PRESS, 20, 46);
    start_in("D/BIG", "<Alt-X>");
    CHECK(!strcmp(sel_name(), "F4999.TXT"), "...on the track's last cell, the end");
    reset();
    keys("<End>");
    mouse_ev(TK_PRESS, 3, 46);
    start_in("D/BIG", "<Alt-X>");
    CHECK(!strcmp(sel_name(), "F0000.TXT"), "...on its first, the start");
    reset();
    mouse_ev(TK_PRESS, 11, 46);
    mouse_ev(TK_DRAG, 12, 46);
    start_in("D/BIG", "<Alt-X>");
    i = atoi(sel_name() + 1);
    CHECK(i > 2300 && i < 2800, "...between, a place in proportion, and dragging on it jumps there");

    reset();
    start_in("D/PROJ/LIBS", "<Alt-X>");
    for (r = 2, i = -1; r < 22; r++)
        if (!strcmp(cells(r, LEFT_NAME, 11), "EMPTY"))
            i = r;
    reset();
    mouse_ev(TK_PRESS, i, 6);
    start_in("D/PROJ/LIBS", "<Alt-X>");
    CHECK(i > 0 && screen_has(1, " D:\\PROJ ") && !strcmp(sel_name(), "EMPTY"),
          "a press in the left column goes up, with that entry selected");
    reset();
    keys("<Bksp>");
    mouse_ev(TK_PRESS, 2, 6);
    start_in("D/PROJ", "<Alt-X>");
    CHECK(col_of(1, " C:\\ ") == 17, "...at a root, a press on a drive goes to it");
    reset();
    mouse_ev(TK_PRESS, 5, 60);
    start_in("D/PROJ", "<Alt-X>");
    CHECK(screen_has(1, " D:\\PROJ ") && !strcmp(sel_name(), "A_VERY_LONG_"), "a press in the right column does nothing");

    reset();
    start_in("D/PROJ", "<Alt-X>");
    i = col_of(0, "Go");
    reset();
    mouse_ev(TK_PRESS, 0, i);
    mouse_ev(TK_RELEASE, 0, i);
    keys("<Snap>");
    mouse_ev(TK_PRESS, 2, i + 2);
    mouse_ev(TK_RELEASE, 2, i + 2);
    start_in("D/PROJ", "<Alt-X>");
    CHECK(snap_has("Go to a folder by name") && col_of(1, " D:\\ ") == 17,
          "a press on Go in the bar opens it; a press and release on Up goes up");
    reset();
    mouse_ev(TK_PRESS, 0, i);
    mouse_ev(TK_RELEASE, 0, i);
    mouse_ev(TK_PRESS, 0, i);
    mouse_ev(TK_RELEASE, 0, i);
    start_in("D/PROJ", "<Snap><Esc><Alt-X>");
    CHECK(snap_has("Go to a folder by name"), "a double press on Go opens it once: the second press doesn't close it");
    reset();
    keys("<F2>");
    mouse_ev(TK_PRESS, 4, 22);              /* the list's second row, D:, then again: over LIBS once the list is gone */
    mouse_ev(TK_PRESS, 4, 22);
    start_in("D/PROJ", "<Alt-X>");
    CHECK(screen_has(1, " D:\\PROJ ") && !strcmp(sel_name(), "LIBS"),
          "a double press on a drive in the F2 list goes to it; the second press selects the row under it, and opens nothing");
    reset();
    start_in("D/PROJ", "<Alt-X>");
    i = col_of(24, "F1 Help");
    reset();
    mouse_ev(TK_PRESS, 24, i + 1);
    start_in("D/PROJ", "<Snap><Esc><Alt-X>");
    CHECK(snap_has(MANUAL[0]), "a press on F1 Help in the key row opens the manual");
    reset();
    start_in("D/PROJ", "<Alt-X>");
    i = col_of(24, "Alt+X Exit");
    run_reset();
    mouse_ev(TK_PRESS, 24, i + 2);
    start_in("D/RUNS", "");
    CHECK(t_extra == 0 && !strcmp(t_chdir_last, "D:\\RUNS"), "...and on Alt+X Exit, DS ends");
    reset();
    keys("<F2>");
    mouse_ev(TK_PRESS, 5, 22);              /* the list's third row: E: */
    start_in("D/PROJ", "<Alt-X>");
    CHECK(col_of(1, " E:\\ ") == 17, "a press on a drive in the F2 list goes to it");
}

/* ---- DS 0.2: scrolling the preview ---------------------------------------------- */
/* A folder made for these tests, and removed after them:
 *   D/SCROLL/MANY/     E00.TXT ... E49.TXT
 *   D/SCROLL/PRJ/      a project ("Scroll test"): P00.TXT ... P39.TXT, project.ini
 *   D/SCROLL/BIG.TXT   2,000 lines of 41 bytes, so longer than 64 KB
 *   D/SCROLL/LONG.C    100 lines; lines 30 to 33 are one comment
 *   D/SCROLL/SHORT.TXT 3 lines
 *   D/SCROLL/TOOL.EXE  a program: its facts only
 * In the middle column: MANY on row 2, PRJ 3, BIG.TXT 4, LONG.C 5,
 * SHORT.TXT 6, TOOL.EXE 7. The preview's scroll bar is column 79: its
 * arrows on rows 2 and 21, its track between. */
static void make_scroll(void)
{
    char name[64], s[64];
    FILE *f;
    int i;
    mkdir(at("D/SCROLL"), 0755);
    mkdir(at("D/SCROLL/MANY"), 0755);
    mkdir(at("D/SCROLL/PRJ"), 0755);
    for (i = 0; i < 50; i++) {
        snprintf(name, sizeof name, "D/SCROLL/MANY/E%02d.TXT", i);
        make_file(name, 0, 0);
    }
    for (i = 0; i < 40; i++) {
        snprintf(name, sizeof name, "D/SCROLL/PRJ/P%02d.TXT", i);
        make_file(name, 0, 0);
    }
    make_text("D/SCROLL/PRJ/project.ini", "[project]\nname = Scroll test\n", 0, 0);
    f = fopen(at("D/SCROLL/BIG.TXT"), "wb");
    for (i = 1; f && i <= 2000; i++)
        fprintf(f, "line %04d %-30s\n", i, "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxx");
    if (f)
        fclose(f);
    f = fopen(at("D/SCROLL/LONG.C"), "wb");
    for (i = 1; f && i <= 100; i++) {
        if (i == 1) fputs("/* LONG.C */\n", f);
        else if (i == 30) fputs("/* a comment\n", f);
        else if (i == 31) fputs(" still the comment\n", f);
        else if (i == 32) fputs(" and still\n", f);
        else if (i == 33) fputs(" */ int after;\n", f);
        else {
            snprintf(s, sizeof s, "int v%03d;\n", i);
            fputs(s, f);
        }
    }
    if (f)
        fclose(f);
    make_text("D/SCROLL/SHORT.TXT", "one\ntwo\nthree\n", 0, 0);
    make_file("D/SCROLL/TOOL.EXE", 1000, 0);
}

#define PV_BAR 79

/* Before Read the folder again: LONG.C made 50 lines long. */
static int hook_shorten(int cmd)
{
    if (cmd == C_REREAD) {
        FILE *f = fopen(at("D/SCROLL/LONG.C"), "wb");
        int i;
        for (i = 1; f && i <= 50; i++)
            fprintf(f, "int w%03d;\n", i);
        if (f)
            fclose(f);
    }
    return 0;
}

/* The frames' colours on row 1: is the middle column's the active one
 * (and the right one's not), or the right one's? */
/* The column with the focus has a double frame, in its own colour; the
 * others single, in the frames' colour. While the preview has it, the
 * list's current row has its marker but not the lit bar. */
static int list_active(void)
{
    return char_at(1, 16) == TK_CH_TLL && char_at(12, 16) == TK_CH_VV && char_at(22, 46) == TK_CH_BRR
           && attr_at(1, 16) != tk_attr[TK_A_FRAME] && attr_at(22, 46) == attr_at(1, 16)
           && char_at(1, 47) == TK_CH_TL && char_at(12, 47) == TK_CH_V && attr_at(1, 47) == tk_attr[TK_A_FRAME]
           && char_at(1, 0) == TK_CH_TL && attr_at(1, 0) == tk_attr[TK_A_FRAME] && bar_lit();
}

static int preview_active(void)
{
    return char_at(1, 47) == TK_CH_TLL && char_at(12, 47) == TK_CH_VV && char_at(22, 79) == TK_CH_BRR
           && attr_at(1, 47) != tk_attr[TK_A_FRAME] && attr_at(12, 47) == attr_at(1, 47)
           && char_at(1, 16) == TK_CH_TL && char_at(12, 16) == TK_CH_V && attr_at(1, 16) == tk_attr[TK_A_FRAME]
           && char_at(1, 0) == TK_CH_TL && attr_at(1, 0) == tk_attr[TK_A_FRAME] && !bar_lit() && sel_row() > 0;
}

static void test_preview_scroll(void)
{
    char script[400];
    int i, reads, thumb, r;
    long bytes;
    puts("Scrolling the preview");
    make_scroll();

    reset();
    start_in("D/SCROLL", "lo<Alt-X>");
    CHECK(!strcmp(sel_name(), "LONG.C") && !strcmp(pv_row(2), "/* LONG.C */") && !strcmp(pv_row(21), "int v020;"),
          "a long source file: its first lines, as many as fit");
    CHECK(list_active(), "the file list has the focus: its frame is in the active colour, the others not");
    CHECK(char_at(2, PV_BAR) == CH_UP && char_at(21, PV_BAR) == CH_DOWN && char_at(3, PV_BAR) == 0xDB
          && attr_at(3, PV_BAR) == tk_attr[TK_A_SCROLL], "...and the preview has a scroll bar, its thumb at the top");
    CHECK(screen_has(24, "Tab Preview"), "...and the key row offers Tab");

    reset();
    start_in("D/SCROLL", "lo<Tab><Alt-X>");
    CHECK(preview_active() && !strcmp(sel_name(), "LONG.C"), "Tab gives the preview the focus: its frame is the active one");
    CHECK(screen_has(24, "Tab List") && !screen_has(24, "Tab Preview"), "...and the key row says Tab goes back");
    reset();
    start_in("D/SCROLL", "lo<Tab><Down><Alt-X>");
    CHECK(!strcmp(pv_row(2), "int v002;") && !strcmp(pv_row(21), "int v021;") && !strcmp(sel_name(), "LONG.C"),
          "Down scrolls the preview a line; the selection stays");
    reset();
    start_in("D/SCROLL", "lo<Tab><Down><Down><Up><Alt-X>");
    CHECK(!strcmp(pv_row(2), "int v002;"), "...Up scrolls back");
    reset();
    start_in("D/SCROLL", "lo<Tab><Up><Alt-X>");
    CHECK(!strcmp(pv_row(2), "/* LONG.C */"), "...not past the top");
    reset();
    start_in("D/SCROLL", "lo<Tab><PgDn><Alt-X>");
    CHECK(!strcmp(pv_row(2), "int v020;"), "PgDn scrolls a screen, less one line");
    reset();
    start_in("D/SCROLL", "lo<Tab><PgDn><PgDn><PgUp><Alt-X>");
    CHECK(!strcmp(pv_row(2), "int v020;"), "...PgUp back");
    reset();
    start_in("D/SCROLL", "lo<Tab><End><Alt-X>");
    CHECK(!strcmp(pv_row(2), "int v081;") && !strcmp(pv_row(21), "int v100;"), "End shows the last lines");
    for (r = 3, thumb = 0; r < 21; r++)
        thumb += char_at(r, PV_BAR) != ' ';
    CHECK(char_at(20, PV_BAR) == 0xDB && thumb == 1, "...the thumb at the end of the track");
    reset();
    start_in("D/SCROLL", "lo<Tab><End><Down><Alt-X>");
    CHECK(!strcmp(pv_row(21), "int v100;"), "...and Down there does nothing");
    reset();
    start_in("D/SCROLL", "lo<Tab><End><Home><Alt-X>");
    CHECK(!strcmp(pv_row(2), "/* LONG.C */") && attr_at(2, PV_COL) == tk_attr[TK_A_COMMENT], "Home goes back to the first line");

    /* the colours when scrolled: line 31 is inside a comment that starts on line 30 */
    reset();
    strcpy(script, "lo<Tab>");
    for (i = 0; i < 30; i++)
        strcat(script, "<Down>");
    strcat(script, "<Alt-X>");
    start_in("D/SCROLL", script);
    CHECK(!strcmp(pv_row(2), " still the comment") && attr_at(2, PV_COL + 1) == tk_attr[TK_A_COMMENT],
          "scrolled into a comment, its lines are still in the comment colour");
    CHECK(!strcmp(pv_row(4), " */ int after;") && attr_at(4, PV_COL + 1) == tk_attr[TK_A_COMMENT]
          && attr_at(4, PV_COL + 4) == tk_attr[TK_A_TYPE], "...and after it ends, the code is coloured as code");
    reset();
    start_in("D/SCROLL", "lo<Tab><End><Home><PgDn><Alt-X>");
    CHECK(!strcmp(pv_row(12), "/* a comment") && attr_at(13, PV_COL + 1) == tk_attr[TK_A_COMMENT]
          && attr_at(2, PV_COL) == tk_attr[TK_A_TYPE], "...after End and Home too");

    /* the focus goes back */
    reset();
    start_in("D/SCROLL", "lo<Tab><Down><Tab><Down><Alt-X>");
    CHECK(list_active() && !strcmp(sel_name(), "SHORT.TXT"), "Tab again gives the focus back to the list");
    reset();
    start_in("D/SCROLL", "lo<Tab><Left><Down><Alt-X>");
    CHECK(list_active() && !strcmp(sel_name(), "SHORT.TXT") && screen_has(1, " D:\\SCROLL "), "...so does Left, without going up");
    reset();
    start_in("D/SCROLL", "lo<Tab><Esc><Down><Alt-X>");
    CHECK(list_active() && !strcmp(sel_name(), "SHORT.TXT"), "...and Esc");
    reset();
    start_in("D/SCROLL", "lo<Tab><Down><Down><Tab><Down><Up><Alt-X>");
    CHECK(!strcmp(sel_name(), "LONG.C") && !strcmp(pv_row(2), "/* LONG.C */"), "selecting another file and back: the preview is at its top again");

    /* other keys while the preview has the focus */
    reset();
    start_in("D/SCROLL", "lo<Tab>sh<Alt-X>");
    CHECK(!strcmp(sel_name(), "LONG.C") && !screen_has(23, "Find:") && preview_active(), "letters don't start a find");
    reset();
    start_in("D/SCROLL", "lo<Tab><Space><Bksp><Right><Alt-X>");
    CHECK(!strcmp(sel_name(), "LONG.C") && !screen_has(23, "marked") && screen_has(1, " D:\\SCROLL ") && preview_active(),
          "...nor do Space, Backspace and Right do anything");
    run_reset();
    start_in("D/SCROLL", "lo<Tab>\n<Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "DE LONG.C", 0, "D:\\SCROLL"), "Enter opens the selected file, as from the list");
    run_reset();
    start_in("D/SCROLL", "lo<Tab><Down><Down><F4><Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "DE LONG.C", 0, "D:\\SCROLL"), "...and F4");
    CHECK(preview_active() && !strcmp(pv_row(2), "int v003;"), "...and after DE, the preview keeps the focus and its place");
    reset();
    ncmds = 0;
    t_command_hook = record_command;
    start_in("D/SCROLL", "lo<Tab><F1><Alt-X>");
    t_command_hook = NULL;
    CHECK(ncmds >= 1 && cmds[0] == C_MANUAL, "...and F1 the manual");
    reset();
    start_in("D/SCROLL", "lo<Tab><Alt-F><Snap><Esc><Alt-X>");
    CHECK(snap_has("Build project"), "...and Alt+F the File menu");

    /* what doesn't scroll */
    reset();
    start_in("D/SCROLL", "to<Tab><Alt-X>");
    CHECK(!strcmp(sel_name(), "TOOL.EXE") && list_active() && col_of(23, "Program") == 1 && !screen_has(24, "Tab"),
          "a program's facts don't scroll: Tab does nothing, and the key row has no Tab");
    CHECK(char_at(3, PV_BAR) == TK_CH_V, "...and its preview has no scroll bar");
    reset();
    start_in("D/SCROLL", "to<Tab><Up><Alt-X>");
    CHECK(!strcmp(sel_name(), "SHORT.TXT"), "...so Up still moves the selection");
    reset();
    start_in("D/SCROLL", "sh<Tab><Alt-X>");
    CHECK(list_active() && !screen_has(24, "Tab") && char_at(3, PV_BAR) == TK_CH_V, "a text that fits doesn't scroll either");

    /* a folder and a project */
    reset();
    start_in("D/SCROLL", "<Alt-X>");
    CHECK(!strcmp(sel_name(), "MANY") && !strcmp(pv_row(20), "  E18.TXT") && !strcmp(pv_row(21), "and 31 more")
          && screen_has(24, "Tab Preview"), "a big folder's preview: as many as fit, how many more, and Tab offered");
    reset();
    start_in("D/SCROLL", "<Tab><PgDn><Alt-X>");
    CHECK(!strcmp(pv_row(2), "  E19.TXT") && !strcmp(pv_row(20), "  E37.TXT") && !strcmp(pv_row(21), "and 12 more"),
          "...scrolled a screen: the next entries, and how many are left");
    reset();
    start_in("D/SCROLL", "<Tab><End><Alt-X>");
    CHECK(!strcmp(pv_row(2), "  E30.TXT") && !strcmp(pv_row(21), "  E49.TXT"), "...at the end, the last entry on the last row");
    reset();
    start_in("D/SCROLL", "pr<Alt-X>");
    CHECK(!strcmp(sel_name(), "PRJ") && !strcmp(pv_row(2), "DOSDev project") && !strcmp(pv_row(3), "Name      Scroll test")
          && !strcmp(pv_row(5), "  P00.TXT"), "a project's preview: its facts, then its entries");
    reset();
    start_in("D/SCROLL", "pr<Tab><Down><Down><Down><Alt-X>");
    CHECK(!strcmp(pv_row(2), "  P00.TXT") && pv_find("DOSDev project") < 0, "...the facts scroll away with the list");
    reset();
    start_in("D/SCROLL", "pr<Tab><End><Alt-X>");
    CHECK(!strcmp(pv_row(20), "  P39.TXT") && !strcmp(pv_row(21), "  project.ini"), "...to its last entry");

    /* the 64 KB rule */
    reset();
    t_file_reads = 0;
    t_file_bytes = 0;
    start_in("D/SCROLL", "bi<Alt-X>");
    reads = t_file_reads;
    bytes = t_file_bytes;
    CHECK(!strcmp(sel_name(), "BIG.TXT") && !strncmp(pv_row(2), "line 0001", 9), "a file over 64 KB: its first lines");
    reset();
    t_file_reads = 0;
    t_file_bytes = 0;
    start_in("D/SCROLL", "bi<Tab><Alt-X>");
    CHECK(t_file_reads == reads && t_file_bytes == bytes, "...Tab alone reads nothing more");
    reset();
    t_file_reads = 0;
    t_file_bytes = 0;
    start_in("D/SCROLL", "bi<Tab><Down><Alt-X>");
    CHECK(t_file_reads == reads + 1 && t_file_bytes == bytes + 65536, "...the first scroll reads the rest of its first 64 KB, once");
    reset();
    t_file_reads = 0;
    t_file_bytes = 0;
    start_in("D/SCROLL", "bi<Tab><Down><End><Home><PgDn><Up><End><Alt-X>");
    CHECK(t_file_reads == reads + 1 && t_file_bytes == bytes + 65536, "...and scrolling on reads nothing more");
    CHECK(!strcmp(pv_row(20), "(the first 64 KB; F4 opens it") && !strcmp(pv_row(21), "all in DE)"),
          "at the end: (the first 64 KB; F4 opens it all in DE)");
    CHECK(!strcmp(pv_row(19), "line 1599 xxxxxxxx"), "...after the part of a line where the 64 KB end");
    reset();
    start_in("D/TEXTS", "<Alt-X>");
    CHECK(!strcmp(sel_name(), "HUGE.TXT") && !strcmp(pv_row(3), "(the first 64 KB; F4 opens it") && !strcmp(pv_row(4), "all in DE)"),
          "a file of one line over 64 KB says so at once, under its line");

    /* the mouse */
    reset();
    keys("lo");
    wheel_ev(10, 60, 1);
    start_in("D/SCROLL", "<Alt-X>");
    CHECK(!strcmp(pv_row(2), "int v004;") && !strcmp(sel_name(), "LONG.C") && list_active(),
          "the wheel over the right column scrolls the preview 3 lines, without moving the focus");
    reset();
    keys("lo");
    wheel_ev(10, 60, 1);
    wheel_ev(10, 60, 1);
    wheel_ev(10, 60, -1);
    start_in("D/SCROLL", "<Alt-X>");
    CHECK(!strcmp(pv_row(2), "int v004;"), "...and back up");
    reset();
    keys("lo");
    wheel_ev(10, 5, 1);
    start_in("D/SCROLL", "<Alt-X>");
    CHECK(!strcmp(pv_row(2), "/* LONG.C */") && !strcmp(sel_name(), "LONG.C") && !strcmp(cells(2, MID_NAME, 12), "MANY"),
          "the wheel over the left column does nothing");
    reset();
    keys("to");
    wheel_ev(10, 60, 1);
    start_in("D/SCROLL", "<Alt-X>");
    CHECK(!strcmp(sel_name(), "TOOL.EXE") && !strcmp(cells(2, MID_NAME, 12), "MANY"), "...and over facts that don't scroll, nothing");
    reset();
    keys("lo");
    mouse_ev(TK_PRESS, 10, 60);
    mouse_ev(TK_RELEASE, 10, 60);
    start_in("D/SCROLL", "<Down><Alt-X>");
    CHECK(preview_active() && !strcmp(pv_row(2), "int v002;") && !strcmp(sel_name(), "LONG.C"),
          "a press in the preview gives it the focus");
    reset();
    keys("to");
    mouse_ev(TK_PRESS, 10, 60);
    start_in("D/SCROLL", "<Up><Alt-X>");
    CHECK(list_active() && !strcmp(sel_name(), "SHORT.TXT"), "...unless it can't scroll");
    reset();
    keys("lo<Tab>");
    mouse_ev(TK_PRESS, 5, 25);
    start_in("D/SCROLL", "<Down><Alt-X>");
    CHECK(list_active() && !strcmp(sel_name(), "SHORT.TXT"), "a press in the middle column gives the focus back to the list");
    reset();
    keys("lo");
    mouse_ev(TK_PRESS, 21, PV_BAR);
    start_in("D/SCROLL", "<Alt-X>");
    CHECK(!strcmp(pv_row(2), "int v020;") && preview_active(), "a press on the preview's down arrow scrolls a screen, and gives it the focus");
    reset();
    keys("lo<Tab><End>");
    mouse_ev(TK_PRESS, 2, PV_BAR);
    start_in("D/SCROLL", "<Alt-X>");
    CHECK(!strcmp(pv_row(2), "int v062;"), "...its up arrow, a screen up");
    reset();
    keys("lo");
    mouse_ev(TK_PRESS, 20, PV_BAR);
    start_in("D/SCROLL", "<Alt-X>");
    CHECK(!strcmp(pv_row(21), "int v100;"), "...the track's last cell, the end");
    reset();
    keys("lo<Tab><End>");
    mouse_ev(TK_PRESS, 3, PV_BAR);
    start_in("D/SCROLL", "<Alt-X>");
    CHECK(!strcmp(pv_row(2), "/* LONG.C */"), "...its first, the start");
    reset();
    keys("lo");
    mouse_ev(TK_PRESS, 11, PV_BAR);
    mouse_ev(TK_DRAG, 12, PV_BAR);
    start_in("D/SCROLL", "<Alt-X>");
    CHECK(!strcmp(pv_row(2), "int v043;"), "...between, a place in proportion, and dragging on it jumps there");

    /* the key row's Tab */
    reset();
    start_in("D/SCROLL", "lo<Alt-X>");
    i = col_of(24, "Tab Preview");
    reset();
    keys("lo");
    mouse_ev(TK_PRESS, 24, i + 1);
    start_in("D/SCROLL", "<Down><Alt-X>");
    CHECK(i > 0 && preview_active() && !strcmp(pv_row(2), "int v002;"), "a press on Tab Preview in the key row gives the preview the focus");

    /* in another theme, the active frame still stands out */
    reset();
    setenv("DOSDEV_PALETTE", PAL_MIDNIGHT, 1);
    start_in("D/SCROLL", "lo<Tab><Alt-X>");
    CHECK(preview_active(), "...in Midnight too");
    unsetenv("DOSDEV_PALETTE");
    tk_theme_set(0);

    /* keys typed ahead: the focus goes with its selection at once, not at
     * the next draw (nothing is drawn while keys wait) */
    reset();
    t_batch = 1;
    start_in("D/SCROLL", "ma<Tab><Enter><Down><Alt-X>");
    t_batch = 0;
    CHECK(!strcmp(mid.dir, "D:\\SCROLL\\MANY") && mid.cur == 1 && !panel_focus,
          "keys typed ahead: after Enter into the folder, Down moves the new list, and the focus is the list's");
    reset();
    t_batch = 1;
    start_in("D/SCROLL", "lo<Tab><Alt-E>m<Down><Alt-X>");
    t_batch = 0;
    CHECK(mid.cur == 5 && !panel_focus, "...and after Edit > Mark has moved the selection on");

    /* the preview's place when the file or the screen changes */
    reset();
    ncmds = 0;
    t_command_hook = hook_shorten;
    start_in("D/SCROLL", "lo<Tab><End><Ctrl-R><Alt-X>");
    t_command_hook = NULL;
    CHECK(!strcmp(pv_row(21), "int w050;") && !strcmp(pv_row(2), "int w031;") && preview_active(),
          "a file scrolled to its end, made shorter and read again: its last line is on the last row");
    make_scroll();                     /* LONG.C as it was */
    reset();
    t_lines_ok = 1;
    start_in("D/SCROLL", "lo<Tab><End>" TO50 "<Alt-X>");
    CHECK(tk_rows == 50 && !strcmp(pv_row(46), "int v100;") && !strcmp(pv_row(2), "int v056;"),
          "at the end, 25 lines to 50: the last line is on the last row");
    reset();
    start_in("D/SCROLL", "lo<Tab><End>" TO50 TO25 "<Alt-X>");
    CHECK(tk_rows == 25 && !strcmp(pv_row(2), "int v056;") && preview_active(), "...and back to 25, it stays where it was");
    t_rows = 25;

    /* in a project, with F9 on the key row, Tab still fits on 80 columns */
    make_text("D/SCROLL/PRJ/LONG.TXT", "", 200, 0);
    reset();
    start_in("D/SCROLL/PRJ", "lo<Alt-X>");
    CHECK(screen_has(24, "F9 Build") && screen_has(24, "Tab Preview") && screen_has(24, "F10 Menu"),
          "in a project, the key row has F9 Build, Tab Preview and F10 Menu");

    /* a double press in the preview, and the find text */
    run_reset();
    wait_ms(1000);
    keys("lo");
    mouse_ev(TK_PRESS, 10, 60);
    mouse_ev(TK_PRESS, 10, 60);
    start_in("D/SCROLL", "<Alt-X>");
    CHECK(t_nruns == 0 && !strcmp(sel_name(), "LONG.C") && preview_active(), "a double press in the preview opens nothing");
    reset();
    keys("lo");
    mouse_ev(TK_PRESS, 10, 60);
    keys("<Snap>");
    start_in("D/SCROLL", "<Alt-X>");
    use_snap();
    CHECK(preview_active() && !screen_has(23, "Find:"), "a press that gives the preview the focus forgets the find text");

    {
        char cmd[600];
        snprintf(cmd, sizeof cmd, "rm -rf '%s'", at("D/SCROLL"));
        if (system(cmd))
            fprintf(stderr, "test: couldn't clear D/SCROLL\n");
    }
}

/* With a menu open, a double click on the key row: the first press closes
 * the menu; the second (a double press) must not run the key. */
/* C++ in the preview, as DE colours it (SYNTAX.C is DE's): a .CPP's
 * words, a raw string over lines, and a .H that is really C++. */
static void make_cpp(void)
{
    char s[64];
    FILE *f;
    int i;
    mkdir(at("D/CPP"), 0755);
    make_text("D/CPP/PLAIN.C", "class x;\ntemplate y;\n", 0, 0);
    make_text("D/CPP/SHAPE.H", "/* SHAPE.H */\nclass Shape {\n    virtual int area() const;\n};\n", 0, 0);
    make_text("D/CPP/UTIL.H", "/* UTIL.H */\nstruct s { int class; };\nusing x;\n", 0, 0);
    make_text("D/CPP/VIEW.CPP", "class View;\ntemplate <class T> T f(T a);\n", 0, 0);
    /* LATE.H: C++ only on line 300, far below the first screenful but in
     * its first 4 KB; the file is longer than 4 KB */
    f = fopen(at("D/CPP/LATE.H"), "wb");
    for (i = 1; f && i <= 700; i++)
        fputs(i == 1 ? "using count = int;\n" : i == 300 ? "class Late {};\n" : "int x;\n", f);
    if (f)
        fclose(f);
    /* FAR.H: C++ only after its first 4 KB, so it is C, as in DE */
    f = fopen(at("D/CPP/FAR.H"), "wb");
    for (i = 1; f && i <= 700; i++)
        fputs(i == 1 ? "using count = int;\n" : i == 700 ? "class Far {};\n" : "int x;\n", f);
    if (f)
        fclose(f);
    /* RAW.CPP: a raw string from line 1 to line 60, then code */
    f = fopen(at("D/CPP/RAW.CPP"), "wb");
    for (i = 1; f && i <= 80; i++) {
        if (i == 1) fputs("auto s = R\"x(first\n", f);
        else if (i == 30) fputs("/* no comment )\" no end\n", f);
        else if (i == 60) fputs("last)x\"; int after;\n", f);
        else if (i < 60) {
            snprintf(s, sizeof s, "inside %03d\n", i);
            fputs(s, f);
        } else {
            snprintf(s, sizeof s, "int v%03d;\n", i);
            fputs(s, f);
        }
    }
    if (f)
        fclose(f);
}

/* Are columns from to to-1 of preview row r in the role's colour? */
static int pv_attr(int r, int from, int to, int role)
{
    int c;
    for (c = from; c < to; c++)
        if (attr_at(r, PV_COL + c) != tk_attr[role])
            return 0;
    return 1;
}

static void test_preview_cpp(void)
{
    char script[400];
    int i, ok;
    puts("C++ in the preview");
    make_cpp();
    reset();
    start_in("D/CPP", "vi<Alt-X>");
    CHECK(!strcmp(sel_name(), "VIEW.CPP") && !strcmp(pv_row(2), "class View;") && pv_attr(2, 0, 5, TK_A_KEYWORD)
          && pv_attr(2, 6, 10, TK_A_TYPE), "a .CPP file: class is a keyword, and the name after it a type (DE's colours)");
    CHECK(!strcmp(pv_row(3), "template <class T> T f(T a);") && pv_attr(3, 0, 8, TK_A_KEYWORD) && pv_attr(3, 10, 15, TK_A_KEYWORD),
          "...and so is template");
    reset();
    start_in("D/CPP", "pl<Alt-X>");
    CHECK(!strcmp(sel_name(), "PLAIN.C") && !strcmp(pv_row(2), "class x;") && pv_attr(2, 0, 5, TK_A_TEXT)
          && pv_attr(3, 0, 8, TK_A_TEXT), "a .C file: class and template are not keywords");
    reset();
    start_in("D/CPP", "sh<Alt-X>");
    CHECK(!strcmp(sel_name(), "SHAPE.H") && !strcmp(pv_row(3), "class Shape {") && pv_attr(3, 0, 5, TK_A_KEYWORD)
          && pv_attr(4, 4, 11, TK_A_KEYWORD), "a .H file with class at a line's start is C++: class and virtual are keywords");
    reset();
    start_in("D/CPP", "ut<Alt-X>");
    CHECK(!strcmp(sel_name(), "UTIL.H") && !strcmp(pv_row(3), "struct s { int class; };") && pv_attr(3, 15, 20, TK_A_TEXT)
          && pv_attr(4, 0, 5, TK_A_TEXT), "...a .H with class only further on in a line is C");
    reset();
    start_in("D/CPP", "sh<Down><Up><Snap><Alt-X>");
    t_use_snap();
    CHECK(screen_has(23, "C++ header"), "...a .H that is C++ is a \"C++ header\" on the status row, as in DE's status line (DS 0.4)");
    reset();
    start_in("D/CPP", "ut<Down><Up><Snap><Alt-X>");
    t_use_snap();
    CHECK(screen_has(23, "C header") && !screen_has(23, "C++"), "...one that is C stays a \"C header\"");
    reset();
    start_in("D/CPP", "la<Alt-X>");
    CHECK(!strcmp(sel_name(), "LATE.H") && !strcmp(pv_row(2), "using count = int;") && pv_attr(2, 0, 5, TK_A_KEYWORD),
          "...a .H whose C++ is below the first screenful, in its first 4 KB, is C++ from the start");
    reset();
    start_in("D/CPP", "la<Tab><End><Home><Alt-X>");
    CHECK(!strcmp(pv_row(2), "using count = int;") && pv_attr(2, 0, 5, TK_A_KEYWORD), "...and still C++ once all of it is read");
    reset();
    start_in("D/CPP", "fa<Alt-X>");
    CHECK(!strcmp(sel_name(), "FAR.H") && pv_attr(2, 0, 5, TK_A_TEXT), "...a .H whose C++ is after its first 4 KB is C, as in DE");
    reset();
    start_in("D/CPP", "fa<Tab><End><Alt-X>");
    CHECK(!strcmp(pv_row(21), "class Far {};") && pv_attr(21, 0, 5, TK_A_TEXT), "...also when scrolled to it");

    /* a raw string over lines */
    reset();
    start_in("D/CPP", "ra<Alt-X>");
    CHECK(!strcmp(sel_name(), "RAW.CPP") && !strcmp(pv_row(2), "auto s = R\"x(first") && pv_attr(2, 0, 4, TK_A_KEYWORD)
          && pv_attr(2, 9, 18, TK_A_STRING), "a raw string: its first line from R\"x( on is a string");
    for (i = 3, ok = 1; i <= 21; i++)
        if (!pv_attr(i, 0, 10, TK_A_STRING))
            ok = 0;
    CHECK(ok && !strcmp(pv_row(21), "inside 020"), "...and every line after it in view");
    reset();
    strcpy(script, "ra<Tab>");
    for (i = 0; i < 28; i++)
        strcat(script, "<Down>");
    strcat(script, "<Alt-X>");
    start_in("D/CPP", script);
    CHECK(!strcmp(pv_row(2), "inside 029") && !strcmp(pv_row(3), "/* no comment )\" no end")
          && pv_attr(2, 0, 10, TK_A_STRING) && pv_attr(3, 0, 23, TK_A_STRING),
          "scrolled past its start, the lines are still a string, a /* and a )\" in it too");
    reset();
    start_in("D/CPP", "ra<Tab><PgDn><PgDn><PgDn><Alt-X>");
    for (i = 2, ok = -1; i <= 21; i++)
        if (!strcmp(pv_row(i), "last)x\"; int after;"))
            ok = i;
    CHECK(ok > 2 && pv_attr(ok, 0, 7, TK_A_STRING) && pv_attr(ok, 9, 12, TK_A_TYPE) && pv_attr(ok - 1, 0, 10, TK_A_STRING)
          && pv_attr(ok + 1, 0, 3, TK_A_TYPE), "...it ends at )x\", and the code after it is code");
    reset();
    strcpy(script, "ra<Tab><End>");
    for (i = 0; i < 40; i++)
        strcat(script, "<Up>");
    strcat(script, "<Alt-X>");
    start_in("D/CPP", script);
    CHECK(!strcmp(pv_row(2), "inside 021") && pv_attr(2, 0, 10, TK_A_STRING), "...and after End and back up, too");
}

static void test_key_row_double(void)
{
    int i;
    puts("The key row and a double press");
    reset();
    start_in("D/PROJ", "<Alt-X>");
    i = col_of(24, "F1 Help");
    reset();
    ncmds = 0;
    t_command_hook = record_command;
    keys("<Alt-F>");
    mouse_ev(TK_PRESS, 24, i + 1);
    mouse_ev(TK_PRESS, 24, i + 1);
    start_in("D/PROJ", "<Alt-X>");
    t_command_hook = NULL;
    CHECK(ncmds == 1 && cmds[0] == C_EXIT, "with a menu open, a double click on F1 Help closes the menu and runs nothing");
    reset();
    ncmds = 0;
    t_command_hook = record_command;
    wait_ms(1000);
    mouse_ev(TK_PRESS, 24, i + 1);
    start_in("D/PROJ", "<Alt-X>");
    t_command_hook = NULL;
    CHECK(ncmds >= 1 && cmds[0] == C_MANUAL, "...while a single press on it still opens the manual");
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
    char line[300], key_name[32];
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

    /* every item the key row can show (MAIN.C's own table): its key, the
     * part before the first space, has a line in the keys table */
    t = topic_line("The keys");
    for (i = 0, ok = t > 0; ok && t_key_row(i); i++) {
        int j, found = 0, n;
        snprintf(key_name, sizeof key_name, "%s", t_key_row(i));
        if (strchr(key_name, ' '))
            *strchr(key_name, ' ') = 0;
        n = (int)strlen(key_name);
        for (j = t + 2; MANUAL[j] && !(MANUAL[j + 1] && MANUAL[j + 1][0] == '-' && MANUAL[j][0]); j++)
            if (!strncmp(MANUAL[j], "  ", 2) && !strncmp(MANUAL[j] + 2, key_name, n)
                && (MANUAL[j][2 + n] == ' ' || MANUAL[j][2 + n] == ','))
                found = 1;
        if (!found) {
            printf("  (the keys table has no line for %s)\n", key_name);
            ok = 0;
        }
    }
    CHECK(ok && i >= 10, "the manual's keys table names every key the key row can show");
}

/* ---- Task 6: file work ------------------------------------------------------------ */
/* The engine (OPS.C) on real folders, made fresh for each test:
 *   D/OPS/A/  ONE.TXT ("hello"), TWO.TXT ("second"), T/top.txt,
 *             T/U/mid.txt, T/U/V/deep.txt  (a tree of three levels)
 *   D/OPS/B/  (empty)
 *   C/OPSC/   (empty): another drive */
extern long long t_free;
extern int t_lfn, t_true_name_off;

static void make_ops(void)
{
    static const char *const dirs[] = { "D/OPS", "D/OPS/A", "D/OPS/A/T", "D/OPS/A/T/U", "D/OPS/A/T/U/V", "D/OPS/B", "C/OPSC" };
    char cmd[1000];
    int i;
    snprintf(cmd, sizeof cmd, "chmod -R u+w '%s' '%s' 2>/dev/null; rm -rf '%s' '%s' '%s' '%s'", at("D/OPS"), at("C/OPSC"),
             at("D/OPS"), at("C/OPSC"), at("F"), at("D/OUTSIDE"));
    if (system(cmd))
        fprintf(stderr, "test: couldn't clear the file work's folders\n");
    for (i = 0; i < (int)(sizeof dirs / sizeof dirs[0]); i++)
        mkdir(at(dirs[i]), 0755);
    make_text("D/OPS/A/ONE.TXT", "hello", 0, t_thisyear);
    make_text("D/OPS/A/TWO.TXT", "second", 0, 0);
    make_text("D/OPS/A/T/top.txt", "top", 0, 0);
    make_text("D/OPS/A/T/U/mid.txt", "mid", 0, 0);
    make_text("D/OPS/A/T/U/V/deep.txt", "deep", 0, 0);
    t_free = -1;
    t_lfn = 1;
    ops_test_fail_after_bytes = -1;
}

static void clear_ops(void)
{
    make_ops();
    rmdir(at("D/OPS/A/T/U/V"));
    {
        char cmd[600];
        snprintf(cmd, sizeof cmd, "rm -rf '%s' '%s'", at("D/OPS"), at("C/OPSC"));
        if (system(cmd))
            fprintf(stderr, "test: couldn't clear the file work's folders\n");
    }
}

static int there(const char *rel)
{
    struct stat st;
    return !lstat(at(rel), &st);
}

/* Does the host's file hold exactly s? */
static int holds(const char *rel, const char *s)
{
    char buf[256];
    FILE *f = fopen(at(rel), "rb");
    size_t n;
    if (!f)
        return 0;
    n = fread(buf, 1, sizeof buf, f);
    fclose(f);
    return n == strlen(s) && !memcmp(buf, s, n);
}

static long inode(const char *rel)
{
    struct stat st;
    return stat(at(rel), &st) ? -1 : (long)st.st_ino;
}

/* How many DS$TMP files are in a folder. */
static int temps(const char *rel)
{
    char cmd[600];
    FILE *p;
    int n = -1;
    snprintf(cmd, sizeof cmd, "ls -A '%s' | grep -c '^DS\\$TMP' ", at(rel));
    p = popen(cmd, "r");
    if (p) {
        if (fscanf(p, "%d", &n) != 1)
            n = -1;
        pclose(p);
    }
    return n;
}

/* The answers the engine gets: each question takes the next one from
 * a script; the questions are counted, and the last path asked about. */
static int ans_exists[8], ans_special[8], ans_original[8], n_exists, n_special, n_original, n_progress, stop_at_progress;
static char asked_path[TK_PATH];

static int q_exists(const char *path)
{
    snprintf(asked_path, sizeof asked_path, "%s", path);
    return ans_exists[n_exists < 8 ? n_exists++ : 7];
}

static int q_special(const char *path, int a)
{
    (void)a;
    snprintf(asked_path, sizeof asked_path, "%s", path);
    return ans_special[n_special < 8 ? n_special++ : 7];
}

static int q_original(const char *path, int a)
{
    (void)a;
    snprintf(asked_path, sizeof asked_path, "%s", path);
    return ans_original[n_original < 8 ? n_original++ : 7];
}

static int q_progress(const char *path)
{
    (void)path;
    n_progress++;
    return stop_at_progress && n_progress >= stop_at_progress;
}

static const OpsAsk asker = { q_exists, q_special, q_progress, q_original };

/* Progress that, before the second file, spoils the first one's copy in
 * C:\OPSC: removes it (spoil 1) or cuts it short (spoil 2). */
static int spoil;

static int q_spoil(const char *path)
{
    (void)path;
    if (++n_progress == 2) {
        if (spoil == 1)
            unlink(at("C/OPSC/ONE.TXT"));
        else if (spoil == 2)
            make_text("C/OPSC/ONE.TXT", "he", 0, 0);
        else
            chmod(at("D/OPS/A/ONE.TXT"), 0444);    /* the original turns read-only */
    }
    return 0;
}

static const OpsAsk spoiler = { q_exists, q_special, q_spoil, q_original };

static void answers(int e0, int e1, int s0, int s1)
{
    int i;
    for (i = 0; i < 8; i++) {
        ans_exists[i] = i == 0 ? e0 : e1;
        ans_special[i] = ans_original[i] = i == 0 ? s0 : s1;
    }
    n_exists = n_special = n_original = n_progress = stop_at_progress = 0;
    asked_path[0] = 0;
}

static int run1(int op, const char *path, const char *dest, OpsResult *res)
{
    const char *v[1];
    v[0] = path;
    return ops_run(op, v, 1, dest, &asker, res);
}

static void test_ops_copy(void)
{
    OpsResult res;
    const char *v[2];
    int st, f, d;
    puts("File work: copying");
    make_ops();
    answers(ANS_STOP, ANS_STOP, ANS_STOP, ANS_STOP);
    st = run1(OP_COPY, "D:\\OPS\\A\\ONE.TXT", "D:\\OPS\\B", &res);
    CHECK(st == 0 && res.files == 1 && holds("D/OPS/B/ONE.TXT", "hello") && holds("D/OPS/A/ONE.TXT", "hello"),
          "a file is copied, with the same content; the original stays");
    CHECK(temps("D/OPS/B") == 0, "...and no temporary file is left");
    {
        struct stat a, b;
        CHECK(!stat(at("D/OPS/A/ONE.TXT"), &a) && !stat(at("D/OPS/B/ONE.TXT"), &b) && a.st_mtime == b.st_mtime,
              "...the copy keeps the original's time");
    }
    CHECK(n_progress == 1 && n_exists == 0, "...progress is told of it, and nothing is asked");

    make_ops();
    CHECK(ops_count("D:\\OPS\\A\\T", &f, &d) == 0 && f == 3 && d == 3, "ops_count: a tree of three levels holds 3 files and 3 folders");
    CHECK(ops_count("D:\\OPS\\A\\ONE.TXT", &f, &d) == 0 && f == 1 && d == 0, "...a file is one file");
    CHECK(ops_count("D:\\OPS\\NOPE", &f, &d) == -1, "...and a missing one is -1");
    st = run1(OP_COPY, "D:\\OPS\\A\\T", "D:\\OPS\\B", &res);
    CHECK(st == 0 && res.files == 3 && res.folders == 3 && holds("D/OPS/B/T/top.txt", "top") && holds("D/OPS/B/T/U/mid.txt", "mid")
          && holds("D/OPS/B/T/U/V/deep.txt", "deep") && holds("D/OPS/A/T/U/V/deep.txt", "deep"),
          "a tree of three levels is copied whole, and stays where it was");

    /* into the folder it is in */
    make_ops();
    st = run1(OP_COPY, "D:\\OPS\\A\\ONE.TXT", "D:\\OPS\\A", &res);
    CHECK(st == 0 && holds("D/OPS/A/Copy of ONE.TXT", "hello") && holds("D/OPS/A/ONE.TXT", "hello") && n_exists == 0,
          "a copy into its own folder is called \"Copy of ONE.TXT\"");
    st = run1(OP_COPY, "D:\\OPS\\A\\ONE.TXT", "D:\\OPS\\A", &res);
    CHECK(st == 0 && holds("D/OPS/A/Copy (2) of ONE.TXT", "hello") && holds("D/OPS/A/Copy of ONE.TXT", "hello"),
          "...a second one \"Copy (2) of ONE.TXT\", the first kept");
    st = run1(OP_COPY, "D:\\OPS\\A\\T", "D:\\OPS\\A", &res);
    CHECK(st == 0 && holds("D/OPS/A/Copy of T/U/V/deep.txt", "deep"), "...and a folder \"Copy of T\"");
    t_lfn = 0;
    make_text("D/OPS/A/LONGNAME.TXT", "8.3", 0, 0);
    st = run1(OP_COPY, "D:\\OPS\\A\\ONE.TXT", "D:\\OPS\\A", &res);
    CHECK(st == 0 && holds("D/OPS/A/ONE~1.TXT", "hello"), "without long names: ONE~1.TXT");
    st = run1(OP_COPY, "D:\\OPS\\A\\ONE.TXT", "D:\\OPS\\A", &res);
    CHECK(st == 0 && holds("D/OPS/A/ONE~2.TXT", "hello") && holds("D/OPS/A/ONE~1.TXT", "hello"), "...then ONE~2.TXT");
    st = run1(OP_COPY, "D:\\OPS\\A\\LONGNAME.TXT", "D:\\OPS\\A", &res);
    CHECK(st == 0 && holds("D/OPS/A/LONGNA~1.TXT", "8.3"), "...and LONGNAME.TXT's copy LONGNA~1.TXT, eight characters");
    t_lfn = 1;

    /* two at once, as marked */
    make_ops();
    v[0] = "D:\\OPS\\A\\ONE.TXT";
    v[1] = "D:\\OPS\\A\\TWO.TXT";
    st = ops_run(OP_COPY, v, 2, "C:\\OPSC", &asker, &res);
    CHECK(st == 0 && res.files == 2 && holds("C/OPSC/ONE.TXT", "hello") && holds("C/OPSC/TWO.TXT", "second"),
          "two files are copied to another drive");
}

static void test_ops_safety(void)
{
    OpsResult res;
    const char *v[2];
    int st;
    puts("File work: what keeps files safe");

    make_ops();
    answers(ANS_STOP, ANS_STOP, ANS_STOP, ANS_STOP);
    st = run1(OP_COPY, "D:\\OPS\\A\\T", "D:\\OPS\\A\\T\\U", &res);
    CHECK(st == -1 && !strcmp(res.why, "A folder can't be put inside itself.") && !res.failed[0],
          "a folder can't be copied into a folder inside it");
    CHECK(!there("D/OPS/A/T/U/T") && temps("D/OPS/A/T/U") == 0 && n_progress == 0, "...nothing is created, nothing started");
    st = run1(OP_MOVE, "D:\\OPS\\A\\T", "D:\\OPS\\A\\T\\U\\V", &res);
    CHECK(st == -1 && !strcmp(res.why, "A folder can't be put inside itself.") && there("D/OPS/A/T/U/V/deep.txt")
          && !there("D/OPS/A/T/U/V/T"), "...nor moved, and it stays where it is");
    st = run1(OP_COPY, "D:\\OPS\\A\\T", "D:\\OPS\\A\\T", &res);
    CHECK(st == -1 && !strcmp(res.why, "A folder can't be put inside itself."), "...nor into itself");
    st = run1(OP_COPY, "D:\\OPS\\A\\ONE.TXT", "D:\\OPS\\NOPE", &res);
    CHECK(st == -1 && !res.failed[0] && !there("D/OPS/NOPE"), "a folder to put it in that isn't there: refused, nothing made");
    st = run1(OP_COPY, "D:\\OPS\\A\\ONE.TXT", "D:\\OPS\\A\\TWO.TXT", &res);
    CHECK(st == -1 && holds("D/OPS/A/TWO.TXT", "second"), "...nor a file in place of the folder");
    st = run1(OP_COPY, "D:\\OPS\\A\\GONE.TXT", "D:\\OPS\\B", &res);
    CHECK(st == -1 && !strcmp(res.failed, "D:\\OPS\\A\\GONE.TXT") && !strcmp(res.why, "It isn't there any more."),
          "a source that is gone: -1, naming it");

    /* too little room: nothing is written */
    make_ops();
    make_text("D/OPS/B/ONE.TXT", "old", 0, 0);
    t_free = 4;
    st = run1(OP_COPY, "D:\\OPS\\A\\ONE.TXT", "D:\\OPS\\B", &res);
    CHECK(st == -1 && !strcmp(res.why, "There isn't enough room on that drive.") && !res.failed[0],
          "too little room on the drive: refused before anything is written");
    CHECK(holds("D/OPS/B/ONE.TXT", "old") && temps("D/OPS/B") == 0 && n_exists == 0 && n_progress == 0,
          "...the file there is untouched, nothing was asked");
    t_free = 5;
    answers(ANS_YES, ANS_YES, ANS_STOP, ANS_STOP);
    st = run1(OP_COPY, "D:\\OPS\\A\\ONE.TXT", "D:\\OPS\\B", &res);
    CHECK(st == 0 && holds("D/OPS/B/ONE.TXT", "hello"), "...with just enough, it is copied");
    t_free = -1;

    /* a write that fails half way */
    make_ops();
    make_text("D/OPS/B/ONE.TXT", "old", 0, 0);
    ops_test_fail_after_bytes = 2;
    answers(ANS_YES, ANS_YES, ANS_STOP, ANS_STOP);
    st = run1(OP_COPY, "D:\\OPS\\A\\ONE.TXT", "D:\\OPS\\B", &res);
    CHECK(st == -1 && !strcmp(res.failed, "D:\\OPS\\A\\ONE.TXT") && !strcmp(res.why, "The drive is full."),
          "a write that fails: -1, with the file and a plain reason");
    CHECK(temps("D/OPS/B") == 0 && holds("D/OPS/B/ONE.TXT", "old") && holds("D/OPS/A/ONE.TXT", "hello") && res.files == 0,
          "...no temporary file is left, the file it would replace and the original are as they were");
    st = run1(OP_COPY, "D:\\OPS\\A\\TWO.TXT", "D:\\OPS\\B", &res);
    CHECK(st == -1 && !there("D/OPS/B/TWO.TXT") && temps("D/OPS/B") == 0, "...and a new file isn't left half written");
    v[0] = "D:\\OPS\\A\\ONE.TXT";
    v[1] = "D:\\OPS\\A\\TWO.TXT";
    st = ops_run(OP_MOVE, v, 2, "C:\\OPSC", &asker, &res);
    CHECK(st == -1 && holds("D/OPS/A/ONE.TXT", "hello") && holds("D/OPS/A/TWO.TXT", "second") && !there("C/OPSC/ONE.TXT")
          && temps("C/OPSC") == 0, "a move across drives whose copy fails deletes nothing");
    ops_test_fail_after_bytes = -1;

    /* a folder and a file of the same name */
    make_ops();
    mkdir(at("D/OPS/B/ONE.TXT"), 0755);
    make_text("D/OPS/B/ONE.TXT/IN.TXT", "in", 0, 0);
    answers(ANS_YES, ANS_YES, ANS_YES, ANS_YES);
    st = run1(OP_COPY, "D:\\OPS\\A\\ONE.TXT", "D:\\OPS\\B", &res);
    CHECK(st == -1 && !strcmp(res.why, "A folder of that name is there; a file can't replace it.") && holds("D/OPS/B/ONE.TXT/IN.TXT", "in"),
          "a file doesn't replace a folder, even when replacing is allowed");
    make_text("D/OPS/B/T", "a file", 0, 0);
    st = run1(OP_COPY, "D:\\OPS\\A\\T", "D:\\OPS\\B", &res);
    CHECK(st == -1 && !strcmp(res.why, "A file of that name is there; a folder can't replace it.") && holds("D/OPS/B/T", "a file"),
          "...nor a folder a file");

    /* a path too long for DS: never cut short, which could name another file */
    make_ops();
    {
        char deep[260], decoy[400], longer[400];
        memset(deep, 0, sizeof deep);
        strcpy(deep, "D/OPS/A/DEEP/");
        memset(deep + 13, 'F', 200);
        mkdir(at("D/OPS/A/DEEP"), 0755);
        mkdir(at(deep), 0755);
        snprintf(decoy, sizeof decoy, "%s/%.44s", deep, "QQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQ");
        snprintf(longer, sizeof longer, "%s/%.44sZZZZZZZZZZZZZZZZ", deep, "QQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQ");
        make_text(decoy, "decoy", 0, 0);
        make_text(longer, "longer", 0, 0);
        chmod(at(decoy), 0444);
        answers(ANS_YES, ANS_YES, ANS_SKIP, ANS_SKIP);
        st = run1(OP_DELETE, "D:\\OPS\\A\\DEEP", NULL, &res);
        CHECK(st == -1 && holds(decoy, "decoy") && holds(longer, "longer") && res.files == 0 && n_progress == 0,
              "a tree with a path too long for DS: refused before anything is deleted");
        st = run1(OP_COPY, "D:\\OPS\\A\\DEEP", "D:\\OPS\\B", &res);
        CHECK(st == -1 && !there("D/OPS/B/DEEP"), "...or copied");
        chmod(at(decoy), 0644);
    }

    /* a drive that is another's folder: F: is D: */
    make_ops();
    if (symlink(at("D"), at("F")) == 0) {
        answers(ANS_YES, ANS_YES, ANS_YES, ANS_YES);
        st = run1(OP_MOVE, "D:\\OPS\\A\\ONE.TXT", "F:\\OPS\\A", &res);
        CHECK(st == 0 && holds("D/OPS/A/ONE.TXT", "hello") && n_exists == 0 && temps("D/OPS/A") == 0,
              "a move into its own folder through another drive's name is seen as one, and does nothing");
        t_true_name_off = 1;           /* where DOS can't tell: the last check still holds */
        st = run1(OP_MOVE, "D:\\OPS\\A\\ONE.TXT", "F:\\OPS\\A", &res);
        t_true_name_off = 0;
        CHECK(st == -1 && holds("D/OPS/A/ONE.TXT", "hello") && !strcmp(res.why, "It and its copy are the same file, so it was kept."),
              "...and where the drive can't say, the move onto itself keeps the file");
        unlink(at("F"));
    } else
        CHECK(0, "couldn't make the link F");
}

static void test_ops_conflicts(void)
{
    OpsResult res;
    const char *v[2];
    int st;
    puts("File work: a name already there");
    v[0] = "D:\\OPS\\A\\ONE.TXT";
    v[1] = "D:\\OPS\\A\\TWO.TXT";

    make_ops();
    make_text("D/OPS/B/ONE.TXT", "old", 0, 0);
    make_text("D/OPS/B/TWO.TXT", "old 2", 0, 0);
    answers(ANS_SKIP, ANS_SKIP, ANS_STOP, ANS_STOP);
    st = ops_run(OP_COPY, v, 2, "D:\\OPS\\B", &asker, &res);
    CHECK(st == 0 && n_exists == 2 && res.skipped == 2 && holds("D/OPS/B/ONE.TXT", "old") && holds("D/OPS/B/TWO.TXT", "old 2"),
          "ANS_SKIP: each is asked about, and kept");
    CHECK(!strcmp(asked_path, "D:\\OPS\\B\\TWO.TXT"), "...the question names the file that is there");

    answers(ANS_YES, ANS_SKIP, ANS_STOP, ANS_STOP);
    st = ops_run(OP_COPY, v, 2, "D:\\OPS\\B", &asker, &res);
    CHECK(st == 0 && n_exists == 2 && holds("D/OPS/B/ONE.TXT", "hello") && holds("D/OPS/B/TWO.TXT", "old 2") && temps("D/OPS/B") == 0,
          "ANS_YES replaces that one only");

    make_text("D/OPS/B/ONE.TXT", "old", 0, 0);
    answers(ANS_ALL, ANS_SKIP, ANS_STOP, ANS_STOP);
    st = ops_run(OP_COPY, v, 2, "D:\\OPS\\B", &asker, &res);
    CHECK(st == 0 && n_exists == 1 && holds("D/OPS/B/ONE.TXT", "hello") && holds("D/OPS/B/TWO.TXT", "second"),
          "ANS_ALL replaces that one and the rest, asking once");

    make_text("D/OPS/B/ONE.TXT", "old", 0, 0);
    make_text("D/OPS/B/TWO.TXT", "old 2", 0, 0);
    answers(ANS_STOP, ANS_YES, ANS_STOP, ANS_STOP);
    st = ops_run(OP_COPY, v, 2, "D:\\OPS\\B", &asker, &res);
    CHECK(st == 1 && n_exists == 1 && holds("D/OPS/B/ONE.TXT", "old") && holds("D/OPS/B/TWO.TXT", "old 2"),
          "ANS_STOP stops: 1, nothing replaced, nothing more done");

    /* read-only, there to be replaced */
    make_text("D/OPS/B/ONE.TXT", "old", 0, 0);
    chmod(at("D/OPS/B/ONE.TXT"), 0444);
    answers(ANS_YES, ANS_YES, ANS_SKIP, ANS_SKIP);
    st = run1(OP_COPY, "D:\\OPS\\A\\ONE.TXT", "D:\\OPS\\B", &res);
    CHECK(st == 0 && n_special == 1 && res.skipped == 1 && holds("D/OPS/B/ONE.TXT", "old"),
          "a read-only file to be replaced is asked about again; skipped, it stays");
    answers(ANS_YES, ANS_YES, ANS_YES, ANS_YES);
    st = run1(OP_COPY, "D:\\OPS\\A\\ONE.TXT", "D:\\OPS\\B", &res);
    CHECK(st == 0 && holds("D/OPS/B/ONE.TXT", "hello") && temps("D/OPS/B") == 0, "...with yes, it is replaced");

    /* a progress that says stop */
    make_ops();
    answers(ANS_YES, ANS_YES, ANS_YES, ANS_YES);
    stop_at_progress = 2;
    st = ops_run(OP_COPY, v, 2, "D:\\OPS\\B", &asker, &res);
    CHECK(st == 1 && res.files == 1 && holds("D/OPS/B/ONE.TXT", "hello") && !there("D/OPS/B/TWO.TXT"),
          "stopped between files: the one done is whole, the next isn't started");
}

/* Two of the things given would end up under one name in the folder they
 * go to, or one is inside another: refused before anything is touched. */
static void test_ops_same_name(void)
{
    static const char *const why_name = "Two of these have the same name, so one would replace the other.";
    OpsResult res;
    const char *v[2];
    int st, op;
    puts("File work: two with the same name, or one inside another");
    v[0] = "D:\\OPS\\A\\ONE.TXT";
    v[1] = "D:\\OPS\\B\\ONE.TXT";
    for (op = OP_COPY; op <= OP_MOVE; op++) {
        const char *what = op == OP_COPY ? "copy" : "move";
        char s[200];
        make_ops();
        make_text("D/OPS/B/ONE.TXT", "other", 0, 0);
        answers(ANS_YES, ANS_YES, ANS_YES, ANS_YES);
        st = ops_run(op, v, 2, "D:\\OPS\\A\\T", &asker, &res);
        snprintf(s, sizeof s, "a %s of A\\ONE.TXT and B\\ONE.TXT into one folder is refused, with why", what);
        CHECK(st == -1 && !res.failed[0] && !strcmp(res.why, why_name), s);
        snprintf(s, sizeof s, "...nothing is made and nothing removed (%s, one drive)", what);
        CHECK(!there("D/OPS/A/T/ONE.TXT") && temps("D/OPS/A/T") == 0 && holds("D/OPS/A/ONE.TXT", "hello")
              && holds("D/OPS/B/ONE.TXT", "other") && n_exists == 0 && n_progress == 0, s);
        make_ops();
        make_text("D/OPS/B/ONE.TXT", "other", 0, 0);
        answers(ANS_YES, ANS_YES, ANS_YES, ANS_YES);
        st = ops_run(op, v, 2, "C:\\OPSC", &asker, &res);
        snprintf(s, sizeof s, "...nor across drives (%s)", what);
        CHECK(st == -1 && !strcmp(res.why, why_name) && !there("C/OPSC/ONE.TXT") && temps("C/OPSC") == 0
              && holds("D/OPS/A/ONE.TXT", "hello") && holds("D/OPS/B/ONE.TXT", "other") && n_progress == 0, s);
    }

    /* the same name in other capitals is the same name to DOS */
    make_ops();
    make_text("D/OPS/B/one.txt", "other", 0, 0);
    v[1] = "D:\\OPS\\B\\one.txt";
    answers(ANS_YES, ANS_YES, ANS_YES, ANS_YES);
    st = ops_run(OP_COPY, v, 2, "C:\\OPSC", &asker, &res);
    CHECK(st == -1 && !strcmp(res.why, why_name) && !there("C/OPSC/ONE.TXT") && !there("C/OPSC/one.txt"),
          "...ONE.TXT and one.txt are the same name");

    /* one inside another: it would be done twice */
    v[0] = "D:\\OPS\\A\\T";
    v[1] = "D:\\OPS\\A\\T\\U";
    for (op = OP_COPY; op <= OP_MOVE; op++) {
        make_ops();
        answers(ANS_YES, ANS_YES, ANS_YES, ANS_YES);
        st = ops_run(op, v, 2, "D:\\OPS\\B", &asker, &res);
        CHECK(st == -1 && !res.failed[0] && !strcmp(res.why, "One of these is inside another of them.")
              && !there("D/OPS/B/T") && !there("D/OPS/B/U") && holds("D/OPS/A/T/U/V/deep.txt", "deep"),
              op == OP_COPY ? "a copy of T and T\\U is refused: nothing made" : "...and a move of them: nothing moved");
    }

    /* a delete is not refused for either: nothing goes anywhere */
    make_ops();
    make_text("D/OPS/B/ONE.TXT", "other", 0, 0);
    v[0] = "D:\\OPS\\A\\ONE.TXT";
    v[1] = "D:\\OPS\\B\\ONE.TXT";
    answers(ANS_YES, ANS_YES, ANS_YES, ANS_YES);
    st = ops_run(OP_DELETE, v, 2, NULL, &asker, &res);
    CHECK(st == 0 && res.files == 2 && !there("D/OPS/A/ONE.TXT") && !there("D/OPS/B/ONE.TXT"),
          "a delete of two files with one name deletes both");
}

static void test_ops_move(void)
{
    OpsResult res;
    const char *v[2];
    long ino, dino;
    int st;
    puts("File work: moving");
    make_ops();
    answers(ANS_STOP, ANS_STOP, ANS_STOP, ANS_STOP);
    ino = inode("D/OPS/A/ONE.TXT");
    dino = inode("D/OPS/A/T");
    st = run1(OP_MOVE, "D:\\OPS\\A\\ONE.TXT", "D:\\OPS\\B", &res);
    CHECK(st == 0 && !there("D/OPS/A/ONE.TXT") && holds("D/OPS/B/ONE.TXT", "hello") && inode("D/OPS/B/ONE.TXT") == ino,
          "a move on one drive is a rename: the same file, in its new place");
    st = run1(OP_MOVE, "D:\\OPS\\A\\T", "D:\\OPS\\B", &res);
    CHECK(st == 0 && !there("D/OPS/A/T") && inode("D/OPS/B/T") == dino && holds("D/OPS/B/T/U/V/deep.txt", "deep")
          && res.files == 3, "...so is a folder's, counted by the files in it");
    st = run1(OP_MOVE, "D:\\OPS\\A\\TWO.TXT", "D:\\OPS\\A", &res);
    CHECK(st == 0 && res.files == 0 && holds("D/OPS/A/TWO.TXT", "second") && !there("D/OPS/A/Copy of TWO.TXT"),
          "a move into its own folder does nothing");

    make_ops();
    v[0] = "D:\\OPS\\A\\ONE.TXT";
    v[1] = "D:\\OPS\\A\\T";
    st = ops_run(OP_MOVE, v, 2, "C:\\OPSC", &asker, &res);
    CHECK(st == 0 && holds("C/OPSC/ONE.TXT", "hello") && holds("C/OPSC/T/U/V/deep.txt", "deep") && !there("D/OPS/A/ONE.TXT")
          && !there("D/OPS/A/T"), "a move across drives copies, then deletes the originals");
    CHECK(temps("C/OPSC") == 0 && temps("D/OPS/A") == 0, "...and leaves no temporary file on either");

    make_ops();
    make_text("C/OPSC/ONE.TXT", "there", 0, 0);
    v[0] = "D:\\OPS\\A\\ONE.TXT";
    v[1] = "D:\\OPS\\A\\TWO.TXT";
    answers(ANS_SKIP, ANS_SKIP, ANS_STOP, ANS_STOP);
    st = ops_run(OP_MOVE, v, 2, "C:\\OPSC", &asker, &res);
    CHECK(st == 0 && res.skipped == 1 && holds("C/OPSC/ONE.TXT", "there") && holds("C/OPSC/TWO.TXT", "second"),
          "a move across drives with one skipped copies the rest");
    CHECK(holds("D/OPS/A/ONE.TXT", "hello") && holds("D/OPS/A/TWO.TXT", "second"), "...and deletes nothing at all");

    make_ops();
    make_text("C/OPSC/TWO.TXT", "there", 0, 0);
    answers(ANS_STOP, ANS_STOP, ANS_STOP, ANS_STOP);
    st = ops_run(OP_MOVE, v, 2, "C:\\OPSC", &asker, &res);
    CHECK(st == 1 && holds("D/OPS/A/ONE.TXT", "hello") && holds("C/OPSC/ONE.TXT", "hello") && holds("C/OPSC/TWO.TXT", "there"),
          "stopped half way: the originals all stay");

    /* the originals go only once their copies are there, whole */
    make_ops();
    answers(ANS_STOP, ANS_STOP, ANS_STOP, ANS_STOP);
    spoil = 1;
    st = ops_run(OP_MOVE, v, 2, "C:\\OPSC", &spoiler, &res);
    CHECK(st == -1 && holds("D/OPS/A/ONE.TXT", "hello") && !strcmp(res.failed, "D:\\OPS\\A\\ONE.TXT")
          && !strcmp(res.why, "Its copy isn't there as it should be, so it was kept."),
          "a move whose copy is gone before the originals are deleted keeps the original");
    make_ops();
    answers(ANS_STOP, ANS_STOP, ANS_STOP, ANS_STOP);
    spoil = 2;
    st = ops_run(OP_MOVE, v, 2, "C:\\OPSC", &spoiler, &res);
    CHECK(st == -1 && holds("D/OPS/A/ONE.TXT", "hello") && !strcmp(res.why, "Its copy isn't there as it should be, so it was kept."),
          "...and so does one whose copy is no longer whole");

    /* A move's read-only original is asked about before anything is touched. */
    make_ops();
    chmod(at("D/OPS/A/TWO.TXT"), 0444);
    answers(ANS_STOP, ANS_STOP, ANS_YES, ANS_YES);
    stop_at_progress = 1;              /* progress not yet called when it is asked */
    st = ops_run(OP_MOVE, v, 2, "C:\\OPSC", &asker, &res);
    CHECK(st == 1 && n_original == 1 && !strcmp(asked_path, "D:\\OPS\\A\\TWO.TXT") && n_progress == 1
          && !there("C/OPSC/ONE.TXT"), "a move asks about a read-only original before it copies anything");
    make_ops();
    chmod(at("D/OPS/A/TWO.TXT"), 0444);
    answers(ANS_STOP, ANS_STOP, ANS_YES, ANS_YES);
    st = ops_run(OP_MOVE, v, 2, "C:\\OPSC", &asker, &res);
    CHECK(st == 0 && n_original == 1 && n_special == 0 && !there("D/OPS/A/TWO.TXT") && !there("D/OPS/A/ONE.TXT")
          && holds("C/OPSC/TWO.TXT", "second") && res.moved == 2, "...ANS_YES: both are moved, and nothing more is asked");
    make_ops();
    chmod(at("D/OPS/A/TWO.TXT"), 0444);
    answers(ANS_STOP, ANS_STOP, ANS_SKIP, ANS_SKIP);
    st = ops_run(OP_MOVE, v, 2, "C:\\OPSC", &asker, &res);
    CHECK(st == 0 && holds("D/OPS/A/TWO.TXT", "second") && !there("C/OPSC/TWO.TXT") && holds("D/OPS/A/ONE.TXT", "hello")
          && holds("C/OPSC/ONE.TXT", "hello") && (fs_attr("D:\\OPS\\A\\TWO.TXT") & TK_FA_RDONLY),
          "...ANS_SKIP: that one isn't copied, and no original is removed");
    CHECK(res.moved == 0 && res.copied == 1 && res.notcopied == 1 && res.part == 0 && res.unreached == 0,
          "...counted exactly: 1 copied whole, 1 not copied, none moved");
    make_ops();
    chmod(at("D/OPS/A/TWO.TXT"), 0444);
    answers(ANS_STOP, ANS_STOP, ANS_STOP, ANS_STOP);
    st = ops_run(OP_MOVE, v, 2, "C:\\OPSC", &asker, &res);
    CHECK(st == 1 && holds("D/OPS/A/TWO.TXT", "second") && holds("D/OPS/A/ONE.TXT", "hello") && !there("C/OPSC/ONE.TXT")
          && !there("C/OPSC/TWO.TXT") && n_progress == 0 && res.unreached == 2 && res.moved == 0,
          "...ANS_STOP: nothing at all is touched, and both are counted as not reached");

    /* the "all" for replacing a read-only file there is not the "all" for originals */
    make_ops();
    make_text("C/OPSC/ONE.TXT", "old", 0, 0);
    chmod(at("C/OPSC/ONE.TXT"), 0444);
    chmod(at("D/OPS/A/TWO.TXT"), 0444);
    answers(ANS_YES, ANS_YES, ANS_SKIP, ANS_SKIP);
    ans_original[0] = ANS_ALL;         /* "Move all" for the originals ... */
    st = ops_run(OP_MOVE, v, 2, "C:\\OPSC", &asker, &res);
    CHECK(n_original == 1 && n_special == 1 && holds("C/OPSC/ONE.TXT", "old") && holds("D/OPS/A/ONE.TXT", "hello"),
          "answers about originals and about files there are kept apart: Move all doesn't replace a read-only file there");

    /* exact counts */
    make_ops();
    make_text("C/OPSC/ONE.TXT", "there", 0, 0);
    answers(ANS_SKIP, ANS_SKIP, ANS_STOP, ANS_STOP);
    st = ops_run(OP_MOVE, v, 2, "C:\\OPSC", &asker, &res);
    CHECK(st == 0 && res.notcopied == 1 && res.copied == 1 && res.moved == 0 && holds("C/OPSC/ONE.TXT", "there")
          && holds("D/OPS/A/ONE.TXT", "hello") && holds("D/OPS/A/TWO.TXT", "second"),
          "a move with a skip on a name already there: 1 not copied (the file there is the user's), 1 copied, none moved");
    make_ops();
    answers(ANS_STOP, ANS_STOP, ANS_STOP, ANS_STOP);
    stop_at_progress = 2;
    st = ops_run(OP_MOVE, v, 2, "C:\\OPSC", &asker, &res);
    CHECK(st == 1 && res.copied == 1 && res.unreached == 1 && res.moved == 0 && holds("D/OPS/A/ONE.TXT", "hello")
          && holds("C/OPSC/ONE.TXT", "hello") && !there("C/OPSC/TWO.TXT"), "a stopped one: 1 copied, 1 not reached");
    make_ops();
    answers(ANS_STOP, ANS_STOP, ANS_STOP, ANS_STOP);
    stop_at_progress = 2;
    st = ops_run(OP_MOVE, v, 2, "D:\\OPS\\B", &asker, &res);
    CHECK(st == 1 && res.moved == 1 && res.copied == 0 && res.unreached == 1 && there("D/OPS/B/ONE.TXT") && there("D/OPS/A/TWO.TXT"),
          "...on one drive: 1 moved (renamed), 1 not reached");
    make_ops();
    answers(ANS_STOP, ANS_STOP, ANS_STOP, ANS_STOP);
    st = ops_run(OP_MOVE, v, 2, "C:\\OPSC", &asker, &res);
    CHECK(st == 0 && res.moved == 2 && res.copied + res.part + res.notcopied + res.unreached + res.rmpart == 0, "all moved: 2 moved");
    make_ops();
    answers(ANS_STOP, ANS_STOP, ANS_STOP, ANS_STOP);
    fs_test_remove_fail_at = 2;        /* ONE goes, TWO can't be removed (and is put back) */
    st = ops_run(OP_MOVE, v, 2, "C:\\OPSC", &asker, &res);
    fs_test_remove_fail_at = 0;
    CHECK(st == -1 && res.moved == 1 && res.copied == 1 && res.rmpart == 0 && !there("D/OPS/A/ONE.TXT")
          && holds("D/OPS/A/TWO.TXT", "second") && holds("C/OPSC/TWO.TXT", "second"),
          "a removal that fails half way: 1 moved, 1 copied with its original kept");
    {
        const char *w[3];
        w[0] = "D:\\OPS\\A\\T";
        w[1] = "D:\\OPS\\A\\ONE.TXT";
        w[2] = "D:\\OPS\\A\\TWO.TXT";
        make_ops();
        answers(ANS_STOP, ANS_STOP, ANS_STOP, ANS_STOP);
        fs_test_remove_fail_at = 2;    /* in T: one file goes, the second can't */
        st = ops_run(OP_MOVE, w, 3, "C:\\OPSC", &asker, &res);
        fs_test_remove_fail_at = 0;
        CHECK(st == -1 && res.rmpart == 1 && res.copied == 2 && res.moved == 0 && there("D/OPS/A/T")
              && holds("C/OPSC/T/U/V/deep.txt", "deep") && holds("D/OPS/A/ONE.TXT", "hello"),
              "...one that fails inside a folder: that original only partly removed, the other two kept");
    }

    /* Round 3: what is reported comes from the disk. */
    {
        unsigned char sv[3];
        make_ops();
        answers(ANS_STOP, ANS_STOP, ANS_STOP, ANS_STOP);
        spoil = 1;                     /* ONE's copy is gone before the originals are removed */
        st = ops_run_states(OP_MOVE, v, 2, "C:\\OPSC", &spoiler, &res, sv);
        CHECK(st == -1 && sv[0] == OS_PART && res.copied == 1 && res.part == 1 && res.moved == 0
              && holds("D/OPS/A/ONE.TXT", "hello") && !there("C/OPSC/ONE.TXT"),
              "a copy DS finds gone at removal is not called whole (part), and its original stays");

        make_ops();
        make_text("C/OPSC/ONE.TXT", "old", 0, 0);
        answers(ANS_YES, ANS_YES, ANS_STOP, ANS_STOP);
        fs_test_remove_fail_at = 1;    /* the file replaced can't be removed after */
        st = ops_run_states(OP_MOVE, v, 1, "C:\\OPSC", &asker, &res, sv);
        fs_test_remove_fail_at = 0;
        CHECK(st == -1 && sv[0] == OS_COPIED && res.copied == 1 && res.unreached == 0 && holds("C/OPSC/ONE.TXT", "hello")
              && holds("C/OPSC/DS$TMP.001", "old") && holds("D/OPS/A/ONE.TXT", "hello")
              && !strcmp(res.why, "The file it replaced couldn't be removed; it is now DS$TMP.001."),
              "a move that replaced a file there and couldn't remove the old one: copied whole, the old one named");

        make_ops();
        answers(ANS_STOP, ANS_STOP, ANS_YES, ANS_YES);
        spoil = 3;                     /* ONE turns read-only after the questions */
        st = ops_run_states(OP_MOVE, v, 2, "C:\\OPSC", &spoiler, &res, sv);
        CHECK(n_original == 0 && holds("D/OPS/A/ONE.TXT", "hello") && sv[0] == OS_COPIED && sv[1] == OS_MOVED && !there("D/OPS/A/TWO.TXT"),
              "an original that turned read-only after the questions is kept, not removed unasked");

        /* Two with one name used to be the way to get here; they are now
         * refused before the start (test_ops_same_name), so DOS refuses
         * the rename instead. */
        make_ops();
        chmod(at("D/OPS/A/ONE.TXT"), 0444);
        answers(ANS_YES, ANS_YES, ANS_SKIP, ANS_SKIP);
        fs_test_rename_fail_at = 1;
        fs_test_rename_fails = 0;
        st = ops_run_states(OP_MOVE, v, 1, "D:\\OPS\\B", &asker, &res, sv);
        fs_test_rename_fail_at = 0;
        CHECK(n_original == 1 && !strcmp(asked_path, "D:\\OPS\\A\\ONE.TXT") && holds("D/OPS/A/ONE.TXT", "hello")
              && !there("D/OPS/B/ONE.TXT") && sv[0] == OS_NOTCOPIED,
              "a rename that turns into a copy (DOS wouldn't rename it) asks about the original first");

        make_ops();
        mkdir(at("D/OUTSIDE"), 0755);
        make_text("D/OUTSIDE/KEEP.TXT", "keep", 0, 0);
        chmod(at("D/OUTSIDE/KEEP.TXT"), 0444);
        if (symlink(at("D/OUTSIDE"), at("D/OPS/A/T/LINK")) == 0) {
            answers(ANS_STOP, ANS_STOP, ANS_STOP, ANS_STOP);
            st = run1(OP_MOVE, "D:\\OPS\\A\\T", "C:\\OPSC", &res);
            CHECK(n_original == 0 && holds("D/OUTSIDE/KEEP.TXT", "keep") && there("D/OPS/A/T"),
                  "the questions about originals don't go through a link");
        } else
            CHECK(0, "couldn't make the link");
        {
            char cmd[600];
            snprintf(cmd, sizeof cmd, "chmod -R u+w '%s'; rm -rf '%s'", at("D/OUTSIDE"), at("D/OUTSIDE"));
            if (system(cmd))
                fprintf(stderr, "test: couldn't clear D/OUTSIDE\n");
        }

        make_ops();
        mkdir(at("D/OPS/A/E"), 0755);
        mkdir(at("D/OPS/A/E/SUB"), 0755);
        make_text("D/OPS/A/E/X.TXT", "x", 0, 0);
        answers(ANS_STOP, ANS_STOP, ANS_STOP, ANS_STOP);
        fs_test_remove_fail_at = 1;    /* SUB (empty) goes, then X.TXT can't */
        st = ops_run_states(OP_MOVE, (const char *[]){ "D:\\OPS\\A\\E" }, 1, "C:\\OPSC", &asker, &res, sv);
        fs_test_remove_fail_at = 0;
        CHECK(st == -1 && sv[0] == OS_RMPART && !there("D/OPS/A/E/SUB") && holds("D/OPS/A/E/X.TXT", "x"),
              "an original that lost only an empty folder before a failure is partly removed, not where it was");

        make_ops();
        answers(ANS_STOP, ANS_STOP, ANS_STOP, ANS_STOP);
        fs_test_remove_fail_at = 1;
        fs_test_rename_fail_at = 3;    /* #1 the copy into place, #2 the original aside, #3 it back */
        fs_test_rename_fails = 1;
        st = ops_run_states(OP_MOVE, v, 1, "C:\\OPSC", &asker, &res, sv);
        fs_test_rename_fail_at = fs_test_rename_fails = fs_test_remove_fail_at = 0;
        CHECK(st == -1 && sv[0] == OS_TMP && res.tmp == 1 && !strcmp(res.tmp_name, "D:\\OPS\\A\\DS$TMP.000")
              && holds("D/OPS/A/DS$TMP.000", "hello") && res.rmpart == 0, "an original left under a temporary name is said to be that");
    }

    /* a same-drive move that has to copy checks the room too */
    make_ops();
    make_text("D/OPS/B/ONE.TXT", "old", 0, 0);
    t_free = 1;
    answers(ANS_YES, ANS_YES, ANS_YES, ANS_YES);
    st = run1(OP_MOVE, "D:\\OPS\\A\\ONE.TXT", "D:\\OPS\\B", &res);
    t_free = -1;
    CHECK(st == -1 && !strcmp(res.why, "There isn't enough room on that drive.") && holds("D/OPS/B/ONE.TXT", "old")
          && holds("D/OPS/A/ONE.TXT", "hello") && temps("D/OPS/B") == 0,
          "a move on one drive that must copy (the name is taken) checks the room first");
}

/* Round 1 of the review: renames and removes that fail, a copy's
 * attributes, two spellings of one folder. */
static void test_ops_failing(void)
{
    OpsResult res;
    int st;
    puts("File work: when a rename or a remove fails");

    /* replacing: the new copy can't take the name */
    make_ops();
    make_text("D/OPS/B/ONE.TXT", "old", 0, 0);
    answers(ANS_YES, ANS_YES, ANS_YES, ANS_YES);
    fs_test_rename_fail_at = 2;        /* #1 the old one aside, #2 the new one into place, #3 the old one back */
    fs_test_rename_fails = 1;
    st = run1(OP_COPY, "D:\\OPS\\A\\ONE.TXT", "D:\\OPS\\B", &res);
    CHECK(st == -1 && holds("D/OPS/B/ONE.TXT", "old") && temps("D/OPS/B") == 0,
          "a replace whose new copy can't take the name puts the old file back");
    fs_test_rename_fail_at = 2;
    fs_test_rename_fails = 2;
    st = run1(OP_COPY, "D:\\OPS\\A\\ONE.TXT", "D:\\OPS\\B", &res);
    CHECK(st == -1 && !strcmp(res.why, "Not renamed: the new copy is DS$TMP.000, the old file DS$TMP.001.")
          && holds("D/OPS/B/DS$TMP.000", "hello") && holds("D/OPS/B/DS$TMP.001", "old"),
          "...and if the old one can't go back either, the message names both temporary files, which hold them");
    make_ops();
    make_text("D/OPS/B/ONE.TXT", "old", 0, 0);
    chmod(at("D/OPS/B/ONE.TXT"), 0444);
    answers(ANS_YES, ANS_YES, ANS_YES, ANS_YES);
    fs_test_rename_fail_at = 2;
    fs_test_rename_fails = 2;
    st = run1(OP_COPY, "D:\\OPS\\A\\ONE.TXT", "D:\\OPS\\B", &res);
    fs_test_rename_fail_at = fs_test_rename_fails = 0;
    CHECK(st == -1 && holds("D/OPS/B/DS$TMP.001", "old") && (fs_attr("D:\\OPS\\B\\DS$TMP.001") & TK_FA_RDONLY),
          "...the old one kept under its temporary name is read-only again, as it was");

    /* replacing: the file replaced can't be removed after */
    make_ops();
    make_text("D/OPS/B/ONE.TXT", "old", 0, 0);
    answers(ANS_YES, ANS_YES, ANS_YES, ANS_YES);
    fs_test_remove_fail_at = 1;
    st = run1(OP_COPY, "D:\\OPS\\A\\ONE.TXT", "D:\\OPS\\B", &res);
    fs_test_remove_fail_at = 0;
    CHECK(st == -1 && !strcmp(res.why, "The file it replaced couldn't be removed; it is now DS$TMP.001.")
          && holds("D/OPS/B/ONE.TXT", "hello") && holds("D/OPS/B/DS$TMP.001", "old"),
          "a replaced file that can't be removed after: the message names the temporary file it is now");

    /* a move's original: the rename back fails */
    make_ops();
    fs_test_remove_fail_at = 1;        /* the original, once renamed, can't be removed */
    answers(ANS_YES, ANS_YES, ANS_YES, ANS_YES);
    st = run1(OP_MOVE, "D:\\OPS\\A\\ONE.TXT", "C:\\OPSC", &res);
    CHECK(st == -1 && holds("D/OPS/A/ONE.TXT", "hello") && holds("C/OPSC/ONE.TXT", "hello") && temps("D/OPS/A") == 0,
          "a move whose original can't be removed puts it back under its name");
    make_ops();
    fs_test_remove_fail_at = 1;
    fs_test_rename_fail_at = 3;        /* #1 the copy into place, #2 the original aside, #3 it back */
    fs_test_rename_fails = 1;
    st = run1(OP_MOVE, "D:\\OPS\\A\\ONE.TXT", "C:\\OPSC", &res);
    CHECK(st == -1 && strstr(res.why, "DS$TMP.000") && holds("D/OPS/A/DS$TMP.000", "hello"),
          "...and if that rename fails, the message names the temporary file that holds it");
    make_ops();
    if (symlink(at("D"), at("F")) == 0) {
        answers(ANS_YES, ANS_YES, ANS_YES, ANS_YES);
        fs_test_rename_fail_at = 4;    /* #1 old aside, #2 new into place, #3 original aside, #4 it back */
        fs_test_rename_fails = 1;
        t_true_name_off = 1;
        st = run1(OP_MOVE, "D:\\OPS\\A\\ONE.TXT", "F:\\OPS\\A", &res);
        t_true_name_off = 0;
        CHECK(st == -1 && strstr(res.why, "DS$TMP.000") && holds("D/OPS/A/DS$TMP.000", "hello"),
              "...also when the original and its copy turned out to be one file");
        unlink(at("F"));
    } else
        CHECK(0, "couldn't make the link F");

    /* a change of capitals only */
    make_ops();
    fs_test_rename_fail_at = 2;        /* #1 to a temporary name, #2 to the new name, #3 back */
    fs_test_rename_fails = 1;
    CHECK(ops_rename("D:\\OPS\\A\\ONE.TXT", "one.txt") == -1 && holds("D/OPS/A/ONE.TXT", "hello") && temps("D/OPS/A") == 0,
          "a change of capitals that fails goes back to the old name");
    fs_test_rename_fail_at = 2;
    fs_test_rename_fails = 2;
    CHECK(ops_rename("D:\\OPS\\A\\ONE.TXT", "one.txt") == -1 && strstr(ops_why, "DS$TMP.000") && holds("D/OPS/A/DS$TMP.000", "hello"),
          "...and if it can't, says which temporary name the file has now");
    fs_test_rename_fail_at = fs_test_rename_fails = fs_test_remove_fail_at = 0;

    /* a folder that can't be removed keeps its read-only bit */
    make_ops();
    chmod(at("D/OPS/A/T"), 0555);
    fs_test_rmdir_fail_at = 1;
    answers(ANS_YES, ANS_YES, ANS_YES, ANS_YES);
    st = run1(OP_MOVE, "D:\\OPS\\A\\T", "C:\\OPSC", &res);
    fs_test_rmdir_fail_at = 0;
    CHECK(st == -1 && there("D/OPS/A/T") && (fs_attr("D:\\OPS\\A\\T") & TK_FA_RDONLY), "a moved folder that can't be removed is read-only again");

    /* a copy keeps read-only */
    make_ops();
    chmod(at("D/OPS/A/ONE.TXT"), 0444);
    st = run1(OP_COPY, "D:\\OPS\\A\\ONE.TXT", "C:\\OPSC", &res);
    CHECK(st == 0 && (fs_attr("C:\\OPSC\\ONE.TXT") & TK_FA_RDONLY) && holds("C/OPSC/ONE.TXT", "hello"),
          "a copy of a read-only file is read-only too");

    /* two spellings of one folder */
    make_ops();
    if (symlink(at("D/OPS/A/T"), at("D/OPS/ALIAS")) == 0) {
        st = run1(OP_COPY, "D:\\OPS\\A\\T", "D:\\OPS\\ALIAS\\U", &res);
        CHECK(st == -1 && !strcmp(res.why, "A folder can't be put inside itself.") && !there("D/OPS/A/T/U/T"),
              "a folder put inside itself through another name for it (a link): refused, nothing made");
        st = run1(OP_MOVE, "D:\\OPS\\A\\T", "D:\\OPS\\ALIAS", &res);
        CHECK(st == -1 && there("D/OPS/A/T/U/V/deep.txt"), "...also for a move");
        unlink(at("D/OPS/ALIAS"));
    } else
        CHECK(0, "couldn't make the link ALIAS");
    st = run1(OP_COPY, "D:\\OPS\\A\\T", "D:\\OPS\\A\\T\\U\\V\\..", &res);
    CHECK(st == -1 && !strcmp(res.why, "A folder can't be put inside itself.") && !there("D/OPS/A/T/U/T"), "...or through \"..\"");
    {
        char t[TK_PATH], u[TK_PATH];
        CHECK(fs_true_name("D:\\OPS\\A\\T\\U\\..", t) == 0 && fs_true_name("D:\\OPS\\A\\T", u) == 0 && tk_eq_nocase(t, u),
              "fs_true_name gives one name for two spellings of a folder");
    }
}

static void test_ops_delete(void)
{
    OpsResult res;
    const char *v[2];
    int st;
    puts("File work: deleting");
    make_ops();
    answers(ANS_STOP, ANS_STOP, ANS_STOP, ANS_STOP);
    st = run1(OP_DELETE, "D:\\OPS\\A\\ONE.TXT", NULL, &res);
    CHECK(st == 0 && res.files == 1 && !there("D/OPS/A/ONE.TXT") && there("D/OPS/A/TWO.TXT"), "a file is deleted, and only it");
    st = run1(OP_DELETE, "D:\\OPS\\A\\T", NULL, &res);
    CHECK(st == 0 && res.files == 3 && res.folders == 3 && !there("D/OPS/A/T"), "a folder is deleted with all inside it");

    make_ops();
    chmod(at("D/OPS/A/ONE.TXT"), 0444);
    answers(ANS_STOP, ANS_STOP, ANS_SKIP, ANS_SKIP);
    st = run1(OP_DELETE, "D:\\OPS\\A\\ONE.TXT", NULL, &res);
    CHECK(st == 0 && n_special == 1 && res.skipped == 1 && holds("D/OPS/A/ONE.TXT", "hello"),
          "a read-only file is asked about; ANS_SKIP keeps it");
    CHECK(fs_attr("D:\\OPS\\A\\ONE.TXT") & TK_FA_RDONLY, "...still read-only");
    answers(ANS_STOP, ANS_STOP, ANS_YES, ANS_YES);
    st = run1(OP_DELETE, "D:\\OPS\\A\\ONE.TXT", NULL, &res);
    CHECK(st == 0 && !there("D/OPS/A/ONE.TXT"), "...ANS_YES deletes it");
    chmod(at("D/OPS/A/T/U/mid.txt"), 0444);
    answers(ANS_STOP, ANS_STOP, ANS_SKIP, ANS_SKIP);
    st = run1(OP_DELETE, "D:\\OPS\\A\\T", NULL, &res);
    CHECK(st == 0 && holds("D/OPS/A/T/U/mid.txt", "mid") && !there("D/OPS/A/T/top.txt") && !there("D/OPS/A/T/U/V"),
          "a read-only file skipped in a folder: it stays, with the folders it is in");
    make_text("D/OPS/A/X.TXT", "x", 0, 0);
    chmod(at("D/OPS/A/X.TXT"), 0444);
    v[0] = "D:\\OPS\\A\\X.TXT";
    v[1] = "D:\\OPS\\A\\T";
    answers(ANS_STOP, ANS_STOP, ANS_STOP, ANS_STOP);
    st = ops_run(OP_DELETE, v, 2, NULL, &asker, &res);
    CHECK(st == 1 && there("D/OPS/A/X.TXT") && there("D/OPS/A/T/U/mid.txt"), "...ANS_STOP stops there, deleting nothing more");

    /* a link inside the tree is removed as a link */
    make_ops();
    mkdir(at("D/OUTSIDE"), 0755);
    make_text("D/OUTSIDE/KEEP.TXT", "keep", 0, 0);
    if (symlink(at("D/OUTSIDE"), at("D/OPS/A/T/LINK")) == 0 && symlink(at("D/OUTSIDE/KEEP.TXT"), at("D/OPS/A/T/FLINK")) == 0) {
        answers(ANS_YES, ANS_YES, ANS_YES, ANS_YES);
        st = run1(OP_DELETE, "D:\\OPS\\A\\T", NULL, &res);
        CHECK(st == 0 && !there("D/OPS/A/T") && holds("D/OUTSIDE/KEEP.TXT", "keep"),
              "a delete removes a link in the tree as a link: what it leads to is untouched");
    } else
        CHECK(0, "couldn't make the links");
    {
        char cmd[600];
        snprintf(cmd, sizeof cmd, "rm -rf '%s'", at("D/OUTSIDE"));
        if (system(cmd))
            fprintf(stderr, "test: couldn't clear D/OUTSIDE\n");
    }
}

static void test_ops_names(void)
{
    static const char bad[] = "\\/:*?\"<>|,";
    char name[16];
    int i, ok = 1;
    puts("File work: names");
    for (i = 0; bad[i]; i++) {
        snprintf(name, sizeof name, "A%cB", bad[i]);
        if (ops_valid_name(name)) {
            printf("  (%s was taken as a name)\n", name);
            ok = 0;
        }
    }
    CHECK(ok, "ops_valid_name refuses each of \\ / : * ? \" < > | ,");
    CHECK(!ops_valid_name("") && !ops_valid_name(".") && !ops_valid_name(".."), "...an empty name, . and ..");
    CHECK(ops_valid_name("My notes.txt") && ops_valid_name("MAIN.C") && ops_valid_name(".hidden"), "...and takes ordinary ones");
    CHECK(ops_short_name("MAIN.C") && ops_short_name("README") && !ops_short_name("My notes.txt") && !ops_short_name("LONGERNAME.C")
          && !ops_short_name("A.B.C") && !ops_short_name("X.HTML"), "ops_short_name knows an 8.3 name");

    make_ops();
    CHECK(ops_rename("D:\\OPS\\A\\ONE.TXT", "UNO.TXT") == 0 && holds("D/OPS/A/UNO.TXT", "hello") && !there("D/OPS/A/ONE.TXT"),
          "ops_rename renames a file");
    CHECK(ops_rename("D:\\OPS\\A\\UNO.TXT", "TWO.TXT") == -1 && holds("D/OPS/A/UNO.TXT", "hello") && holds("D/OPS/A/TWO.TXT", "second")
          && !strcmp(ops_why, "Something of that name is already there."), "...not to a name that is taken: both stay");
    CHECK(ops_rename("D:\\OPS\\A\\UNO.TXT", "A*B") == -1 && there("D/OPS/A/UNO.TXT"), "...nor to a name that isn't valid");
    CHECK(ops_rename("D:\\OPS\\A\\UNO.TXT", "uno.txt") == 0 && holds("D/OPS/A/uno.txt", "hello") && !there("D/OPS/A/UNO.TXT")
          && temps("D/OPS/A") == 0, "...a change of capitals only works, by way of a temporary name");
    make_text("D/OPS/A/UNO.TXT", "other", 0, 0);
    CHECK(ops_rename("D:\\OPS\\A\\uno.txt", "UNO.TXT") == -1 && holds("D/OPS/A/uno.txt", "hello") && holds("D/OPS/A/UNO.TXT", "other"),
          "...but not onto another file with those capitals");
    CHECK(ops_rename("D:\\OPS\\A\\T", "TREE") == 0 && holds("D/OPS/A/TREE/U/mid.txt", "mid"), "...and renames a folder");
    t_lfn = 0;
    CHECK(ops_rename("D:\\OPS\\A\\TWO.TXT", "A long name.txt") == -1 && there("D/OPS/A/TWO.TXT"),
          "without long names, a long name is refused");
    t_lfn = 1;

    CHECK(ops_mkdir("D:\\OPS\\B", "NEW") == 0 && there("D/OPS/B/NEW"), "ops_mkdir makes a folder");
    CHECK(ops_mkdir("D:\\OPS\\B", "NEW") == -1 && !strcmp(ops_why, "Something of that name is already there."), "...not one that is there");
    CHECK(ops_mkdir("D:\\OPS\\B", "A?") == -1 && !there("D/OPS/B/A?"), "...nor one with a name that isn't valid");
    CHECK(fs_same_drive("D:\\A", "d:\\B") && !fs_same_drive("C:\\A", "D:\\A"), "fs_same_drive compares the drive letters");
    {
        int a = fs_attr("D:\\OPS\\B\\NEW");
        CHECK(a >= 0 && (a & TK_FA_DIR), "fs_attr: a folder");
        CHECK(fs_set_attr("D:\\OPS\\A\\TWO.TXT", TK_FA_RDONLY) == 0 && (fs_attr("D:\\OPS\\A\\TWO.TXT") & TK_FA_RDONLY)
              && fs_set_attr("D:\\OPS\\A\\TWO.TXT", 0) == 0 && !(fs_attr("D:\\OPS\\A\\TWO.TXT") & TK_FA_RDONLY),
              "fs_set_attr sets and clears read-only");
    }
}

/* The file work through DS's keys, in D:\OPS\A: T (a folder), ONE.TXT,
 * TWO.TXT, in that order. */
static int hook_vanish(int cmd)
{
    if (cmd == C_PASTE)
        unlink(at("D/OPS/A/ONE.TXT"));
    return 0;
}

static void test_progress(void)
{
    puts("The progress line");
    reset();
    ui_open();
    CHECK(tk_progress("Copying D:\\OPS\\A\\ONE.TXT", "Stop here? What is done so far stays done.") == 0 && col_of(23, "Copying D:\\OPS\\A\\ONE.TXT") == 1
          && screen_has(23, "Esc stops") && t_shows == 1, "ui_progress shows the file on the status row, at once");
    t_batch = 1;
    keys("x");
    CHECK(tk_progress("Copying D:\\X", "Stop here? What is done so far stays done.") == 0 && t_kpos == t_nkeys, "...a key other than Esc is let go");
    keys("<Esc><Snap>\n");
    CHECK(tk_progress("Copying D:\\X", "Stop here? What is done so far stays done.") == 1 && snap_has("Stop here?"), "...Esc asks \"Stop here?\", and Enter alone stops");
    keys("<Esc><Right>\n");
    CHECK(tk_progress("Copying D:\\X", "Stop here? What is done so far stays done.") == 0, "...Go on goes on");
    t_batch = 0;
    t_nkeys = t_kpos = t_extra = 0;
}

static void test_work_marks(void)
{
    int r;
    puts("File work: marking and carrying");
    make_ops();
    reset();
    start_in("D/OPS/A", "<Space><Alt-X>");
    r = mid_row("T");
    CHECK(r > 0 && attr_at(r, MID_NAME) == tk_attr[TK_A_SELECT] && !strcmp(sel_name(), "ONE.TXT"),
          "Space marks the selected entry, drawn in the marked colour, and moves down");
    CHECK(screen_has(23, "1 marked \xFA 1 folder, 2 files"), "...and the status row counts the marks");
    reset();
    start_in("D/OPS/A", "<Space><Up><Space><Alt-X>");
    r = mid_row("T");
    CHECK(r > 0 && attr_at(r, MID_NAME) != tk_attr[TK_A_SELECT] && !screen_has(23, "marked"), "Space on a marked entry unmarks it");
    reset();
    start_in("D/OPS/A", "<Alt-E>a<Alt-X>");
    CHECK(screen_has(23, "3 marked"), "Edit > Mark all marks them all");
    reset();
    start_in("D/OPS/A", "<Alt-E>a<Alt-E>a<Alt-X>");
    CHECK(!screen_has(23, "marked"), "...and again, none");
    reset();
    start_in("D/OPS/A", "<Space><Left><Right><Alt-X>");
    CHECK(!screen_has(23, "marked") && attr_at(mid_row("T"), MID_NAME) != tk_attr[TK_A_SELECT], "marks are gone after leaving the folder");
    reset();
    start_in("D/OPS/A", "<Space><Ctrl-R><Alt-X>");
    CHECK(screen_has(23, "1 marked"), "...but stay when it is read again");
    {
        /* 5,000 marked, read again with one gone and one new: the marks
         * stay on the names still there, and only on them */
        int i, n = 0, ok = 1;
        reset();
        start_in("D/BIG", "<Alt-E>a<Alt-X>");
        unlink(at("D/BIG/F0002.TXT"));
        make_file("D/BIG/F0002A.TXT", 0, 0);
        panel_reread();
        for (i = 0; i < mid.n; i++) {
            n += mid.mark[i] != 0;
            if (!strcmp(mid.e[i].name, "F0002A.TXT") ? mid.mark[i] != 0 : mid.mark[i] == 0)
                ok = 0;
        }
        CHECK(mid.n == 5000 && n == 4999 && ok, "5,000 marked and read again: 4,999 still marked, the new one not");
        CHECK(mid.mark[0] && mid.mark[4999] && !strcmp(mid.e[4999].name, "F4999.TXT") && !strcmp(mid.e[2].name, "F0002A.TXT")
              && !mid.mark[2] && mid.mark[3], "...the first and the last marked, the new one beside them not");
        unlink(at("D/BIG/F0002A.TXT"));
        make_file("D/BIG/F0002.TXT", 0, 0);
        if (mid.n)
            memset(mid.mark, 0, mid.n);
    }

    reset();
    start_in("D/OPS/A", "<Down><Ctrl-C><Alt-X>");
    CHECK(screen_has(23, "Carrying 1 to copy") && !screen_has(23, "files"), "Ctrl+C picks up the selected one: \"Carrying 1 to copy\"");
    reset();
    start_in("D/OPS/A", "<Down><Space><Space><Ctrl-X><Alt-X>");
    CHECK(screen_has(23, "Carrying 2 to move") && !screen_has(23, "marked"), "Ctrl+X picks up the marked ones, and the marks go");
    reset();
    start_in("D/OPS/A", "<Down><Ctrl-C><Left><Alt-G>c<Alt-X>");
    CHECK(screen_has(23, "Carrying 1 to copy") && col_of(1, " C:\\ ") == 17, "...what is carried stays while DS goes to other folders and drives");
    reset();
    start_in("D/OPS/A", "<Down><Ctrl-C><Alt-E>d<Alt-X>");
    CHECK(!screen_has(23, "Carrying"), "Edit > Drop what is being carried empties it");
    work_drop();
    reset();
    start_in("D/OPS/A", "<Ctrl-V><Snap>\n<Alt-X>");
    CHECK(snap_has("Nothing is being carried."), "Ctrl+V with nothing carried says how to pick things up");
    CHECK(screen_has(24, "F8 Delete"), "the key row shows F8 Delete where it fits");
}

static void test_work_paste(void)
{
    puts("File work: putting down");
    make_ops();
    reset();
    start_in("D/OPS/A", "<Down><Ctrl-C><Left><Down>\n<Ctrl-V><Alt-X>");
    CHECK(col_of(1, " D:\\OPS\\B ") == 17 && holds("D/OPS/B/ONE.TXT", "hello") && holds("D/OPS/A/ONE.TXT", "hello"),
          "Space, Ctrl+C, another folder, Ctrl+V: the file is copied there");
    CHECK(mid_row("ONE.TXT") > 0 && !screen_has(23, "Copying"), "...the folder shows it, and the progress line is gone");
    CHECK(!screen_has(23, "Carrying"), "...and once it is put down whole, nothing is carried (DS 0.4)");
    make_text("D/OPS/B/ONE.TXT", "old", 0, 0);
    reset();
    start_in("D/OPS/A", "<Down><Ctrl-C><Alt-X>");   /* ONE.TXT picked up again */
    reset();
    start_in("D/OPS/B", "<Ctrl-V><Snap>\n\n<Alt-X>");
    CHECK(snap_has("ONE.TXT is already there.") && snap_has(" Replace ") && snap_has(" Skip ") && snap_has(" Replace all ")
          && snap_has(" Stop "), "a name already there: \"ONE.TXT is already there.\" with Replace, Skip, Replace all, Stop");
    CHECK(holds("D/OPS/B/ONE.TXT", "old"), "...Enter alone takes Stop: nothing is replaced");
    reset();
    start_in("D/OPS/B", "<Ctrl-V>r<Alt-X>");
    CHECK(holds("D/OPS/B/ONE.TXT", "hello") && temps("D/OPS/B") == 0, "...R replaces it");
    work_drop();

    make_ops();
    reset();
    start_in("D/OPS/A", "<Down><Space><Space><Ctrl-X><Alt-G>gC:\\OPSC\n<Ctrl-V><Alt-X>");
    CHECK(holds("C/OPSC/ONE.TXT", "hello") && holds("C/OPSC/TWO.TXT", "second") && !there("D/OPS/A/ONE.TXT") && !there("D/OPS/A/TWO.TXT"),
          "Ctrl+X, another drive, Ctrl+V: both are moved");
    CHECK(!screen_has(23, "Carrying") && mid_row("TWO.TXT") > 0, "...nothing is carried after a move, and the folder shows them");

    make_ops();
    reset();
    start_in("D/OPS/A", "<Down><Ctrl-C><Ctrl-V>\n<Alt-X>");
    CHECK(holds("D/OPS/A/ONE2.TXT", "hello") && !there("D/OPS/A/Copy of ONE.TXT"),
          "Ctrl+V in the folder it came from asks the copy's name, ONE2.TXT offered (DS 0.4.1)");
    work_drop();

    make_ops();
    reset();
    t_command_hook = hook_vanish;
    start_in("D/OPS/A", "<Down><Ctrl-C><Left><Down>\n<Ctrl-V><Snap>\n<Alt-X>");
    t_command_hook = NULL;
    CHECK(snap_has("What you picked up isn't there any more.") && !there("D/OPS/B/ONE.TXT") && !screen_has(23, "Carrying"),
          "putting down what is gone says \"What you picked up isn't there any more.\"");

    make_ops();
    reset();
    ops_test_fail_after_bytes = 1;
    start_in("D/OPS/A", "<Down><Ctrl-C><Left><Down>\n<Ctrl-V><Snap>\n<Alt-X>");
    ops_test_fail_after_bytes = -1;
    CHECK(snap_has("Stopped at ONE.TXT: The drive is full. 0 done, 1") && snap_has("ONE.TXT is in D:\\OPS\\A.") && !there("D/OPS/B/ONE.TXT")
          && temps("D/OPS/B") == 0, "a failure says where it stopped, why, and how many were done");
    work_drop();

    make_ops();
    reset();
    start_in("D/OPS/A", "<Ctrl-C><Right><Ctrl-V><Snap>\n<Alt-X>");
    CHECK(snap_has("A folder can't be put inside itself.") && !there("D/OPS/A/T/T"), "a folder put down inside itself: refused, plainly");
    work_drop();

    /* Esc between files */
    make_ops();
    reset();
    t_batch = 1;
    start_in("D/OPS/A", "<Down><Space><Space><Ctrl-C><Alt-G>gD:\\OPS\\B\n<Ctrl-V><Esc><Snap>\n\n<Alt-X>");
    t_batch = 0;
    CHECK(snap_has("Stop here?") && !there("D/OPS/B/ONE.TXT") && !there("D/OPS/B/TWO.TXT"),
          "Esc while it works asks \"Stop here?\"; Enter stops it, before the next file");
    work_drop();
}

static int hook_vanish_two(int cmd)
{
    if (cmd == C_PASTE || cmd == C_DELETE)
        unlink(at("D/OPS/A/TWO.TXT"));
    return 0;
}

static void spoil_copy(void)
{
    unlink(at("C/OPSC/ONE.TXT"));
}

/* Before a move's originals are removed: both originals and both
 * copies gone, so DS can find neither. */
static void lose_all(void)
{
    unlink(at("D/OPS/A/ONE.TXT"));
    unlink(at("D/OPS/A/TWO.TXT"));
    unlink(at("C/OPSC/ONE.TXT"));
    unlink(at("C/OPSC/TWO.TXT"));
}

/* ---- review of 0.3: no answered box during a job; keys typed ahead; long paths ------ */

static int box_seen, status_seen;
static void look_during_move(void)
{
    box_seen = t_find("already there") >= 0;
    status_seen = t_find("Moving") >= 0;
}

static void test_review_work(void)
{
    char longdir[200], rel[200], script[400];
    int i;
    puts("File work: no answered box stays up, keys typed ahead, long paths");
    /* the reviewer's R2: a question answered, then the job goes on */
    make_ops();
    make_text("C/OPSC/ONE.TXT", "old", 0, 0);
    reset();
    ops_test_before_removal = look_during_move;
    box_seen = status_seen = -1;
    start_in("D/OPS/A", "<Down><Space><Space><Ctrl-X><Alt-G>gC:\\OPSC\n<Ctrl-V>r<Alt-X>");
    ops_test_before_removal = NULL;
    CHECK(box_seen == 0 && status_seen == 1 && holds("C/OPSC/ONE.TXT", "hello") && holds("C/OPSC/TWO.TXT", "second"),
          "after Replace, while the move goes on, the question is gone from the screen and the status row says Moving");
    work_drop();

    /* a key typed before a question was on the screen doesn't answer it */
    make_ops();
    make_text("D/OPS/B/ONE.TXT", "old1", 0, 0);
    reset();
    start_in("D/OPS/A", "<Down><Ctrl-C><Alt-G>gD:\\OPS\\B\n<Alt-X>");
    CHECK(work_carrying(NULL) == 1, "(ONE.TXT carried, in D:\\OPS\\B)");
    reset();
    ui_open();
    panel_go("D:\\OPS\\B");
    t_batch = 1;                       /* "r" typed during the job, before the question */
    keys("r");
    work_paste();
    t_batch = 0;
    CHECK(holds("D/OPS/B/ONE.TXT", "old1") && t_extra > 0 && snap_has("ONE.TXT is already there."),
          "a key typed before \"already there\" was on the screen is let go: the question waits for its own answer");
    tk_done();
    work_drop();

    /* a 140-character folder at 80x25: the facts first, the path once, last */
    snprintf(longdir, sizeof longdir, "C:\\");
    snprintf(rel, sizeof rel, "C");
    for (i = 0; strlen(longdir) + 20 <= 140; i++) {
        char part[24];
        snprintf(part, sizeof part, "FOLDER_NUMBER_%02d", i);
        strcat(longdir, i ? "\\" : "");
        strcat(longdir, part);
        strcat(rel, "/");
        strcat(rel, part);
        mkdir(at(rel), 0755);
    }
    while (strlen(longdir) < 140) {    /* a last folder to make it 140 exactly */
        char last[40];
        int n = 140 - (int)strlen(longdir) - 1;
        memset(last, 'X', (size_t)n);
        last[n] = 0;
        strcat(longdir, "\\");
        strcat(longdir, last);
        strcat(rel, "/");
        strcat(rel, last);
        mkdir(at(rel), 0755);
    }
    CHECK(strlen(longdir) == 140, "(a folder 140 characters long)");
    make_ops();
    snprintf(script, sizeof script, "%s/ONE.TXT", rel);
    make_text(script, "there", 0, 0);
    reset();
    snprintf(script, sizeof script, "<Down><Space><Space><Ctrl-X><Alt-G>g%s\n<Ctrl-V>s<Snap>\n<Alt-X>", longdir);
    start_in("D/OPS/A", script);
    CHECK(snap_has("These originals are where they were:") && snap_has("ONE.TXT, TWO.TXT") && snap_has("Nothing was moved.")
          && snap_has("1 was copied whole, and is here.") && snap_has("1 was not copied, because you skipped it.")
          && snap_has("Here is") && snap_has("C:\\FOLDER_NUMBER_00\\FOLDER_NUMBER_01"),
          "at 80x25, a move's report into a 140-character folder shows every fact, the names of the originals, then the path");
    work_drop();
}

static void test_work_kept(void)
{
    char longname[260], rel[300];
    puts("File work: what a move kept, and what is gone");
    /* a replace whose old file can't be removed, in a move */
    make_ops();
    make_text("C/OPSC/ONE.TXT", "old", 0, 0);
    reset();
    fs_test_remove_fail_at = 1;
    start_in("D/OPS/A", "<Down><Ctrl-X><Alt-G>gC:\\OPSC\n<Ctrl-V>r<Snap>\n<Alt-X>");
    fs_test_remove_fail_at = 0;
    CHECK(snap_has("it is now DS$TMP.001.") && snap_has("Nothing was moved.") && snap_has("1 was copied whole, and is here.")
          && snap_has("This original is where it was:") && snap_has("Here is C:\\OPSC.") && !snap_has("not reached"),
          "a move that replaced a file and couldn't remove the old one says the copy is there, and names the old one");
    CHECK(holds("C/OPSC/ONE.TXT", "hello") && holds("C/OPSC/DS$TMP.001", "old") && holds("D/OPS/A/ONE.TXT", "hello"), "...as the files are");
    work_drop();

    /* a move refused before anything is touched: the plain reason only */
    make_ops();
    reset();
    start_in("D/OPS/A", "<Ctrl-X><Right><Ctrl-V><Snap>\n<Alt-X>");
    CHECK(snap_has("A folder can't be put inside itself.") && !snap_has("Nothing was moved") && there("D/OPS/A/T/U")
          && !there("D/OPS/A/T/T"), "a move refused before it starts gives only the reason");
    work_drop();

    /* a copy DS finds gone when it comes to remove the original */
    make_ops();
    reset();
    ops_test_before_removal = spoil_copy;
    start_in("D/OPS/A", "<Down><Space><Space><Ctrl-X><Alt-G>gC:\\OPSC\n<Ctrl-V><Snap>\n<Alt-X>");
    ops_test_before_removal = NULL;
    CHECK(snap_has("Its copy isn't there") && snap_has("The copy of ONE.TXT here may not be")
          && snap_has("1 was copied whole, and is here.") && snap_has("Here is C:\\OPSC.") && !snap_has("2 were copied whole"),
          "a copy DS found gone is named as perhaps not complete, never \"copied whole\"");
    CHECK(holds("D/OPS/A/ONE.TXT", "hello") && holds("D/OPS/A/TWO.TXT", "second") && !there("C/OPSC/ONE.TXT")
          && holds("C/OPSC/TWO.TXT", "second"), "...as the files are");
    work_drop();

    /* two gone, neither original nor copy found: "of them", not "of it" */
    make_ops();
    reset();
    ops_test_before_removal = lose_all;
    start_in("D/OPS/A", "<Down><Space><Space><Ctrl-X><Alt-G>gC:\\OPSC\n<Ctrl-V><Snap>\n<Alt-X>");
    ops_test_before_removal = NULL;
    CHECK(snap_has("2 are no longer where they were, and DS can't find") && snap_has("a copy of them.") && !snap_has("of it."),
          "two that DS can't find anywhere: \"a copy of them\"");
    work_drop();

    /* an original left under a temporary name */
    make_ops();
    reset();
    fs_test_remove_fail_at = 1;
    fs_test_rename_fail_at = 3;
    fs_test_rename_fails = 1;
    start_in("D/OPS/A", "<Down><Ctrl-X><Alt-G>gC:\\OPSC\n<Ctrl-V><Snap>\n<Alt-X>");
    fs_test_rename_fail_at = fs_test_rename_fails = fs_test_remove_fail_at = 0;
    CHECK(snap_has("ONE.TXT is now DS$TMP.000, in the same folder.") && !snap_has("partly removed")
          && holds("D/OPS/A/DS$TMP.000", "hello") && holds("C/OPSC/ONE.TXT", "hello"), "an original left under a temporary name is named");
    work_drop();

    /* many names, or one too long to list: counted, singular or plural */
    make_ops();
    memset(longname, 'L', 210);
    strcpy(longname + 210, ".TXT");
    snprintf(rel, sizeof rel, "D/OPS/A/%s", longname);
    make_text(rel, "long", 0, 0);
    chmod(at(rel), 0444);
    reset();
    start_in("D/OPS/A", "LL<Ctrl-X><Alt-G>gC:\\OPSC\n<Ctrl-V>\n<Snap>\n<Alt-X>");
    CHECK(snap_has("1 original is where it was.") && !snap_has("1 originals"), "one original whose name is too long to list: \"1 original\"");
    work_drop();
    make_ops();
    make_text("D/OPS/A/F1.TXT", "1", 0, 0);
    make_text("D/OPS/A/F2.TXT", "2", 0, 0);
    make_text("D/OPS/A/F3.TXT", "3", 0, 0);
    chmod(at("D/OPS/A/TWO.TXT"), 0444);
    reset();
    start_in("D/OPS/A", "<Alt-E>a<Ctrl-X><Alt-G>gC:\\OPSC\n<Ctrl-V>\n<Snap>\n<Alt-X>");
    CHECK(snap_has("6 originals are where they were.") && there("D/OPS/A/F1.TXT") && !there("C/OPSC/F1.TXT"),
          "...and many: \"6 originals are where they were.\"");
    work_drop();

    /* after a move that moved some: what moved is no longer carried */
    make_ops();
    reset();
    t_batch = 1;
    start_in("D/OPS/A", "<Down><Space><Space><Ctrl-X><Alt-G>gD:\\OPS\\B\n<Ctrl-V><Esc><Right>\n<Esc>\n\n<Alt-X>");
    t_batch = 0;
    CHECK(work_carrying(NULL) == 1 && there("D/OPS/B/ONE.TXT"), "after a move that moved one of two, one is carried");
    work_drop();

    /* a skip on a name already there, across drives */
    make_ops();
    make_text("C/OPSC/ONE.TXT", "there", 0, 0);
    reset();
    start_in("D/OPS/A", "<Down><Space><Space><Ctrl-X><Alt-G>gC:\\OPSC\n<Ctrl-V>s<Snap>\n<Alt-X>");
    CHECK(snap_has("Nothing was moved.") && snap_has("1 was copied whole, and is here.")
          && snap_has("1 was not copied, because you skipped it.") && snap_has("These originals are where they were:")
          && snap_has("ONE.TXT, TWO.TXT"), "a move with a skip says exactly what was copied, what wasn't, and where the originals are");
    CHECK(holds("C/OPSC/ONE.TXT", "there") && holds("C/OPSC/TWO.TXT", "second") && holds("D/OPS/A/ONE.TXT", "hello")
          && holds("D/OPS/A/TWO.TXT", "second") && screen_has(23, "Carrying 2 to move"),
          "...and that is how the files are: the user's own ONE.TXT there untouched; both originals; still carried");
    CHECK(!snap_has("copies are in"), "...it never calls the user's file a copy");
    work_drop();

    /* stopped at the question about a read-only original: nothing touched */
    make_ops();
    chmod(at("D/OPS/A/TWO.TXT"), 0444);
    reset();
    start_in("D/OPS/A", "<Down><Space><Space><Ctrl-X><Alt-G>gC:\\OPSC\n<Ctrl-V><Snap>\n<Snap>\n<Alt-X>");
    CHECK(snap_has("Stopped, as you asked.") && snap_has("Nothing was moved.") && snap_has("2 were not reached.")
          && !snap_has("copied"), "stopped at the question about a read-only original: nothing moved, nothing copied");
    CHECK(holds("D/OPS/A/ONE.TXT", "hello") && holds("D/OPS/A/TWO.TXT", "second") && !there("C/OPSC/ONE.TXT")
          && !there("C/OPSC/TWO.TXT") && temps("C/OPSC") == 0, "...and nothing was touched");
    work_drop();
    reset();
    make_ops();
    chmod(at("D/OPS/A/TWO.TXT"), 0444);
    start_in("D/OPS/A", "<Down><Space><Space><Ctrl-X><Alt-G>gC:\\OPSC\n<Ctrl-V><Snap>\n\n<Alt-X>");
    CHECK(snap_has("TWO.TXT is read-only.") && snap_has("Move it anyway?") && snap_has(" Move "), "...the question says Move");
    work_drop();

    /* stopped half way */
    make_ops();
    reset();
    t_batch = 1;
    start_in("D/OPS/A", "<Down><Space><Space><Ctrl-X><Alt-G>gC:\\OPSC\n<Ctrl-V><Esc><Right>\n<Esc>\n<Snap>\n<Alt-X>");
    t_batch = 0;
    CHECK(snap_has("Stopped, as you asked.") && snap_has("Nothing was moved.") && snap_has("1 was copied whole, and is here.")
          && snap_has("1 was not reached.") && snap_has("ONE.TXT, TWO.TXT"), "a move stopped half way gives the exact counts");
    CHECK(holds("D/OPS/A/ONE.TXT", "hello") && holds("D/OPS/A/TWO.TXT", "second") && holds("C/OPSC/ONE.TXT", "hello")
          && !there("C/OPSC/TWO.TXT") && screen_has(23, "Carrying 2 to move"), "...as the files are");
    work_drop();

    /* stopped half way on one drive: what was renamed is moved */
    make_ops();
    reset();
    t_batch = 1;
    start_in("D/OPS/A", "<Down><Space><Space><Ctrl-X><Alt-G>gD:\\OPS\\B\n<Ctrl-V><Esc><Right>\n<Esc>\n<Snap>\n<Alt-X>");
    t_batch = 0;
    CHECK(snap_has("1 was moved.") && snap_has("1 was not reached.") && snap_has("This original is where it was:") && snap_has(" TWO.TXT ") && !snap_has("copied"),
          "...on one drive, 1 moved and 1 not reached, nothing called a copy");
    CHECK(there("D/OPS/B/ONE.TXT") && !there("D/OPS/A/ONE.TXT") && there("D/OPS/A/TWO.TXT"), "...as the files are");
    work_drop();

    /* a removal that fails half way */
    make_ops();
    reset();
    fs_test_remove_fail_at = 2;        /* T is first: one of its files goes, the next can't */
    start_in("D/OPS/A", "<Alt-E>a<Ctrl-X><Alt-G>gC:\\OPSC\n<Ctrl-V><Snap>\n<Alt-X>");
    fs_test_remove_fail_at = 0;
    CHECK(snap_has("Stopped at ") && snap_has("is in D:\\OPS\\A\\T") && snap_has("Nothing was moved.")
          && snap_has("2 were copied whole, and are here.") && snap_has("1 original was only partly removed; what was")
          && snap_has("removed is here.") && snap_has("Here is C:\\OPSC.") && snap_has("ONE.TXT, TWO.TXT"),
          "a removal that fails half way gives the exact numbers");
    CHECK(holds("C/OPSC/T/U/V/deep.txt", "deep") && holds("C/OPSC/ONE.TXT", "hello") && holds("C/OPSC/TWO.TXT", "second")
          && there("D/OPS/A/T") && holds("D/OPS/A/ONE.TXT", "hello") && holds("D/OPS/A/TWO.TXT", "second"), "...as the files are");
    work_drop();

    make_ops();
    reset();
    t_command_hook = hook_vanish_two;
    start_in("D/OPS/A", "<Down><Space><Space><Ctrl-C><Alt-G>gD:\\OPS\\B\n<Ctrl-V><Snap>\n<Alt-X>");
    t_command_hook = NULL;
    CHECK(snap_has("1 of what you picked up isn't there any more.") && holds("D/OPS/B/ONE.TXT", "hello"),
          "putting down when some of it is gone says how many, and puts down the rest");
    work_drop();

    make_ops();
    reset();
    t_command_hook = hook_vanish_two;
    start_in("D/OPS/A", "<End><Del><Snap>\n<Alt-X>");
    t_command_hook = NULL;
    CHECK(snap_has("TWO.TXT isn't there any more.") && !snap_has("Delete ?") && mid_row("TWO.TXT") < 0,
          "a delete of something already gone says so, and the folder is read again");
    {
        int t = topic_line("Working with files"), j, tmp = 0;
        for (j = t; t > 0 && MANUAL[j]; j++)
            if (strstr(MANUAL[j], "DS$TMP") && (strstr(MANUAL[j], "interrupted") || strstr(MANUAL[j + 1], "interrupted")))
                tmp = 1;
        CHECK(tmp, "the manual says what a DS$TMP file left behind is");
    }
}

static void test_work_files(void)
{
    puts("File work: delete, rename, new folder");
    make_ops();
    reset();
    start_in("D/OPS/A", "<Down><Del><Snap>\n<Alt-X>");
    CHECK(snap_has("Delete ONE.TXT?") && snap_has(" Delete ") && snap_has(" Cancel "), "Del asks \"Delete ONE.TXT?\", Delete or Cancel");
    CHECK(holds("D/OPS/A/ONE.TXT", "hello"), "...Enter alone is Cancel: nothing is deleted");
    reset();
    start_in("D/OPS/A", "<Down><Del><Esc><Alt-X>");
    CHECK(holds("D/OPS/A/ONE.TXT", "hello"), "...Esc deletes nothing");
    reset();
    start_in("D/OPS/A", "<Down><F8><Right>\n<Alt-X>");
    CHECK(!there("D/OPS/A/ONE.TXT") && !strcmp(sel_name(), "TWO.TXT"), "F8, Right to Delete, Enter: it is deleted; the next is selected");
    reset();
    start_in("D/OPS/A", "<Down><Del>d<Alt-X>");
    CHECK(!there("D/OPS/A/TWO.TXT") && there("D/OPS/A/T"), "Del then D deletes, and only that");

    make_ops();
    reset();
    start_in("D/OPS/A", "<Del><Snap><Esc><Alt-X>");
    CHECK(snap_has("Delete the folder T (3 files and 2 folders inside)?") && there("D/OPS/A/T/U/V/deep.txt"),
          "a folder's question gives what is in it, as the engine counts it");
    reset();
    start_in("D/OPS/A", "<Space><Space><Del><Snap><Esc><Alt-X>");
    CHECK(snap_has("Delete 1 file and 1 folder (3 files and 2") && snap_has("inside)?"), "...several marked: how many of each, and inside");
    reset();
    start_in("D/OPS/A", "<Space><Space><Del>d<Alt-X>");
    CHECK(!there("D/OPS/A/T") && !there("D/OPS/A/ONE.TXT") && there("D/OPS/A/TWO.TXT") && mid_row("TWO.TXT") > 0,
          "...D deletes the marked ones");

    make_ops();
    chmod(at("D/OPS/A/ONE.TXT"), 0444);
    reset();
    start_in("D/OPS/A", "<Down><Del>d<Snap>\n\n<Alt-X>");
    CHECK(snap_has("ONE.TXT is read-only.") && snap_has("Delete it anyway?") && holds("D/OPS/A/ONE.TXT", "hello"),
          "a read-only file asks again; Enter alone (Stop) keeps it");
    reset();
    start_in("D/OPS/A", "<Down><Del>dd<Alt-X>");
    CHECK(!there("D/OPS/A/ONE.TXT"), "...D deletes it");

    make_ops();
    reset();
    start_in("D/OPS/A", "<Down><F6><Snap>UNO.TXT\n<Alt-X>");
    CHECK(snap_has("A new name for ONE.TXT:") && holds("D/OPS/A/UNO.TXT", "hello") && !strcmp(sel_name(), "UNO.TXT"),
          "F6 renames, and the renamed one stays selected");
    reset();
    start_in("D/OPS/A", "<Down><F6>UNO.TXT\n<Snap>\n<Alt-X>");
    CHECK(snap_has("TWO.TXT can't be renamed to UNO.TXT.") && snap_has("Something of that name is already there.")
          && holds("D/OPS/A/TWO.TXT", "second") && holds("D/OPS/A/UNO.TXT", "hello"), "...not to a name that is taken: a message, both kept");
    reset();
    start_in("D/OPS/A", "<End><F6>XYZ<Esc><Alt-X>");
    CHECK(there("D/OPS/A/UNO.TXT") && !there("D/OPS/A/XYZ"), "...Esc renames nothing");

    reset();
    start_in("D/OPS/A", "<F7>A*B\n<Snap>\n<Alt-X>");
    CHECK(snap_has("A folder called \"A*B\" can't be made.") && snap_has("A name can't be empty"), "F7 with a name that isn't valid: a message");
    reset();
    start_in("D/OPS/A", "<F7>New one\n<Alt-X>");
    CHECK(there("D/OPS/A/New one") && !strcmp(sel_name(), "New one"), "F7 makes a folder, and selects it");
}

/* A double press on a button: its first press answers the box, and its
 * second must answer nothing else (the next box, or the list under it). */
static int opened;

static int hook_count_open(int cmd)
{
    if (cmd == C_OPEN) {
        opened++;
        return 1;                      /* counted, not done */
    }
    return 0;
}

/* Where a button is on the screen kept by <Snap>: the row that holds the
 * text row_has (the row of buttons), and the column where label starts
 * on it; 0, or -1 if it isn't there. */
static int snap_at(const char *label, const char *row_has, int *row, int *col)
{
    use_snap();
    *row = screen_find(row_has);
    *col = *row < 0 ? -1 : col_of(*row, label);
    return *col < 0 ? -1 : 0;
}

static void test_work_double(void)
{
    char script[200];
    int r, c, i, k;
    puts("File work: a double press on a button");
    make_ops();
    make_text("D/OPS/B/ONE.TXT", "old1", 0, 0);
    make_text("D/OPS/B/TWO.TXT", "old2", 0, 0);
    reset();
    start_in("D/OPS/A", "<Down><Space><Space><Ctrl-C><Alt-G>gD:\\OPS\\B\n<Ctrl-V><Snap><Esc><Esc><Alt-X>");
    CHECK(snap_at("Replace", "Stop", &r, &c) == 0, "(the Replace button, found)");
    work_drop();
    reset();
    keys("<Down><Space><Space><Ctrl-C><Alt-G>gD:\\OPS\\B\n<Ctrl-V>");
    mouse_ev(TK_PRESS, r, c + 1);
    mouse_ev(TK_RELEASE, r, c + 1);
    mouse_ev(TK_PRESS, r, c + 1);
    mouse_ev(TK_RELEASE, r, c + 1);
    start_in("D/OPS/A", "<Snap><Esc><Esc><Alt-X>");
    CHECK(holds("D/OPS/B/ONE.TXT", "hello") && holds("D/OPS/B/TWO.TXT", "old2"),
          "a double press on Replace replaces one file, not the next one too");
    CHECK(snap_has("TWO.TXT is already there."), "...the second question waits for its own answer");
    work_drop();

    /* Delete, then the second press lands on the list under the box */
    make_ops();
    for (i = 0; i < 20; i++) {
        char rel[40];
        snprintf(rel, sizeof rel, "D/OPS/A/F%02d.TXT", i);
        make_text(rel, "f", 0, 0);
    }
    reset();
    start_in("D/OPS/A", "<Down><Del><Snap><Esc><Alt-X>");
    CHECK(snap_at("Delete", "Cancel", &r, &c) == 0 && r - 2 > 1 && r - 2 < 21, "(the Delete button, found over the list)");
    opened = 0;
    reset();
    keys("<Down><Del>");                   /* F00.TXT; the row under the button is another */
    mouse_ev(TK_PRESS, r, c + 1);
    mouse_ev(TK_RELEASE, r, c + 1);
    mouse_ev(TK_PRESS, r, c + 1);
    mouse_ev(TK_RELEASE, r, c + 1);
    t_command_hook = hook_count_open;
    start_in("D/OPS/A", "<Alt-X>");
    t_command_hook = NULL;
    CHECK(!there("D/OPS/A/F00.TXT") && opened == 0, "a double press on Delete deletes, and opens nothing under the box");
    k = r - 2;                             /* the entry on the row under the button */
    snprintf(script, sizeof script, "<Home>");
    for (i = 0; i < k; i++)
        strcat(script, "<Down>");
    strcat(script, "<Del>");
    opened = 0;
    reset();
    keys(script);
    mouse_ev(TK_PRESS, r, c + 1);
    mouse_ev(TK_RELEASE, r, c + 1);
    mouse_ev(TK_PRESS, r, c + 1);
    mouse_ev(TK_RELEASE, r, c + 1);
    t_command_hook = hook_count_open;
    start_in("D/OPS/A", "<Alt-X>");
    t_command_hook = NULL;
    CHECK(opened == 0 && mid.n == 21, "...even when the entry selected after the delete is the one under the button");
}

/* ---- Task 7: icons, 50 lines and settings -------------------------------------- */

extern int t_shapes_ok, t_shape_calls, t_shape_n, t_shape_height, t_shape_dones, t_shapes_live;
extern unsigned char t_shape_codes[64], t_shape_dots[64 * 16];
extern int t_lines_ok, t_lines_calls, t_report_fd;

static void look_reset(void)
{
    reset();
    t_shapes_ok = 1;
    t_shape_calls = t_shape_n = t_shape_height = t_shape_dones = t_shapes_live = 0;
    t_lines_ok = 1;
    t_lines_calls = 0;
    t_report_fd = -1;
    t_rows = 25;
    t_cols = 80;
}

/* Run DS as if DS.EXE were at argv0 (DS.INI is looked for beside it). */
static int start_as(const char *argv0, const char *rel, const char *script)
{
    char name[TK_PATH], *argv[2];
    int st;
    snprintf(name, sizeof name, "%s", argv0);
    argv[0] = name;
    argv[1] = NULL;
    if (chdir(at(rel))) {
        perror(at(rel));
        exit(2);
    }
    keys(script);
    st = ds_main(1, argv);
    t_nkeys = t_kpos = t_extra = 0;
    keep_cells();
    return st;
}

/* Every kind, and a name holding an icon's code (K_FOLDER's left half).
 *   D/LOOK/  PRJ/ (a project), SUB/, A.C, B.TXT, C.EXE, D.BAT, E.BIN,
 *            \xC6F.TXT (its text holds the code too) */
#define ODD_NAME "\xC6" "F.TXT"
static void make_look(void)
{
    mkdir(at("D/LOOK"), 0755);
    mkdir(at("D/LOOK/PRJ"), 0755);
    mkdir(at("D/LOOK/SUB"), 0755);
    make_text("D/LOOK/PRJ/project.ini", "[project]\nname = Look\n", 0, 0);
    make_text("D/LOOK/SUB/IN.C", "int y;\n", 0, 0);
    make_text("D/LOOK/A.C", "int a;\n", 0, 0);
    make_text("D/LOOK/B.TXT", "Bee\n", 0, 0);
    make_file("D/LOOK/C.EXE", 10, 0);
    make_text("D/LOOK/D.BAT", "@ECHO OFF\r\n", 0, 0);
    make_file("D/LOOK/E.BIN", 3, 0);
    make_text("D/LOOK/" ODD_NAME, "x\xC6y\n", 0, 0);
}

static int is_icon_code(int ch)
{
    int i;
    for (i = 0; i < t_shape_n && i < 64; i++)
        if (t_shape_codes[i] == ch)
            return i + 1;
    return 0;
}

/* The screen kept by <Snap>: does an icon's code appear anywhere but as
 * part of an icon, at the columns the lists and the preview draw icons in
 * (middle 18, left 2, preview PV_COL)? A left half is followed by its own
 * right half, and a right half follows its own left half, unless a menu
 * or a box covers the other one. Returns the number of whole icons seen,
 * or -1 at a stray code. */
static int scan_snap(void)
{
    int r, c, icons = 0;
    for (r = 0; r < t_rows; r++)
        for (c = 0; c < t_cols; c++) {
            int ch = t_snap[r * t_cols + c] & 0xFF, k = is_icon_code(ch), next, prev;
            if (!k)
                continue;
            k--;
            next = c + 1 < t_cols ? t_snap[r * t_cols + c + 1] & 0xFF : 0;
            prev = c > 0 ? t_snap[r * t_cols + c - 1] & 0xFF : 0;
            if (k % 2 == 0 && (c == 2 || c == 18 || c == PV_COL)
                && (next == t_shape_codes[k + 1] || !is_icon_code(next))) {
                icons += next == t_shape_codes[k + 1];
                continue;
            }
            if (k % 2 == 1 && (c == 3 || c == 19 || c == PV_COL + 1)
                && (prev == t_shape_codes[k - 1] || !is_icon_code(prev)))
                continue;
            printf("  (an icon's code %02X at row %d, column %d)\n", ch, r, c);
            return -1;
        }
    return icons;
}

static void test_icons(void)
{
    int r, i, ok, fd[2];
    char got[64];
    long n;
    puts("Icons");
    make_look();
    look_reset();
    CHECK(pipe(fd) == 0, "(a pipe for what is put back)");
    t_report_fd = fd[1];
    start_in("D/LOOK", "<Alt-X>");
    t_report_fd = -1;
    close(fd[1]);
    n = read(fd[0], got, sizeof got - 1);
    close(fd[0]);
    got[n > 0 ? n : 0] = 0;
    CHECK(t_shape_calls == 1 && t_shape_n == 2 * K_COUNT && t_shape_height == 16,
          "at the start DS gives 2 x K_COUNT characters shapes of 16 rows");
    ok = 1;
    for (i = 0; i < 2 * K_COUNT; i++) {
        if (i % 2 == 0 && (t_shape_codes[i] < 0xC0 || t_shape_codes[i] > 0xDF))
            ok = 0;                    /* a left half must be one whose ninth column joins */
        for (r = 0; r < i; r++)
            if (t_shape_codes[r] == t_shape_codes[i])
                ok = 0;
    }
    CHECK(ok, "...all different, each left half one of C0h-DFh");
    ok = 1;
    for (i = 0; i < 2 * K_COUNT; i += 2)
        for (r = 0; r < 16; r++)
            if (t_shape_dots[(i + 1) * 16 + r] & 1)
                ok = 0;                /* the right half's last column: the gap before the name */
    CHECK(ok, "...and each right half leaves its last column blank");
    {
        /* the same for the 8-row pictures, given at 50 lines; then DS as
         * at first again, for the checks below */
        look_reset();
        start_in("D/LOOK", TO50 "<Alt-X>");
        ok = t_shape_height == 8 && t_shape_n == 2 * K_COUNT;
        for (i = 0; i < 2 * K_COUNT; i += 2)
            for (r = 0; r < 8; r++)
                if (t_shape_dots[(i + 1) * 8 + r] & 1)
                    ok = 0;
        CHECK(ok, "...in the 8-row pictures for 50 lines too");
        look_reset();
        start_in("D/LOOK", "<Alt-X>");
    }
    CHECK(n >= 2 && !strcmp(got + n - 2, "SD"), "leaving DS puts the shapes back, then the screen");
    CHECK(!t_shapes_live, "...so none of DS's shapes are left");
    r = mid_row("SUB");
    CHECK(r > 0 && char_at(r, 18) == t_shape_codes[2 * K_FOLDER] && char_at(r, 19) == t_shape_codes[2 * K_FOLDER + 1],
          "a folder's row shows the folder's icon");
    r = mid_row("C.EXE");
    CHECK(r > 0 && char_at(r, 18) == t_shape_codes[2 * K_PROGRAM], "...a program's, the program's");
    r = mid_row(".F.TXT");
    CHECK(r > 0 && char_at(r, 18) == t_shape_codes[2 * K_TEXT], "a name holding an icon's code shows it as \".\"");

    /* the codes nowhere else, in every part of DS that draws */
    {
        static const struct { const char *rel, *script, *what; } states[] = {
            { "D/LOOK", "<Snap><Alt-X>", "the columns" },
            { "D/LOOK", "<End><Snap><Alt-X>", "the preview of a file holding an icon's code" },
            { "D/LOOK", "P<Snap><Alt-X>", "the preview of a project" },
            { "D/LOOK", "S<Snap><Alt-X>", "the preview of a folder" },
            { "D", "LOOK<Snap><Alt-X>", "the drives, and a folder with that name in it" },
            { "D/LOOK", "<End><F8><Snap><Esc><Alt-X>", "the question to delete it" },
            { "D/LOOK", "<End><F6><Snap><Esc><Alt-X>", "renaming it" },
            { "D/LOOK", "<Alt-F><Snap><Esc><Alt-X>", "a menu" },
            { "D/LOOK", "<F2><Snap><Esc><Alt-X>", "the drives list" },
            { "D/LOOK", "<F1><Snap><Esc><Alt-X>", "the manual" },
            { "D/LOOK", "<F1><Enter><Snap><Esc><Esc><Alt-X>", "a topic of the manual" },
        };
        int bad = 0, seen = 0;
        for (i = 0; i < (int)(sizeof states / sizeof states[0]); i++) {
            int k;
            look_reset();
            start_in(states[i].rel, states[i].script);
            k = scan_snap();
            if (k < 0) {
                printf("  (in %s)\n", states[i].what);
                bad = 1;
            } else
                seen += k;
        }
        CHECK(!bad && seen > 30, "an icon's codes are drawn only as icons: columns, previews, menus, questions, the manual");
    }
    look_reset();
    start_in("D/LOOK", "<End><Snap><Alt-X>");
    use_snap();
    CHECK(!strcmp(pv_row(2), "x.y"), "...a file's text holding one shows \".\"");
    look_reset();
    start_in("D/LOOK", "<End><F8><Snap><Esc><Alt-X>");
    CHECK(snap_has("Delete .F.TXT?"), "...and so does a question naming it");
    look_reset();
    start_in("D", "<Snap><Alt-X>");
    CHECK(char_at(3, 2) == t_shape_codes[2 * K_DRIVE] && !strcmp(cells(3, LEFT_NAME, 11), "D:"), "at a root, the drives have the drive icon");

    /* no shapes */
    look_reset();
    t_shapes_ok = 0;
    CHECK(start_as("DS.EXE", "D/LOOK", "<Down><Up><Alt-X>") == 0 && !t_icons_shown && t_shape_calls == 1,
          "a display that can't take shapes: DS works");
    r = mid_row("SUB");
    CHECK(r > 0 && char_at(r, 18) == 0x10 && char_at(r, 19) == ' ' && char_at(mid_row("A.C"), 18) == ' ',
          "...a folder's row starts with the plain mark, a file's with spaces");
    CHECK(mid_row(ODD_NAME) > 0, "...and a name is shown as it is");
}

static void hook_count_shapes(const char *cmd)
{
    (void)cmd;
    t_lines_calls = t_shape_calls;     /* (borrowed: the calls before the program) */
}

static void test_icons_run(void)
{
    int before, r;
    puts("Icons around a program, and a crash");
    run_reset();
    look_reset();
    t_run_hook = hook_count_shapes;
    start_in("D/RUNS", "main.e\n<Alt-X>");
    before = t_lines_calls;
    CHECK(t_nruns == 1 && !t_runs[0].shapes_live, "a program is run with the display's own shapes");
    CHECK(t_shape_calls == before + 1, "...and DS gives its shapes again after it");
    run_reset();
    look_reset();
    start_in("D/RUNS", "main.e\n<Snap><Alt-X>");
    use_snap();
    r = mid_row("MAIN.EXE");
    CHECK(r > 0 && char_at(r, 18) == t_shape_codes[2 * K_PROGRAM], "...so the icons are back on the screen");
    t_run_hook = NULL;

#ifdef DS_TEST_CRASH
    {
        int fd[2], st = 0;
        char got[64];
        long n;
        pid_t pid;
        look_reset();
        if (pipe(fd)) {
            CHECK(0, "(a pipe for the crash)");
            return;
        }
        fflush(stdout);
        pid = fork();
        if (pid == 0) {
            struct rlimit no = { 0, 0 };
            setrlimit(RLIMIT_CORE, &no);   /* no core file in the tree */
            close(fd[0]);
            t_report_fd = fd[1];
            if (!freopen("/dev/null", "w", stderr))
                _exit(3);
            start_in("D/PROJ", "<Alt-F12>");
            _exit(0);                  /* the crash key didn't crash */
        }
        close(fd[1]);
        n = 0;                         /* the child writes a byte at a time: read to the end */
        for (;;) {
            long k = read(fd[0], got + n, sizeof got - 1 - n);
            if (k <= 0 || (n += k) >= (long)sizeof got - 1)
                break;
        }
        close(fd[0]);
        got[n] = 0;
        waitpid(pid, &st, 0);
        if (!WIFSIGNALED(st) || WTERMSIG(st) != SIGILL)
            printf("  (the child: status %d, signal %d, reported \"%s\")\n", st, WIFSIGNALED(st) ? WTERMSIG(st) : 0, got);
        CHECK(WIFSIGNALED(st) && WTERMSIG(st) == SIGILL, "the test build's crash key (Alt+F12) crashes DS, which ends by its signal");
        CHECK(n >= 2 && strstr(got, "SD"), "...after putting the shapes back, then the screen");
        look_reset();
        start_in("D/PROJ", "<F10><Left><Enter><Snap><Esc><Alt-X>");
        CHECK(snap_has("Crash now"), "...and the system menu has Crash now, in that build only");
    }
#endif
}

static void test_lines(void)
{
    int rows25 = 0, rows50 = 0, r;
    puts("50 lines");
    look_reset();
    start_in("D/BIG", "<Snap>" TO50 "<Alt-X>");
    for (r = 0; r < 25; r++)
        rows25 += (t_snap[r * 80 + MID_NAME] & 0xFF) == 'F' && (t_snap[r * 80 + MID_NAME + 5] & 0xFF) == '.';
    for (r = 0; r < tk_rows; r++)
        rows50 += char_at(r, MID_NAME) == 'F' && char_at(r, MID_NAME + 5) == '.';
    CHECK(tk_rows == 50 && t_rows == 25, "View > Screen size, 80 x 50: the screen has 50 (and DOS its own 25 again after)");
    last_screen();
    CHECK(rows50 - rows25 == 25 && rows25 == 20, "...and the list 25 more rows (45, not 20)");
    CHECK(t_shape_height == 8 && t_shape_calls == 2, "...and the icons are given again, 8 rows high");
    CHECK(screen_has(49, "F1 Help") && screen_has(48, "0 folders, 5000 files"), "...the status and key rows at the bottom");
    look_reset();
    start_in("D/BIG", TO50 "<Alt-V><Snap><Esc>" TO25 "<Alt-X>");
    use_snap();
    r = screen_find(" Hidden files");
    CHECK(r > 0 && screen_has(r, " Off "), "View shows Hidden files as Off");
    look_reset();
    start_in("D/BIG", TO50 "<Alt-V>s<Snap><Esc>" TO25 "<Alt-X>");
    use_snap();
    t_rows = 50;                       /* the snapshot is of the 50-row screen */
    r = screen_find("80 x 50");
    CHECK(r > 0 && char_at(r, col_of(r, "80 x 50") - 3) == 0x10 && !screen_has(screen_find("80 x 25"), "\x10"),
          "the size list marks the size the screen has");
    t_rows = 25;
    CHECK(tk_rows == 25 && t_shape_height == 16 && t_shape_calls == 3, "...and choosing it again goes back to 25, icons 16 rows high");
    look_reset();
    t_lines_ok = 0;
    start_in("D/BIG", "<Alt-V>s<Snap><Esc><Alt-X>");
    CHECK(tk_rows == 25 && snap_has("as DOS had it") && !snap_has("80 x 50"),
          "a screen that can't change: the list offers only DOS's own size");
    look_reset();
    t_size_fail = 1;
    start_in("D/BIG", TO50 "<Snap><Enter><Alt-X>");
    CHECK(tk_rows == 25 && snap_has("could not change to 80 x 50"), "a size the display refuses: TK says so and stays at 25");
    look_reset();
}

static void test_scroll_halves(void)
{
    int r, thumb = 0;
    puts("The scroll bar's thumb in half rows");
    look_reset();
    start_in("D/BIG", "<Alt-X>");
    CHECK(char_at(3, 46) == 0xDB && char_at(4, 46) == ' ', "at the top: a whole block on the track's first row");
    look_reset();
    start_in("D/BIG", "<PgDn><PgDn><PgDn><PgDn><PgDn><PgDn><PgDn><PgDn><Alt-X>");
    CHECK(char_at(3, 46) == 0xDC && char_at(4, 46) == 0xDF, "a little lower: half blocks, the lower half of one row and the upper of the next");
    look_reset();
    start_in("D/BIG", "<End><Alt-X>");
    for (r = 3; r < 21; r++)
        thumb += char_at(r, 46) != ' ';
    CHECK(char_at(20, 46) == 0xDB && thumb == 1, "at the end: a whole block on the last row, the rest of the track clear");
}

/* DS.INI, in C:\CFG, beside a DS.EXE there. */
static void write_ini(const char *text)
{
    make_text("C/CFG/DS.INI", text, 0, 0);
}

static char *read_ini(void)
{
    static char s[2000];
    FILE *f = fopen(at("C/CFG/DS.INI"), "rb");
    size_t n = 0;
    s[0] = 0;
    if (f) {
        n = fread(s, 1, sizeof s - 1, f);
        fclose(f);
    }
    s[n] = 0;
    return s;
}

static void test_settings(void)
{
    char *s;
    int st;
    puts("Settings: DS.INI");
    mkdir(at("C/CFG"), 0755);
    unlink(at("C/CFG/DS.INI"));
    look_reset();
    st = start_as("C:\\CFG\\DS.EXE", "D/PROJ", "<Alt-X>");
    CHECK(st == 0 && t_shape_calls == 1 && tk_rows == 25 && mid_row(".hidden") < 0,
          "no DS.INI: 25 lines, icons, no hidden files");
    CHECK(!there("C/CFG/DS.INI"), "...and DS writes none when nothing changed");

    write_ini("# my settings\r\nicons = yes\r\ncolour = red\r\n[later]\r\n");
    look_reset();
    start_as("C:\\CFG\\DS.EXE", "D/PROJ", "<Alt-V>i<Alt-X>");
    s = read_ini();
    CHECK(strstr(s, "icons = no\r\n") && !t_icons_shown, "View > Icons turns them off, and DS.INI says icons = no");
    CHECK(strstr(s, "# my settings\r\n") == s && strstr(s, "colour = red\r\n") && strstr(s, "[later]\r\n"),
          "...keeping the lines DS doesn't know, in their places");
    CHECK(strstr(s, "screen = default\r\n") && strstr(s, "hidden = no\r\n"), "...and adding the other settings");
    CHECK(!there("C/CFG/TK$INI.TMP") && !there("C/CFG/DS$INI.TMP"), "...with no temporary file left");
    look_reset();
    start_as("C:\\CFG\\DS.EXE", "D/PROJ", "<Alt-X>");
    CHECK(t_shape_calls == 0 && !t_icons_shown && char_at(mid_row("EMPTY"), 18) == 0x10,
          "the next start gives no shapes: the plain characters");
    look_reset();
    start_as("C:\\CFG\\DS.EXE", "D/PROJ", "<Alt-V>i<Alt-X>");
    CHECK(strstr(read_ini(), "icons = yes\r\n") && t_icons_shown, "...and View > Icons turns them on again");

    write_ini("hidden = yes\n");
    look_reset();
    start_as("C:\\CFG\\DS.EXE", "D/PROJ", "<Alt-X>");
    CHECK(mid_row(".hidden") > 0 && screen_has(23, "4 folders, 8 files"), "hidden = yes: hidden files are shown, and counted");
    look_reset();
    start_as("C:\\CFG\\DS.EXE", "D", "PROJ<Snap><Alt-X>");
    CHECK(snap_has(".hidden"), "...in a folder's preview too");
    look_reset();
    start_as("C:\\CFG\\DS.EXE", "D/PROJ", "<Alt-V>h<Alt-X>");
    CHECK(mid_row(".hidden") < 0 && strstr(read_ini(), "hidden = no\r\n"), "View > Hidden files hides them again, and says so in DS.INI");
    look_reset();
    start_as("C:\\CFG\\DS.EXE", "D", "PROJ<Snap><Alt-X>");
    CHECK(!snap_has(".hidden"), "...in the preview too");

    write_ini("lines = 50\n");
    look_reset();
    start_as("C:\\CFG\\DS.EXE", "D/PROJ", "<Alt-X>");
    CHECK(tk_rows == 50 && t_shape_height == 8 && t_shape_calls == 1, "lines = 50: DS starts at 50 lines, its icons 8 rows high");
    look_reset();
    start_as("C:\\CFG\\DS.EXE", "D/PROJ", TO25 "<Alt-X>");
    CHECK(tk_rows == 25 && strstr(read_ini(), "screen = 80x25\r\n"), "...and View > Screen size, 80 x 25, goes back to 25 and says so");

    write_ini("icons = yes\nicons = no\n");
    look_reset();
    start_as("C:\\CFG\\DS.EXE", "D/PROJ", "<Alt-X>");
    CHECK(!t_icons_shown, "a key written twice: the last line counts");
    look_reset();
    start_as("C:\\CFG\\DS.EXE", "D/PROJ", "<Alt-V>i<Alt-X>");
    look_reset();
    start_as("C:\\CFG\\DS.EXE", "D/PROJ", "<Alt-X>");
    CHECK(t_icons_shown && !strstr(read_ini(), "icons = no"), "...and a change is written to every line of it, so it lasts");

    write_ini("lines = 7\nicons = maybe\nhidden = what\n");
    look_reset();
    start_as("C:\\CFG\\DS.EXE", "D/PROJ", "<Alt-X>");
    CHECK(tk_rows == 25 && t_shape_calls == 1 && mid_row(".hidden") < 0, "values DS doesn't know: the defaults");

    look_reset();
    st = start_as("C:\\NOPE\\DS.EXE", "D/PROJ", "<Alt-V>i<Alt-V>h<Snap><Alt-X>");
    CHECK(st == 0 && !t_icons_shown && mid_row(".hidden") > 0 && !snap_has("DS.INI") && !there("C/NOPE"),
          "a DS.INI that can't be written: the settings change all the same, and nothing is said");
    unlink(at("C/CFG/DS.INI"));
    rmdir(at("C/CFG"));
    look_reset();
}

/* ---- DS 0.3: the screen's size, and TK's key order ------------------------------- */

#define LONG_NAME "A_RATHER_LONG_NAME_OF_A_FILE.TXT"        /* 32 characters */
#define DIGITS "01234567890123456789012345678901234567890123456789"   /* 50 */

/* D/WIDE holds one file with a long name, its one line 50 digits. */
static void make_wide(void)
{
    mkdir(at("D/WIDE"), 0755);
    make_text("D/WIDE/" LONG_NAME, DIGITS "\n", 0, 0);
}

/* How many of the 50 digits the preview's first row shows. */
static int digits_shown(int col)
{
    int n = 0;
    while (n < 50 && char_at(2, col + n) == DIGITS[n])
        n++;
    return n;
}

/* DS at cols x rows, in D/WIDE and D/BIG: the three columns share the
 * width as on 80 (16, 31 and 33 eightieths), and every row is used. */
static void check_layout(int cols, int rows, const char *how)
{
    int lw = cols * 16 / 80, mw = cols * 31 / 80, rc = lw + mw, nw = mw - 2 - 17, ok;
    char what[200], name[64];
    snprintf(name, sizeof name, "%.*s", nw < 32 ? nw : 32, LONG_NAME);
    last_screen();
    snprintf(what, sizeof what, "%dx%d (%s): DS has the size, the frame on its edges, status and keys at the bottom",
             cols, rows, how);
    ok = tk_cols == cols && tk_rows == rows && char_at(1, 0) == TK_CH_TL && char_at(rows - 3, 0) == TK_CH_BL
         && char_at(1, cols - 1) == TK_CH_TR && char_at(rows - 3, cols - 1) == TK_CH_BR
         && char_at(1, lw) == TK_CH_TLL && char_at(1, rc - 1) == TK_CH_TRR && char_at(1, rc) == TK_CH_TL
         && screen_has(rows - 1, "F1 Help") && screen_has(rows - 2, "0 folders, 1 file");
    CHECK(ok, what);
    snprintf(what, sizeof what, "%dx%d: the name column is %d wide, the preview's text %d", cols, rows, nw, cols - rc - 4);
    CHECK(!strcmp(cells(2, lw + 4, nw), name) && digits_shown(rc + 2) == (cols - rc - 4 < 50 ? cols - rc - 4 : 50), what);
}

static void check_list_rows(int cols, int rows)
{
    int lw = cols * 16 / 80;
    char what[120];
    last_screen();
    snprintf(what, sizeof what, "%dx%d: the list fills every row between the frames (%d files shown)", cols, rows, rows - 5);
    CHECK(tk_rows == rows && char_at(rows - 4, lw + 4) == 'F' && char_at(2, lw + 4) == 'F'
          && cells(rows - 4, lw + 4, 9)[0] == 'F' && !strcmp(cells(rows - 4, lw + 4, 9), (rows == 25 ? "F0019.TXT" : rows == 43 ? "F0037.TXT" : "F0054.TXT"))
          && char_at(rows - 3, lw + 4) == TK_CH_HH, what);
}

static void test_sizes(void)
{
    puts("The screen's size: layout from 80x25 to 132x60");
    unsetenv("DOSDEV_SCREEN");
    make_wide();
    mkdir(at("C/CFG"), 0755);

    look_reset();                      /* DOS's 80 x 25 */
    start_in("D/WIDE", "<Alt-X>");
    check_layout(80, 25, "DOS's");
    look_reset();
    start_in("D/BIG", "<Alt-X>");
    check_list_rows(80, 25);

    write_ini("screen = 80x60\n");     /* DS's own size */
    look_reset();
    start_as("C:\\CFG\\DS.EXE", "D/WIDE", "<Alt-X>");
    check_layout(80, 60, "DS.INI");
    look_reset();
    start_as("C:\\CFG\\DS.EXE", "D/BIG", "<Alt-X>");
    check_list_rows(80, 60);
    unlink(at("C/CFG/DS.INI"));

    setenv("DOSDEV_SCREEN", "132x43", 1);   /* DOSDev's */
    look_reset();
    start_in("D/WIDE", "<Alt-X>");
    check_layout(132, 43, "DOSDEV_SCREEN");
    look_reset();
    start_in("D/BIG", "<Alt-X>");
    check_list_rows(132, 43);
    unsetenv("DOSDEV_SCREEN");

    look_reset();                      /* DOS's own 132 x 60 */
    t_cols = 132;
    t_rows = 60;
    start_in("D/WIDE", "<Alt-X>");
    check_layout(132, 60, "DOS's");
    look_reset();
    t_cols = 132;
    t_rows = 60;
    start_in("D/BIG", "<Alt-X>");
    check_list_rows(132, 60);
    CHECK(t_cols == 132 && t_rows == 60, "...and DOS keeps its own size after");

    look_reset();                      /* moving at 132 x 60: the bar, the preview's scrolling, the mouse */
    t_cols = 132;
    t_rows = 60;
    start_in("D/BIG", "<End><Alt-X>");
    last_screen();
    CHECK(panel_sel() && !strcmp(panel_sel()->name, "F4999.TXT") && !strcmp(cells(56, 26 + 4, 9), "F4999.TXT") && attr_at(56, 26 + 4) == tk_attr[TK_A_LISTSEL],
          "132x60: End goes to the last file, on the list's last row");
    look_reset();
    t_cols = 132;
    t_rows = 60;
    keys("");
    start_in("D/WIDE", "<Alt-V><Snap><Esc><Alt-X>");
    CHECK(snap_has(" Screen size... "), "132x60: the menus open as on 80");
    look_reset();
    t_shapes_ok = 0;                   /* as DOS's VESA text modes: no shapes of the program's own */
    t_cols = 132;
    t_rows = 43;
    start_in("D/LOOK", "<Alt-V>i<Alt-V>i<Snap>\n<Alt-X>");
    CHECK(snap_has("at this size") && cfg_icons == 1 && !t_icons_shown,
          "132x43: View > Icons says the icons wait for a size that allows them");
    {
        unsigned short plain, shown;
        look_reset();
        t_cols = 132;
        t_rows = 60;
        start_in("D/WIDE", "<Snap><Alt-X>");
        plain = t_snap[59 * 132 + 131];
        look_reset();
        t_cols = 132;
        t_rows = 60;
        t_move(59, 131);
        start_in("D/WIDE", "<Snap><Alt-X>");
        shown = t_snap[59 * 132 + 131];
        CHECK(shown == (unsigned short)((plain & 0x77FF) ^ 0x7700) && shown != plain,
              "132x60: TK draws the pointer, and it reaches the last row and column");
    }
    rmdir(at("C/CFG"));
    look_reset();
}

/* The size rule: DS's own saved size wins; else DOSDev's (DOSDEV_SCREEN);
 * else DOS's. A DOSDEV_SCREEN that is ill-formed, or a size this display
 * does not offer, is ignored without a word. */
static void test_size_rule(void)
{
    static const char *bad[] = { "132x44", "132x43;", " 132x43", "132X43x", "x43", "132x", "99999x25", "-80x25",
                                 "80x25 ", "0x0", "", "\xff" "80x50" };
    int i, ok = 1;
    puts("The screen's size: DS's own, else DOSDev's, else DOS's");
    mkdir(at("C/CFG"), 0755);
    unlink(at("C/CFG/DS.INI"));

    setenv("DOSDEV_SCREEN", "132x43", 1);
    look_reset();
    start_as("C:\\CFG\\DS.EXE", "D/PROJ", "<Alt-X>");
    CHECK(tk_cols == 132 && tk_rows == 43 && !there("C/CFG/DS.INI"), "no size of DS's own: DOSDev's, and nothing written");
    write_ini("screen = 80x50\n");
    look_reset();
    start_as("C:\\CFG\\DS.EXE", "D/PROJ", "<Alt-X>");
    CHECK(tk_cols == 80 && tk_rows == 50, "DS's own size wins over DOSDev's");
    write_ini("screen = default\n");
    look_reset();
    start_as("C:\\CFG\\DS.EXE", "D/PROJ", "<Alt-X>");
    CHECK(tk_cols == 132 && tk_rows == 43, "screen = default: DOSDev's");
    write_ini("lines = 50\n");
    look_reset();
    start_as("C:\\CFG\\DS.EXE", "D/PROJ", "<Alt-X>");
    CHECK(tk_cols == 80 && tk_rows == 50, "DS 0.2's lines = 50 is DS's own 80 x 50, and wins too");

    unlink(at("C/CFG/DS.INI"));
    for (i = 0; i < (int)(sizeof bad / sizeof bad[0]); i++) {
        setenv("DOSDEV_SCREEN", bad[i], 1);
        look_reset();
        start_as("C:\\CFG\\DS.EXE", "D/PROJ", "<Snap><Alt-X>");
        if (tk_cols != 80 || tk_rows != 25 || !snap_has("F1 Help") || snap_has("DOSDEV") || t_lines_calls)
            ok = 0;
    }
    CHECK(ok, "an ill-formed DOSDEV_SCREEN, or a size the display doesn't offer: DOS's 80 x 25, nothing said or set");

    setenv("DOSDEV_SCREEN", "132x43", 1);
    write_ini("screen = 80x50\n");
    look_reset();
    start_as("C:\\CFG\\DS.EXE", "D/PROJ", "<Alt-V>s<Home><Snap>\n<Alt-X>");
    CHECK(snap_has("DOSDev's setting (132 x 43)"), "View > Screen size offers DOSDev's setting first, with its size");
    CHECK(tk_cols == 132 && tk_rows == 43 && strstr(read_ini(), "screen = default\r\n"),
          "...which takes DOSDev's size and forgets DS's own");
    look_reset();
    start_as("C:\\CFG\\DS.EXE", "D/PROJ", "<Alt-V>s<End>\n<Alt-X>");
    CHECK(tk_cols == 132 && tk_rows == 60 && strstr(read_ini(), "screen = 132x60\r\n"), "another size is DS's own, saved");
    look_reset();
    start_as("C:\\CFG\\DS.EXE", "D/PROJ", "<Alt-X>");
    CHECK(tk_cols == 132 && tk_rows == 60, "...and the next start has it, over DOSDev's");

    unsetenv("DOSDEV_SCREEN");
    write_ini("screen = 80x43\n");     /* (80 wide, as the snapshot is read) */
    look_reset();
    start_as("C:\\CFG\\DS.EXE", "D/PROJ", "<Alt-V>s<Home><Snap>\n<Alt-X>");
    CHECK(snap_has("No size of its own (DOS's)") && tk_cols == 80 && tk_rows == 25 && strstr(read_ini(), "screen = default\r\n"),
          "outside DOSDev, the first entry is DOS's own size, and forgets DS's");
    setenv("DOSDEV_THEME", "midnight", 1);
    look_reset();
    start_as("C:\\CFG\\DS.EXE", "D/PROJ", "<Alt-V>s<Snap><Esc><Alt-X>");
    CHECK(snap_has("DOSDev's setting (DOS's own size)"), "...in DOSDev with no DOSDEV_SCREEN, DOSDev's setting is DOS's own size");
    unsetenv("DOSDEV_THEME");

    write_ini("screen = 132x60\n");
    setenv("DOSDEV_SCREEN", "132x43", 1);
    look_reset();
    t_size_fail = 1;                   /* DS.INI's size refused by the display */
    start_as("C:\\CFG\\DS.EXE", "D/PROJ", "<Snap><Alt-X>");
    CHECK(tk_cols == 132 && tk_rows == 43 && !snap_has("could not"), "DS.INI's size refused: DOSDev's next, nothing said");
    unsetenv("DOSDEV_SCREEN");
    write_ini("screen = 132x60\n");
    look_reset();
    t_lines_ok = 0;
    start_as("C:\\CFG\\DS.EXE", "D/PROJ", "<Snap><Alt-X>");
    CHECK(tk_cols == 80 && tk_rows == 25 && snap_has("F1 Help"), "a saved size the display can't show: DOS's, nothing said");
    unlink(at("C/CFG/DS.INI"));
    rmdir(at("C/CFG"));
    look_reset();
}

/* TK's key order: the menus (Alt+letter, F10), then the menu items' F,
 * Ctrl and Alt keys, then DS's own keys, then the items' other keys
 * (Enter, Space). Checked in each place a key can land. */
static int command_in(const char *rel, const char *script)
{
    char s[200];
    reset();
    ncmds = 0;
    t_command_hook = record_command;
    snprintf(s, sizeof s, "%s<Esc><Alt-X>", script);
    start_in(rel, s);
    t_command_hook = NULL;
    return ncmds > 0 ? cmds[0] : -1;
}

static int record_and_do(int cmd)
{
    if (ncmds < 64)
        cmds[ncmds++] = cmd;
    return 0;
}

/* ---- DS 0.4: two ways out, DX for what DS can't open, Esc drops ------------------ */

static void test_ds04(void)
{
    puts("DS 0.4: two ways out, DX, carrying");
    reset();
    unsetenv("DOSDEV_BACK");
    CHECK(start_in_st("D/PROJ", "<Alt-F><Snap><Esc><Alt-X>") == 0 && snap_has(" Exit ") && !snap_has("Exit to DOS"),
          "from a DOS prompt: File > Exit (Alt+X), exit code 0");
    setenv("DOSDEV_BACK", "1", 1);
    reset();
    CHECK(start_in_st("D/PROJ", "<Alt-F><Snap><Esc><Alt-X>") == 100 && snap_has("Exit to DOSDev") && snap_has("Exit to DOS "),
          "started by DOSDev's menu: Exit to DOSDev (Alt+X) ends with 100, so DOSDev's menu is back");
    reset();
    CHECK(start_in_st("D/PROJ", "<Alt-F>s") == 0, "...File > Exit to DOS ends with 0, at the DOS prompt");
    unsetenv("DOSDEV_BACK");

    /* DX for a file DS can't open */
    make_runs();
    mkdir(at("E/BIN"), 0755);
    run_reset();
    start_in("D/RUNS", "da\n<Snap>\n<Alt-X>");
    CHECK(t_nruns == 0 && snap_has("F4 opens it in DE"), "without DX: Enter on DATA.BIN says what it is, as before");
    make_file("E/BIN/DX.EXE", 100, 0);
    run_reset();
    start_in("D/RUNS", "da\n<Snap><Alt-X>");
    CHECK(snap_has("Enter shows it in DX") && t_nruns == 1 && ran(0, "E:\\BIN\\DX.EXE DATA.BIN", 0, "D:\\RUNS"),
          "with E:\\BIN\\DX.EXE: the status row says Enter shows it in DX, and Enter runs DX on it, no pause");
    run_reset();
    start_in("D/RUNS", "main.c\n<Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "DE MAIN.C", 0, "D:\\RUNS"), "...a source file still opens in DE");
    run_reset();
    start_in("D/RUNS", "main.e<Alt-F>w<Snap><Down>\n<Alt-X>");
    CHECK(snap_has("Editor (DE)") && snap_has("Inspector (DX)") && t_nruns == 1
          && ran(0, "E:\\BIN\\DX.EXE MAIN.EXE", 0, "D:\\RUNS"), "File > Open with: DE or DX; DX on a program");
    run_reset();
    start_in("D/RUNS", "da<Alt-F>w\n<Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "DE DATA.BIN", 0, "D:\\RUNS"), "...DE on any file");
    run_reset();
    start_in("D/RUNS", "da<Alt-F>w<Esc><Alt-X>");
    CHECK(t_nruns == 0, "...Esc opens nothing");
    unlink(at("E/BIN/DX.EXE"));
    make_file("C/DOSDEV/DX.EXE", 100, 0);
    run_reset();
    start_in("D/RUNS", "da\n<Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "C:\\DOSDEV\\DX.EXE DATA.BIN", 0, "D:\\RUNS"), "...or DX found on the PATH");
    unlink(at("C/DOSDEV/DX.EXE"));
    run_reset();
    start_in("D/RUNS", "da<Alt-F>w<Snap><Esc><Alt-X>");
    CHECK(snap_has("Editor (DE)") && !snap_has("(DX)"), "without DX, Open with offers DE alone");

    /* Esc drops what is carried */
    make_ops();
    reset();
    start_in("D/OPS/A", "<Down><Ctrl-C><Snap><Esc><Alt-X>");
    CHECK(snap_has("Carrying 1 to copy") && !screen_has(23, "Carrying"), "Esc drops what is carried");
    work_drop();
}

/* ---- DS 0.4 review fixes -------------------------------------------------------------- */

static void test_ds04_review(void)
{
    puts("DS 0.4 review: what a child gets, what it says, a skip, a big carry");
    make_runs();
    mkdir(at("E/BIN"), 0755);
    make_file("E/BIN/DX.EXE", 100, 0);

    /* a program DS starts doesn't get DOSDEV_BACK (TK's tk_exec) */
    setenv("DOSDEV_BACK", "1", 1);
    run_reset();
    start_in("D/RUNS", "da\n<Alt-X>");
    CHECK(t_nruns == 1 && !strcmp(t_runs[0].back, ""), "started by DOSDev's menu, DS runs DX with DOSDEV_BACK empty: DX shows one Exit");
    run_reset();
    start_in("D/RUNS", "main.c\n<Alt-X>");
    CHECK(t_nruns == 1 && !strcmp(t_runs[0].back, "") && getenv("DOSDEV_BACK") && !strcmp(getenv("DOSDEV_BACK"), "1"),
          "...DE too; and DS's own is 1 again after");
    unsetenv("DOSDEV_BACK");

    /* DX or DE that ends with an error: DS says so */
    run_reset();
    t_run_status = 1;
    start_in("D/RUNS", "da\n<Snap>\n<Alt-X>");
    CHECK(t_nruns == 1 && snap_has("DX couldn't show DATA.BIN") && snap_has("code 1"),
          "DX ends with 1 (it couldn't open the file): DS says so, as DX's own words went with DOS's screen");
    run_reset();
    t_run_status = 2;
    start_in("D/RUNS", "main.c\n<Snap>\n<Alt-X>");
    CHECK(t_nruns == 1 && snap_has("DE ended with code 2"), "...DE too");
    run_reset();
    start_in("D/RUNS", "da\n<Snap><Alt-X>");
    CHECK(t_nruns == 1 && !snap_has("couldn't show"), "...and nothing is said when it ends with 0");

    /* a name DOS or DJGPP would read as something else */
    make_file("D/RUNS/@LIST.BMP", 10, 0);
    make_file("D/RUNS/-CHECK.BMP", 10, 0);
    run_reset();
    start_in("D/RUNS", "@\n<Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "E:\\BIN\\DX.EXE /SHOW .\\@LIST.BMP", 0, "D:\\RUNS"),
          "a name that begins with @ goes as .\\@LIST.BMP (DJGPP reads @NAME as a list of arguments)");
    run_reset();
    start_in("D/RUNS", "-\n<Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "E:\\BIN\\DX.EXE /SHOW .\\-CHECK.BMP", 0, "D:\\RUNS"), "...and one that begins with - (an option)");
    unlink(at("D/RUNS/@LIST.BMP"));
    unlink(at("D/RUNS/-CHECK.BMP"));

    /* Open with: different first letters, so each can be chosen by its letter */
    run_reset();
    start_in("D/RUNS", "da<Alt-F>w<Snap>i<Alt-X>");
    CHECK(snap_has("Editor (DE)") && snap_has("Inspector (DX)") && t_nruns == 1 && ran(0, "E:\\BIN\\DX.EXE DATA.BIN", 0, "D:\\RUNS"),
          "Open with: Editor (DE) and Inspector (DX); I takes DX");
    run_reset();
    start_in("D/RUNS", "da<Alt-F>we<Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "DE DATA.BIN", 0, "D:\\RUNS"), "...E takes DE");
    make_file("D/RUNS/HERO.SPR", 266, 0);
    make_file("E/BIN/DP.EXE", 100, 0);
    run_reset();
    start_in("D/RUNS", "hero<Alt-F>w<Snap>p<Alt-X>");
    CHECK(snap_has("Paint (DP)") && t_nruns == 1 && ran(0, "E:\\BIN\\DP.EXE", 0, "D:\\RUNS")
          && !strcmp(sel_name(), "HERO.SPR"), "Paint runs in the project and restores the selected sprite");
    run_reset();
    start_in("D/RUNS", "hero\n<Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "E:\\BIN\\DX.EXE HERO.SPR", 0, "D:\\RUNS"), "Enter still inspects a sprite");
    make_file("D/RUNS/OTHER.SPR", 266, 0);
    run_reset();
    start_in("D/RUNS", "other<Alt-F>w<Snap><Esc><Alt-X>");
    CHECK(!snap_has("Paint (DP)") && !t_nruns, "DP cannot open arbitrary names yet");
    unlink(at("E/BIN/DX.EXE"));
    run_reset();
    start_in("D/RUNS", "hero<Alt-F>wp<Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "E:\\BIN\\DP.EXE", 0, "D:\\RUNS"), "Paint works without DX");
    unlink(at("E/BIN/DP.EXE"));
    run_reset();
    start_in("D/RUNS", "hero<Alt-F>w<Snap><Esc><Alt-X>");
    CHECK(!snap_has("Paint (DP)") && !t_nruns, "without Paint, Escape launches nothing");
    unlink(at("D/RUNS/HERO.SPR"));
    unlink(at("D/RUNS/OTHER.SPR"));


    /* a copy where everything was skipped keeps what is carried */
    make_ops();
    make_text("D/OPS/B/ONE.TXT", "old", 0, 0);
    reset();
    start_in("D/OPS/A", "<Down><Ctrl-C><Alt-X>");
    reset();
    start_in("D/OPS/B", "<Ctrl-V>s<Alt-X>");
    CHECK(holds("D/OPS/B/ONE.TXT", "old") && screen_has(23, "Carrying 1 to copy"),
          "a copy you skipped: nothing copied, and the file is still carried (the manual: put down whole)");
    work_drop();

    /* Esc on a big carry says so */
    make_text("D/OPS/A/THREE.TXT", "third", 0, 0);
    reset();
    start_in("D/OPS/A", "<Down><Space><Space><Space><Ctrl-C><Snap><Esc><Alt-X>");
    t_use_snap();
    CHECK(screen_has(23, "Carrying 3 to copy"), "(three carried)");
    reset();
    start_in("D/OPS/A", "<Down><Space><Space><Space><Ctrl-C><Esc><Snap><Alt-X>");
    CHECK(snap_has("dropped") && !screen_has(23, "Carrying"), "Esc on three or more carried: the status row says they were dropped");
    reset();
    start_in("D/OPS/A", "<Down><Ctrl-C><Esc><Snap><Alt-X>");
    CHECK(!snap_has("dropped"), "...one: nothing said");
    work_drop();
}

/* ---- DS 0.4.1: from two walk-throughs of DOSDev 0.21.0 ----------------------------- */

static void test_ds041(void)
{
    puts("DS 0.4.1: a copy's name, text with no ending, DX shows pictures, F3");
    make_runs();
    mkdir(at("E/BIN"), 0755);
    make_file("E/BIN/DX.EXE", 100, 0);
    make_file("D/RUNS/PIC.BMP", 100, 0);
    make_text("D/RUNS/LIST.IGN", "*.o\nbuild/\n", 0, 0);   /* (.gitignore is hidden in the stand-in) */
    make_text("D/RUNS/NOTES", "Some words, in lines.\r\nMore words.\r\n", 0, 0);

    /* 3: a text file with no ending DS knows */
    run_reset();
    start_in("D/RUNS", "list.<Down><Up><Snap>\n<Alt-X>");
    t_use_snap();
    CHECK(screen_has(23, "Text") && screen_has(23, "Enter opens it in DE") && t_nruns == 1 && ran(0, "DE LIST.IGN", 0, "D:\\RUNS"),
          "LIST.IGN (an ending DS doesn't know) holds text: the status row says Text, Enter opens it in DE");
    CHECK(t_snap_has("build/"), "...and the preview shows its lines");
    run_reset();
    start_in("D/RUNS", "notes\n<Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "DE NOTES", 0, "D:\\RUNS"), "...NOTES, no ending at all: DE too");
    run_reset();
    start_in("D/RUNS", "da<Down><Up><Snap>\n<Alt-X>");
    t_use_snap();
    CHECK(screen_has(23, "Enter shows it in DX") && ran(0, "E:\\BIN\\DX.EXE DATA.BIN", 0, "D:\\RUNS"),
          "...a file that isn't text still goes to DX");

    /* 4: a picture goes to DX with /SHOW: DX shows the picture first */
    run_reset();
    start_in("D/RUNS", "pic\n<Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "E:\\BIN\\DX.EXE /SHOW PIC.BMP", 0, "D:\\RUNS"), "Enter on PIC.BMP: DX /SHOW PIC.BMP");

    /* 5: F3 shows the lit file in DX, whatever it is */
    run_reset();
    start_in("D/RUNS", "main.e<F3><Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "E:\\BIN\\DX.EXE MAIN.EXE", 0, "D:\\RUNS"), "F3 on MAIN.EXE: DX shows its bytes (Enter would run it)");
    run_reset();
    start_in("D/RUNS", "main.c<F3><Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "E:\\BIN\\DX.EXE /TEXT MAIN.C", 0, "D:\\RUNS"), "...F3 on MAIN.C: DX too, in its text view (DS 0.4.2)");
    run_reset();
    start_in("D/RUNS", "pic<F3><Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "E:\\BIN\\DX.EXE /SHOW PIC.BMP", 0, "D:\\RUNS"), "...F3 on a picture: /SHOW");
    run_reset();
    start_in("D/RUNS", "<Alt-F><Snap><Esc><Alt-X>");
    CHECK(snap_has("View in DX") && snap_has("F3") && screen_has(24, "F3 View"), "File > View in DX (F3), and F3 View on the key row");
    unlink(at("E/BIN/DX.EXE"));
    run_reset();
    start_in("D/RUNS", "main.e<F3><Snap>\n<Alt-X>");
    CHECK(t_nruns == 0 && snap_has("DX isn't there"), "...without DX, F3 says so");
    run_reset();
    start_in("D/RUNS", "<Alt-X>");
    CHECK(!screen_has(24, "F3 View"), "...and the key row has no F3");
    unlink(at("D/RUNS/PIC.BMP"));
    unlink(at("D/RUNS/LIST.IGN"));
    unlink(at("D/RUNS/NOTES"));

    /* 1: a copy into the folder it came from: its name asked, 8.3 */
    make_ops();
    reset();
    start_in("D/OPS/A", "one<Ctrl-C><Ctrl-V><Snap>\n<Alt-X>");
    CHECK(snap_has("ONE2.TXT") && holds("D/OPS/A/ONE2.TXT", "hello") && holds("D/OPS/A/ONE.TXT", "hello")
          && !there("D/OPS/A/Copy of ONE.TXT") && !screen_has(23, "Carrying"),
          "Ctrl+C, Ctrl+V in the same folder: the copy's name is asked, ONE2.TXT offered; Enter makes it, nothing carried");
    reset();
    start_in("D/OPS/A", "one<Ctrl-C><Ctrl-V><Snap>\n<Alt-X>");
    CHECK(snap_has("ONE3.TXT") && holds("D/OPS/A/ONE3.TXT", "hello"), "...the next free number: ONE3.TXT");
    reset();
    start_in("D/OPS/A", "one<Ctrl-C><Ctrl-V><Esc><Alt-X>");
    CHECK(!there("D/OPS/A/ONE4.TXT") && screen_has(23, "Carrying 1 to copy"), "...Esc: nothing copied, still carried");
    work_drop();
    reset();
    start_in("D/OPS/A", "one<Ctrl-C><Ctrl-V>TWO.TXT\n<Snap>\n\n<Alt-X>");
    CHECK(snap_has("TWO.TXT is already there.") && holds("D/OPS/A/TWO.TXT", "second"),
          "...a name that is there: the usual question, Enter (Stop) replaces nothing");
    work_drop();
    reset();
    start_in("D/OPS/A", "one<Ctrl-C><Ctrl-V>one.txt\n<Snap>\n<Alt-X>");
    CHECK(snap_has("original. Nothing was copied") && holds("D/OPS/A/ONE.TXT", "hello") && screen_has(23, "Carrying 1 to copy"),
          "...the original's own name: refused, nothing done, still carried");
    work_drop();
    make_text("D/OPS/A/LONGNAME.TXT", "8.3", 0, 0);
    reset();
    start_in("D/OPS/A", "longn<Ctrl-C><Ctrl-V><Snap>\n<Alt-X>");
    CHECK(snap_has("LONGNAM2.TXT") && holds("D/OPS/A/LONGNAM2.TXT", "8.3"), "...LONGNAME.TXT: LONGNAM2.TXT, eight characters");
    reset();
    start_in("D/OPS/A", "<Home><Down>t<Ctrl-C><Ctrl-V><Snap>\n<Alt-X>");
    CHECK(snap_has("T2") && holds("D/OPS/A/T2/U/V/deep.txt", "deep"), "...a folder T: T2");
    work_drop();
}

/* DX 0.3 and older don't know /SHOW: they end with 1 ("DX opens one file") */
static void hook_old_dx(const char *cmd)
{
    t_run_status = strstr(cmd, "/SHOW") ? 1 : 0;
}

static void test_ds041_review(void)
{
    int a, b;
    puts("DS 0.4.1 review: the copy box's names, an older DX, the list's look");
    make_runs();
    mkdir(at("E/BIN"), 0755);
    make_file("E/BIN/DX.EXE", 100, 0);
    make_file("D/RUNS/PIC.BMP", 100, 0);
    make_text("D/RUNS/LIST.IGN", "*.o\nbuild/\n", 0, 0);

    /* M5: DX older than 0.3.1 */
    run_reset();
    t_run_hook = hook_old_dx;
    start_in("D/RUNS", "pic\n<Snap><Alt-X>");
    t_run_hook = NULL;
    CHECK(t_nruns == 2 && ran(0, "E:\\BIN\\DX.EXE /SHOW PIC.BMP", 0, "D:\\RUNS") && ran(1, "E:\\BIN\\DX.EXE PIC.BMP", 0, "D:\\RUNS")
          && !snap_has("couldn't show"), "a DX that doesn't know /SHOW (it ends with 1): DS runs DX PIC.BMP, and says nothing");
    run_reset();
    t_run_status = 1;
    start_in("D/RUNS", "pic\n<Snap>\n<Alt-X>");
    CHECK(t_nruns == 2 && snap_has("DX couldn't show PIC.BMP"), "...and when that ends with 1 too, DS says so, once");

    /* M6: the list's look comes from the name alone (icons on) */
    look_reset();
    start_in("D/RUNS", "list.<Down><Up>da<Alt-X>");
    a = mid_row("LIST.IGN");
    b = mid_row("PIC.BMP");
    CHECK(a > 0 && b > 0 && attr_at(a, MID_NAME) == attr_at(b, MID_NAME)
          && t_screen[a * t_cols + MID_NAME - 1] == t_screen[b * t_cols + MID_NAME - 1],
          "LIST.IGN, read as text while lit, looks as PIC.BMP does in the list once the bar has gone on");
    unlink(at("D/RUNS/PIC.BMP"));
    unlink(at("D/RUNS/LIST.IGN"));
    unlink(at("E/BIN/DX.EXE"));

    /* M1: a folder's copy given the name of a folder that is there */
    make_ops();
    mkdir(at("D/OPS/A/W"), 0755);
    reset();
    start_in("D/OPS/A", "<Home><Down>t<Ctrl-C><Ctrl-V>W\n<Snap>\n<Esc><Alt-X>");
    CHECK(snap_has("W is already there") && !there("D/OPS/A/W/U") && screen_has(23, "Carrying 1 to copy"),
          "a folder's copy named as a folder that is there: said, asked again (Esc: nothing put down, still carried)");
    work_drop();

    /* M2: on a drive without long names, an 8.3 name, as Rename asks */
    t_lfn = 0;
    reset();
    start_in("D/OPS/A", "one<Ctrl-C><Ctrl-V>ALONGERNAME.TEXT\n<Snap>\n<Esc><Alt-X>");
    t_lfn = 1;
    CHECK(snap_has("up to 8 characters") && !there("D/OPS/A/ALONGERNAME.TEXT") && !there("D/OPS/A/ALONGERN.TEX"),
          "without long names: ALONGERNAME.TEXT is refused, as Rename refuses it, and asked again");
    work_drop();

    /* S1: names DOS keeps for its devices */
    reset();
    start_in("D/OPS/A", "one<Ctrl-C><Ctrl-V>NUL.TXT\n<Snap>\n<Esc><Alt-X>");
    CHECK(snap_has("DOS keeps") && !there("D/OPS/A/NUL.TXT"), "the copy box refuses NUL.TXT: a name DOS keeps for a device");
    work_drop();
    reset();
    start_in("D/OPS/A", "<F7>con\n<Snap>\n<Alt-X>");
    CHECK(snap_has("DOS keeps") && !there("D/OPS/A/con"), "...New folder refuses CON");
    reset();
    start_in("D/OPS/A", "one<F6>com1\n<Snap>\n<Alt-X>");
    CHECK(snap_has("DOS keeps") && there("D/OPS/A/ONE.TXT"), "...Rename refuses COM1");

    /* S2: another name for the original itself (here a link; on DOS its short alias) */
    if (symlink("ONE.TXT", at("D/OPS/A/ALIAS.TXT")) == 0) {
        reset();
        start_in("D/OPS/A", "one<Ctrl-C><Ctrl-V>ALIAS.TXT\n<Snap>\n<Alt-X>");
        CHECK(snap_has("original. Nothing was copied") && holds("D/OPS/A/ONE.TXT", "hello") && screen_has(23, "Carrying 1 to copy"),
              "a name that is the original under another name (LONGFI~1.TXT): refused as the original, nothing copied");
        unlink(at("D/OPS/A/ALIAS.TXT"));
        work_drop();
    }
}

/* ---- DS 0.4.2: from the second round of walk-throughs ---------------------------- */

static void test_ds042(void)
{
    puts("DS 0.4.2: DOSBox-X's folder lists, DX's text view, devices");

    /* 1: Ctrl+R, and coming back from a program, have DOSBox-X read the drive again */
    make_runs();
    setenv("DOSDEV_THEME", "midnight", 1);
    run_reset();
    t_rescans = 0;
    start_in("D/RUNS", "<Ctrl-R><Alt-X>");
    CHECK(t_rescans == 1 && t_rescan_drive == 'D', "in DOSDev, Ctrl+R has DOSBox-X read drive D again first (a file put in from Linux)");
    run_reset();
    t_rescans = 0;
    start_in("D/RUNS", "main.c\n<Alt-X>");
    CHECK(t_nruns == 1 && t_rescans == 1, "...and so does coming back from DE (or DX, or a program)");
    run_reset();
    t_rescans = 0;
    start_in("D/RUNS", "<F7>NEWDIR\n<Alt-X>");
    CHECK(t_rescans == 0, "...not DS's own file work: DOSBox-X knows what DOS did");
    unsetenv("DOSDEV_THEME");
    rmdir(at("D/RUNS/NEWDIR"));

    /* 3: F3 on a text file: DX's text view */
    mkdir(at("E/BIN"), 0755);
    make_file("E/BIN/DX.EXE", 100, 0);
    make_text("D/RUNS/LIST.IGN", "*.o\n", 0, 0);
    run_reset();
    start_in("D/RUNS", "main.c<F3><Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "E:\\BIN\\DX.EXE /TEXT MAIN.C", 0, "D:\\RUNS"), "F3 on MAIN.C: DX /TEXT MAIN.C, its text");
    run_reset();
    start_in("D/RUNS", "list.<F3><Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "E:\\BIN\\DX.EXE /TEXT LIST.IGN", 0, "D:\\RUNS"), "...a file read as text, too");
    run_reset();
    start_in("D/RUNS", "main.e<F3><Alt-X>");
    CHECK(t_nruns == 1 && ran(0, "E:\\BIN\\DX.EXE MAIN.EXE", 0, "D:\\RUNS"), "...a program: its bytes, no switch");
    run_reset();
    t_run_hook = hook_old_dx;
    start_in("D/RUNS", "main.c<F3><Snap><Alt-X>");
    t_run_hook = NULL;
    CHECK(t_nruns == 1 && !snap_has("couldn't show"), "(an older DX's answer to /SHOW only is looked at: /TEXT ends with 0 here)");
    run_reset();
    t_run_status = 0;
    unlink(at("E/BIN/DX.EXE"));
    unlink(at("D/RUNS/LIST.IGN"));

    make_ops();
    /* 5: devices, as DOS has them; the name's validity before "is it the original" */
    reset();
    start_in("D/OPS/A", "<F7>COM9\n<Alt-X>");
    CHECK(there("D/OPS/A/COM9"), "COM9 is no device in DOS: New folder makes it");
    reset();
    start_in("D/OPS/A", "<F7>lpt3\n<Snap>\n<Alt-X>");
    CHECK(snap_has("DOS keeps") && !there("D/OPS/A/LPT3"), "...LPT3 is, and is refused");
    reset();
    start_in("D/OPS/A", "two<Ctrl-C><Ctrl-V>..\\A\\TWO.TXT\n<Snap>\n<Esc><Alt-X>");
    CHECK(snap_has("can't be the copy's name") && !snap_has("Nothing was copied") && screen_has(23, "Carrying 1 to copy"),
          "the copy box: a path that leads to the original (..\\A\\TWO.TXT) is no name: said so first, and asked again");
    work_drop();
}

/* DS /CHECK FILE, for DOSDev's build: starts and stops with no key, and
 * says so in FILE. */
static void test_check(void)
{
    char a0[] = "DS.EXE", a1[] = "/CHECK", a2[] = "D:\\CHECKED.TXT", line[40] = "";
    char *argv[] = { a0, a1, a2, NULL };
    FILE *f;
    int st;
    puts("DS /CHECK FILE");
    reset();
    keys("");
    st = ds_main(3, argv);
    f = fopen(at("D/CHECKED.TXT"), "rb");
    if (f) {
        if (!fgets(line, sizeof line, f))
            line[0] = 0;
        fclose(f);
    }
    CHECK(st == 0 && t_inits == 1 && t_dones == 1 && t_extra == 0 && !strcmp(line, "DS 0.6.0 ok\n"),
          "DS /CHECK FILE: the screen taken and given back, no key read, \"DS 0.6.0 ok\" in FILE, status 0");
    unlink(at("D/CHECKED.TXT"));
}

static void test_key_order(void)
{
    static const struct { const char *keys; int cmd; } list[] = {
        { "<F4>", C_EDIT }, { "<F6>", C_RENAME }, { "<F7>", C_NEWDIR }, { "<F8>", C_DELETE }, { "<F9>", C_BUILD },
        { "<F1>", C_MANUAL }, { "<Ctrl-C>", C_COPY }, { "<Ctrl-X>", C_CUT }, { "<Ctrl-V>", C_PASTE },
        { "<Ctrl-R>", C_REREAD }, { "<Del>", C_DELETE }, { "<Space>", C_MARK }, { "gf\n", C_OPEN },
    };
    static const struct { const char *keys; int cmd; } pv[] = {
        { "<F4>", C_EDIT }, { "<F8>", C_DELETE }, { "<F1>", C_MANUAL }, { "<Ctrl-C>", C_COPY }, { "<Ctrl-R>", C_REREAD },
        { "<Alt-F>e", C_EDIT },
    };
    char what[160];
    int i, got;
    puts("TK's key order, in every place");
    for (i = 0; i < (int)(sizeof list / sizeof list[0]); i++) {
        got = command_in("D/PROJ", list[i].keys);
        snprintf(what, sizeof what, "the columns: %s gives command %d (got %d)", list[i].keys, list[i].cmd, got);
        CHECK(got == list[i].cmd, what);
    }
    make_scroll();
    for (i = 0; i < (int)(sizeof pv / sizeof pv[0]); i++) {
        snprintf(what, sizeof what, "lo<Tab>%s", pv[i].keys);
        got = command_in("D/SCROLL", what);
        snprintf(what, sizeof what, "the preview with the focus: %s gives command %d (got %d)", pv[i].keys, pv[i].cmd, got);
        CHECK(got == pv[i].cmd, what);
    }
    CHECK(command_in("D/SCROLL", "lo<Tab><Down><Space><PgDn><Home><End>") == C_EXIT,
          "...where its own keys (Up, Down, PgUp, PgDn, Home, End, Space) scroll and give no command");
    CHECK(command_in("D/PROJ", "<F2><F8><Ctrl-C><F4><Esc>") == C_EXIT,
          "the drive list: F, Ctrl and Alt keys do nothing while it is open");
    reset();
    ncmds = 0;
    t_command_hook = record_and_do;
    start_in("D/PROJ", "<F7><F8><Ctrl-V><F4><Esc><Alt-X>");
    t_command_hook = NULL;
    CHECK(ncmds == 2 && cmds[0] == C_NEWDIR && cmds[1] == C_EXIT,
          "a dialog (New folder): F and Ctrl keys do nothing while it is open");
    CHECK(command_in("D/PROJ", "<Alt-F><F8><Esc>") == C_EXIT, "an open menu: an item's F key does nothing until it closes");
    CHECK(command_in("D/PROJ", "<F10><Enter>\n") == C_OPEN && command_in("D/PROJ", "<F10><Left><Enter>\n") == C_ABOUT,
          "F10 opens the File menu first (the system menu is to its left)");
    CHECK(command_in("D/PROJ", "ma") == C_EXIT && panel_sel() && !strcmp(panel_sel()->name, "MAIN.C"),
          "plain letters are DS's own: typing to find, not menu letters");
}

static void test_look(void)
{
    int r, a, b, t, ok;
    puts("How it looks");
    look_reset();
    start_in("D/LOOK", "B<Alt-X>");
    r = mid_row("SUB");
    CHECK(attr_at(r, MID_NAME) == tk_attr[TK_A_KEYWORD] && attr_at(r, 18) == tk_attr[TK_A_KEYWORD], "a folder's name, and its icon, in the folders' colour");
    CHECK(attr_at(mid_row("PRJ"), MID_NAME) == tk_attr[TK_A_TEXT], "...a project's in the projects'");
    CHECK(attr_at(mid_row("C.EXE"), MID_NAME) == tk_attr[TK_A_STRING] && attr_at(mid_row("D.BAT"), MID_NAME) == tk_attr[TK_A_STRING],
          "...programs and batch files in their own");
    CHECK(attr_at(mid_row("A.C"), MID_NAME) == tk_attr[TK_A_COMMENT] && attr_at(mid_row("E.BIN"), MID_NAME) == tk_attr[TK_A_COMMENT],
          "...other files in a calmer one");
    ok = 1;
    for (t = 1; t < TK_NTHEMES; t++) {
        tk_theme_set(t);
        if (kind_attr(K_FOLDER) == kind_attr(K_OTHER) || kind_attr(K_PROJECT) == kind_attr(K_OTHER)
            || (kind_attr(K_OTHER) & 0xF0) != (tk_attr[TK_A_TEXT] & 0xF0) || (kind_attr(K_FOLDER) & 0xF0) != (tk_attr[TK_A_TEXT] & 0xF0))
            ok = 0;
    }
    CHECK(ok, "...in every theme: on the column's background, folders apart from files");

    /* the lit button */
    reset();
    ui_open();
    keys("");
    tk_ask("Delete", "Delete MAIN.C?", "~D~elete|Cancel", 1);
    use_snap();
    r = screen_find("Cancel");
    a = r > 0 ? col_of(r, "Delete") : -1;
    b = r > 0 ? col_of(r, "Cancel") : -1;
    CHECK(r > 0 && char_at(r, b - 2) == 0x10 && char_at(r, b + 7) == 0x11, "the lit button is marked at both ends");
    CHECK(a > 0 && char_at(r, a - 2) == ' ' && (attr_at(r, a) & 0xF0) != (attr_at(r, b) & 0xF0),
          "...and the other is not, on another colour");
    t_nkeys = t_kpos = t_extra = 0;

    /* the manual inside the desktop */
    look_reset();
    start_in("D/PROJ", "<F1><Snap><Esc><Alt-X>");
    use_snap();
    CHECK(attr_at(23, 40) == tk_attr[TK_A_STATUS] && screen_has(24, "F1 Help") && attr_at(22, 79) != tk_attr[TK_A_STATUS],
          "the manual's window and its shadow stay above the status row");
    CHECK(char_at(21, 2) == TK_CH_BLL, "...its bottom edge on the desktop's last row but one");

    /* the Go menu's drives */
    look_reset();
    start_in("D/PROJ", "<Alt-G><Snap><Esc><Alt-X>");
    use_snap();
    r = screen_find(" C: ");
    CHECK(r > 0 && !screen_has(r, "F2") && !screen_has(screen_find(" D: "), "F2"), "Go's drives show no key");
}

/* The Learner (DL), over DS: Alt+L, and Help's item. */
static void test_learner(void)
{
    puts("The Learner");
    mkdir(at("D/LRN"), 0755);
    mkdir(at("D/LRN/SHELF"), 0755);
    mkdir(at("D/LRN/EMPTY"), 0755);
    make_text("D/LRN/project.ini", "[project]\nname=Learning\n", 0, 0);
    make_text("D/LRN/LESSON.MD", "# Drawing lines\n\n## Idea: What a line is\n\nThe pixels closest to it.\n\n"
              "## Build: The loop\n\n```c file=MAIN.C\nint x;\n```\n", 0, 0);
    make_text("D/LRN/SHELF/D001.TXT", "The manual's words.\n", 0, 0);
    make_text("D/LRN/SHELF/INDEX.DL", "Manuals\tA manual\tD001.TXT\tmanual:one\n", 0, 0);
    setenv("DOSDEV_LEARN", at("D/LRN/SHELF"), 1);

    dl_tk_done();
    reset();
    start_in("D/LRN", "<Alt-L><Snap><Esc><Alt-X>");
    CHECK(snap_has(" Drawing lines ") && snap_has("Idea") && snap_has("What a line is")
          && snap_has("The pixels closest to it.") && snap_has(" 1/2 "), "Alt+L shows the lesson of the project DS is in");
    reset();
    start_in("D/LRN", "<Alt-L><Right><Snap><Alt-L><Alt-X>");
    CHECK(snap_has("Build") && snap_has("MAIN.C") && snap_has("int x;") && snap_has(" 2/2 "), "Right turns to the next step");
    reset();
    start_in("D/LRN", "<Alt-L><Snap><Esc><Alt-X>");
    CHECK(snap_has(" 2/2 "), "...and the place is kept");
    reset();
    start_in("D/LRN", "<Alt-L>c<Snap><Down><Down>\n<Snap><Esc><Alt-X>");
    CHECK(snap_has("The manual's words."), "C shows the list, and Enter reads the document lit");
    reset();
    start_in("D/LRN", "<Alt-L>c<Snap><Esc><Esc><Alt-X>");
    CHECK(snap_has(" Learner ") && snap_has("This project") && snap_has("Its lesson") && snap_has("Manuals")
          && snap_has("A manual"), "...the list has the project's own and the shelf's");
    reset();
    ncmds = 0;
    t_command_hook = record_command;
    start_in("D/LRN", "<Alt-H>l<Alt-X>");
    t_command_hook = NULL;
    CHECK(ncmds >= 1 && cmds[0] == C_LEARNER, "Help > The Learner is the same command");

    dl_tk_done();
    unsetenv("DOSDEV_LEARN");
    reset();
    start_in("D/LRN/EMPTY", "<Alt-L><Snap><Esc><Alt-X>");
    CHECK(snap_has("Drawing lines"), "in a folder of a project, the project's lesson");
    dl_tk_done();
    reset();
    start_in("D", "<Alt-L><Snap><Esc><Alt-X>");
    CHECK(snap_has("nothing to read"), "with nothing to read, the Learner says so");
    dl_tk_done();
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 0);  /* what passed is seen even if a test stops the run */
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
    test_preview_scroll();
    test_preview_cpp();
    test_key_row_double();
    test_manual();
    test_ops_copy();
    test_ops_safety();
    test_ops_conflicts();
    test_ops_same_name();
    test_ops_move();
    test_ops_delete();
    test_ops_names();
    test_ops_failing();
    test_progress();
    test_work_marks();
    test_work_paste();
    test_work_files();
    test_work_double();
    test_review_work();
    test_work_kept();
    clear_ops();
    test_icons();
    test_icons_run();
    test_lines();
    test_scroll_halves();
    test_settings();
    test_sizes();
    test_size_rule();
    test_key_order();
    test_ds04();
    test_ds04_review();
    test_ds041();
    test_ds041_review();
    test_ds042();
    test_check();
    test_look();
    test_learner();
    printf("\n%d passed, %d failed\n", passes, fails);
    return fails != 0;
}
