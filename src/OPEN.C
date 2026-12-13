/* DS - opening things: Enter on a file, F4 (edit in DE), F9 (build the
 * project), File > Run, the DOS prompt, and leaving DOS in the shown
 * folder at the end.
 *
 * Every program is run in the shown folder, by its name, so a command is
 * short: "DE MAIN.C", "MAIN.EXE". DOS takes commands of at most 126
 * characters; a longer one is not run cut short, DS says so instead. A
 * program can change anything on the disk, so the folder is read again
 * after each one. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "DS.H"

/* A name as a command takes it: in double quotes if it holds a space. */
static void quoted(const char *name, char *out, size_t n)
{
    snprintf(out, n, strchr(name, ' ') ? "\"%s\"" : "%s", name);
}

/* A file's name given to DE or DX: as quoted, and .\ before one that
 * begins with @ (DJGPP's start-up reads @NAME as a file of arguments) or
 * - (read as an option, -CHECK as /CHECK). */
static void quoted_arg(const char *name, char *out, size_t n)
{
    char t[TK_PATH + 4];
    snprintf(t, sizeof t, "%s%s", name[0] == '@' || name[0] == '-' ? ".\\" : "", name);
    quoted(t, out, n);
}

/* Is cmd short enough for DOS? If not, a message says so, naming what
 * it was for ("open MAIN.C"). */
static int fits(const char *cmd, const char *what)
{
    char s[TK_PATH + 160];
    if (strlen(cmd) <= CMD_MAX)
        return 1;
    snprintf(s, sizeof s, "The command to %s would be too long. DOS takes commands of at most %d characters.",
             what, CMD_MAX);
    tk_message("Too long", s);
    return 0;
}

/* Run cmd in the folder in, then read the shown folder again (keeping the
 * selection by name) and draw everything on the screen as it now is.
 * Returns the program's exit status, -1 when it couldn't be run (DS has
 * said so), -2 when DS couldn't go to the folder (said too). */
static int run_in(const char *in, const char *cmd, int flags)
{
    char s[TK_PATH + 160];
    int st;
    if (tk_chdir(in)) {
        snprintf(s, sizeof s, "DS couldn't go to %s, so nothing was run. The drive may not be ready, or the folder may be gone.", in);
        tk_message("Can't run", s);
        panel_reread();
        return -2;
    }
    st = tk_exec(cmd, flags);          /* TK gives it DOS's screen, and takes DS's back after */
    tk_rescan(mid.dir);                /* in DOSDev: what changed from Linux meanwhile is seen too */
    panel_reread();
    if (st == -1) {
        snprintf(s, sizeof s, "%.200s couldn't be run.", cmd);
        tk_message("Can't run", s);
    }
    return st;
}

/* DE on the selected file, with no pause: when DE ends, DS is back. */
static void edit(const TK_Entry *e)
{
    char where[TK_PATH], q[TK_PATH + 8], cmd[TK_PATH + 12], what[TK_PATH + 16], s[3 * TK_PATH + 200], name[TK_PATH];
    int st;
    snprintf(name, sizeof name, "%s", e->name);   /* (e goes when the folder is read again) */
    if (!tk_which("DE", where)) {
        tk_message("No DE", "DE isn't on the PATH, so there is nothing to open this with.");
        return;
    }
    quoted_arg(e->name, q, sizeof q);
    snprintf(cmd, sizeof cmd, "DE %s", q);
    snprintf(what, sizeof what, "open %s", e->name);
    if (fits(cmd, what) && (st = run_in(mid.dir, cmd, 0)) > 0) {
        /* what DE said went with DOS's screen, when DS took its own back */
        snprintf(s, sizeof s, "DE ended with code %d, on %s. What it said was on DOS's screen: type DE %s at the DOS prompt (the system menu) to read it.",
                 st, name, q);
        tk_message("DE", s);
    }
}

/* A program or batch file, by its name, with a pause after. */
static void run_file(const TK_Entry *e)
{
    char cmd[TK_PATH + 4], what[TK_PATH + 16];
    quoted(e->name, cmd, sizeof cmd);
    snprintf(what, sizeof what, "run %s", e->name);
    if (fits(cmd, what))
        run_in(mid.dir, cmd, PR_PAUSE);
}

/* DX, the file inspector, for a file DS doesn't open itself: a picture
 * (BMP, PCX), an archive, a program's bytes, any other file. It is
 * looked for once, when DS starts: E:\BIN\DX.EXE (DOSDev's), else DX on
 * the PATH. */
int dx_here;
static char dx_path[TK_PATH];

void open_find_dx(void)
{
    TK_Entry e;
    if (!fs_stat("E:\\BIN\\DX.EXE", &e))
        strcpy(dx_path, "E:\\BIN\\DX.EXE");
    else if (!tk_which("DX", dx_path))
        dx_path[0] = 0;
    dx_here = dx_path[0] != 0;
}

