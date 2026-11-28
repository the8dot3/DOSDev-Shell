/* DS - the DOSDev Shell: a text-mode file navigator for DOS.
 * Shared declarations. DS is plain C; only DOS.C knows it runs on DOS
 * (DJGPP), so the rest builds and is tested anywhere.
 *
 * SCREEN.C and SYNTAX.C are DE's (the DOSDev Editor's) files, unchanged.
 * They include "DE.H", which here is just this file, so what they use is
 * declared below as DE.H declares it. SHARED.md lists what came from DE. */
#ifndef DS_H
#define DS_H

#include <stddef.h>

#define DS_NAME    "DOSDev Shell"
#define DS_VERSION "0.2.1"
#define DS_PATH    260

/* ---- keys -------------------------------------------------------------- */
/* A key is a character (32-255), one of the codes below, or either with
 * KM_SHIFT, KM_CTRL or KM_ALT added. Ctrl+A is KM_CTRL | 'A'; Alt+F is
 * KM_ALT | 'F'. */
#define DK_BACKSPACE 8
#define DK_TAB       9
#define DK_ENTER     13
#define DK_ESC       27
enum {
    DK_UP = 0x100, DK_DOWN, DK_LEFT, DK_RIGHT, DK_HOME, DK_END, DK_PGUP, DK_PGDN,
    DK_INS, DK_DEL, DK_F1, DK_F2, DK_F3, DK_F4, DK_F5, DK_F6, DK_F7, DK_F8, DK_F9,
    DK_F10, DK_F11, DK_F12, DK_MOUSE, DK_NONE
};
#define KM_SHIFT 0x1000
#define KM_CTRL  0x2000
#define KM_ALT   0x4000
#define KM_ALL   (KM_SHIFT | KM_CTRL | KM_ALT)
#define KBASE(k) ((k) & 0x0FFF)

/* ---- the mouse (filled in by the platform before it returns DK_MOUSE) --- */
/* M_DOUBLE is a second press on the same cell within 400 ms of the first;
 * M_WHEEL a step of the wheel, wheel being -1 (up) or +1 (down). */
enum { M_PRESS = 1, M_RELEASE, M_DRAG, M_WHEEL, M_DOUBLE };
typedef struct { int row, col, event, wheel; } Mouse;
extern Mouse mouse;
#define M_PRESSED(ev) ((ev) == M_PRESS || (ev) == M_DOUBLE)
/* The platforms call this for each press of the button: M_DOUBLE when it
 * is the second press on that cell within 400 ms (plat_ms), else M_PRESS.
 * A third press is a single one again. In MAIN.C. */
int  mouse_press(int row, int col);
#define DOUBLE_MS 400
/* Every press mouse_press has seen, single or double, counted. A part of
 * DS that keeps the count at its own press can tell whether the press
 * before this one was its own too (PANEL.C). */
extern int mouse_presses;

/* ---- the platform: DOS.C on DOS, test/HOSTPLAT.C in the tests ----------- */
int  plat_init(void);          /* 0: ready */
void plat_done(void);          /* puts the DOS screen back */
int  plat_rows(void);
int  plat_cols(void);
/* Show a screen of cells (character | attribute << 8), and the cursor:
 * 0 hidden, 1 a line, 2 a block. */
void plat_show(const unsigned short *cells, int row, int col, int cursor);
int  plat_key(void);           /* waits for a key or a mouse event */
int  plat_pending(void);       /* is a key waiting already? */
long plat_ms(void);            /* a clock, in milliseconds (DOS: 55 ms steps) */
/* Give the 16 text colours these R, G, B values (8-bit, colour 0 first);
 * NULL puts back the colours DS found. */
void plat_palette(const unsigned char rgb[48]);
/* Character shapes: give n characters (their codes in codes) new shapes,
 * height bytes each (16, or 8 on a screen of 50 lines), one byte a row,
 * the leftmost dot in the top bit, character i's rows from dots[i *
 * height]. The shapes they had are kept the first time, to be put back.
 * 0, or -1 if the display can't (no VGA, or another height). */
int  plat_shapes(const unsigned char *codes, const unsigned char *dots, int n, int height);
/* The kept shapes back; nothing if there are none. Safe to call twice.
 * A change of lines (plat_lines) or of mode puts the display's own shapes
 * back too, so after one the shapes must be given again. */
