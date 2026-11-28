/* DS - file work on the shown folder, the part that talks to you:
 * marking (Space), picking up what to copy or move (Ctrl+C, Ctrl+X),
 * putting it down (Ctrl+V), delete (F8), rename (F6) and a new folder
 * (F7). The questions OPS.C asks are boxes here, and what it reports is a
 * message. OPS.C does the work itself, with no screen code; PANEL.C has
 * the lists this works on (mid, the middle column).
 *
 * Wherever something would be replaced or removed, the button lit first
 * (taken by Enter alone) is the one that does nothing: Cancel or Stop. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "DS.H"

/* ---- marking and carrying -------------------------------------------------------------- */

static char **carry;                   /* what is carried: whole paths */
static int ncarry, carry_move;         /* how many; 1 to move them, 0 to copy them */

int panel_marked(void)
{
    int i, m = 0;
    for (i = 0; i < mid.n; i++)
        m += mid.mark[i] != 0;
    return m;
}

static void carry_free(void)
{
    int i;
    for (i = 0; i < ncarry; i++)
        free(carry[i]);
    free(carry);
    carry = NULL;
    ncarry = 0;
}

int panel_carrying(int *move)
{
    if (move)
        *move = carry_move;
    return ncarry;
}

static void paths_free(char **v, int n)
{
    int i;
    for (i = 0; i < n; i++)
        free(v[i]);
    free(v);
}

/* An entry's whole path: 0, or -1 (and a message) when it would be too
 * long, as a path cut short could be another file's. */
static int entry_path(const char *name, char *out)
{
    char s[DS_PATH + 80];
    if (strlen(mid.dir) + 1 + strlen(name) < DS_PATH) {
        fs_join(mid.dir, name, out);
        return 0;
    }
    snprintf(s, sizeof s, "The path of %s is too long for DS to work on.", name);
    ui_message("Too long", s);
    return -1;
}

/* The marked entries' paths, or the selected one's; how many (none if
 * one of them has a path too long). */
static int chosen(char ***out)
{
    char p[DS_PATH], **v = NULL;
    int i, n = 0, m = panel_marked();
    for (i = 0; i < mid.n; i++)
        if (m ? mid.mark[i] : i == mid.cur) {
            if (entry_path(mid.e[i].name, p)) {
                paths_free(v, n);
                *out = NULL;
                return 0;
            }
            v = xrealloc(v, (n + 1) * sizeof *v);
            v[n++] = xstrdup(p);
        }
    *out = v;
    return n;
}

void panel_mark(void)
{
    if (!mid.n)
        return;
    mid.mark[mid.cur] = !mid.mark[mid.cur];
    panel_move(mid.cur + 1);
}

void panel_mark_all(void)
{
    int all = mid.n && panel_marked() == mid.n;
    if (mid.n)
        memset(mid.mark, !all, mid.n);
}

void panel_pick(int move)
{
    char **v;
    int n = chosen(&v);
    if (!n)
        return;
    carry_free();
    carry = v;
    ncarry = n;
    carry_move = move;
    if (mid.n)
        memset(mid.mark, 0, mid.n);    /* picked up: the marks have done their work */
}

void panel_drop(void)
{
    carry_free();
}

/* ---- the questions OPS.C asks, and what it reports --------------------------------------- */

static const char *verb;               /* "Copying", "Moving", "Deleting": for the progress line */

/* A path as a question shows it: its name if it is in the shown folder,
 * else whole. */
static const char *shown_name(const char *path)
{
    static char up[DS_PATH];
    fs_parent(path, up);
    return eq_nocase(up, mid.dir) ? base_name(path) : path;
}

static int answer(int k)
{
    return k == 0 ? ANS_YES : k == 1 ? ANS_SKIP : k == 2 ? ANS_ALL : ANS_STOP;
}

static int ask_exists(const char *path)
{
    char s[DS_PATH + 40];
    snprintf(s, sizeof s, "%s is already there.", shown_name(path));
    return answer(ui_ask_def("Already there", s, "~R~eplace|~S~kip|Replace ~a~ll|S~t~op", 3));
}

/* "MAIN.C is read-only and hidden." */
static void special_text(char *s, size_t size, const char *path, int a)
{
    snprintf(s, size, "%s is %s%s%s%s%s.", shown_name(path),
             a & FA_RDONLY ? "read-only" : "", (a & FA_RDONLY) && (a & (FA_HIDDEN | FA_SYSTEM)) ? " and " : "",
             a & FA_HIDDEN ? "hidden" : "", (a & FA_HIDDEN) && (a & FA_SYSTEM) ? " and " : "",
             a & FA_SYSTEM ? "a system file" : "");
}

