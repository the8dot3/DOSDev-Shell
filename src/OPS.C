/* DS - file work: copy, move, delete, rename and a new folder, for files
 * and whole folders. No screen code: what to do when a name is already
 * there, or a file is read-only, is asked through the OpsAsk the caller
 * gives, and so is whether to stop.
 *
 * The rules that keep files safe, each in one place below:
 *   - Nothing is written over and nothing deleted without a question
 *     (exists, special), and fs_rename never writes over a name.
 *   - A copy is written as DS$TMP.nnn in the folder it goes to, checked
 *     for its size, and only then given its name. If anything fails the
 *     temporary file is removed and the original is as it was.
 *   - A file that is replaced is first renamed out of the way, and put
 *     back if the new one can't be put in its place.
 *   - Before anything is touched (check_first): the folder to put things
 *     in exists, no folder goes into itself, no two of the things given
 *     have one name, none is inside another, and there is room.
 *   - A move across drives copies everything first; it deletes the
 *     originals only if nothing was skipped, nothing failed and the user
 *     didn't stop, and each only once its copy is there at the same size.
 *   - A delete removes a link (the host's tests have them; DOS has none)
 *     as a link, and never goes into what it leads to. */
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "DS.H"

char ops_why[80];
#ifdef DS_TEST
long ops_test_fail_after_bytes = -1;
void (*ops_test_before_removal)(void);  /* called once a move has copied all, before its originals go */
#endif

/* One ops_run: what it does, whom it asks, and the answers that stand
 * for the rest ("Replace all"). */
typedef struct {
    const OpsAsk *ask;
    OpsResult *res;
    int replace_all, special_all, original_all;
    char **skip, **ok;                 /* a move's special originals the user said to leave, or to move */
    int nskip, nok;
    int removed;                       /* files and folders of originals removed so far */
    int held;                          /* originals kept in the removal: special, but not asked about */
    int badcopy;                       /* the removal found a copy missing or short */
} Run;

#define GO      0
#define STOPPED 1
#define FAILED  (-1)

/* ---- small parts ---------------------------------------------------------------------- */

static const char *errno_text(int e)
{
    switch (e) {
    case ENOENT: return "It isn't there any more.";
    case EACCES: case EPERM: return "DOS refused: it may be read-only or in use.";
    case ENOSPC: return "The drive is full.";
    case EEXIST: return "Something of that name is already there.";
    case EROFS: return "The drive can't be written to.";
    case ENOTEMPTY: return "The folder isn't empty.";
    case ENAMETOOLONG: return "The name is too long.";
    default: return "The drive reported an error.";
    }
}

static int fail(Run *r, const char *path, const char *why)
{
    snprintf(r->res->failed, sizeof r->res->failed, "%s", path);
    snprintf(r->res->why, sizeof r->res->why, "%s", why);
    return FAILED;
}

static int fail_errno(Run *r, const char *path, int e)
{
    return fail(r, path, errno_text(e));
}

static int same(const char *a, const char *b)
{
    return tk_eq_nocase(a, b);
}

/* Is path inside the folder dir (at any depth), as written? */
static int inside_text(const char *path, const char *dir)
{
    size_t n = strlen(dir);
    char head[TK_PATH];
    if (strlen(path) <= n)
        return 0;
    snprintf(head, sizeof head, "%.*s", (int)n, path);
    return same(head, dir) && (path[n] == '\\' || path[n] == '/' || (n && (dir[n - 1] == '\\' || dir[n - 1] == '/')));
}

/* The same two questions on the names the drive itself gives, so that
 * two spellings of one folder (a short name for a long one, "..", a
 * link) are seen to be one. */
static int same_place(const char *a, const char *b)
{
    char ta[TK_PATH], tb[TK_PATH];
    if (same(a, b))
        return 1;
    return !fs_true_name(a, ta) && !fs_true_name(b, tb) && same(ta, tb);
}

static int inside(const char *path, const char *dir)
{
    char tp[TK_PATH], td[TK_PATH];
    if (inside_text(path, dir))
        return 1;
    return !fs_true_name(path, tp) && !fs_true_name(dir, td) && inside_text(tp, td);
}

/* dir and name as one path, as fs_join makes it: 0, or -1 if it would be
 * too long. fs_join cuts a long path short, and a path cut short can name
 * another file, so OPS.C never works on one. */
static int join(const char *dir, const char *name, char *out)
{
    if (strlen(dir) + 1 + strlen(name) >= TK_PATH) {
        out[0] = 0;
        return -1;
    }
    fs_join(dir, name, out);
    return 0;
}

#define TOO_LONG "A path in it is too long for DS."

static int is_dir(const TK_Entry *e)
{
    return (e->attr & TK_FA_DIR) && !(e->attr & TK_FA_LINK);
}

/* A name in dir that nothing has: DS$TMP.000 ... DS$TMP.999. */
static int temp_name(const char *dir, char *out)
{
    TK_Entry e;
    int i;
    for (i = 0; i < 1000; i++) {
        char n[24];
        snprintf(n, sizeof n, "DS$TMP.%03d", i);
        if (join(dir, n, out))
            return -1;
        if (fs_stat(out, &e))
            return 0;
    }
    return -1;
}

