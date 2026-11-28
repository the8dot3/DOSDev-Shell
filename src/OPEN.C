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

#define INI_MAX 8192L                  /* the most of a project.ini read */

/* A name as a command takes it: in double quotes if it holds a space. */
static void quoted(const char *name, char *out, size_t n)
{
    snprintf(out, n, strchr(name, ' ') ? "\"%s\"" : "%s", name);
}

/* Is cmd short enough for DOS? If not, a message says so, naming what
 * it was for ("open MAIN.C"). */
static int fits(const char *cmd, const char *what)
{
    char s[DS_PATH + 160];
    if (strlen(cmd) <= CMD_MAX)
        return 1;
    snprintf(s, sizeof s, "The command to %s would be too long. DOS takes commands of at most %d characters.",
             what, CMD_MAX);
    ui_message("Too long", s);
    return 0;
}

/* Run cmd in the folder in, then read the shown folder again (keeping the
 * selection by name) and draw everything on the screen as it now is. */
static void run_in(const char *in, const char *cmd, int flags)
{
    char s[DS_PATH + 160];
    int st;
    if (plat_chdir(in)) {
        snprintf(s, sizeof s, "DS couldn't go to %s, so nothing was run. The drive may not be ready, or the folder may be gone.", in);
        ui_message("Can't run", s);
        panel_reread();
        return;
    }
    plat_shapes_done();                /* the program gets the display's own shapes */
    st = plat_run(cmd, flags);
    ds_screen();                       /* the program may have left another size, and DOS's shapes */
    panel_reread();
    if (st == -1) {
        snprintf(s, sizeof s, "%.200s couldn't be run.", cmd);
        ui_message("Can't run", s);
    }
}

/* DE on the selected file, with no pause: when DE ends, DS is back. */
static void edit(const Entry *e)
{
    char where[DS_PATH], q[DS_PATH + 4], cmd[DS_PATH + 8], what[DS_PATH + 16];
    if (!plat_which("DE", where)) {
        ui_message("No DE", "DE isn't on the PATH, so there is nothing to open this with.");
        return;
    }
    quoted(e->name, q, sizeof q);
    snprintf(cmd, sizeof cmd, "DE %s", q);
    snprintf(what, sizeof what, "open %s", e->name);
    if (fits(cmd, what))
        run_in(mid.dir, cmd, 0);
}

/* A program or batch file, by its name, with a pause after. */
static void run_file(const Entry *e)
{
    char cmd[DS_PATH + 4], what[DS_PATH + 16];
    quoted(e->name, cmd, sizeof cmd);
    snprintf(what, sizeof what, "run %s", e->name);
    if (fits(cmd, what))
        run_in(mid.dir, cmd, PR_PAUSE);
}

/* A file DS has no use for: what it is, and that F4 opens it in DE. */
static void show_facts(const Entry *e, int kind)
{
    char s[DS_PATH + 160], n[32];
    commas(e->size, n);
    snprintf(s, sizeof s, "%s: %s, %s byte%s. Enter doesn't open this kind of file. F4 opens it in DE.",
             e->name, kind_name(kind, e->name), n, e->size == 1 ? "" : "s");
    ui_message("File", s);
}

void open_enter(void)
{
    const Entry *e = panel_sel();
    int kind = panel_sel_kind();
    char s[DS_PATH + 80];
    if (!e)
        return;
    switch (kind_enter(kind)) {
    case E_EDIT: edit(e); break;
    case E_RUN: run_file(e); break;
    case E_ASK:
        snprintf(s, sizeof s, "%s is a batch file. Run it, or open it in DE?", e->name);
        switch (ui_ask("Batch file", s, "~R~un|~E~dit|Cancel")) {
        case 0: run_file(e); break;
        case 1: edit(e); break;
        }
        break;
    case E_SHOW: show_facts(e, kind); break;
    default: break;                    /* a folder: the columns go in */
    }
}

void open_edit(void)
{
    const Entry *e = panel_sel();
    char s[DS_PATH + 80];
    if (!e)
        return;
    if (e->attr & FA_DIR) {
        snprintf(s, sizeof s, "%s is a folder. F4 opens files in DE.", e->name);
        ui_message("Edit", s);
        return;
    }
    edit(e);
}

/* ---- the project ---------------------------------------------------------------- */

static char *trim(char *s)
{
    char *end;
    while (*s == ' ' || *s == '\t')
        s++;
    end = s + strlen(s);
    while (end > s && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r'))
        *--end = 0;
    return s;
}

/* build_on and build from a project.ini, as DE reads them: "key = value"
 * lines in any section; lines starting with #, ; or [ are skipped. */
static void read_build(const char *dir, char *on, size_t on_n, char *build, size_t build_n)
{
    char path[DS_PATH], *buf = xrealloc(NULL, INI_MAX + 1), *line, *next;
    long n;
    on[0] = build[0] = 0;
    fs_join(dir, "project.ini", path);
    n = fs_load(path, buf, INI_MAX, 0);
    buf[n > 0 ? n : 0] = 0;
    for (line = buf; line; line = next) {
        char *eq, *s;
        next = strchr(line, '\n');
        if (next)
            *next++ = 0;
        s = trim(line);
        if (*s == '#' || *s == ';' || *s == '[' || !(eq = strchr(s, '=')))
            continue;
        *eq = 0;
        if (eq_nocase(trim(s), "build_on"))
            snprintf(on, on_n, "%s", trim(eq + 1));
        else if (eq_nocase(trim(s), "build"))
            snprintf(build, build_n, "%s", trim(eq + 1));
    }
    free(buf);
}

/* The project at or above the shown folder is looked for once each time
 * a folder is read (panel_gen), not on each draw of the key row. */
static int above_gen = -1, above_found;
static char above_dir[DS_PATH];

int open_project(char *out)
{
    char d[DS_PATH], ini[DS_PATH];
    const Entry *e = panel_sel();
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
        snprintf(out, DS_PATH, "%s", above_dir);
    return above_found;
}

/* The project's build: build from project.ini when build_on is dos, else
 * its BUILD.BAT; run in the project's folder, with a pause after. */
void open_build(void)
{
    char dir[DS_PATH], on[16], build[256], bat[DS_PATH], s[DS_PATH + 200];
    if (!open_project(dir)) {
        ui_message("Build", "This isn't inside a DOSDev project.");
        return;
    }
    read_build(dir, on, sizeof on, build, sizeof build);
    if (eq_nocase(on, "dos") && build[0]) {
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
    ui_message("Build", s);
}

/* File > Run: a program or a batch file, run with no question. */
void open_run(void)
{
    const Entry *e = panel_sel();
    int kind = panel_sel_kind();
    char s[DS_PATH + 80];
    if (!e)
        return;
    if (kind == K_PROGRAM || kind == K_BATCH) {
        run_file(e);
        return;
    }
    snprintf(s, sizeof s, "%s isn't a program or a batch file, so it can't be run.", e->name);
    ui_message("Run", s);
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
        plat_chdir(mid.dir);
}