void plat_shapes_done(void);
/* 25 or 50 lines: returns how many the screen now has (as before, if it
 * can't). Then plat_rows says so too, and DS reads the size again. */
int  plat_lines(int lines);

/* ---- folders and drives: FS.C, and the platform's part of it -------------- */
/* A path is DOS's: "D:\WIREFRAM\MAIN.C", a drive's root "D:\". On the
 * host, the stand-in platform maps a drive to a folder. */
enum { FA_DIR = 1, FA_RDONLY = 2, FA_HIDDEN = 4, FA_SYSTEM = 8, FA_LINK = 16 };
#define FA_SPECIAL (FA_RDONLY | FA_HIDDEN | FA_SYSTEM)
typedef struct { char name[DS_PATH]; long size; long mtime; unsigned char attr; } Entry;
/* A folder's entries, sorted: folders first, then by name without regard
 * to case. Hidden ones only if hidden is set. 0, or -1 (and *out = NULL,
 * *n = 0) if the folder can't be read. */
int  fs_read(const char *dir, Entry **out, int *n, int hidden);
/* The order fs_read sorts in, as strcmp answers: below 0, 0 or above 0.
 * Two names that differ only in case are 0 here. */
int  fs_order(const Entry *a, const Entry *b);
int  fs_drives(char *letters);              /* "CDE": drives that exist; returns how many */
int  fs_ready(const char *path);            /* 1 if the folder can be read now */
void fs_parent(const char *path, char *out);/* "D:\A\B" -> "D:\A"; a root gives itself */
void fs_join(const char *dir, const char *name, char *out);
int  fs_is_root(const char *path);
/* Files, through C's stdio. fs_load reads the start of a file into buf:
 * at most max bytes, in pieces, stopping early once it holds lines line
 * ends (0: no such limit). It returns the bytes read, or -1 if the file
 * can't be opened. fs_exists: 1 if the file can be opened. */
long fs_load(const char *path, char *buf, long max, int lines);
int  fs_exists(const char *path);
/* An .ini file (project.ini, DS.INI): "key = value" lines, [section]
 * lines, and comment lines starting with # or ;. DS reads at most INI_MAX
 * bytes of one. ini_value puts in out (n bytes, cut short if longer) the
 * value of the last line for key (in any capitals), in the [section]
 * named (any capitals), or in any section when section is NULL. 1 if
 * there is such a line, else 0 and out empty. */
#define INI_MAX 8192L
int  ini_value(const char *path, const char *section, const char *key, char *out, int n);
/* For the file work (OPS.C): C's own calls, on a DS path. fs_rename never
 * writes over anything: it fails (EEXIST) if the new name is taken. */
void *fs_open(const char *path, const char *mode);     /* a FILE *, or NULL */
int  fs_rename(const char *from, const char *to);      /* 0, or -1 and errno */
int  fs_remove(const char *path);                      /* a file (or a link) */
int  fs_mkdir(const char *path);
int  fs_rmdir(const char *path);                       /* an empty folder only */
int  fs_set_time(const char *path, long mtime);
int  fs_stat(const char *path, Entry *e);              /* as plat_stat */
int  fs_attr(const char *path);                        /* its FA_ bits, or -1 */
int  fs_set_attr(const char *path, int attr);
long long fs_free(const char *path);                   /* -1: unknown */
int  fs_same_drive(const char *a, const char *b);
int  fs_long_names(const char *path);
/* The path as the drive itself names it, so two spellings of one folder
 * ("D:\MYPROJ~1", "D:\My projects", one reached through a link) compare
 * equal: 0, or -1 (out is then path as it is). */
int  fs_true_name(const char *path, char *out);
int  plat_true_name(const char *path, char *out);    /* the platform's part: DS_PATH long */
#ifdef DS_TEST
extern int fs_test_rename_fail_at, fs_test_rename_fails;  /* the Nth fs_rename from now (1 is the next) fails, and so many after it */
extern int fs_test_remove_fail_at, fs_test_rmdir_fail_at;  /* the Nth fs_remove, fs_rmdir from now fails */
#endif
/* The platform: every entry of a folder but . and .., one call of each
 * for each; each returns 1 to stop early. 0, or -1 if the folder can't be
 * read. On DOS it never asks "Abort, Retry, Fail": a drive that isn't
 * ready just fails. */