/* Ask a question unless an earlier "all" answers it: ANS_YES, ANS_SKIP
 * or ANS_STOP. With no one to ask, the answer is to stop. */
static int ask(int (*q)(const char *, int), int (*q1)(const char *), const char *path, int attr, int *all)
{
    int a;
    if (*all)
        return ANS_YES;
    a = q ? q(path, attr) : q1 ? q1(path) : ANS_STOP;
    if (a == ANS_ALL) {
        *all = 1;
        return ANS_YES;
    }
    return a == ANS_YES || a == ANS_SKIP ? a : ANS_STOP;
}

static int progress(Run *r, const char *path)
{
    return r->ask->progress && r->ask->progress(path) ? STOPPED : GO;
}

/* ---- counting ---------------------------------------------------------------------------- */

static int count(const char *path, const TK_Entry *self, int *files, int *folders, long long *bytes)
{
    TK_Entry *e;
    int n, i, st = 0;
    if (!is_dir(self)) {
        (*files)++;
        *bytes += self->size;
        return 0;
    }
    (*folders)++;
    if (fs_read(path, &e, &n, 1))
        return -1;
    for (i = 0; i < n && !st; i++) {
        char p[TK_PATH];
        st = join(path, e[i].name, p) ? -1 : count(p, &e[i], files, folders, bytes);
    }
    free(e);
    return st;
}

int ops_count(const char *path, int *files, int *folders)
{
    TK_Entry e;
    long long bytes = 0;
    *files = *folders = 0;
    if (fs_stat(path, &e))
        return -1;
    return count(path, &e, files, folders, &bytes);
}

/* ---- copying --------------------------------------------------------------------------------- */

/* The bytes of src into the new file tmp, which is checked for its size
 * and given src's time. On any failure tmp is removed. */
static int write_copy(Run *r, const char *src, const TK_Entry *se, const char *tmp)
{
    static char buf[16384];
    FILE *in = fs_open(src, "rb"), *out;
    long long done = 0;
    size_t got;
    int e = 0;
    TK_Entry te;
    if (!in)
        return fail_errno(r, src, errno);
    out = fs_open(tmp, "wb");
    if (!out) {
        e = errno;
        fclose(in);
        return fail_errno(r, src, e);
    }
    while ((got = fread(buf, 1, sizeof buf, in)) > 0) {
#ifdef DS_TEST
        if (ops_test_fail_after_bytes >= 0 && done + (long long)got > ops_test_fail_after_bytes) {
            fwrite(buf, 1, (size_t)(ops_test_fail_after_bytes - done), out);
            e = ENOSPC;                /* as if the drive were full */
            break;
        }
#endif
        errno = 0;
        if (fwrite(buf, 1, got, out) != got) {
            e = errno ? errno : EIO;
            break;
        }
        done += (long long)got;
    }
    if (!e && ferror(in))
        e = errno ? errno : EIO;
    fclose(in);
    errno = 0;
    if (fclose(out) && !e)
        e = errno ? errno : EIO;
    if (!e && (fs_stat(tmp, &te) || te.size != se->size))
        e = -1;
    if (e) {
        fs_remove(tmp);
        return e < 0 ? fail(r, src, "The copy came out a different size.") : fail_errno(r, src, e);
    }
    fs_set_time(tmp, se->mtime);
    return GO;
}

/* The file src into the folder dir as name: through a temporary name,
 * and over a file already there only when the user says so. */
static int copy_file(Run *r, const char *src, const TK_Entry *se, const char *dir, const char *name)
{
    char to[TK_PATH], tmp[TK_PATH], old[TK_PATH];
    TK_Entry te;
    int there, a;
    if (join(dir, name, to))
        return fail(r, src, TOO_LONG);
    if (same(src, to))
        return GO;                     /* it is already where it would go */
    if (progress(r, src))
        return STOPPED;
    there = !fs_stat(to, &te);
    if (there) {
        if (is_dir(&te))
            return fail(r, to, "A folder of that name is there; a file can't replace it.");
        a = ask(NULL, r->ask->exists, to, 0, &r->replace_all);
        if (a == ANS_SKIP) {
            r->res->skipped++;
            return GO;
        }
        if (a == ANS_STOP)
            return STOPPED;
        if (te.attr & FA_SPECIAL) {
            a = ask(r->ask->special, NULL, to, te.attr & FA_SPECIAL, &r->special_all);
            if (a == ANS_SKIP) {
                r->res->skipped++;
                return GO;
            }
            if (a == ANS_STOP)
                return STOPPED;
        }
    }
    if (temp_name(dir, tmp))
        return fail(r, to, "There is no free temporary name in that folder.");
    a = write_copy(r, src, se, tmp);
    if (a)
        return a;
    if (there) {
        /* the old one out of the way, under a temporary name of its own */
        if (te.attr & TK_FA_RDONLY)
            fs_set_attr(to, te.attr & ~TK_FA_RDONLY);
        if (temp_name(dir, old) || fs_rename(to, old)) {
            int e = errno;
            fs_remove(tmp);
            if (te.attr & TK_FA_RDONLY)
                fs_set_attr(to, te.attr);
            return fail(r, to, e == EEXIST ? "It couldn't be replaced." : errno_text(e));
        }
    }
    if (fs_rename(tmp, to)) {
        int e = errno;
        if (!there) {
            fs_remove(tmp);
            return fail_errno(r, to, e);
        }
        if (!fs_rename(old, to)) {     /* the old one back as it was */
            if (te.attr & TK_FA_RDONLY)
                fs_set_attr(to, te.attr);
            fs_remove(tmp);
            return fail_errno(r, to, e);
        }
        {
            char why[80];
            if (te.attr & TK_FA_RDONLY)   /* kept under its temporary name, read-only as it was */
                fs_set_attr(old, te.attr);
            snprintf(why, sizeof why, "Not renamed: the new copy is %s, the old file %s.", tk_base_name(tmp), tk_base_name(old));
            return fail(r, to, why);
        }
    }
    if (se->attr & FA_SPECIAL)
        fs_set_attr(to, se->attr);     /* read-only, hidden, system: as the original */
    if (there && fs_remove(old)) {
        char why[80];
        r->res->files++;               /* the copy is whole, in its place */
        snprintf(why, sizeof why, "The file it replaced couldn't be removed; it is now %s.", tk_base_name(old));
        return fail(r, to, why);
    }
    r->res->files++;
    return GO;
}

