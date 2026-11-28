/* DS - starting and stopping, the main loop, and small helpers the other
 * files share. */
#include <ctype.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "DS.H"

int running;

/* What DS changed on the display, put back: the character shapes, the
 * colours DS found, then DOS's screen. When DS ends, when memory runs
 * out, and on a crash. */
static void restore_screen(void)
{
    plat_shapes_done();
    theme_done();
    plat_done();
}

/* ---- memory and names ------------------------------------------------------------- */

/* Out of memory: put the screen and colours back, say so, and end. */
static void out_of_memory(void)
{
    static int busy;
    if (!busy) {
        busy = 1;
        restore_screen();
    }
    fputs("DS: out of memory\n", stderr);
    exit(3);
}

void *xrealloc(void *p, size_t n)
{
    void *q = realloc(p, n ? n : 1);
    if (!q)
        out_of_memory();
    return q;
}

char *xstrdup(const char *s)
{
    size_t n = strlen(s) + 1;
    return memcpy(xrealloc(NULL, n), s, n);
}

int eq_nocase(const char *a, const char *b)
{
    for (; *a && *b; a++, b++)
        if (toupper((unsigned char)*a) != toupper((unsigned char)*b))
            return 0;
    return *a == *b;
}

const char *base_name(const char *path)
{
    const char *a = strrchr(path, '/'), *b = strrchr(path, '\\'), *c = strrchr(path, ':');
    const char *p = path;
    if (a && a + 1 > p) p = a + 1;
    if (b && b + 1 > p) p = b + 1;
    if (c && c + 1 > p) p = c + 1;
    return p;
}

/* 9214 as 9,214. */
void commas(long v, char *out)
{
    char d[24];
    int n = snprintf(d, sizeof d, "%ld", v), i, j = 0;
    for (i = 0; i < n; i++) {
        out[j++] = d[i];
        if (d[i] != '-' && (n - 1 - i) % 3 == 0 && i < n - 1)
            out[j++] = ',';
    }
    out[j] = 0;
}

int in_dosdev(void)
{
    const char *t = getenv("DOSDEV_THEME"), *p = getenv("DOSDEV_PALETTE");
    return (t && t[0]) || (p && p[0]);
}

/* ---- the mouse ---------------------------------------------------------------------- */

/* The last press, to tell a double press from two single ones. */
static int press_row = -1, press_col = -1;
static long press_ms;
int mouse_presses;

int mouse_press(int row, int col)
{
    long now = plat_ms();
    mouse_presses++;
    if (row == press_row && col == press_col && now - press_ms < DOUBLE_MS) {
        press_row = press_col = -1;    /* a third press is a single one */
        return M_DOUBLE;
    }
    press_row = row;
    press_col = col;
    press_ms = now;
    return M_PRESS;
}

/* ---- commands ----------------------------------------------------------------------- */

#ifdef DS_TEST
int (*t_command_hook)(int cmd);        /* the tests see each command first; 1 keeps it from being done */
#endif

void ds_screen(void)
{
    scr_init();
    icons_set(cfg_icons);
}

/* View's three settings: each takes effect at once and is written to
 * DS.INI (CONFIG.C) when it changed. */
static void view_lines(void)
{
    int want = SR >= 50 ? 25 : 50, was = cfg_lines;
    plat_lines(want);
    ds_screen();
    cfg_lines = SR >= 50 ? 50 : 25;
    if (SR != want)
        ui_message("50 lines", want == 50 ? "This screen can't show 50 lines, so DS stays as it is."
                                          : "This screen can't go back to 25 lines.");
    if (cfg_lines != was)
        config_save();
}

static void view_icons(void)
{
    int was = cfg_icons;
    cfg_icons = !icons_on;
    if (!icons_set(cfg_icons) && cfg_icons)
        ui_message("Icons", "This display can't change the shapes of characters, so DS shows plain ones "
                   "in front of the names.");
    if (cfg_icons != was)
        config_save();
}

static void view_hidden(void)
{
    cfg_hidden = !cfg_hidden;
    panel_reread();
    config_save();
}

#ifdef DS_TEST_CRASH
/* A test build's crash, to see that the screen is put back: an
 * instruction the processor doesn't have, as a bug could leave DS
 * running into. */
static void crash_now(void)
{
#if defined(__i386__) || defined(__x86_64__)
    __asm__ volatile ("ud2");
#endif
    raise(SIGILL);
}
#endif

