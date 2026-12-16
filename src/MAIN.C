/* DS - its menus and keys, its commands, and starting: the rest of DS is
 * the panels (PANEL.C), the file work (WORK.C, OPS.C), the preview, and
 * the open rules. TK (tk/) runs the main loop, the menus and dialogs,
 * and gives the screen back on every way out. */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "DS.H"
#include "MANUAL.H"
#include "DLTK.H"

void ds_manual(const char *topic)
{
    tk_manual(MANUAL, topic);
}

/* ---- the menus ---------------------------------------------------------------------- */
/* The first menu is the system menu, shown as its mark; F10 lights the
 * second, File (first_menu, below). Each item has a label (~X~ marks its
 * letter), the key shown at its right, that key (TK does the item's
 * command for it), and its command. Go and View are made as they open:
 * Go lists the drives (and Your projects, in DOSDev); View says On or Off
 * at its settings' right. */
#define LINE TK_MENU_LINE
#define END  TK_MENU_END
static const TK_Item m_system[] = {
    { "~A~bout DS", "", 0, C_ABOUT, NULL, NULL }, { "~D~OS prompt", "", 0, C_SHELL, NULL, NULL },
#ifdef DS_TEST_CRASH
    { "~C~rash now (a test build)", "Alt+F12", TK_ALT | TK_F12, C_CRASH, NULL, NULL },
#endif
    END
};
static const TK_Item m_file[] = {
    { "~O~pen", "Enter", TK_ENTER, C_OPEN, NULL, NULL }, { "~E~dit", "F4", TK_F4, C_EDIT, NULL, NULL },
    { "~V~iew in DX", "F3", TK_F3, C_VIEWDX, NULL, NULL },
    { "Open ~w~ith...", "", 0, C_OPENWITH, NULL, NULL }, { "~R~un", "", 0, C_RUN, NULL, NULL },
    { "~B~uild project", "F9", TK_F9, C_BUILD, NULL, NULL }, LINE,
    { "~N~ew folder", "F7", TK_F7, C_NEWDIR, NULL, NULL }, { "Rena~m~e", "F6", TK_F6, C_RENAME, NULL, NULL },
    { "~D~elete", "F8", TK_F8, C_DELETE, NULL, NULL }, LINE, TK_EXIT_ITEMS(C_EXIT), END
};
static const TK_Item m_edit[] = {
    { "~M~ark", "Space", ' ', C_MARK, NULL, NULL }, { "Mark ~a~ll", "", 0, C_MARKALL, NULL, NULL }, LINE,
    { "~C~opy", "Ctrl+C", TK_CTRL | 'C', C_COPY, NULL, NULL }, { "Cu~t~", "Ctrl+X", TK_CTRL | 'X', C_CUT, NULL, NULL },
    { "~P~aste", "Ctrl+V", TK_CTRL | 'V', C_PASTE, NULL, NULL }, { "~D~rop what is being carried", "", 0, C_DROP, NULL, NULL },
    END
};
static const TK_Item m_help[] = {
    { "The ~m~anual", "F1", TK_F1, C_MANUAL, NULL, NULL }, { "The ~k~eys", "", 0, C_KEYS, NULL, NULL }, LINE,
    { "The ~L~earner", "Alt+L", TK_ALT | 'L', C_LEARNER, NULL, NULL }, END
};

/* Go: Up, the drives, each with its letter (unless an item of Go has that
 * letter already), then Go to a folder by name, and Your projects when DS
 * is inside DOSDev. A drive shows no key: F2 is the drives list, not one
 * drive. */
static int build_go(TK_Item *out, int max)
{
    static char labels[26][8];
    char letters[27];
    int n = 0, i, nd = fs_drives(letters);
    memset(out, 0, max * sizeof *out);
    if (max < 34)
        return 0;
    out[n].label = "~U~p";
    out[n].keys = "Backspace";
    out[n++].cmd = C_UP;
    n++;                               /* a line */
    for (i = 0; i < nd; i++) {
        int taken = letters[i] == 'U' || letters[i] == 'G' || letters[i] == 'Y';
        snprintf(labels[i], sizeof labels[i], taken ? "%c:" : "~%c~:", letters[i]);
        out[n].label = labels[i];
        out[n].keys = "";
        out[n++].cmd = C_DRIVE + letters[i] - 'A';
    }
    n++;                               /* a line */
    out[n].label = "~G~o to a folder by name";
    out[n].keys = "";
    out[n++].cmd = C_GOTO;
    if (tk_in_dosdev()) {
        out[n].label = "~Y~our projects";
        out[n].keys = "";
        out[n++].cmd = C_PROJECTS;
    }
    return n;
}

/* View: the screen's size (TK's list), and two settings that say On or
 * Off where a key would be. */