static int copy_item(Run *r, const char *src, const TK_Entry *se, const char *dir, const char *name);

/* A folder and all inside it, into dir as name. If a folder of that name
 * is there already, what is copied goes into it. */
static int copy_dir(Run *r, const char *src, const char *dir, const char *name)
{
    char to[TK_PATH];
    TK_Entry te, *e;
    int n, i, st = GO;
    if (join(dir, name, to))
        return fail(r, src, TOO_LONG);
    if (same(src, to) || same_place(dir, src) || inside(dir, src))
        return fail(r, src, "A folder can't be put inside itself.");
    if (fs_stat(to, &te)) {
        if (fs_mkdir(to))
            return fail_errno(r, to, errno);
        r->res->folders++;
    } else if (!is_dir(&te))
        return fail(r, to, "A file of that name is there; a folder can't replace it.");
    if (fs_read(src, &e, &n, 1))
        return fail(r, src, "The folder can't be read.");
    for (i = 0; i < n && st == GO; i++) {
        char p[TK_PATH];
        st = join(src, e[i].name, p) ? fail(r, src, TOO_LONG) : copy_item(r, p, &e[i], to, e[i].name);
    }
    free(e);
    return st;
}

static int copy_item(Run *r, const char *src, const TK_Entry *se, const char *dir, const char *name)
{
    int i;
    for (i = 0; i < r->nskip; i++)
        if (same(r->skip[i], src)) {
            r->res->skipped++;         /* an original the user said to leave */
            return GO;
        }
    if ((se->attr & TK_FA_LINK) && (se->attr & TK_FA_DIR)) {
        r->res->skipped++;             /* a link to a folder is not followed */
        return GO;
    }
    return is_dir(se) ? copy_dir(r, src, dir, name) : copy_file(r, src, se, dir, name);
}

int ops_here(const char *path, const char *dest)
{
    char parent[TK_PATH];
    fs_parent(path, parent);
    return same_place(parent, dest);
}

/* The name a copy into the folder it came from gets: "Copy of NAME",
 * or where names are 8.3, NAME~1.EXT ... NAME~9.EXT. */
static int copy_name(const char *dir, const char *name, char *out)
{
    char n[TK_PATH], p[TK_PATH];
    TK_Entry e;
    int i;
    for (i = 1; i <= 9; i++) {
        if (fs_long_names(dir)) {
            if (i == 1)
                snprintf(n, sizeof n, "Copy of %.200s", name);
            else
                snprintf(n, sizeof n, "Copy (%d) of %.200s", i, name);
        } else {
            const char *dot = strrchr(name, '.');
            int len = dot ? (int)(dot - name) : (int)strlen(name);
            snprintf(n, sizeof n, "%.*s~%d%.4s", len > 6 ? 6 : len, name, i, dot ? dot : "");
        }
        if (join(dir, n, p))
            return -1;
        if (fs_stat(p, &e)) {
            snprintf(out, TK_PATH, "%s", n);
            return 0;
        }
    }
    return -1;
}

/* ---- deleting ---------------------------------------------------------------------------------- */

