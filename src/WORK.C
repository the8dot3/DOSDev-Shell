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

int work_marked(void)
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

int work_carrying(int *move)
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
    char s[TK_PATH + 80];
    if (strlen(mid.dir) + 1 + strlen(name) < TK_PATH) {
        fs_join(mid.dir, name, out);
        return 0;
    }
    snprintf(s, sizeof s, "The path of %s is too long for DS to work on.", name);
    tk_message("Too long", s);
    return -1;
}

/* The marked entries' paths, or the selected one's; how many (none if
 * one of them has a path too long). */
static int chosen(char ***out)
{
    char p[TK_PATH], **v = NULL;
    int i, n = 0, m = work_marked();
    for (i = 0; i < mid.n; i++)
        if (m ? mid.mark[i] : i == mid.cur) {
            if (entry_path(mid.e[i].name, p)) {
                paths_free(v, n);
                *out = NULL;
                return 0;
            }
            v = tk_alloc(v, (n + 1) * sizeof *v);
            v[n++] = tk_strdup(p);
        }
    *out = v;
    return n;
}

void work_mark(void)
{
    if (!mid.n)
        return;
    mid.mark[mid.cur] = !mid.mark[mid.cur];
    panel_move(mid.cur + 1);
}

void work_mark_all(void)
{
    int all = mid.n && work_marked() == mid.n;
    if (mid.n)
        memset(mid.mark, !all, mid.n);
}

void work_pick(int move)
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

void work_drop(void)
{
    carry_free();
}

/* ---- the questions OPS.C asks, and what it reports --------------------------------------- */

static const char *verb;               /* "Copying", "Moving", "Deleting": for the progress line */

/* A path as a question shows it: its name if it is in the shown folder,
 * else whole. */
static const char *shown_name(const char *path)
{
    static char up[TK_PATH];
    fs_parent(path, up);
    return tk_eq_nocase(up, mid.dir) ? tk_base_name(path) : path;
}

/* A question in the middle of the file work: keys typed before it was
 * on the screen are let go first, so none can answer it unseen (a second
 * press meant for the question before, a key typed during a copy). */
static int ask(const char *title, const char *text, const char *buttons, int def)
{
    tk_keys_drop();
    return tk_ask(title, text, buttons, def);
}

static int answer(int k)
{
    return k == 0 ? ANS_YES : k == 1 ? ANS_SKIP : k == 2 ? ANS_ALL : ANS_STOP;
}

static int ask_exists(const char *path)
{
    char s[TK_PATH + 40];
    snprintf(s, sizeof s, "%s is already there.", shown_name(path));
    return answer(ask("Already there", s, "~R~eplace|~S~kip|Replace ~a~ll|S~t~op", 3));
}

/* "MAIN.C is read-only and hidden." */
static void special_text(char *s, size_t size, const char *path, int a)
{
    char words[64];
    attr_words(a, "a system file", words, sizeof words);
    snprintf(s, size, "%s is %s.", shown_name(path), words);
}

/* A move's original of that kind, asked about before the move begins. */
static int ask_original(const char *path, int a)
{
    char s[TK_PATH + 120];
    special_text(s, sizeof s - 40, path, a);
    strcat(s, "\nMove it anyway? Skip leaves it where it is.");
    return answer(ask("Move", s, "~M~ove|~S~kip|Move ~a~ll|S~t~op", 3));
}

static int ask_special(const char *path, int a)
{
    char s[TK_PATH + 120];
    int deleting = !strcmp(verb, "Deleting");
    special_text(s, sizeof s - 40, path, a);
    strcat(s, deleting ? "\nDelete it anyway?" : "\nReplace it anyway?");
    return answer(ask(deleting ? "Delete" : "Replace", s,
                             deleting ? "~D~elete|~S~kip|Delete ~a~ll|S~t~op" : "~R~eplace|~S~kip|Replace ~a~ll|S~t~op", 3));
}