static int build_view(TK_Item *out, int max)
{
    static const TK_Item v[] = {
        { "~S~creen size...", "", 0, C_SIZE, NULL, NULL }, { "~I~cons", "", 0, C_ICONS, NULL, NULL },
        { "~H~idden files", "", 0, C_HIDDEN, NULL, NULL }, LINE,
        { "~R~ead the folder again", "Ctrl+R", TK_CTRL | 'R', C_REREAD, NULL, NULL },
    };
    int n = (int)(sizeof v / sizeof v[0]);
    if (max < n)
        return 0;
    memcpy(out, v, sizeof v);
    out[1].keys = icons_on ? "On" : "Off";
    out[2].keys = cfg_hidden ? "On" : "Off";
    return n;
}

/* View's item with a key, for the key: TK looks keys up in a menu's
 * items table only, never by making the menu (TK.H, TK_Menu). */
static const TK_Item view_keys[] = {
    { "~R~ead the folder again", "Ctrl+R", TK_CTRL | 'R', C_REREAD, NULL, NULL }, END
};

static const TK_Menu menus[] = {
    { S_SYSTEM, m_system, NULL }, { "~F~ile", m_file, NULL }, { "~E~dit", m_edit, NULL }, { "~G~o", NULL, build_go },
    { "~V~iew", view_keys, build_view }, { "~H~elp", m_help, NULL }, { NULL, NULL, NULL }
};

/* ---- commands ----------------------------------------------------------------------- */

#ifdef DS_TEST
int (*t_command_hook)(int cmd);        /* the tests see each command first; 1 keeps it from being done */
#endif

/* View's settings: each takes effect at once and is written to DS.INI
 * (CONFIG.C) when it changed. The size: TK's list; DS keeps the size
 * chosen as its own, or, for TK's first entry, none (DOSDev's, or DOS's). */
static void view_size(void)
{
    int r = tk_pick_size();
    if (r == 0 && (tk_cols != cfg_cols || tk_rows != cfg_rows)) {
        cfg_cols = tk_cols;
        cfg_rows = tk_rows;
        config_save();
    } else if (r == TK_SIZE_DEFAULT && cfg_cols) {
        cfg_cols = cfg_rows = 0;
        config_save();
    }
}

static void view_icons(void)
{
    int was = cfg_icons;
    cfg_icons = !icons_on;
    if (!icons_set(cfg_icons) && cfg_icons)
        tk_message("Icons", "The display can't change the shapes of characters at this size, so DS shows "
                   "plain ones in front of the names. The icons stay on, for a size that allows them.");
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
    panel_note(NULL);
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
        if (!panel_key(TK_ENTER))
            open_enter();
        break;
    case C_EDIT: open_edit(); break;
    case C_RUN: open_run(); break;
    case C_BUILD: open_build(); break;
    case C_EXIT:
        open_leave();
        tk_quit();
        break;
    case C_UP: panel_up(); break;
    case C_PROJECTS: panel_visit("D:\\"); break;
    case C_GOTO: {
        char p[TK_PATH];
        snprintf(p, sizeof p, "%s", mid.dir);
        if (!tk_input("Go to a folder", "The folder's path, or a name in this one:", p, sizeof p))
            panel_visit(p);
        break;
    }
    case C_REREAD:
        tk_rescan(mid.dir);            /* in DOSDev: DOSBox-X reads the drive again (a file put in from Linux) */
        panel_reread();
        break;
    case C_MANUAL: ds_manual(NULL); break;
    case C_KEYS: ds_manual("The keys"); break;
    case C_LEARNER: {
        /* The Learner (DL): the lesson of the project this folder is in,
         * or this folder's own README and notes, and DOSDev's shelf. */
        char p[TK_PATH];
        if (!open_project(p))
            snprintf(p, sizeof p, "%s", mid.dir);
#ifdef DS_TEST
        {   /* in the tests a drive is a folder of Linux's: DL opens files by their real names */
            char h[TK_PATH];
            if (!t_host(p, h, sizeof h))
                snprintf(p, sizeof p, "%s", h);
        }
#endif
        dl_tk_learner(p);
        break;
    }
    case C_ABOUT:
        tk_message("About DS", DS_NAME " " DS_VERSION "\n\nA text-mode file navigator for DOS, part of DOSDev."
                   "\n\nFree software under the GNU General Public License, version 2 or later.");
        break;
    case C_SHELL: open_shell(); break;
    case C_OPENWITH: open_with(); break;
    case C_VIEWDX: open_view_dx(); break;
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
    case C_SIZE: view_size(); break;
    case C_ICONS: view_icons(); break;
    case C_HIDDEN: view_hidden(); break;
#ifdef DS_TEST_CRASH
    case C_CRASH: crash_now(); break;
#endif
    default: break;
    }
}

/* ---- the screen, and the keys ---------------------------------------------------------- */

/* The key row: each item, its key, and when it is shown: always, only
 * when there is a project to build, or only when the preview can scroll
 * (Tab, which says where it goes: to the preview, or back to the list).
 * A press on an item is its key. Items that don't fit are left out from
 * the end. Tab comes before F10 Menu, so it is shown in a project's
 * folder too, where F9 Build takes room; there, on 80 columns, Alt+X
 * Exit is the one left out (File > Exit, and Alt+X itself, still work).
 * The file work's keys come last: the File menu has them all. */