int  plat_dir(const char *dir, int (*each)(const Entry *e, void *ctx), void *ctx);
/* One entry by its path, as plat_dir gives it (a root is a folder): 0, or
 * -1 if there is nothing of that name. A link (on the host only: DOS has
 * none) has FA_LINK, and FA_DIR only if it leads to a folder. */
int  plat_stat(const char *path, Entry *e);
int  plat_set_attr(const char *path, int attr);    /* FA_RDONLY, FA_HIDDEN, FA_SYSTEM; 0, or -1 */
long long plat_free(const char *path);            /* bytes free on its drive, or -1 if unknown */
int  plat_long_names(const char *path);           /* 1 if that drive takes long names */
int  plat_drives(char *letters);            /* as fs_drives */
void plat_cwd(char *out);                   /* the current folder, as a path */
void plat_drive_dir(int letter, char *out); /* that drive's current folder, "C:\DOS" */

/* ---- running programs: the platform ------------------------------------------ */
/* plat_run gives the program the screen as DOS had it: DOS's colours,
 * cursor and critical-error handler. After it, DS's are set again, and
 * plat_rows and plat_cols may differ, so DS reads them again and draws
 * everything. With PR_PAUSE, the program's output stays on the screen,
 * under "Press a key to go back to DS.", until a key. Returns the
 * program's exit status, or -1 if it couldn't be run. A command must be
 * shorter than 127 characters, as DOS takes no more. */
/* PR_SHELL: "Type EXIT to come back to DS." is written first, for a DOS
 * prompt. */
enum { PR_PAUSE = 1, PR_SHELL = 2 };
#define CMD_MAX 126
int  plat_run(const char *cmd, int flags);
int  plat_chdir(const char *path);          /* DOS's current drive and folder; 0, or -1 */
/* 1 if a .COM, .EXE or .BAT of that name is in a folder on the PATH, and
 * its path in out (DS_PATH long); else 0. */
int  plat_which(const char *program, char *out);

/* ---- memory and names: MAIN.C -------------------------------------------- */
void *xrealloc(void *p, size_t n);     /* never NULL: out of memory ends DS */
char *xstrdup(const char *s);
int   eq_nocase(const char *a, const char *b);
const char *base_name(const char *path);   /* the name after the last \ / or : */
void commas(long v, char *out);            /* 9214 as "9,214"; out holds 32 */
/* 1 when DS runs inside DOSDev: DOSDev sets DOSDEV_THEME or DOSDEV_PALETTE.
 * Only then is D: called "Your projects". */
int  in_dosdev(void);

/* ---- the screen and colours: SCREEN.C (DE's) ------------------------------ */
/* The colour roles are DE's; DS draws with the ones that fit its parts. */
enum {
    A_TEXT, A_KEYWORD, A_TYPE, A_COMMENT, A_STRING, A_NUMBER, A_PREPROC,
    A_SYMBOL, A_SELECT, A_MATCH, A_GUTTER, A_GUTTERCUR, A_FRAME, A_TITLE,
    A_SCROLL, A_MENU, A_MENUHOT, A_MENUSEL, A_MENUSELHOT, A_STATUS,
    A_STATUSKEY, A_DIALOG, A_DIALOGFRAME, A_DIALOGHOT, A_INPUT, A_BUTTON,
    A_BUTTONSEL, A_LIST, A_LISTSEL, A_HELP, A_HELPHEAD, A_ERROR, A_GHOST,
    A_MARKERR, A_MARKWARN, A_COUNT
};
#define NTHEMES 5                  /* Follow DOSDev, then DOSDev's four */
extern unsigned char attr[A_COUNT];
extern int theme;
extern const char *const theme_name[NTHEMES];
extern const char *const theme_id[NTHEMES];
void theme_set(int t);
void theme_done(void);             /* before DS ends: the colours DS found */

extern int SR, SC;                 /* screen rows and columns */
extern unsigned short *scr;        /* what's drawn, shown by show() */
void scr_init(void);
void put(int r, int c, int ch, int a);
int  text(int r, int c, const char *s, int a, int w);   /* w < 0: no limit */
int  hot(int r, int c, const char *s, int a, int ha);   /* ~X~ is the hot key */
int  hotlen(const char *s);
int  hotkey(const char *s);
void fill(int r, int c, int h, int w, int ch, int a);
void box(int r, int c, int h, int w, int a, int dbl);
void border(int r, int c, int h, int w, int a, int dbl);   /* just the edges */
void shadow(int r, int c, int h, int w);
void show(int row, int col, int cursor);

