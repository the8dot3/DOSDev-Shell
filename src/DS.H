/* DS - the DOSDev Shell: a text-mode file navigator for DOS.
 * Shared declarations. DS is built on the DOSDev Toolkit (TK, in tk/): TK
 * has the screen, the menus, the dialogs, the mouse and everything that
 * knows DOS. What is here is DS's own: its panels, file work, preview,
 * kinds, icons, settings and commands.
 *
 * SYNTAX.C is DE's file (the DOSDev Editor's), unchanged. It includes
 * "DE.H", which here is just this file, so what it uses is declared below
 * as DE.H declares it. SHARED.md lists what came from DE, and from TK. */
#ifndef DS_H
#define DS_H

#include <stddef.h>
#include "TK.H"

#define DS_NAME    "DOSDev Shell"
#define DS_VERSION "0.4.2"

/* A press, single or double (TK_PRESS or TK_DOUBLE). */
#define M_PRESSED(ev) ((ev) == TK_PRESS || (ev) == TK_DOUBLE)

/* Two arrows for the scroll bars (code page 437). */
#define CH_UP   0x18
#define CH_DOWN 0x19
/* Two characters DS writes inside strings, so named as strings. */
#define S_DOT    "\xFA"            /* between the parts of the status row: "C source \xFA 9,214 bytes" */
#define S_SYSTEM "\xF0"            /* the mark of the system menu, at the left of the bar */

/* ---- what SYNTAX.C (DE's) needs, in DE's names -------------------------------- */
/* The colour roles are TK's, in DE 0.7's order, so A_TEXT is TK_A_TEXT and
 * so on; SYNTAX.C gives each character of a line one of them. */
enum {
    A_TEXT = TK_A_TEXT, A_KEYWORD = TK_A_KEYWORD, A_TYPE = TK_A_TYPE, A_COMMENT = TK_A_COMMENT,
    A_STRING = TK_A_STRING, A_NUMBER = TK_A_NUMBER, A_PREPROC = TK_A_PREPROC, A_SYMBOL = TK_A_SYMBOL,
    /* DE has four roles more; DS shows them in the colours they had before:
     * a function's name as text, an operator as a symbol, a constant as a
     * number, an escape in a string as the string. */
    A_FUNCTION = TK_A_TEXT, A_OPERATOR = TK_A_SYMBOL, A_CONSTANT = TK_A_NUMBER, A_ESCAPE = TK_A_STRING
};
#define xrealloc  tk_alloc
#define base_name tk_base_name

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

/* ---- folders and files: FS.C, DS's own calls over TK's ------------------------ */
/* A path is DOS's: "D:\WIREFRAM\MAIN.C", a drive's root "D:\". */
#define FA_SPECIAL (TK_FA_RDONLY | TK_FA_HIDDEN | TK_FA_SYSTEM)
/* A folder's entries, sorted: folders first, then by name without regard
 * to case. Hidden ones only if hidden is set. 0, or -1 (and *out = NULL,
 * *n = 0) if the folder can't be read. */
int  fs_read(const char *dir, TK_Entry **out, int *n, int hidden);
/* The order fs_read sorts in, as strcmp answers: below 0, 0 or above 0.
 * Two names that differ only in case are 0 here. */
int  fs_order(const TK_Entry *a, const TK_Entry *b);
int  fs_drives(char *letters);              /* "CDE": drives that exist; returns how many */
int  fs_ready(const char *path);            /* 1 if the folder can be read now */
void fs_parent(const char *path, char *out);/* "D:\A\B" -> "D:\A"; a root gives itself */
void fs_join(const char *dir, const char *name, char *out);   /* cut at TK_PATH, as DS always did */
int  fs_is_root(const char *path);
/* Files. fs_load reads the start of a file into buf: at most max bytes,
 * in pieces, stopping early once it holds lines line ends (0: no such
 * limit). It returns the bytes read, or -1 if the file can't be opened.
 * fs_exists: 1 if the file can be opened. */
long fs_load(const char *path, char *buf, long max, int lines);
int  fs_exists(const char *path);
/* An .ini file's value (project.ini): the last line for key, in the
 * [section] named, or in any section when section is NULL. 1 if there is
 * one (in out, n bytes), else 0 and out empty. DS reads at most INI_MAX. */
#define INI_MAX 8192L
int  ini_value(const char *path, const char *section, const char *key, char *out, int n);
/* For the file work (OPS.C): TK's calls, and DS's rule for a rename:
 * fs_rename never writes over anything: it fails (EEXIST) if the new name
 * is taken. */