void do_command(int cmd)
{
#ifdef DS_TEST
    if (t_command_hook && t_command_hook(cmd))
        return;
#endif
    if (cmd >= C_DRIVE && cmd < C_DRIVE + 26) {
        panel_drive('A' + cmd - C_DRIVE);
        return;
    }
    switch (cmd) {
    case C_OPEN:                       /* as Enter: a folder is gone into, a file opened */
        if (!panel_key(DK_ENTER))
            open_enter();
        break;
    case C_EDIT: open_edit(); break;
    case C_RUN: open_run(); break;
    case C_BUILD: open_build(); break;
    case C_EXIT:
        open_leave();
        running = 0;
        break;
    case C_UP: panel_up(); break;
    case C_PROJECTS: panel_visit("D:\\"); break;
    case C_GOTO: {
        char p[DS_PATH];
        snprintf(p, sizeof p, "%s", mid.dir);
        if (!ui_input("Go to a folder", "The folder's path, or a name in this one:", p, sizeof p))
            panel_visit(p);
        break;
    }
    case C_REREAD: panel_reread(); break;
    case C_MANUAL: ui_manual(NULL); break;
    case C_KEYS: ui_manual("The keys"); break;
    case C_ABOUT:
        ui_message("About DS", DS_NAME " " DS_VERSION "\n\nA text-mode file navigator for DOS, part of DOSDev."
                   "\n\nFree software under the GNU General Public License, version 2 or later.");
        break;
    case C_SHELL: open_shell(); break;
    /* File work: WORK.C asks, OPS.C does it. */
    case C_NEWDIR: work_newdir(); break;
    case C_RENAME: work_rename(); break;
    case C_DELETE: work_delete(); break;
    case C_MARK: work_mark(); break;
    case C_MARKALL: work_mark_all(); break;
    case C_COPY: work_pick(0); break;
    case C_CUT: work_pick(1); break;
    case C_PASTE: work_paste(); break;
    case C_DROP: work_drop(); break;
    case C_LINES50: view_lines(); break;
    case C_ICONS: view_icons(); break;
    case C_HIDDEN: view_hidden(); break;
#ifdef DS_TEST_CRASH
    case C_CRASH: crash_now(); break;
#endif
    default: break;
    }
}

/* The keys shown beside the menus' items. The columns take theirs first
 * (moving, typing to find, Enter on a folder, Backspace, F2). */
static const struct { int key, cmd; } shortcuts[] = {
    { DK_ENTER, C_OPEN }, { DK_F4, C_EDIT }, { DK_F9, C_BUILD }, { DK_F7, C_NEWDIR },
    { DK_F6, C_RENAME }, { DK_F8, C_DELETE }, { DK_DEL, C_DELETE }, { KM_ALT | 'X', C_EXIT },
    { ' ', C_MARK }, { KM_CTRL | 'C', C_COPY }, { KM_CTRL | 'X', C_CUT }, { KM_CTRL | 'V', C_PASTE },
    { KM_CTRL | 'R', C_REREAD }, { DK_F1, C_MANUAL },
#ifdef DS_TEST_CRASH
    { KM_ALT | DK_F12, C_CRASH },
#endif
    { 0, 0 }
};

/* ---- the screen and the main loop -------------------------------------------------- */

/* The key row: each item, its key, and when it is shown: always, only
 * when there is a project to build, or only when the preview can scroll
 * (Tab, which says where it goes: to the preview, or back to the list).
 * A press on an item is its key. Items that don't fit are left out from
 * the end. Tab comes before F10 Menu, so it is shown in a project's
 * folder too, where F9 Build takes room; there, on 80 columns, Alt+X
 * Exit is the one left out (File > Exit, and Alt+X itself, still work).
 * The file work's keys come last: the File menu has them all. */
enum { KR_ALWAYS, KR_PROJECT, KR_TO_PREVIEW, KR_TO_LIST };
static const struct { const char *text; int key, when; } key_row[] = {
    { "F1 Help", DK_F1, KR_ALWAYS }, { "Enter Open", DK_ENTER, KR_ALWAYS }, { "F2 Drives", DK_F2, KR_ALWAYS },
    { "F4 Edit", DK_F4, KR_ALWAYS }, { "F9 Build", DK_F9, KR_PROJECT },
    { "Tab Preview", DK_TAB, KR_TO_PREVIEW }, { "Tab List", DK_TAB, KR_TO_LIST }, { "F10 Menu", DK_F10, KR_ALWAYS },
    { "Alt+X Exit", KM_ALT | 'X', KR_ALWAYS },
    { "F8 Delete", DK_F8, KR_ALWAYS }, { "F6 Rename", DK_F6, KR_ALWAYS }, { "F7 New folder", DK_F7, KR_ALWAYS },
};
#define NKEYROW ((int)(sizeof key_row / sizeof key_row[0]))
static int key_shown[NKEYROW], nkey_shown;

#ifdef DS_TEST
/* For the tests: item i of the key row, or NULL past the last, so they
 * check each item against the manual's keys table. */
const char *t_key_row(int i)
{
    return i >= 0 && i < NKEYROW ? key_row[i].text : NULL;
}
#endif