/* Box-drawing and other characters (code page 437). */
#define CH_H   0xC4
#define CH_V   0xB3
#define CH_TL  0xDA
#define CH_TR  0xBF
#define CH_BL  0xC0
#define CH_BR  0xD9
#define CH_HH  0xCD
#define CH_VV  0xBA
#define CH_TLL 0xC9
#define CH_TRR 0xBB
#define CH_BLL 0xC8
#define CH_BRR 0xBC
#define CH_LT  0xC3
#define CH_RT  0xB4
#define CH_UP  0x18
#define CH_DOWN 0x19
/* Two characters DS writes inside strings, so named as strings. */
#define S_DOT    "\xFA"            /* between the parts of the status row: "C source \xFA 9,214 bytes" */
#define S_SYSTEM "\xF0"            /* the mark of the system menu, at the left of the bar */

/* ---- syntax colours: SYNTAX.C (DE's) -------------------------------------- */
enum { L_TEXT, L_C, L_ASM, L_PASCAL, L_BASIC, L_BATCH, L_MAKE, L_INI, L_CPP, L_COUNT };
extern const char *const lang_name[L_COUNT];
int  lang_of(const char *path);
int  lang_of_text(const char *path, const char *text, long n);   /* ... and a .H's first 4 KB: C or C++ */
int  lang_family(int lang);                      /* C for C++: languages whose files share names */
int  ext_is(const char *path, const char *list);   /* list: " C H CPP " */
int  syn_line(int lang, const char *s, int n, int state, unsigned char *role);
const char *lang_comment(int lang);
int  lang_lists(int lang, const char *out[4]);
int  lang_nocase(int lang);
int  is_word_char(int lang, int c);

/* ---- the screen's layout ---------------------------------------------------- */
/* Row 0 is the menu bar, the last row the keys, the one above it the
 * status row; the desktop is between. */
#define ROW_BAR     0
#define ROW_STATUS  (SR - 2)
#define ROW_KEYS    (SR - 1)
#define DESK_TOP    1
#define DESK_ROWS   (SR - 3)

/* ---- commands: what the menus, and the keys beside their items, do ---------- */
/* C_DRIVE + 0 is A:, C_DRIVE + 2 is C: ... */
enum {
    C_NONE, C_OPEN, C_EDIT, C_RUN, C_BUILD, C_NEWDIR, C_RENAME, C_DELETE, C_EXIT,
    C_MARK, C_MARKALL, C_COPY, C_CUT, C_PASTE, C_DROP, C_UP, C_PROJECTS, C_GOTO,
    C_LINES50, C_ICONS, C_HIDDEN, C_REREAD, C_MANUAL, C_KEYS, C_ABOUT, C_SHELL,
    C_CRASH,                       /* only in a build with DS_TEST_CRASH: see MAIN.C */
    C_DRIVE
};
void do_command(int cmd);                           /* MAIN.C */

/* ---- the menu bar, rows and dialogs: UI.C ----------------------------------- */
void ui_bar(void);                                  /* draws row 0 */
/* F10 (the bar, File lit), Alt+F, Alt+E, Alt+G, Alt+V, Alt+H (that menu,
 * open) or a press on a menu's name in the bar: runs the menus until one
 * of their items is chosen and returns its command, or C_NONE for none.
 * For any other key it returns -1 and does nothing. */
int  ui_menu_key(int k);
/* The key row's item at that column (counting from 0, as in the spec
 * ui_keys last drew), or -1. */
int  ui_key_at(int col);
void ui_status(const char *left, const char *right);   /* draws the status row */
/* Draws the key row from a spec such as "F1 Help|Enter Open|Alt-X Exit":
 * each item is a key, a space, and what it does. Items that don't fit are
 * left out. */
void ui_keys(const char *spec);
/* A message in a box, over DS, until Enter (0) or Esc (-1). */
int  ui_message(const char *title, const char *text);
/* A short list in a box at row r, column c, item sel lit first, until
 * Enter takes the one lit, or a key takes the item starting with its
 * letter: returns its number, or -1 for Esc. */
int  ui_list(const char *title, const char *const *items, int n, int sel, int r, int c);
/* A question in a box, with buttons such as "~R~un|~E~dit|Cancel" (at most
 * 8; ~X~ marks a hot key): returns the number of the one chosen, or -1
 * for Esc. */