static int ask_progress(const char *path)
{
    char s[TK_PATH + 40];
    snprintf(s, sizeof s, "%s %s", verb, path);
    return tk_progress(s, "Stop here? What is done so far stays done.");
}

static const OpsAsk asker = { ask_exists, ask_special, ask_progress, ask_original };

/* The facts first, the long path once and last: a message says a file
 * by its name, "here" for the folder shown, and ends with where that is
 * (and, when the file it stopped at is elsewhere, where that is), so a
 * long folder never pushes the facts out of the box. */
static const char *where_line(const char *failed)
{
    static char t[2 * TK_PATH + 40];
    char up[TK_PATH];
    if (!failed || !failed[0])
        return "";
    fs_parent(failed, up);
    if (tk_eq_nocase(up, mid.dir))
        return "";
    snprintf(t, sizeof t, "\n%s is in %s.", tk_base_name(failed), up);
    return t;
}

/* How it went, when it didn't go as asked: total is the files it was to
 * do. */
static void report(int st, const OpsResult *res, int total)
{
    char s[TK_PATH + 160];
    int not = total - res->files;
    if (not < 0)
        not = 0;
    if (st < 0 && !res->failed[0]) {
        tk_message("Can't do that", res->why);
        return;
    }
    if (st < 0)
        snprintf(s, sizeof s, "Stopped at %s: %s %d done, %d not.%s", tk_base_name(res->failed), res->why, res->files, not,
                 where_line(res->failed));
    else if (st > 0)
        snprintf(s, sizeof s, "Stopped, as you asked. %d done, %d not.", res->files, not);
    else
        return;
    tk_message("Stopped", s);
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
    char t[TK_PATH + 120];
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
    char s[4 * TK_PATH + 800] = "", names[200] = "", t[2 * TK_PATH + 80];
    int i, left = 0, fit = 1, nparts = 0;
    if (st < 0)
        snprintf(s, sizeof s, "Stopped at %s: %s", res->failed[0] ? tk_base_name(res->failed) : "this folder", res->why);
    else if (st > 0)
        snprintf(s, sizeof s, "Stopped, as you asked.");
    if (res->moved)
        addf(s, sizeof s, "%d %s moved.%s", res->moved, was(res->moved), "");
    else
        addl(s, sizeof s, "Nothing was moved.");
    if (res->copied)
        addf(s, sizeof s, "%d %s copied whole, and %s here.", res->copied, was(res->copied), res->copied == 1 ? "is" : "are");
    for (i = 0; i < ncarry; i++)       /* a copy that may not be whole, by name */
        if (state[i] == OS_PART && ++nparts <= 3) {
            snprintf(t, sizeof t, "The copy of %s here may not be complete.", tk_base_name(carry[i]));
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
        addf(s, sizeof s, "%d original %s only partly removed; what was removed is here.%s", res->rmpart, was(res->rmpart),
             "");
    for (i = 0; i < ncarry; i++)
        if (state[i] == OS_TMP) {
            snprintf(t, sizeof t, "%s is now %s, in the same folder.", tk_base_name(carry[i]), tk_base_name(res->tmp_name));
            addl(s, sizeof s, t);
        }
    if (res->gone)
        addf(s, sizeof s, res->gone == 1 ? "%d is no longer where it was, and DS can't find a copy of it.%s%s"
                                         : "%d are no longer where they were, and DS can't find a copy of them.%s%s",
             res->gone, "", "");
    for (i = 0; i < ncarry; i++)
        if (state[i] == OS_COPIED || state[i] == OS_PART || state[i] == OS_NOTCOPIED || state[i] == OS_UNREACHED) {
            const char *nm = tk_base_name(carry[i]);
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
    if (res->copied || nparts || res->rmpart) {   /* "here", said once, last */
        snprintf(t, sizeof t, "Here is %s.", mid.dir);
        addl(s, sizeof s, t);
    }
    if (st < 0 && where_line(res->failed)[0])
        addl(s, sizeof s, where_line(res->failed) + 1);   /* (without its "\n") */
    tk_message(st == 0 ? "Not all moved" : "Stopped", s);
}

/* ---- the commands ---------------------------------------------------------------------- */

static void trim(char *s);

/* A name for a copy of name in its own folder, offered in the box: the
 * first of NAME2.EXT, NAME3.EXT ... that is free, an 8.3 name (the name
 * cut so that the number fits in eight characters; the ending kept, up
 * to three, as it is written). A name with no part before its dot
 * (.gitignore) gets COPY: COPY2.git. */
static void copy_suggest(const char *name, char *out)
{
    const char *dot = strrchr(name, '.');
    const char *base = dot == name ? "COPY" : name;
    int blen = dot == name ? 4 : dot ? (int)(dot - name) : (int)strlen(name), i;
    char num[12], p[TK_PATH];
    TK_Entry e;
    for (i = 2; i < 10000; i++) {
        int keep;
        snprintf(num, sizeof num, "%d", i);
        keep = 8 - (int)strlen(num);
        snprintf(out, TK_PATH, "%.*s%s%.4s", blen < keep ? blen : keep, base, num, dot ? dot : "");
        fs_join(mid.dir, out, p);
        if (fs_stat(p, &e))
            return;
    }
}

/* The names for the copies of what is carried that go into the folder
 * they came from (a copy beside its original needs a name of its own):
 * asked one by one, with copy_suggest's offered. 0, or -1 when the paste
 * is not to go on (Esc, or the original's own name). */
static int copy_names(char (*names)[TK_PATH], const char **as)
{
    char label[TK_PATH + 80], s[2 * TK_PATH + 160], p[TK_PATH];
    TK_Entry e, orig;
    int i;
    for (i = 0; i < ncarry; i++) {
        const char *name = tk_base_name(carry[i]);
        as[i] = NULL;
        if (!ops_here(carry[i], mid.dir))
            continue;
        copy_suggest(name, names[i]);
        snprintf(label, sizeof label, "%s is in this folder. A name for its copy:", name);
        for (;;) {
            if (tk_input("Copy", label, names[i], TK_PATH))
                return -1;             /* Esc: nothing copied, still carried */
            trim(names[i]);
            if (ops_name_problem(mid.dir, names[i])) {   /* first: a path, a device ... asks again */
                snprintf(s, sizeof s, "\"%s\" can't be the copy's name. %s", names[i], ops_why);
                tk_message("Copy", s);
                continue;
            }
            ops_name_case(mid.dir, names[i], NULL);      /* copy2.txt: COPY2.TXT (only a spelling) */
            fs_join(mid.dir, names[i], p);
            if (tk_eq_nocase(names[i], name) || (!fs_stat(p, &e) && ops_same_file(p, carry[i]))) {
                /* its own name, or another name of the same file (its
                 * short alias, LONGFI~1.TXT): Replace would copy it over itself */
                snprintf(s, sizeof s, "The copy can't be called %s: that is the original. Nothing was copied.", names[i]);
                tk_message("Copy", s);
                return -1;
            }
            if (!fs_stat(carry[i], &orig) && (orig.attr & TK_FA_DIR) && !fs_stat(p, &e)) {
                /* a folder's copy onto something there would be merged into it */
                snprintf(s, sizeof s, "%s is already there. A folder's copy needs a name nothing has. Type another.", names[i]);
                tk_message("Copy", s);
                continue;
            }
            break;
        }
        as[i] = names[i];
    }
    return 0;
}

void work_paste(void)
{
    OpsResult res;
    TK_Entry e;
    char s[TK_PATH + 200];
    unsigned char *state;
    int i, j, st, total, had = ncarry;
    if (!ncarry) {
        tk_message("Nothing carried", "Nothing is being carried. Select or mark what you want, press Ctrl+C to "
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
        tk_message("Put down", "What you picked up isn't there any more.");
        return;
    }
    if (ncarry < had) {
        snprintf(s, sizeof s, "%d of what you picked up %s there any more. The rest is put down now.", had - ncarry,
                 had - ncarry == 1 ? "isn't" : "aren't");
        tk_message("Put down", s);
    }
    verb = carry_move ? "Moving" : "Copying";
    total = files_in(carry, ncarry);
    if (!carry_move) {
        OpsAsk named = asker;
        char (*names)[TK_PATH] = tk_alloc(NULL, ncarry * sizeof *names);
        const char **as = tk_alloc(NULL, ncarry * sizeof *as);
        if (copy_names(names, as)) {
            free(names);
            free(as);
            return;
        }
        named.as = as;
        st = ops_run(OP_COPY, (const char *const *)carry, ncarry, mid.dir, &named, &res);
        free(names);
        free(as);
        panel_reread();
        report(st, &res, total);
        if (st == 0 && res.skipped == 0)
            carry_free();              /* put down whole: nothing carried now (a skip keeps it all) */
        return;
    }
    state = tk_alloc(NULL, ncarry);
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

void work_delete(void)
{
    char **v, s[TK_PATH + 160], inside[64] = "", what[64] = "";
    OpsResult res;
    int n = chosen(&v), i, files = 0, folders = 0, in_files = 0, in_folders = 0, f, d, st, cur = mid.cur;
    if (!n)
        return;
    for (i = 0; i < n; i++) {
        TK_Entry e;
        if (fs_stat(v[i], &e)) {
            snprintf(s, sizeof s, "%s isn't there any more.", tk_base_name(v[i]));
            paths_free(v, n);
            panel_reread();
            tk_message("Delete", s);
            return;
        }
        if ((e.attr & TK_FA_DIR) && !(e.attr & TK_FA_LINK)) {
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
        snprintf(s, sizeof s, "Delete %s?", tk_base_name(v[0]));
    else if (n == 1 && folders == 1)
        snprintf(s, sizeof s, "Delete the folder %s%s?", tk_base_name(v[0]), inside);
    else {
        if (files)
            snprintf(what, sizeof what, "%d file%s%s", files, files == 1 ? "" : "s", folders ? " and " : "");
        if (folders)
            snprintf(what + strlen(what), sizeof what - strlen(what), "%d folder%s", folders, folders == 1 ? "" : "s");
        snprintf(s, sizeof s, "Delete %s%s?", what, inside);
    }
    if (ask("Delete", s, "~D~elete|Cancel", 1) != 0) {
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

void work_rename(void)
{
    char old[TK_PATH], p[TK_PATH], buf[TK_PATH], label[TK_PATH + 40], s[2 * TK_PATH + 120];
    if (!panel_sel())
        return;
    snprintf(old, sizeof old, "%s", panel_sel()->name);
    snprintf(buf, sizeof buf, "%s", old);
    snprintf(label, sizeof label, "A new name for %s:", old);
    if (tk_input("Rename", label, buf, sizeof buf))
        return;
    trim(buf);
    if (entry_path(old, p))
        return;
    if (!ops_name_problem(mid.dir, buf))
        ops_name_case(mid.dir, buf, old);   /* backup.c: BACKUP.C, as DE writes it (only a spelling) */
    if (ops_rename(p, buf)) {
        snprintf(s, sizeof s, "%s can't be renamed to %s.\n%s", old, buf, ops_why);
        tk_message("Can't rename", s);
        return;
    }
    panel_reread();
    panel_select(&mid, buf);
}

void work_newdir(void)
{
    char buf[TK_PATH] = "", s[TK_PATH + 120];
    if (tk_input("New folder", "The new folder's name:", buf, sizeof buf))
        return;
    trim(buf);
    if (!ops_name_problem(mid.dir, buf))
        ops_name_case(mid.dir, buf, NULL);  /* old: OLD, as DE writes a new name */
    if (ops_mkdir(mid.dir, buf)) {
        snprintf(s, sizeof s, "A folder called \"%s\" can't be made.\n%s", buf, ops_why);
        tk_message("Can't make the folder", s);
        return;
    }
    panel_reread();
    panel_select(&mid, buf);
}