static int when_project(void)
{
    char p[TK_PATH];
    return open_project(p);
}
static int when_dx(void) { return dx_here; }
static int when_to_preview(void) { return preview_can_scroll() && !panel_focus; }
static int when_to_list(void) { return panel_focus; }

static const TK_KeyItem key_row[] = {
    { "F1 Help", TK_F1, NULL }, { "Enter Open", TK_ENTER, NULL }, { "F2 Drives", TK_F2, NULL }, { "F3 View", TK_F3, when_dx },
    { "F4 Edit", TK_F4, NULL }, { "F9 Build", TK_F9, when_project },
    { "Tab Preview", TK_TAB, when_to_preview }, { "Tab List", TK_TAB, when_to_list }, { "F10 Menu", TK_F10, NULL },
    { "Alt+X Exit", TK_ALT | 'X', NULL },
    { "F8 Delete", TK_F8, NULL }, { "F6 Rename", TK_F6, NULL }, { "F7 New folder", TK_F7, NULL }, { NULL, 0, NULL }
};

#ifdef DS_TEST
/* For the tests: item i of the key row, or NULL past the last, so they
 * check each item against the manual's keys table. */
const char *t_key_row(int i)
{
    return i >= 0 && i < (int)(sizeof key_row / sizeof key_row[0]) ? key_row[i].text : NULL;
}
#endif

/* TK draws the bar, clears the desktop and the status row, and draws the
 * key row; DS draws the columns and the status row. */
#ifdef DS_TEST
int t_icons_shown;                     /* the tests: whether the last screen drawn had the icons */
#endif

void ds_paint(void)
{
    panel_draw();
    panel_status();
#ifdef DS_TEST
    t_icons_shown = icons_on;
#endif
}

/* A key TK's menus and the menu items' F, Ctrl and Alt keys did not take:
 * a mouse event for the columns, then the columns' keys, then Del, which
 * File > Delete shows as F8. Enter, Space and the other plain keys of the
 * items come after (TK). */
int ds_key(int k)
{
    panel_note(NULL);
    if (k == TK_MOUSE) {
        if (tk_mouse.row == TK_ROW_KEYS || tk_mouse.row == TK_ROW_BAR)
            return 1;
        if (panel_mouse() == 2)
            do_command(C_OPEN);
        return 1;
    }
    if (panel_key(k))
        return 1;
    if (k == TK_DEL) {
        do_command(C_DELETE);
        return 1;
    }
    if (k == TK_ESC && work_carrying(NULL)) {
        int n = work_carrying(NULL);
        char s[48];
        work_drop();                   /* Esc: nothing carried any more */
        if (n >= 3) {                  /* (a list picked up with care: say it went) */
            snprintf(s, sizeof s, "%d dropped: nothing carried", n);
            panel_note(s);
        }
        return 1;
    }
    return 0;
}

static void ds_command(int cmd)
{
    do_command(cmd);
}

/* DS starts in the current folder; if that can't be read, at its
 * drive's root, else at the first drive that can be read. */
static void start_folder(void)
{
    char d[TK_PATH], letters[27];
    int i;
    tk_cwd(d);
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

/* DS from start to end: read DS.INI, take the screen (TK), its size by
 * the rule (DS.INI's, else DOSDev's, else DOS's own), DOSDev's colours if
 * it gave some, the icons, run until File > Exit (Alt+X), then put all of
 * it back (TK). Returns the exit status. */
static const TK_App app = { menus, key_row, ds_paint, ds_command, ds_key, 1 };

#ifdef DS_TEST
const TK_App *t_ds_app(void)           /* for the tests of the dialogs alone, over DS */
{
    return &app;
}
#endif

int ds_main(int argc, char **argv)
{
    int cols, rows, st = tk_check(argc, argv, "DS " DS_VERSION);
    if (st >= 0)                       /* DS /CHECK FILE: started, stopped, said so in FILE */
        return st;
    config_where(argc > 0 && argv[0] ? argv[0] : "");
    config_load();
    if (tk_init(&app)) {
        fputs("DS needs a text screen of at least 80 columns and 25 rows.\n", stderr);
        return 1;
    }
    if ((!cfg_cols || tk_set_size(cfg_cols, cfg_rows)) && !tk_size_default(&cols, &rows))
        tk_set_size(cols, rows);       /* DS's own size, else DOSDev's, else DOS's */
    icons_set(cfg_icons);
    open_find_dx();
    panel_focus = 0;                   /* DS starts in the file list */
    start_folder();
    tk_run();
    tk_done();
    return tk_exit_code();             /* 100: back to DOSDev's menu (it started DS); 0: DOS */
}

#ifndef DS_NO_MAIN
int main(int argc, char **argv)
{
    return ds_main(argc, argv);
}
#endif