int  ui_ask(const char *title, const char *text, const char *buttons);
/* The same with button def lit first, so Enter alone takes it. */
int  ui_ask_def(const char *title, const char *text, const char *buttons, int def);
/* The status row as "Copying D:\SRC\MAIN.C", shown at once, while file
 * work goes on. Then, if Esc was pressed since, "Stop here?": 1 to stop. */
int  ui_progress(const char *doing, const char *path);
/* A line to type, in a box with a label above it: buf holds what is shown
 * first (all of it replaced by the first character typed) and what was
 * typed, at most max - 1 characters. 0 for Enter, -1 for Esc. */
int  ui_input(const char *title, const char *label, char *buf, int max);
/* The manual (DS.TXT, built in as MANUAL.H): its contents, or the topic
 * of that title (such as "The keys") when topic isn't NULL. Until Esc. */
void ui_manual(const char *topic);

/* ---- file work: OPS.C (no screen code: it asks and reports through OpsAsk) -- */
/* Copy and move put things into the folder dest; delete takes dest NULL.
 * A file is written as dest\DS$TMP.nnn and given its name only once it is
 * whole, so a failure never leaves half a file under a real name, and
 * never touches the original. A move across drives deletes nothing until
 * everything is copied with nothing skipped. ops_run returns 0 when done,
 * 1 when the user stopped it, -1 when it failed: res->failed is the file
 * (empty if nothing was started) and res->why a plain sentence. */
enum { OP_COPY, OP_MOVE, OP_DELETE };
enum { ANS_YES, ANS_SKIP, ANS_STOP, ANS_ALL };
typedef struct {
    int  (*exists)(const char *path);           /* already there: ANS_YES replaces, ANS_SKIP, ANS_STOP, ANS_ALL */
    int  (*special)(const char *path, int attr);/* read-only, hidden or system, about to be replaced or
                                                 * deleted (a move's original too) */
    int  (*progress)(const char *path);         /* before each file: 1 stops here */
    /* A move's original that is read-only, hidden or system: asked before
     * anything is copied or removed (NULL: special is asked). ANS_SKIP
     * leaves it where it is, uncopied; ANS_STOP stops with nothing done. */
    int  (*original)(const char *path, int attr);
} OpsAsk;
/* files: files copied, moved or deleted; folders: made or removed;
 * skipped: files and folders skipped. After a move, each of the things it
 * was given is counted by what DS finds on the disk then (and by what DS
 * itself finished writing); the counts add up to n:
 *   moved      the original gone, and DS's copy (or the renamed one) there
 *   copied     every file copied by DS, the copy there now and never
 *              found wanting, the original untouched where it was
 *   part       DS wrote some of it, but the copy may not be complete; the
 *              original untouched where it was
 *   notcopied  nothing written, because something was skipped
 *   unreached  nothing written, nothing touched
 *   here       already in that folder: nothing to do
 *   rmpart     the original is there, but DS removed part of it (each
 *              part removed was first checked to be at the destination)
 *   tmp        the original is whole, but under the name in tmp_name
 *   gone       the original isn't there, and DS can't find its copy
 * ops_run_states also gives each one's OS_ state, in state (n bytes). */
enum { OS_UNREACHED, OS_MOVED, OS_COPIED, OS_PART, OS_NOTCOPIED, OS_HERE, OS_RMPART, OS_TMP, OS_GONE };
typedef struct {
    int files, folders, skipped;
    int moved, copied, part, notcopied, unreached, here, rmpart, tmp, gone;
    char tmp_name[DS_PATH];            /* a file left under a temporary name, or empty */
    char failed[DS_PATH]; char why[80];
} OpsResult;
int  ops_count(const char *path, int *files, int *folders);  /* the path itself and all inside it; 0, or -1 */
int  ops_run(int op, const char *const *paths, int n, const char *dest, const OpsAsk *ask, OpsResult *res);
int  ops_run_states(int op, const char *const *paths, int n, const char *dest, const OpsAsk *ask, OpsResult *res,
                    unsigned char *state);