static int delete_item(Run *r, const char *path, const TK_Entry *e)
{
    int a, attr = e->attr & FA_SPECIAL;
    if (e->attr & TK_FA_LINK) {
        /* the link itself, never what it leads to */
        if (progress(r, path))
            return STOPPED;
        if (fs_remove(path))
            return fail_errno(r, path, errno);
        r->res->files++;
        return GO;
    }
    if (!is_dir(e) && progress(r, path))
        return STOPPED;
    if (attr) {
        a = ask(r->ask->special, NULL, path, attr, &r->special_all);
        if (a == ANS_SKIP) {
            r->res->skipped++;
            return GO;
        }
        if (a == ANS_STOP)
            return STOPPED;
    }
    if (is_dir(e)) {
        TK_Entry *in;
        int n, i, st = GO, skipped = r->res->skipped;
        if (fs_read(path, &in, &n, 1))
            return fail(r, path, "The folder can't be read.");
        if (attr & TK_FA_RDONLY)
            fs_set_attr(path, attr & ~TK_FA_RDONLY);
        for (i = 0; i < n && st == GO; i++) {
            char p[TK_PATH];
            st = join(path, in[i].name, p) ? fail(r, path, TOO_LONG) : delete_item(r, p, &in[i]);
        }
        free(in);
        if (st != GO || r->res->skipped != skipped) {
            if (attr & TK_FA_RDONLY)
                fs_set_attr(path, attr);
            return st;                 /* what was kept keeps its folder */
        }
        if (fs_rmdir(path)) {
            int er = errno;
            if (attr & TK_FA_RDONLY)
                fs_set_attr(path, attr);
            return fail_errno(r, path, er);
        }
        r->res->folders++;
        return GO;
    }
    if (attr & TK_FA_RDONLY)
        fs_set_attr(path, attr & ~TK_FA_RDONLY);
    if (fs_remove(path)) {
        int er = errno;
        if (attr & TK_FA_RDONLY)
            fs_set_attr(path, attr);
        return fail_errno(r, path, er);
    }
    r->res->files++;
    return GO;
}

/* ---- moving ------------------------------------------------------------------------------------- */

/* A file renamed to tmp is put back as path; if it can't be, why names
 * the temporary file, so the user can find it. */
static int put_back(Run *r, const char *tmp, const char *path, const char *why)
{
    char w[80];
    if (!fs_rename(tmp, path))
        return fail(r, path, why);
    snprintf(w, sizeof w, "It couldn't be named again; it is now %s, in the same folder.", tk_base_name(tmp));
    snprintf(r->res->tmp_name, sizeof r->res->tmp_name, "%s", tmp);
    return fail(r, path, w);
}

static void add_path(char ***v, int *n, const char *path)
{
    *v = tk_alloc(*v, (*n + 1) * sizeof **v);
    (*v)[(*n)++] = tk_strdup(path);
}

static int listed(char **v, int n, const char *path)
{
    int i;
    for (i = 0; i < n; i++)
        if (same(v[i], path))
            return 1;
    return 0;
}

/* A move's originals that are read-only, hidden or system, asked about
 * before anything is copied or removed: ANS_SKIP puts it on the list of
 * those to leave (copy_item then skips it, so no original is removed),
 * ANS_STOP stops. A folder left is left whole. */
static int ask_originals(Run *r, const char *path, const TK_Entry *e)
{
    int attr = e->attr & FA_SPECIAL, a, st = GO;
    if (attr && !(e->attr & TK_FA_LINK)) {
        a = ask(r->ask->original ? r->ask->original : r->ask->special, NULL, path, attr, &r->original_all);
        if (a == ANS_STOP)
            return STOPPED;
        if (a == ANS_SKIP) {
            add_path(&r->skip, &r->nskip, path);
            return GO;
        }
        add_path(&r->ok, &r->nok, path);   /* asked, and to be moved */
    }
    if (is_dir(e)) {
        TK_Entry *in;
        int n, i;
        if (fs_read(path, &in, &n, 1))
            return fail(r, path, "The folder can't be read.");
        for (i = 0; i < n && st == GO; i++) {
            char p[TK_PATH];
            st = join(path, in[i].name, p) ? fail(r, path, TOO_LONG) : ask_originals(r, p, &in[i]);
        }
        free(in);
    }
    return st;
}

/* After a copy that skipped nothing: the original src goes, but a file
 * only once its copy to is there at the same size. (Read-only, hidden
 * and system originals were asked about before the move began.) The
 * original is first renamed: if the copy went with it, the two were one
 * file (a drive that is another's folder), and it is put back. A folder
 * goes once empty. */
static int remove_moved(Run *r, const char *src, const TK_Entry *se, const char *to)
{
    TK_Entry te, now;
    int attr;
    if (fs_stat(src, &now))
        return fail(r, src, "It isn't there any more.");
    attr = now.attr & FA_SPECIAL;      /* as it is now, not as it was at the start */
    if (attr && !(now.attr & TK_FA_LINK) && !listed(r->ok, r->nok, src)) {
        r->held++;                     /* read-only, hidden or system now, but not asked about: kept */
        return GO;
    }
    if (is_dir(se)) {
        TK_Entry *e;
        int n, i, st = GO, held = r->held;
        if (fs_read(src, &e, &n, 1))
            return fail(r, src, "The folder can't be read.");
        if (attr & TK_FA_RDONLY)
            fs_set_attr(src, attr & ~TK_FA_RDONLY);
        for (i = 0; i < n && st == GO; i++) {
            char p[TK_PATH], q[TK_PATH];
            if (join(src, e[i].name, p) || join(to, e[i].name, q))
                st = fail(r, src, TOO_LONG);
            else
                st = remove_moved(r, p, &e[i], q);
        }
        free(e);
        if (st == GO && r->held == held) {
            if (fs_rmdir(src))
                st = fail_errno(r, src, errno);
            else {
                r->removed++;
                return GO;
            }
        }
        if (attr & TK_FA_RDONLY)
            fs_set_attr(src, attr);    /* kept: as it was */
        return st;
    }
    if ((se->attr & TK_FA_LINK) && (se->attr & TK_FA_DIR))
        return fail(r, src, "A link to a folder isn't moved.");
    if (same(src, to) || fs_stat(to, &te) || is_dir(&te) || te.size != se->size) {
        r->badcopy = 1;
        return fail(r, src, "Its copy isn't there as it should be, so it was kept.");
    }
    {
        char dir[TK_PATH], tmp[TK_PATH];
        fs_parent(src, dir);
        if (temp_name(dir, tmp) || fs_rename(src, tmp))
            return fail(r, src, "It couldn't be removed after it was copied; both are kept.");
        if (fs_stat(to, &te))
            return put_back(r, tmp, src, "It and its copy are the same file, so it was kept.");
        if (attr & TK_FA_RDONLY)
            fs_set_attr(tmp, attr & ~TK_FA_RDONLY);
        if (fs_remove(tmp)) {
            if (attr & TK_FA_RDONLY)
                fs_set_attr(tmp, attr);
            return put_back(r, tmp, src, "It couldn't be removed after it was copied; both are kept.");
        }
        r->removed++;
    }
    return GO;
}