/* DX on the selected file, with no pause: when DX ends, DS is back.
 * text: the file is text (F3 on it): DX /TEXT NAME, its text view. */
static void show_in_dx(const TK_Entry *e, int text)
{
    char q[TK_PATH + 8], prog[TK_PATH + 4], cmd[2 * TK_PATH + 24], what[TK_PATH + 16], s[3 * TK_PATH + 200], name[TK_PATH];
    int st;
    snprintf(name, sizeof name, "%s", e->name);   /* (e goes when the folder is read again) */
    quoted_arg(e->name, q, sizeof q);
    quoted(dx_path, prog, sizeof prog);   /* (a PATH folder may have a space in its name) */
    /* a picture: /SHOW, so DX shows the picture first (DX.TXT) */
    snprintf(cmd, sizeof cmd, "%s %s%s", prog, ext_is(name, " BMP PCX ") ? "/SHOW " : text ? "/TEXT " : "", q);
    snprintf(what, sizeof what, "show %s", e->name);
    if (!fits(cmd, what))
        return;
    st = run_in(mid.dir, cmd, 0);
    if (st == 1 && (strstr(cmd, " /SHOW ") || strstr(cmd, " /TEXT "))) {
        /* DX 0.3 and older don't know /SHOW (0.3.1, /TEXT), and end with
         * 1: as they want it, then (F9 there shows the picture, F4 the text) */
        snprintf(cmd, sizeof cmd, "%s %s", prog, q);
        st = run_in(mid.dir, cmd, 0);
    }
    if (st > 0) {
        /* DX ends with 1 when it can't open the file; it said why on DOS's
         * screen, which DS has taken back */
        snprintf(s, sizeof s, "DX couldn't show %s (it ended with code %d). To read what it said, type DX %s at the DOS prompt (the system menu).",
                 name, st, q);
        tk_message("DX", s);
    }
}

/* A file DS has no use for: what it is, and that F4 opens it in DE. */
static void show_facts(const TK_Entry *e, int kind)
{
    char s[TK_PATH + 160], n[32];
    tk_commas(e->size, n);
    snprintf(s, sizeof s, "%s: %s, %s byte%s. Enter doesn't open this kind of file. F4 opens it in DE.",
             e->name, kind_name(kind, e->name), n, e->size == 1 ? "" : "s");
    tk_message("File", s);
}

void open_enter(void)
{
    const TK_Entry *e = panel_sel();
    int kind = panel_sel_kind();
    char s[TK_PATH + 80];
    if (!e)
        return;
    switch (kind_enter(kind)) {
    case E_EDIT: edit(e); break;
    case E_RUN: run_file(e); break;
    case E_ASK:
        snprintf(s, sizeof s, "%s is a batch file. Run it, or open it in DE?", e->name);
        switch (tk_ask("Batch file", s, "~R~un|~E~dit|Cancel", 0)) {
        case 0: run_file(e); break;
        case 1: edit(e); break;
        }
        break;
    case E_SHOW: show_facts(e, kind); break;
    case E_DX: show_in_dx(e, 0); break;
    default: break;                    /* a folder: the columns go in */
    }
}

/* Paint currently edits only HERO.SPR in its working folder. Never
 * offer it for another sprite: that would edit the wrong drawing. */
static int find_paint(char *path)
{
    TK_Entry file;
    if (!fs_stat("E:\\BIN\\DP.EXE", &file) && !(file.attr & TK_FA_DIR)) {
        strcpy(path, "E:\\BIN\\DP.EXE");
        return 1;
    }
    return tk_which("DP", path) && ext_is(path, " EXE ");
}

void open_with(void)
{
    const char *choices[3] = { "Editor (DE)" };
    const TK_Entry *e = panel_sel();
    char s[TK_PATH + 80], path[TK_PATH], command[TK_PATH + 4];
    int k, count = 1, paint = -1;
    if (!e)
        return;
    if (e->attr & TK_FA_DIR) {
        snprintf(s, sizeof s, "%s is a folder: Enter goes into it.", e->name);
        tk_message("Open with", s);
        return;
    }
    if (dx_here)
        choices[count++] = "Inspector (DX)";
    if (tk_eq_nocase(e->name, "HERO.SPR") && find_paint(path)) {
        paint = count;
        choices[count++] = "Paint (DP)";
    }
    k = tk_pick("Open with", choices, count, 0, -1, -1);
    if (k < 0)
        return;
    if (k == 0)
        edit(e);
    else if (k == paint) {
        quoted(path, command, sizeof command);
        if (fits(command, "start Paint") && run_in(mid.dir, command, 0) > 0)
            tk_message("Paint", "DP could not open HERO.SPR. Run DP at the DOS prompt for details.");
    } else if (k == 1)
        show_in_dx(e, 0);
}