int  ops_rename(const char *path, const char *new_name);     /* 0, or -1 and ops_why */
int  ops_mkdir(const char *dir, const char *name);           /* 0, or -1 and ops_why */
int  ops_valid_name(const char *name);                       /* no \ / : * ? " < > | , not empty, not . or .. */
int  ops_short_name(const char *name);                       /* an 8.3 name, for a drive without long names */
extern char ops_why[80];                                     /* why ops_rename or ops_mkdir failed */
#ifdef DS_TEST
extern long ops_test_fail_after_bytes;                       /* >= 0: a copy fails after writing this much */
extern void (*ops_test_before_removal)(void);                /* a move has copied all; its originals go next */
#endif

/* ---- what a file is: KIND.C ------------------------------------------------- */
/* A kind comes from the name alone, but for K_PROJECT: a folder that
 * holds a project.ini. K_DRIVE is a drive in the drives list ("C:"). */
enum { K_FOLDER, K_PROJECT, K_SOURCE, K_TEXT, K_PROGRAM, K_BATCH, K_OTHER, K_DRIVE, K_COUNT };
enum { E_ENTER, E_EDIT, E_RUN, E_ASK, E_SHOW };            /* what Enter does */
int         kind_of(const char *dir, const Entry *e);
const char *kind_name(int kind, const char *name);         /* "C source", "Folder" ... */
int         kind_enter(int kind);
const char *kind_enter_text(int kind);                     /* "Enter opens it in DE" ... */
/* The colour an entry's name is drawn in, when it isn't lit: folders and
 * projects stand out, programs have a tint of their own, other files are
 * calmer. */
int         kind_attr(int kind);
/* An entry's read-only, hidden and system bits in words, as a list:
 * "read-only", "hidden and a system file", "read-only, hidden and
 * system". system is the word for the system bit: "system" in the
 * preview's short line, "a system file" in a sentence ("MAIN.C is ...").
 * Empty when none of the three is set. */
void        attr_words(int attr, const char *system, char *out, size_t n);

/* ---- icons: ICONS.C ---------------------------------------------------------- */
/* Each kind's icon is two characters whose shapes DS draws (plat_shapes).
 * icon_put draws the two cells in front of a name, in the lists and the
 * folder preview, for an entry of that K_ kind: its icon, or, when the
 * display can't change shapes or the icons are turned off, plain
 * characters: \x10 and a space for a folder, a project or a drive; two
 * spaces for the rest. */
extern int icons_on;                        /* the icons are on the screen */
int  icons_set(int on);                     /* returns icons_on */
void icon_put(int r, int c, int kind, int a);
/* While the icons are shown, a character that is one of their codes, in
 * a name or a file, is drawn as '.', so it never looks like an icon. */
int  icon_safe(int ch);
int  text_safe(int r, int c, const char *s, int a, int w);   /* text() with icon_safe */

/* ---- settings: CONFIG.C -------------------------------------------------------- */
/* DS.INI, in the folder DS.EXE is in: "lines = 25" (or 50), "icons = yes"
 * (or no), "hidden = no" (or yes). Other lines are kept as they are. No
 * file, or one that can't be read, means these defaults; one that can't
 * be written is no error: the settings last until DS ends. */
extern int cfg_lines, cfg_icons, cfg_hidden;
void config_where(const char *argv0);       /* DS.EXE's path; no folder in it: no DS.INI */
void config_load(void);
void config_save(void);

/* ---- the three columns: PANEL.C ---------------------------------------------- */
/* The left column is the folder above (at a drive's root: the drives),
 * its cursor on the folder you are in; the middle one is where you are;
 * the right one shows what is selected (PREVIEW.C). mark holds one byte
 * for each entry, 1 when it is marked (drawn in A_SELECT). kind holds
 * each entry's K_ kind once it is known, 0xFF before. */
typedef struct { char dir[DS_PATH]; Entry *e; int n, cur, top; unsigned char *mark, *kind; } List;
extern List mid, left;
int  panel_go(const char *dir);             /* 0, or -1 with the lists unchanged */
void panel_draw(void);                      /* the three frames, lists, scroll bars */
void panel_status(void);                    /* the status row */
int  panel_key(int k);                      /* 1 if it used the key */
const Entry *panel_sel(void);               /* NULL in an empty folder */
int  panel_sel_kind(void);                  /* its K_ kind; -1 in an empty folder */
void panel_reread(void);                    /* keeps the selection by name when it can */
void panel_up(void);                        /* up a folder, the one left selected */
/* To a drive: its current folder, or its root if that can't be read; a
 * message if neither can. */