/* ---- the run ---------------------------------------------------------------------------------- */

/* Refused before anything was touched: no file to name. */
static int refuse(Run *r, const char *why)
{
    r->res->failed[0] = 0;
    snprintf(r->res->why, sizeof r->res->why, "%s", why);
    return FAILED;
}

/* Names in the order of their capitals, for qsort: "one.txt" and
 * "ONE.TXT" come out side by side, as equal. */
static int name_cmp(const void *a, const void *b)
{
    const unsigned char *s = *(const unsigned char *const *)a, *t = *(const unsigned char *const *)b;
    for (; *s && toupper(*s) == toupper(*t); s++, t++)
        ;
    return toupper(*s) - toupper(*t);
}

/* Do two of the paths have the same name (without regard to case)? A
 * copy or move puts each into the one folder under its own name, so the
 * second would replace the first, and a move would then remove both
 * originals. Sorted, two such names are side by side, so 5,000 marked
 * cost a sort, not 5,000 times 5,000 comparisons. */
static int same_name_twice(const char *const *paths, int n)
{
    const char **names = tk_alloc(NULL, n * sizeof *names);
    int i, found = 0;
    for (i = 0; i < n; i++)
        names[i] = tk_base_name(paths[i]);
    qsort(names, n, sizeof *names, name_cmp);
    for (i = 1; i < n && !found; i++)
        found = same(names[i - 1], names[i]);
    free(names);
    return found;
}

/* Is one of the paths a folder that holds another of them? That one
 * would be copied or moved twice. When all are in one folder (as when
 * they are marked in one list), none can hold another, since no two have
 * the same name; only otherwise is each pair looked at. */
static int one_inside_another(const char *const *paths, const TK_Entry *se, int n)
{
    char first[TK_PATH], up[TK_PATH];
    int i, j, one_folder = 1;
    fs_parent(paths[0], first);
    for (i = 1; i < n && one_folder; i++) {
        fs_parent(paths[i], up);
        one_folder = same(up, first);
    }
    if (one_folder)
        return 0;
    for (i = 0; i < n; i++)
        for (j = 0; j < n; j++)
            if (i != j && is_dir(&se[i]) && inside(paths[j], paths[i]))
                return 1;
    return 0;
}

/* What ops_run knows of each thing a move was given (beside the disk). */
enum { F_HERE = 1, F_RENAMED = 2, F_WROTE = 4, F_WHOLE = 8, F_SKIP = 16, F_TOUCHED = 32, F_ASKED = 64, F_TMP = 128 };

/* Will a move of this one have to copy it and remove the original? On
 * another drive, or where its name is taken; a rename can still fail
 * and come to that, and is asked about then. */
static int must_copy(const char *path, const char *dest)
{
    char to[TK_PATH];
    TK_Entry te;
    return !fs_same_drive(path, dest) || join(dest, tk_base_name(path), to) || !fs_stat(to, &te);
}

int ops_run(int op, const char *const *paths, int n, const char *dest, const OpsAsk *ask_, OpsResult *res)
{
    return ops_run_states(op, paths, n, dest, ask_, res, NULL);
}

/* The first of ops_run's four steps: the checks before anything is
 * touched. Each is there, and can be read to its end, with no path too
 * long; then, to copy or move, the folder to put it in, that none goes
 * into itself, no two with one name, none inside another, and room; then,
 * for a move, the originals that are read-only, hidden or system are
 * asked about. Fills se (each one as it is now) and fl (F_HERE, F_ASKED).
 * GO, or why not. */