void open_view_dx(void)
{
    const TK_Entry *e = panel_sel();
    char s[TK_PATH + 120];
    if (!e)
        return;
    if (e->attr & TK_FA_DIR) {
        snprintf(s, sizeof s, "%s is a folder. F3 shows files in DX.", e->name);
        tk_message("View in DX", s);
    } else if (!dx_here)
        tk_message("No DX", "DX isn't there (E:\\BIN\\DX.EXE, or DX on the PATH), so there is nothing to show this in. F4 opens it in DE.");
    else
        show_in_dx(e, panel_sel_kind() == K_SOURCE || panel_sel_kind() == K_TEXT);
}

void open_edit(void)
{
    const TK_Entry *e = panel_sel();
    char s[TK_PATH + 80];
    if (!e)
        return;
    if (e->attr & TK_FA_DIR) {
        snprintf(s, sizeof s, "%s is a folder. F4 opens files in DE.", e->name);
        tk_message("Edit", s);
        return;
    }
    edit(e);
}

/* ---- the project ---------------------------------------------------------------- */

/* build_on and build from a project.ini, from any section, as DE reads
 * them: DE's contract is that these two keys count wherever they are,
 * and DS builds a project the way DE does. (The preview reads name,
 * output and template from [project] only.) */
static void read_build(const char *dir, char *on, size_t on_n, char *build, size_t build_n)
{
    char path[TK_PATH];
    fs_join(dir, "project.ini", path);
    ini_value(path, NULL, "build_on", on, (int)on_n);
    ini_value(path, NULL, "build", build, (int)build_n);
}

/* The project at or above the shown folder is looked for once each time
 * a folder is read (panel_gen), not on each draw of the key row. */
static int above_gen = -1, above_found;
static char above_dir[TK_PATH];

int open_project(char *out)
{
    char d[TK_PATH], ini[TK_PATH];
    const TK_Entry *e = panel_sel();
    if (e && panel_sel_kind() == K_PROJECT) {
        fs_join(mid.dir, e->name, out);
        return 1;
    }
    if (!mid.dir[0])
        return 0;
    if (above_gen != panel_gen) {
        above_gen = panel_gen;
        above_found = 0;
        snprintf(d, sizeof d, "%s", mid.dir);
        for (;;) {
            fs_join(d, "project.ini", ini);
            if (fs_exists(ini)) {
                snprintf(above_dir, sizeof above_dir, "%s", d);
                above_found = 1;
                break;
            }
            if (fs_is_root(d))
                break;
            fs_parent(d, d);
        }
    }
    if (above_found)
        snprintf(out, TK_PATH, "%s", above_dir);
    return above_found;
}

/* The project's build: build from project.ini when build_on is dos, else
 * its BUILD.BAT; run in the project's folder, with a pause after. */
void open_build(void)
{
    char dir[TK_PATH], on[16], build[256], bat[TK_PATH], s[TK_PATH + 200];
    if (!open_project(dir)) {
        tk_message("Build", "This isn't inside a DOSDev project.");
        return;
    }
    read_build(dir, on, sizeof on, build, sizeof build);
    if (tk_eq_nocase(on, "dos") && build[0]) {
        if (fits(build, "build this project"))
            run_in(dir, build, PR_PAUSE);
        return;
    }
    fs_join(dir, "BUILD.BAT", bat);
    if (fs_exists(bat)) {
        run_in(dir, "BUILD.BAT", PR_PAUSE);
        return;
    }
    snprintf(s, sizeof s, "DS has nothing to build %s with. Its project.ini doesn't give a DOS build "
             "(build_on = dos and a build command), and it has no BUILD.BAT.", dir);
    tk_message("Build", s);
}

/* File > Run: a program or a batch file, run with no question. */
void open_run(void)
{
    const TK_Entry *e = panel_sel();
    int kind = panel_sel_kind();
    char s[TK_PATH + 80];
    if (!e)
        return;
    if (kind == K_PROGRAM || kind == K_BATCH) {
        run_file(e);
        return;
    }
    snprintf(s, sizeof s, "%s isn't a program or a batch file, so it can't be run.", e->name);
    tk_message("Run", s);
}

/* The DOS prompt: COMSPEC (else COMMAND.COM) in the shown folder, with no
 * pause after; EXIT comes back to DS. */
void open_shell(void)
{
    const char *shell = getenv("COMSPEC");
    if (!shell || !shell[0])
        shell = "COMMAND.COM";
    if (mid.dir[0] && fits(shell, "start the DOS prompt"))
        run_in(mid.dir, shell, PR_SHELL);
}

void open_leave(void)
{
    if (mid.dir[0])
        tk_chdir(mid.dir);
}