void panel_drive(int letter);
/* To a folder, or a message saying it can't be read: 0, or -1 (and the
 * lists unchanged). A path that isn't whole ("LIBS", "..", "\DOS") is
 * taken from the shown folder. */
int  panel_visit(const char *path);
/* A mouse event over the columns: 0 if it wasn't for them, 1 if they used
 * it, 2 if it asks to open the selection, as Enter: a double press whose
 * first press selected that row. */
int  panel_mouse(void);
/* Which column has the focus: the file list (0) or the preview (1). Tab
 * moves it; the preview takes it only when it can scroll. While it has
 * it, the keys that move scroll the preview instead. */
extern int panel_focus;
extern int panel_gen;                       /* goes up each time a folder is read into the lists */
void panel_select(List *l, const char *name);   /* the entry called name (any case) selected, if l has one */
void panel_move(int i);                     /* mid's selection to entry i, or the nearest there is */

/* ---- file work on the shown folder: WORK.C ----------------------------------- */
/* The part of file work that asks and reports; OPS.C does the work.
 * Marks belong to the shown folder and go when DS leaves it. What is
 * carried (picked up with Ctrl+C or Ctrl+X) is a list of whole paths,
 * and stays while DS goes elsewhere, until it is put down (a move) or
 * dropped. */
int  work_marked(void);                     /* how many of mid's entries are marked */
void work_mark(void);                       /* Space: mark or unmark, and move down */
void work_mark_all(void);                   /* all marked; if they were already, none */
void work_pick(int move);                   /* Ctrl+C (0) or Ctrl+X (1) */
void work_drop(void);
void work_paste(void);                      /* Ctrl+V: into the shown folder */
void work_rename(void);                     /* F6 */
void work_newdir(void);                     /* F7 */
void work_delete(void);                     /* F8, Del */
int  work_carrying(int *move);              /* how many things are carried; *move 1 if to move them */

/* ---- the right column's inside: PREVIEW.C ------------------------------------ */
/* Draws a preview of the selected entry into rows r to r + h - 1,
 * columns c to c + w - 1. A file or folder is read when the selection
 * changes to it, not on each draw. */
void preview_draw(int r, int c, int h, int w);
/* Reads the selection for a preview of h rows, if what is kept isn't for
 * it, unless a key is waiting (with force, even then). 1 when what is
 * kept is the selection's. */
int  preview_ready(int h, int force);
/* Scrolling, in lines (a file's lines, or a folder's entries). A preview
 * can scroll when it holds more than fits; the facts of a program or any
 * other file never do. The first scroll of a file reads the rest of its
 * first 64 KB. */
int  preview_can_scroll(void);
int  preview_key(int k);                    /* Up, Down, PgUp, PgDn, Home, End: 1 if used */
void preview_to(int top);                   /* that line at the top, kept between the start and the end */
int  preview_top(void);
int  preview_lines(void);                   /* how many lines there are */
/* For the scroll bar: 1 if there is one, with the top line and the lines
 * there are (for a file only partly read, more than fit). */
int  preview_bar(int *top, int *n);

/* ---- opening things: OPEN.C ------------------------------------------------- */
/* Enter on a file opens it as its kind says (KIND.C): DE edits, a program
 * runs, a batch file asks which. F4 opens any file in DE; F9 builds the
 * project. Each goes to the shown folder (DOS's current folder) first, and
 * reads it again after. */
void open_enter(void);
void open_edit(void);                       /* F4 */
void open_build(void);                      /* F9 */
void open_leave(void);                      /* Alt+X: DOS is left in the shown folder */
void open_run(void);                        /* File > Run: a program or batch file, no question */
void open_shell(void);                      /* the DOS prompt (COMSPEC), in the shown folder */
/* The project F9 builds: the selected project folder, else the nearest
 * folder at or above the shown one that holds project.ini. 1 and its path
 * in out (DS_PATH long), or 0. */
int  open_project(char *out);

/* ---- starting and the main loop: MAIN.C ------------------------------------- */
extern int running;                /* the main loop goes on while this is set */
int  ds_main(int argc, char **argv);   /* all of DS; main() calls it */
void ds_paint(void);               /* draw everything into scr */
void ds_key(int k);                /* act on one key (or mouse event) */
void ds_step(void);                /* the main loop, once: draw (unless keys wait), then a key */
/* The screen's size read again and the icons given again: after a
 * program has run, or the lines changed. */
void ds_screen(void);

#endif
