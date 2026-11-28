/* DS tests: scripted keys against DS's own code, on Linux, with the
 * stand-in platform in HOSTPLAT.C.
 *   dstest [WORKDIR]
 *
 * The first part is the harness every test uses: keys() queues keys from a
 * script, start() runs DS on them, and row_text(), screen_has(),
 * screen_find() and attr_at() read the last screen DS showed. Then one
 * section of tests for each part of DS, each a function main() calls. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "DS.H"

extern int t_keys[], t_nkeys, t_kpos, t_extra, t_rows, t_cols, t_shift, t_batch;
extern unsigned short t_screen[], t_snap[];
extern int t_crow, t_ccol, t_cursor, t_shows, t_snapped;
extern int t_init_fail, t_inits, t_dones;
extern int t_pal_calls, t_pal_set, t_pal_restores;
extern unsigned char t_pal[48];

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

/* Forget what the last script left: keys, counts, the screen. */
static void reset(void)
{
    t_nkeys = t_kpos = t_extra = t_snapped = 0;
    t_shows = t_inits = t_dones = 0;
    t_pal_calls = t_pal_set = t_pal_restores = 0;
    t_init_fail = t_batch = t_shift = 0;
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
            if (char_at(r, c) != ' ' || attr_at(r, c) != attr[A_TEXT])
                blank = 0;
    CHECK(blank, "between them is the empty desktop, in the theme's colours");

    reset();
    st = start("abc<Down><F5><Esc><Alt-X>");
    CHECK(st == 0 && t_kpos == 0 && t_extra == 0, "other keys do nothing yet, and Alt+X still ends it");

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

int main(int argc, char **argv)
{
    t_rows = 25;
    t_cols = 80;
    snprintf(dir, sizeof dir, "%s", argc > 1 ? argv[1] : "/tmp/dstest");
    mkdir(dir, 0755);
    test_start();
    test_palette();
    test_ui_rows();
    test_message();
    printf("\n%d passed, %d failed\n", passes, fails);
    return fails != 0;
}