static int check_first(Run *r, int op, const char *const *paths, int n, const char *dest, TK_Entry *se, unsigned char *fl)
{
    TK_Entry de;
    int i, st = GO;
    for (i = 0; i < n; i++)
        if (fs_stat(paths[i], &se[i]))
            return fail(r, paths[i], "It isn't there any more.");
    for (i = 0; i < n; i++) {
        int f = 0, d = 0;
        long long b = 0;
        if (count(paths[i], &se[i], &f, &d, &b))
            return fail(r, paths[i], "It can't be read to its end, or a path in it is too long.");
    }
    if (op != OP_DELETE) {
        long long bytes = 0, room;
        if (!dest || fs_stat(dest, &de) || !is_dir(&de))
            return refuse(r, "The folder to put things in isn't there.");
        for (i = 0; i < n; i++)
            if (same_place(paths[i], dest) || (is_dir(&se[i]) && inside(dest, paths[i])))
                return refuse(r, "A folder can't be put inside itself.");
        if (same_name_twice(paths, n))
            return refuse(r, "Two of these have the same name, so one would replace the other.");
        if (one_inside_another(paths, se, n))
            return refuse(r, "One of these is inside another of them.");
        for (i = 0; i < n; i++) {
            char parent[TK_PATH];
            int f = 0, d = 0;
            fs_parent(paths[i], parent);
            if (same_place(parent, dest))
                fl[i] |= F_HERE;
            if (op == OP_MOVE && (same_place(parent, dest) || fs_same_drive(paths[i], dest)))
                continue;              /* a rename takes no room */
            count(paths[i], &se[i], &f, &d, &bytes);
        }
        room = fs_free(dest);
        if (bytes > 0 && room >= 0 && room < bytes)
            return refuse(r, "There isn't enough room on that drive.");
        if (op == OP_MOVE)
            for (i = 0; i < n && st == GO; i++)
                if (!(fl[i] & F_HERE) && must_copy(paths[i], dest)) {
                    st = ask_originals(r, paths[i], &se[i]);
                    fl[i] |= F_ASKED;
                }
    }
    return st;
}

/* The second step: the work on each one, in turn, until one stops or
 * fails. A delete deletes; a copy copies; a move renames where it can and
 * copies where it can't, leaving its originals for the third step. For a
 * move, fl gets what was done to each (F_RENAMED, F_WROTE, F_SKIP,
 * F_WHOLE). GO, STOPPED or FAILED. */
static int work_each(Run *r, int op, const char *const *paths, int n, const char *dest, const TK_Entry *se, unsigned char *fl)
{
    OpsResult *res = r->res;
    int i, st = GO;
    for (i = 0; i < n && st == GO; i++) {
        const char *name = tk_base_name(paths[i]);
        char to[TK_PATH], cname[TK_PATH];
        int f0 = res->files, d0 = res->folders, s0 = res->skipped, f = 0, d = 0;
        long long b = 0;
        TK_Entry te;
        if (op == OP_DELETE) {
            st = delete_item(r, paths[i], &se[i]);
            continue;
        }
        if (fl[i] & F_HERE) {
            if (op == OP_MOVE)
                continue;              /* it is there already */
            if (r->ask->as && r->ask->as[i])
                snprintf(cname, sizeof cname, "%s", r->ask->as[i]);
            else if (copy_name(dest, name, cname))
                st = fail(r, paths[i], "There is no free name for the copy.");
            if (st == GO)
                st = copy_item(r, paths[i], &se[i], dest, cname);
            continue;
        }
        if (op == OP_COPY) {
            st = copy_item(r, paths[i], &se[i], dest, name);
            continue;
        }
        /* A move. On one drive, to a name nothing has, it is a rename;
         * otherwise (or if DOS can't rename it there) a copy now, and the
         * original deleted after, when all is copied. */
        if (join(dest, name, to)) {
            st = fail(r, paths[i], TOO_LONG);
            break;
        }
        count(paths[i], &se[i], &f, &d, &b);
        if (fs_same_drive(paths[i], dest)) {
            long long room;
            if (fs_stat(to, &te)) {
                if (progress(r, paths[i])) {
                    st = STOPPED;
                    break;
                }
                if (!fs_rename(paths[i], to)) {
                    res->files += f;
                    res->folders += d;
                    fl[i] |= F_RENAMED;
                    continue;
                }
            }
            room = fs_free(dest);      /* a copy needs the room a copy needs */
            if (b > 0 && room >= 0 && room < b) {
                st = fail(r, paths[i], "There isn't enough room on that drive.");
                break;
            }
        }
        if (!(fl[i] & F_ASKED)) {
            /* a copy the questions before the start didn't foresee (DOS
             * wouldn't rename it, or its name has been taken since): its
             * read-only, hidden and system originals are asked about now,
             * before it is touched */
            fl[i] |= F_ASKED;
            st = ask_originals(r, paths[i], &se[i]);
            if (st != GO)
                break;
        }
        st = copy_item(r, paths[i], &se[i], dest, name);
        if (res->files > f0 || res->folders > d0)
            fl[i] |= F_WROTE;
        if (res->skipped > s0)
            fl[i] |= F_SKIP;
        else if (st == GO || (f > 0 && res->files - f0 == f))
            fl[i] |= F_WHOLE;          /* every file of it written by DS, and in its place */
    }
    return st;
}

/* The third step, for a move that copied all with nothing skipped (the
 * caller checks that): the originals of what was copied whole are
 * removed (remove_moved). fl gets F_TOUCHED where some of an original
 * went, F_TMP where one was left under a temporary name, and loses
 * F_WHOLE where the copy was found missing or short. */