/* A move's original of that kind, asked about before the move begins. */
static int ask_original(const char *path, int a)
{
    char s[DS_PATH + 120];
    special_text(s, sizeof s - 40, path, a);
    strcat(s, "\nMove it anyway? Skip leaves it where it is.");
    return answer(ui_ask_def("Move", s, "~M~ove|~S~kip|Move ~a~ll|S~t~op", 3));
}

static int ask_special(const char *path, int a)
{
    char s[DS_PATH + 120];
    int deleting = !strcmp(verb, "Deleting");
    snprintf(s, sizeof s, "%s is %s%s%s%s%s.\n%s it anyway?", shown_name(path),
             a & FA_RDONLY ? "read-only" : "", (a & FA_RDONLY) && (a & (FA_HIDDEN | FA_SYSTEM)) ? " and " : "",
             a & FA_HIDDEN ? "hidden" : "", (a & FA_HIDDEN) && (a & FA_SYSTEM) ? " and " : "",
             a & FA_SYSTEM ? "a system file" : "", deleting ? "Delete" : "Replace");
    return answer(ui_ask_def(deleting ? "Delete" : "Replace", s,
                             deleting ? "~D~elete|~S~kip|Delete ~a~ll|S~t~op" : "~R~eplace|~S~kip|Replace ~a~ll|S~t~op", 3));
}

static int ask_progress(const char *path)
{
    return ui_progress(verb, path);
}

static const OpsAsk asker = { ask_exists, ask_special, ask_progress, ask_original };

/* How it went, when it didn't go as asked: total is the files it was to
 * do. */
static void report(int st, const OpsResult *res, int total)
{
    char s[DS_PATH + 160];
    int not = total - res->files;
    if (not < 0)
        not = 0;
    if (st < 0 && !res->failed[0]) {
        ui_message("Can't do that", res->why);
        return;
    }
    if (st < 0)
        snprintf(s, sizeof s, "Stopped at %s: %s %d done, %d not.", res->failed, res->why, res->files, not);
    else if (st > 0)
        snprintf(s, sizeof s, "Stopped, as you asked. %d done, %d not.", res->files, not);
    else
        return;
    ui_message("Stopped", s);
}

static int files_in(char **v, int n)
{
    int i, f, d, total = 0;
    for (i = 0; i < n; i++)
        if (!ops_count(v[i], &f, &d))
            total += f;
    return total;
}

/* "1 was", "3 were" */
static const char *was(int n)
{
    return n == 1 ? "was" : "were";
}

/* A line more on s: fmt with a number and two strings. */
static void addf(char *s, size_t size, const char *fmt, int a, const char *b, const char *c)
{
    size_t len = strlen(s);
    char t[DS_PATH + 120];
    snprintf(t, sizeof t, fmt, a, b, c);
    snprintf(s + len, size - len, "%s%s", len ? "\n" : "", t);
}

/* A line more on s, as it is. */
static void addl(char *s, size_t size, const char *line)
{
    size_t len = strlen(s);
    snprintf(s + len, size - len, "%s%s", len ? "\n" : "", line);
}

/* What a move that didn't move everything did, from the engine's exact
 * counts, and each original left in place by name (or by number when
 * there are many). Never a copy where none was made. */