void *fs_open(const char *path, const char *mode);     /* a FILE *, or NULL */
int  fs_rename(const char *from, const char *to);      /* 0, or -1 and errno */
int  fs_remove(const char *path);                      /* a file (or a link) */
int  fs_mkdir(const char *path);
int  fs_rmdir(const char *path);                       /* an empty folder only */
int  fs_set_time(const char *path, long mtime);
int  fs_stat(const char *path, TK_Entry *e);
int  fs_attr(const char *path);                        /* its TK_FA_ bits, or -1 */
int  fs_set_attr(const char *path, int attr);
long long fs_free(const char *path);                   /* -1: unknown */
int  fs_same_drive(const char *a, const char *b);
int  fs_long_names(const char *path);
int  fs_true_name(const char *path, char *out);        /* as tk_true_name */
#ifdef DS_TEST
extern int fs_test_rename_fail_at, fs_test_rename_fails;  /* the Nth fs_rename from now (1 is the next) fails, and so many after it */
extern int fs_test_remove_fail_at, fs_test_rmdir_fail_at;  /* the Nth fs_remove, fs_rmdir from now fails */
extern int t_file_reads;                                   /* fs_load's reads, and their bytes */
extern long t_file_bytes;
#endif

/* ---- names: MAIN.C ----------------------------------------------------------- */
#define CMD_MAX TK_CMD_MAX
enum { PR_PAUSE = TK_EXEC_PAUSE, PR_SHELL = TK_EXEC_SHELL };

/* ---- the screen's layout ------------------------------------------------------ */
/* TK's: row 0 the menu bar, the last row the keys, the one above it the
 * status row; the desktop (TK_DESK_TOP, TK_DESK_ROWS) between. */

/* ---- commands: what the menus, and the keys beside their items, do ---------- */
/* C_DRIVE + 0 is A:, C_DRIVE + 2 is C: ... */
enum {
    C_NONE, C_OPEN, C_EDIT, C_RUN, C_BUILD, C_NEWDIR, C_RENAME, C_DELETE, C_EXIT,
    C_MARK, C_MARKALL, C_COPY, C_CUT, C_PASTE, C_DROP, C_UP, C_PROJECTS, C_GOTO,
    C_SIZE, C_ICONS, C_HIDDEN, C_REREAD, C_MANUAL, C_KEYS, C_ABOUT, C_SHELL, C_OPENWITH, C_VIEWDX,
    C_CRASH,                       /* only in a build with DS_TEST_CRASH: see MAIN.C */
    C_DRIVE
};
void do_command(int cmd);                           /* MAIN.C */
/* The manual (DS.TXT, built in as MANUAL.H): its contents, or the topic
 * of that title (such as "The keys") when topic isn't NULL. Until Esc. */
void ds_manual(const char *topic);                  /* MAIN.C */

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
    /* A copy into the folder its original is in: the name for each of
     * paths (ops_here says which), or NULL for OPS's own ("Copy of NAME",
     * NAME~1.EXT). A file's name that is there gets the exists question;
     * a folder copied onto a folder that is there would be merged into
     * it, so WORK.C never gives a folder a name that is there. */
    const char *const *as;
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
    char tmp_name[TK_PATH];            /* a file left under a temporary name, or empty */
    char failed[TK_PATH]; char why[80];
} OpsResult;
int  ops_count(const char *path, int *files, int *folders);  /* the path itself and all inside it; 0, or -1 */
int  ops_run(int op, const char *const *paths, int n, const char *dest, const OpsAsk *ask, OpsResult *res);
int  ops_run_states(int op, const char *const *paths, int n, const char *dest, const OpsAsk *ask, OpsResult *res,
                    unsigned char *state);
int  ops_rename(const char *path, const char *new_name);     /* 0, or -1 and ops_why */
int  ops_mkdir(const char *dir, const char *name);           /* 0, or -1 and ops_why */
int  ops_here(const char *path, const char *dest);          /* 1: path's folder is dest (a copy needs a new name) */
/* 1 if name can't be given to something new in dir, with ops_why saying
 * why: not a valid name, a device's name (CON, NUL, COM1 ...), or not 8.3
 * on a drive without long names. Rename and New folder use it too. */
int  ops_name_problem(const char *dir, const char *name);
int  ops_same_file(const char *a, const char *b);
/* The spelling a name typed for something new in dir is stored in, as DE
 * 0.10.1 spells a name typed (its rules N1-N4): the folder has it exactly:
 * as typed; it has it in one other case only: that spelling; in two or
 * more: as typed; not at all: an 8.3 name in capitals (NOTES.C, OLD),
 * unless its name part is makefile, in any case (make looks for it as
 * written); any other as typed. except: an entry to leave out of the
 * folder (the one being renamed), or NULL. A folder that can't be read:
 * as typed. It only chooses a spelling: every "already there" question
 * and refusal still comes after it, by DOS's own look. */