static int remove_originals(Run *r, const char *const *paths, int n, const char *dest, const TK_Entry *se, unsigned char *fl)
{
    int i, st = GO;
    for (i = 0; i < n && st == GO; i++)
        if ((fl[i] & F_WHOLE) && !(fl[i] & F_RENAMED)) {
            char to[TK_PATH];
            int r0 = r->removed;
            r->badcopy = 0;
            r->res->tmp_name[0] = 0;
            st = join(dest, tk_base_name(paths[i]), to) ? fail(r, paths[i], TOO_LONG) : remove_moved(r, paths[i], &se[i], to);
            if (r->removed > r0)
                fl[i] |= F_TOUCHED;
            if (r->badcopy)
                fl[i] &= ~F_WHOLE;     /* DS found its copy missing or short */
            if (r->res->tmp_name[0])
                fl[i] |= F_TMP;
        }
    return st;
}

/* The last step, for a move, whatever happened before: what each one is
 * now, from the disk and from fl, in state, and counted in res. */
static void count_states(const char *const *paths, int n, const char *dest, const unsigned char *fl, unsigned char *state,
                         OpsResult *res)
{
    int i;
    for (i = 0; i < n; i++) {
        char to[TK_PATH];
        TK_Entry e;
        int orig = !fs_stat(paths[i], &e), there = !join(dest, tk_base_name(paths[i]), to) && !fs_stat(to, &e);
        int whole = (fl[i] & F_WHOLE) && there;
        if (fl[i] & F_HERE)
            state[i] = OS_HERE;
        else if ((fl[i] & F_TMP) && !orig && !fs_stat(res->tmp_name, &e))
            state[i] = OS_TMP;
        else if (!orig)
            state[i] = ((fl[i] & F_RENAMED) || whole) && there ? OS_MOVED : OS_GONE;
        else if (fl[i] & F_TOUCHED)
            state[i] = OS_RMPART;
        else if (whole)
            state[i] = OS_COPIED;
        else if (fl[i] & F_WROTE)
            state[i] = OS_PART;
        else if (fl[i] & F_SKIP)
            state[i] = OS_NOTCOPIED;
        else
            state[i] = OS_UNREACHED;
        switch (state[i]) {
        case OS_MOVED: res->moved++; break;
        case OS_COPIED: res->copied++; break;
        case OS_PART: res->part++; break;
        case OS_NOTCOPIED: res->notcopied++; break;
        case OS_HERE: res->here++; break;
        case OS_RMPART: res->rmpart++; break;
        case OS_TMP: res->tmp++; break;
        case OS_GONE: res->gone++; break;
        default: res->unreached++; break;
        }
    }
}

/* The four steps in order. A step runs only if the one before went on
 * (GO); the states are counted for a move whatever happened. */
int ops_run_states(int op, const char *const *paths, int n, const char *dest, const OpsAsk *ask_, OpsResult *res,
                   unsigned char *state)
{
    Run r;
    TK_Entry *se;
    unsigned char *mine = NULL, *fl;
    int i, st;
    memset(res, 0, sizeof *res);
    memset(&r, 0, sizeof r);
    r.ask = ask_;
    r.res = res;
    if (n <= 0)
        return GO;
    if (!state)
        state = mine = tk_alloc(NULL, n);
    memset(state, OS_UNREACHED, n);
    fl = tk_alloc(NULL, n);
    memset(fl, 0, n);
    se = tk_alloc(NULL, n * sizeof *se);
    st = check_first(&r, op, paths, n, dest, se, fl);
    if (st == GO)
        st = work_each(&r, op, paths, n, dest, se, fl);
#ifdef DS_TEST
    if (op == OP_MOVE && st == GO && res->skipped == 0 && ops_test_before_removal)
        ops_test_before_removal();
#endif
    /* A move's originals go only if all was copied, nothing skipped and
     * nothing stopped: else every original stays. */
    if (op == OP_MOVE && st == GO && res->skipped == 0)
        st = remove_originals(&r, paths, n, dest, se, fl);
    if (op == OP_MOVE)
        count_states(paths, n, dest, fl, state, res);
    for (i = 0; i < r.nskip; i++)
        free(r.skip[i]);
    free(r.skip);
    for (i = 0; i < r.nok; i++)
        free(r.ok[i]);
    free(r.ok);
    free(fl);
    free(se);
    free(mine);
    return st;
}

/* ---- names -------------------------------------------------------------------------------------- */

int ops_valid_name(const char *name)
{
    size_t n = strlen(name), i;
    if (!n || n > 250 || !strcmp(name, ".") || !strcmp(name, ".."))
        return 0;
    for (i = 0; i < n; i++)
        if ((unsigned char)name[i] < 32 || strchr("\\/:*?\"<>|,", name[i]))
            return 0;
    return name[0] != ' ' && name[n - 1] != ' ' && name[n - 1] != '.';
}

int ops_short_name(const char *name)
{
    const char *dot = strchr(name, '.');
    size_t base = dot ? (size_t)(dot - name) : strlen(name), ext = dot ? strlen(dot + 1) : 0;
    if (!ops_valid_name(name) || strpbrk(name, " +;=[]") || base < 1 || base > 8 || ext > 3)
        return 0;
    return !dot || (ext && !strchr(dot + 1, '.'));
}

/* CON, NUL, PRN, AUX, CLOCK$, COM1 to COM4, LPT1 to LPT3, with any
 * ending: DOS's devices. A file can't have such a name; DOS opens the
 * device instead. */