static void move_report(int st, const OpsResult *res, const unsigned char *state)
{
    char s[4 * DS_PATH + 800] = "", names[200] = "", t[2 * DS_PATH + 80];
    int i, left = 0, fit = 1, nparts = 0;
    if (st < 0)
        snprintf(s, sizeof s, "Stopped at %s: %s", res->failed[0] ? res->failed : mid.dir, res->why);
    else if (st > 0)
        snprintf(s, sizeof s, "Stopped, as you asked.");
    if (res->moved)
        addf(s, sizeof s, "%d %s moved.%s", res->moved, was(res->moved), "");
    else
        addl(s, sizeof s, "Nothing was moved.");
    if (res->copied) {
        size_t len;
        addf(s, sizeof s, "%d %s copied whole, and %s in", res->copied, was(res->copied), res->copied == 1 ? "is" : "are");
        len = strlen(s);
        snprintf(s + len, sizeof s - len, " %s.", mid.dir);
    }
    for (i = 0; i < ncarry; i++)       /* a copy that may not be whole, by name */
        if (state[i] == OS_PART && ++nparts <= 3) {
            snprintf(t, sizeof t, "The copy of %s in %s may not be complete.", base_name(carry[i]), mid.dir);
            addl(s, sizeof s, t);
        }
    if (nparts > 3)
        addf(s, sizeof s, "%d more copies may not be complete.%s%s", nparts - 3, "", "");
    if (res->notcopied)
        addf(s, sizeof s, "%d %s not copied, because you skipped %s.", res->notcopied, was(res->notcopied),
             res->notcopied == 1 ? "it" : "them");
    if (res->unreached)
        addf(s, sizeof s, "%d %s not reached.%s", res->unreached, was(res->unreached), "");
    if (res->rmpart)
        addf(s, sizeof s, "%d original %s only partly removed; what was removed is in %s.", res->rmpart, was(res->rmpart),
             mid.dir);
    for (i = 0; i < ncarry; i++)
        if (state[i] == OS_TMP) {
            snprintf(t, sizeof t, "%s is now %s, in the same folder.", base_name(carry[i]), base_name(res->tmp_name));
            addl(s, sizeof s, t);
        }
    if (res->gone)
        addf(s, sizeof s, "%d %s no longer where %s, and DS can't find a copy of it.", res->gone, res->gone == 1 ? "is" : "are",
             res->gone == 1 ? "it was" : "they were");
    for (i = 0; i < ncarry; i++)
        if (state[i] == OS_COPIED || state[i] == OS_PART || state[i] == OS_NOTCOPIED || state[i] == OS_UNREACHED) {
            const char *nm = base_name(carry[i]);
            if (strlen(names) + strlen(nm) + 3 >= sizeof names - 1)
                fit = 0;
            else
                snprintf(names + strlen(names), sizeof names - strlen(names), "%s%s", left ? ", " : "", nm);
            left++;
        }
    if (left && fit && left <= 4) {
        addl(s, sizeof s, left == 1 ? "This original is where it was:" : "These originals are where they were:");
        addl(s, sizeof s, names);
    } else if (left == 1)
        addl(s, sizeof s, "1 original is where it was.");
    else if (left)
        addf(s, sizeof s, "%d originals are where they were.%s%s", left, "", "");
    ui_message(st == 0 ? "Not all moved" : "Stopped", s);
}

/* ---- the commands ---------------------------------------------------------------------- */

void panel_paste(void)
{
    OpsResult res;
    Entry e;
    char s[DS_PATH + 200];
    unsigned char *state;
    int i, j, st, total, had = ncarry;
    if (!ncarry) {
        ui_message("Nothing carried", "Nothing is being carried. Select or mark what you want, press Ctrl+C to "
                   "copy it or Ctrl+X to move it, go to where it should go, and press Ctrl+V.");
        return;
    }
    for (i = j = 0; i < ncarry; i++)   /* what is gone is no longer carried */
        if (!fs_stat(carry[i], &e))
            carry[j++] = carry[i];
        else
            free(carry[i]);
    ncarry = j;
    if (!ncarry) {
        carry_free();
        ui_message("Put down", "What you picked up isn't there any more.");
        return;
    }
    if (ncarry < had) {
        snprintf(s, sizeof s, "%d of what you picked up %s there any more. The rest is put down now.", had - ncarry,
                 had - ncarry == 1 ? "isn't" : "aren't");
        ui_message("Put down", s);
    }
    verb = carry_move ? "Moving" : "Copying";
    total = files_in(carry, ncarry);
    if (!carry_move) {
        st = ops_run(OP_COPY, (const char *const *)carry, ncarry, mid.dir, &asker, &res);
        panel_reread();
        report(st, &res, total);
        return;
    }
    state = xrealloc(NULL, ncarry);
    st = ops_run_states(OP_MOVE, (const char *const *)carry, ncarry, mid.dir, &asker, &res, state);
    panel_reread();
    if (st < 0 && !res.failed[0])
        report(st, &res, total);       /* refused before anything was touched */
    else if (res.moved + res.here < ncarry)
        move_report(st, &res, state);  /* something stays: it is still carried */
    else if (st == 0)
        carry_free();                  /* all moved: nothing is carried now */
    else
        report(st, &res, total);
    free(state);
    for (i = j = 0; i < ncarry; i++)   /* what moved is no longer carried */
        if (!fs_stat(carry[i], &e))
            carry[j++] = carry[i];
        else
            free(carry[i]);
    ncarry = j;
    if (!ncarry)
        carry_free();
}