void ds_paint(void)
{
    char p[DS_PATH], spec[200] = "";
    int i, project, scroll;
    ui_bar();
    fill(DESK_TOP, 0, DESK_ROWS, SC, ' ', attr[A_TEXT]);
    panel_draw();
    panel_status();
    project = open_project(p);
    scroll = preview_can_scroll();
    for (i = nkey_shown = 0; i < NKEYROW; i++) {
        int w = key_row[i].when;
        if (w == KR_ALWAYS || (w == KR_PROJECT && project) || (w == KR_TO_PREVIEW && scroll && !panel_focus)
            || (w == KR_TO_LIST && panel_focus)) {
            if (spec[0])
                strcat(spec, "|");
            strcat(spec, key_row[i].text);
            key_shown[nkey_shown++] = key_row[i].key;
        }
    }
    ui_keys(spec);
}

/* A mouse event outside the menus: the key row, or the columns. The key
 * row takes a single press only, as the menus and boxes do (UI.C): the
 * first press of a double one may have closed a menu, and the second is
 * not meant as a key. */
static void ds_mouse(void)
{
    if (mouse.row == ROW_KEYS) {
        int i = mouse.event == M_PRESS ? ui_key_at(mouse.col) : -1;
        if (i >= 0 && i < nkey_shown)
            ds_key(key_shown[i]);
        return;
    }
    if (panel_mouse() == 2)
        do_command(C_OPEN);
}

/* The menus first (F10, Alt+F ...), then the columns (the keys they move
 * by, and Enter on a folder), then the keys of the menus' items. */
void ds_key(int k)
{
    int cmd = ui_menu_key(k), i;
    if (cmd >= 0) {                    /* the menus had the key */
        if (cmd != C_NONE)
            do_command(cmd);
        return;
    }
    if (k == DK_MOUSE) {
        ds_mouse();
        return;
    }
    if (panel_key(k))
        return;
    for (i = 0; shortcuts[i].key; i++)
        if (shortcuts[i].key == k) {
            do_command(shortcuts[i].cmd);
            return;
        }
}

/* DS starts in the current folder; if that can't be read, at its
 * drive's root, else at the first drive that can be read. */
static void start_folder(void)
{
    char d[DS_PATH], letters[27];
    int i;
    plat_cwd(d);
    if (!panel_go(d))
        return;
    snprintf(d + 1, sizeof d - 1, ":\\");
    if (!panel_go(d))
        return;
    fs_drives(letters);
    for (i = 0; letters[i]; i++) {
        snprintf(d, sizeof d, "%c:\\", letters[i]);
        if (!panel_go(d))
            return;
    }
}

void ds_step(void)
{
    if (!plat_pending()) {
        ds_paint();
        show(0, 0, 0);
    }
    ds_key(plat_key());
}

/* A crash (a bad pointer, a division by zero, abort, an instruction the
 * processor doesn't have): the shapes, the colours and DOS's screen are
 * put back, then the signal does what it would have done, so DOS (DJGPP)
 * still says what happened. Ctrl+C and Ctrl+Break are not crashes: DS
 * ignores SIGINT (DOS.C), as Ctrl+C is Copy. */
static const int crash_signals[] = { SIGSEGV, SIGFPE, SIGABRT, SIGILL };
#define NCRASH ((int)(sizeof crash_signals / sizeof crash_signals[0]))

static void crashed(int sig)
{
    static volatile sig_atomic_t busy;
    signal(sig, SIG_DFL);
    if (!busy) {
        busy = 1;
        restore_screen();
    }
    raise(sig);
}

/* DS from start to end: read DS.INI, take the screen, set its lines,
 * DOSDev's colours if it gave some and the icons, run until File > Exit
 * (Alt+X), then put all of it back. Returns the exit status. */
int ds_main(int argc, char **argv)
{
    void (*was[NCRASH])(int);
    int i;
    config_where(argc > 0 && argv[0] ? argv[0] : "");
    config_load();
    if (plat_init()) {
        fputs("DS needs a text screen of at least 80 columns and 25 rows.\n", stderr);
        return 1;
    }
    for (i = 0; i < NCRASH; i++)
        was[i] = signal(crash_signals[i], crashed);
    /* Even when the screen has cfg_lines already: so the platform knows
     * DS's lines, and puts them back after a program that leaves others. */
    if (plat_rows() == 25 || plat_rows() == 50)
        plat_lines(cfg_lines);
    scr_init();
    theme_set(0);
    icons_set(cfg_icons);
    panel_focus = 0;                   /* DS starts in the file list */
    start_folder();
    running = 1;
    while (running)
        ds_step();
    restore_screen();
    for (i = 0; i < NCRASH; i++)          /* DOS's screen is back: a crash now is an ordinary one */
        signal(crash_signals[i], was[i] == SIG_ERR ? SIG_DFL : was[i]);
    return 0;
}

#ifndef DS_NO_MAIN
int main(int argc, char **argv)
{
    return ds_main(argc, argv);
}
#endif