static int device_name(const char *name)
{
    static const char *const dev[] = { "CON", "NUL", "PRN", "AUX", "CLOCK$" };   /* and COM1-4, LPT1-3 */
    char base[16];
    size_t n = strcspn(name, ".");
    int i;
    if (n >= sizeof base)
        return 0;
    for (i = 0; i < (int)n; i++)
        base[i] = (char)toupper((unsigned char)name[i]);
    base[n] = 0;
    for (i = 0; i < 5; i++)
        if (!strcmp(base, dev[i]))
            return 1;
    return n == 4 && ((!strncmp(base, "COM", 3) && base[3] >= '1' && base[3] <= '4')
                      || (!strncmp(base, "LPT", 3) && base[3] >= '1' && base[3] <= '3'));   /* DOS's own; COM9 isn't one */
}

static int bad_name(const char *dir, const char *name);

int ops_same_file(const char *a, const char *b)
{
    return same_place(a, b);
}

void ops_name_case(const char *dir, char *name, const char *except)
{
    TK_Entry *e;
    char part[TK_PATH], other[TK_PATH];
    size_t len = strlen(name);
    int n, i, exact = 0, others = 0;
    if (!len || fs_read(dir, &e, &n, 1))
        return;                        /* N5: as typed */
    for (i = 0; i < n; i++) {
        if (except && !strcmp(e[i].name, except))
            continue;
        if (strlen(e[i].name) == len && tk_eq_nocase(e[i].name, name)) {
            if (!strcmp(e[i].name, name))
                exact = 1;
            else if (others++ == 0)
                snprintf(other, sizeof other, "%s", e[i].name);
        }
    }
    free(e);
    if (exact || others > 1)
        return;                        /* N1, N3 */
    if (others == 1) {
        memcpy(name, other, len);      /* N2: the folder's spelling (the same length) */
        return;
    }
    snprintf(part, sizeof part, "%.*s", (int)strcspn(name, "."), name);
    if (ops_short_name(name) && !tk_eq_nocase(part, "makefile"))
        for (i = 0; name[i]; i++)      /* N4 */
            name[i] = (char)toupper((unsigned char)name[i]);
}

int ops_name_problem(const char *dir, const char *name)
{
    return bad_name(dir, name);
}

static int bad_name(const char *dir, const char *name)
{
    if (!ops_valid_name(name)) {
        snprintf(ops_why, sizeof ops_why, "A name can't be empty, or hold \\ / : * ? \" < > | or a comma.");
        return 1;
    }
    if (device_name(name)) {
        snprintf(ops_why, sizeof ops_why, "%.20s is a name DOS keeps for a device.", name);
        return 1;
    }
    if (!fs_long_names(dir) && !ops_short_name(name)) {
        snprintf(ops_why, sizeof ops_why, "On this drive a name is up to 8 characters, a dot and 3 more.");
        return 1;
    }
    return 0;
}

int ops_rename(const char *path, const char *new_name)
{
    char dir[TK_PATH], to[TK_PATH], tmp[TK_PATH];
    TK_Entry e;
    ops_why[0] = 0;
    fs_parent(path, dir);
    if (bad_name(dir, new_name))
        return -1;
    if (fs_stat(path, &e)) {
        snprintf(ops_why, sizeof ops_why, "%s", errno_text(ENOENT));
        return -1;
    }
    if (!strcmp(tk_base_name(path), new_name))
        return 0;
    if (join(dir, new_name, to)) {
        snprintf(ops_why, sizeof ops_why, "%s", errno_text(ENAMETOOLONG));
        return -1;
    }
    if (tk_eq_nocase(tk_base_name(path), new_name)) {
        /* only capitals change: DOS sees the new name as taken by the old,
         * so by way of a temporary name, and back if that fails */
        if (temp_name(dir, tmp) || fs_rename(path, tmp)) {
            snprintf(ops_why, sizeof ops_why, "%s", errno_text(errno));
            return -1;
        }
        if (fs_rename(tmp, to)) {
            snprintf(ops_why, sizeof ops_why, "%s", errno_text(errno));
            if (fs_rename(tmp, path))
                snprintf(ops_why, sizeof ops_why, "It couldn't be named again; it is now %s, in the same folder.",
                         tk_base_name(tmp));
            return -1;
        }
        return 0;
    }
    if (!fs_stat(to, &e)) {
        snprintf(ops_why, sizeof ops_why, "%s", errno_text(EEXIST));
        return -1;
    }
    if (fs_rename(path, to)) {
        snprintf(ops_why, sizeof ops_why, "%s", errno_text(errno));
        return -1;
    }
    return 0;
}

int ops_mkdir(const char *dir, const char *name)
{
    char p[TK_PATH];
    TK_Entry e;
    ops_why[0] = 0;
    if (bad_name(dir, name))
        return -1;
    if (join(dir, name, p)) {
        snprintf(ops_why, sizeof ops_why, "%s", errno_text(ENAMETOOLONG));
        return -1;
    }
    if (!fs_stat(p, &e)) {
        snprintf(ops_why, sizeof ops_why, "%s", errno_text(EEXIST));
        return -1;
    }
    if (fs_mkdir(p)) {
        snprintf(ops_why, sizeof ops_why, "%s", errno_text(errno));
        return -1;
    }
    return 0;
}