void panel_delete(void)
{
    char **v, s[DS_PATH + 160], inside[64] = "", what[64] = "";
    OpsResult res;
    int n = chosen(&v), i, files = 0, folders = 0, in_files = 0, in_folders = 0, f, d, st, cur = mid.cur;
    if (!n)
        return;
    for (i = 0; i < n; i++) {
        Entry e;
        if (fs_stat(v[i], &e)) {
            snprintf(s, sizeof s, "%s isn't there any more.", base_name(v[i]));
            paths_free(v, n);
            panel_reread();
            ui_message("Delete", s);
            return;
        }
        if ((e.attr & FA_DIR) && !(e.attr & FA_LINK)) {
            folders++;
            if (!ops_count(v[i], &f, &d)) {
                in_files += f;
                in_folders += d - 1;
            }
        } else
            files++;
    }
    if (folders) {
        if (in_files && in_folders)
            snprintf(inside, sizeof inside, " (%d file%s and %d folder%s inside)", in_files, in_files == 1 ? "" : "s",
                     in_folders, in_folders == 1 ? "" : "s");
        else if (in_files || in_folders)
            snprintf(inside, sizeof inside, " (%d %s%s inside)", in_files ? in_files : in_folders, in_files ? "file" : "folder",
                     (in_files ? in_files : in_folders) == 1 ? "" : "s");
        else
            snprintf(inside, sizeof inside, " (empty)");
    }
    if (n == 1 && files == 1)
        snprintf(s, sizeof s, "Delete %s?", base_name(v[0]));
    else if (n == 1 && folders == 1)
        snprintf(s, sizeof s, "Delete the folder %s%s?", base_name(v[0]), inside);
    else {
        if (files)
            snprintf(what, sizeof what, "%d file%s%s", files, files == 1 ? "" : "s", folders ? " and " : "");
        if (folders)
            snprintf(what + strlen(what), sizeof what - strlen(what), "%d folder%s", folders, folders == 1 ? "" : "s");
        snprintf(s, sizeof s, "Delete %s%s?", what, inside);
    }
    if (ui_ask_def("Delete", s, "~D~elete|Cancel", 1) != 0) {
        paths_free(v, n);
        return;
    }
    verb = "Deleting";
    st = ops_run(OP_DELETE, (const char *const *)v, n, NULL, &asker, &res);
    paths_free(v, n);
    panel_reread();
    if (mid.n && mid.cur == 0)
        panel_move(cur);                  /* near where the deleted one was */
    report(st, &res, files + in_files);
}

/* A name as typed, without spaces around it. */
static void trim(char *s)
{
    size_t n = strlen(s), i = 0;
    while (s[i] == ' ')
        i++;
    memmove(s, s + i, n - i + 1);
    n -= i;
    while (n && s[n - 1] == ' ')
        s[--n] = 0;
}

void panel_rename(void)
{
    char old[DS_PATH], p[DS_PATH], buf[DS_PATH], label[DS_PATH + 40], s[2 * DS_PATH + 120];
    if (!panel_sel())
        return;
    snprintf(old, sizeof old, "%s", panel_sel()->name);
    snprintf(buf, sizeof buf, "%s", old);
    snprintf(label, sizeof label, "A new name for %s:", old);
    if (ui_input("Rename", label, buf, sizeof buf))
        return;
    trim(buf);
    if (entry_path(old, p))
        return;
    if (ops_rename(p, buf)) {
        snprintf(s, sizeof s, "%s can't be renamed to %s.\n%s", old, buf, ops_why);
        ui_message("Can't rename", s);
        return;
    }
    panel_reread();
    panel_select(&mid, buf);
}

void panel_newdir(void)
{
    char buf[DS_PATH] = "", s[DS_PATH + 120];
    if (ui_input("New folder", "The new folder's name:", buf, sizeof buf))
        return;
    trim(buf);
    if (ops_mkdir(mid.dir, buf)) {
        snprintf(s, sizeof s, "A folder called \"%s\" can't be made.\n%s", buf, ops_why);
        ui_message("Can't make the folder", s);
        return;
    }
    panel_reread();
    panel_select(&mid, buf);
}