void ops_name_case(const char *dir, char *name, const char *except);            /* the same file under two names (DOS's true names) */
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
enum { E_ENTER, E_EDIT, E_RUN, E_ASK, E_SHOW, E_DX };      /* what Enter does */
extern int dx_here;                 /* OPEN.C: 1 when DX is there to show a file in (open_find_dx) */
int         kind_of(const char *dir, const TK_Entry *e);
/* 1 if the file's first 512 bytes are text (no NUL, few control
 * characters): a file of a kind DS doesn't know by its name (.gitignore,
 * NOTES) is then K_TEXT. Only the selected file is read so. */
int         kind_is_text(const char *path);
const char *kind_name(int kind, const char *name);         /* "C source", "Folder" ... */
/* kind_name, but for the entry the preview has read: a .H whose first
 * 4 KB show C++ (lang_of_text) is a "C++ header", as DE's status line says. */
const char *kind_name_of(int kind, const TK_Entry *e);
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
/* Each kind's icon is two characters whose shapes DS draws (tk_shapes).
 * icon_put draws the two cells in front of a name, in the lists and the
 * folder preview, for an entry of that K_ kind: its icon, or, when the
 * display can't change shapes or the icons are turned off, plain
 * characters: \x10 and a space for a folder, a project or a drive; two
 * spaces for the rest. */
#define icons_on (tk_shapes_on())               /* the icons are on the screen now */
int  icons_set(int on);                     /* returns icons_on */
void icon_put(int r, int c, int kind, int a);
/* While the icons are shown, a character that is one of their codes, in
 * a name or a file, is drawn as '.' by tk_text (tk_safe), so it never
 * looks like an icon. */

/* ---- settings: CONFIG.C -------------------------------------------------------- */
/* DS.INI, in the folder DS.EXE is in: "screen = 132x50" (or "default":
 * no size of DS's own), "icons = yes" (or no), "hidden = no" (or yes). An
 * old "lines = 50", with no screen line, is 80 x 50. Other lines are kept
 * as they are. No file, or one that can't be read, means these defaults;
 * one that can't be written is no error: the settings last until DS ends.
 * cfg_cols and cfg_rows are 0 for no size of DS's own. */
extern int cfg_cols, cfg_rows, cfg_icons, cfg_hidden;
void config_where(const char *argv0);       /* DS.EXE's path; no folder in it: no DS.INI */
void config_load(void);
void config_save(void);

/* ---- the three columns: PANEL.C ---------------------------------------------- */
/* The left column is the folder above (at a drive's root: the drives),
 * its cursor on the folder you are in; the middle one is where you are;
 * the right one shows what is selected (PREVIEW.C). mark holds one byte
 * for each entry, 1 when it is marked (drawn in A_SELECT). kind holds
 * each entry's K_ kind once it is known, 0xFF before. */
typedef struct { char dir[TK_PATH]; TK_Entry *e; int n, cur, top; unsigned char *mark, *kind; } List;
extern List mid, left;
int  panel_go(const char *dir);             /* 0, or -1 with the lists unchanged */
void panel_draw(void);                      /* the three frames, lists, scroll bars */
void panel_status(void);                    /* the status row */
/* A word on the status row's right, in place of the counts, until the
 * next key ("3 dropped"); NULL takes it away. */
void panel_note(const char *s);
int  panel_key(int k);                      /* 1 if it used the key */
const TK_Entry *panel_sel(void);               /* NULL in an empty folder */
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
void open_find_dx(void);                    /* DX looked for: E:\BIN\DX.EXE, else on the PATH (dx_here) */
void open_with(void);                       /* File > Open with: DE, or DX */
void open_view_dx(void);                    /* F3, File > View in DX: the selected file in DX */
void open_edit(void);                       /* F4 */
void open_build(void);                      /* F9 */
void open_leave(void);                      /* Alt+X: DOS is left in the shown folder */
void open_run(void);                        /* File > Run: a program or batch file, no question */
void open_shell(void);                      /* the DOS prompt (COMSPEC), in the shown folder */
/* The project F9 builds: the selected project folder, else the nearest
 * folder at or above the shown one that holds project.ini. 1 and its path
 * in out (TK_PATH long), or 0. */
int  open_project(char *out);

/* ---- starting: MAIN.C ---------------------------------------------------------- */
int  ds_main(int argc, char **argv);   /* all of DS; main() calls it */
void ds_paint(void);               /* DS's part of the screen: the columns and the status row (TK draws the rest) */
int  ds_key(int k);                /* a key (or mouse event) for DS: 1 if it used it */

#endif
