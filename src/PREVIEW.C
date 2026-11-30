/* DS - the right column's inside: a preview of what is selected. PANEL.C
 * draws the column's frame and title (the selected name) and clears the
 * inside; this draws into rows r to r + h - 1, columns c to c + w - 1.
 *
 * What is shown depends on the kind (KIND.C):
 *   source and text   its lines, source in its syntax colours
 *   a folder          its entries
 *   a project         what its project.ini says, then its entries
 *   anything else     the facts: kind, size, date and time, attributes
 *
 * A file or folder is read when the selection changes to it, and kept;
 * drawing again (each key, a dialog over DS) uses what was kept. It is
 * read again when the folder shown is read again (panel_gen), even if
 * its size and date are the same: on a FAT drive a folder's date doesn't
 * change when a file is added in it. When a key is already waiting, a
 * new selection is not read: the column stays blank until the keys stop,
 * so keys that are already waiting are not held up by reading.
 *
 * A file is never read past its first 64 KB. For a new selection it is
 * read in pieces only until there are enough lines for the column, so
 * moving through a folder stays quick. The rest of the 64 KB is read
 * once, the first time the preview is scrolled.
 *
 * Colours are DE's (SYNTAX.C). The language is DE's choice too: by the
 * name, and for a .H, by its first 4 KB (lang_of_text: a .H with C++ in
 * them is C++). fs_load reads 4 KB at a time, so even the first, short
 * read has those 4 KB (or the whole of a smaller file), and the choice is
 * the one DE makes. It is made again each time the file is read.
 *
 * Scrolling. What the preview shows is a list of lines, and top is the
 * first one in view: a file's lines (and, for a file longer than 64 KB, a
 * last note that says so), or a folder's entries (a project's facts
 * first, so they scroll away with its list). The facts of other files
 * don't scroll. A new selection starts at its top. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "DS.H"

#define PV_MAX  65536L                 /* never more of a file than this */
#define PV_TEXT 512                    /* a zero byte in this many first bytes: not text */
#define TAB 4
/* The last line of a file longer than 64 KB, once all 64 KB are read. */
#define PV_NOTE "(the first 64 KB; F4 opens it all in DE)"

enum { P_TEXT, P_FACTS, P_FOLDER, P_PROJECT };

/* What was read for the selection, and what it was read for. */
static struct {
    int valid;
    int gen;                           /* panel_gen when it was read */
    char path[TK_PATH];
    long size, mtime;
    unsigned char attr;
    int kind, what;                    /* K_ kind; P_ what is shown */
    int lang;                          /* P_TEXT: its L_ language, for the colours */
    char *buf;                         /* P_TEXT: the start of the file */
    long n;
    int lines, all;                    /* read for this many lines; all: there is no more to read */
    int capped;                        /* all, and the file goes on past the 64 KB read */
    int failed;                        /* the file or folder can't be read */
    int binary;                        /* a source or text file that isn't text */
    /* P_TEXT: where each line starts in buf (start[nl] is the end), and
     * the syntax state each line starts in, known for the first nstate
     * lines: the colours of a line depend on the lines above it (a
     * comment that began earlier), so they are worked out from the top,
     * once, as far as the preview has been scrolled. A state is one byte,
     * as in DE: a C++ raw string's states go up to 255. */
    long *start;
    unsigned char *state;
    int nl, nstate;
    TK_Entry *e;                          /* P_FOLDER, P_PROJECT: the entries */
    int ne, hidden;                    /* hidden: read with hidden entries */
    unsigned char *ekind;              /* each one's kind, 0xFF until drawn */
    char name[80], output[80], tmpl[80];   /* P_PROJECT: from project.ini */
    int top;                           /* the first line in view */
} pv;

static int ph, pw = 29;                /* the rows and columns it was last drawn in */
static unsigned char *roles;           /* syntax roles of one line */
static int rolecap;

/* ---- reading ------------------------------------------------------------------------ */

static void forget(void)
{
    free(pv.e);
    free(pv.ekind);
    free(pv.start);
    free(pv.state);
    pv.e = NULL;
    pv.ekind = NULL;
    pv.start = NULL;
    pv.state = NULL;
    pv.nl = pv.nstate = 0;
    pv.ne = 0;
    pv.n = 0;
    pv.failed = pv.binary = pv.all = pv.capped = 0;
    pv.name[0] = pv.output[0] = pv.tmpl[0] = 0;
    pv.top = 0;
    pv.valid = 0;
}

const char *kind_name_of(int kind, const TK_Entry *e)
{
    if (kind == K_SOURCE && pv.valid && pv.what == P_TEXT && pv.lang == L_CPP && ext_is(e->name, " H ")
        && !strcmp(tk_base_name(pv.path), e->name) && pv.size == e->size && pv.mtime == e->mtime)
        return "C++ header";
    return kind_name(kind, e->name);
}

/* Is this what was read, for at least this many lines? */
static int kept(const char *path, const TK_Entry *e, int lines)
{
    return pv.valid && pv.gen == panel_gen && !strcmp(pv.path, path) && pv.size == e->size && pv.mtime == e->mtime
           && pv.attr == e->attr && (pv.what != P_TEXT || pv.all || pv.lines >= lines)
           && ((pv.what != P_FOLDER && pv.what != P_PROJECT) || pv.hidden == cfg_hidden);
}

/* name, output and template, from the [project] section of project.ini,
 * where DOSDev writes them. (F9's build settings are read from any
 * section: see OPEN.C.) */
static void read_ini(const char *dir)
{
    char path[TK_PATH];
    fs_join(dir, "project.ini", path);
    ini_value(path, "project", "name", pv.name, sizeof pv.name);
    ini_value(path, "project", "output", pv.output, sizeof pv.output);
    ini_value(path, "project", "template", pv.tmpl, sizeof pv.tmpl);
}

/* Where each line of buf starts. A line end at the very end starts no
 * new line. */
static void index_lines(void)
{
    long i;
    int cap = 64;
    free(pv.start);
    free(pv.state);
    pv.start = tk_alloc(NULL, cap * sizeof *pv.start);
    pv.nl = 0;
    for (i = 0; i < pv.n; i++)
        if (i == 0 || pv.buf[i - 1] == '\n') {
            if (pv.nl + 2 > cap) {
                cap *= 2;
                pv.start = tk_alloc(pv.start, cap * sizeof *pv.start);
            }
            pv.start[pv.nl++] = i;
        }
    pv.start[pv.nl] = pv.n;
    pv.state = tk_alloc(NULL, pv.nl + 1);
    pv.state[0] = 0;
    pv.nstate = 1;
}

/* The file's start into buf: for lines lines, or (0) all of its first
 * 64 KB. */
static void read_text(const char *path, int lines)
{
    long i;
    int ends = 0;
    pv.what = P_FACTS;                 /* until it is found to be text */
    pv.failed = pv.binary = pv.all = pv.capped = 0;
    pv.nl = pv.nstate = 0;
    pv.lines = lines;
    pv.n = fs_load(path, pv.buf, PV_MAX, lines);
    if (pv.n < 0) {
        pv.failed = 1;
        pv.n = 0;
        return;
    }
    for (i = 0; i < pv.n && i < PV_TEXT; i++)
        if (!pv.buf[i]) {
            pv.binary = 1;
            return;
        }
    pv.lang = lang_of_text(path, pv.buf, pv.n);
    /* fs_load stops early only once it has the lines it was asked for */
    for (i = 0; i < pv.n; i++)
        if (pv.buf[i] == '\n')
            ends++;
    pv.all = !lines || ends < lines || pv.n >= PV_MAX || pv.n >= pv.size;
    pv.capped = pv.all && pv.n >= PV_MAX && pv.size > PV_MAX;
    for (i = 0; i < pv.n; i++)
        if (pv.buf[i] == 0x1A) {       /* DOS's end of text */
            pv.n = i;
            pv.all = 1;
            pv.capped = 0;
            break;
        }
    pv.what = P_TEXT;
    index_lines();
}

static void load(const char *path, const TK_Entry *e, int kind, int lines)
{
    forget();
    snprintf(pv.path, sizeof pv.path, "%s", path);
    pv.size = e->size;
    pv.mtime = e->mtime;
    pv.attr = e->attr;
    pv.kind = kind;
    pv.lines = lines;
    pv.gen = panel_gen;
    pv.valid = 1;
    if (kind == K_FOLDER || kind == K_PROJECT) {
        pv.what = kind == K_PROJECT ? P_PROJECT : P_FOLDER;
        pv.hidden = cfg_hidden;
        if (fs_read(path, &pv.e, &pv.ne, cfg_hidden))
            pv.failed = 1;
        pv.ekind = tk_alloc(NULL, pv.ne);
        memset(pv.ekind, 0xFF, pv.ne);
        if (kind == K_PROJECT)
            read_ini(path);
        return;
    }
    pv.what = P_FACTS;
    if (kind != K_SOURCE && kind != K_TEXT && kind != K_BATCH)
        return;
    if (!pv.buf)
        pv.buf = tk_alloc(NULL, PV_MAX);
    read_text(path, lines);
}

/* All of the first 64 KB, if only the start was read: before scrolling. */
static void read_all(void)
{
    if (pv.what != P_TEXT || pv.all)
        return;
    read_text(pv.path, 0);
    if (pv.what != P_TEXT)             /* changed, and now isn't text: nothing to scroll */
        pv.top = 0;
}

/* ---- what is in view ----------------------------------------------------------------- */

/* The note's words, wrapped to w columns: its lines into out (if not
 * NULL), and how many there are. */
static int note_lines(int w, char out[][64], int max)
{
    const char *s = PV_NOTE;
    int n = 0;
    if (w < 8)
        w = 8;
    while (*s && n < max) {
        int len = (int)strlen(s), cut = len;
        if (len > w) {
            for (cut = w; cut > 0 && s[cut] != ' '; cut--)
                ;
            if (!cut)
                cut = w;
        }
        if (out)
            snprintf(out[n], 64, "%.*s", cut, s);
        n++;
        s += cut;
        while (*s == ' ')
            s++;
    }
    return n;
}

/* A project's facts: the label, each field that has a value, a blank. */
static int facts_lines(void)
{
    return pv.what != P_PROJECT ? 0 : 2 + !!pv.name[0] + !!pv.output[0] + !!pv.tmpl[0];
}

/* How many lines there are to show. For a file only partly read, the
 * lines read so far (there are more). */
static int total(void)
{
    char t[4][64];
    switch (pv.what) {
    case P_TEXT: return pv.nl + (pv.capped ? note_lines(pw, t, 4) : 0);
    case P_FOLDER:
    case P_PROJECT: return facts_lines() + (pv.ne && !pv.failed ? pv.ne : 1);
    default: return 0;
    }
}

/* The highest top: the last lines fill the column. */
static int max_top(void)
{
    int m = total() - ph;
    return m > 0 ? m : 0;
}

/* ---- drawing ------------------------------------------------------------------------ */

/* Line i of the file: where it starts, and its length without its line
 * end. */
static int text_line(int i, const char **s)
{
    long from = pv.start[i], to = pv.start[i + 1];
    *s = pv.buf + from;
    if (to > from && pv.buf[to - 1] == '\n')
        to--;
    if (to > from && pv.buf[to - 1] == '\r')
        to--;
    if (rolecap < to - from + 1) {
        rolecap = (int)(to - from) + 256;
        roles = tk_alloc(roles, rolecap);
    }
    return (int)(to - from);
}

/* The syntax state line i starts in: worked out from the last line whose
 * state is known, and kept. */
static int state_at(int i, int lang)
{
    while (pv.nstate <= i) {
        const char *s;
        int k = pv.nstate - 1, len = text_line(k, &s);
        pv.state[pv.nstate++] = (unsigned char)syn_line(lang, s, len, pv.state[k], roles);
    }
    return pv.state[i];
}

/* The lines from top, cut to w columns; tabs to the next of every 4. */
static void draw_text(int r, int c, int h, int w)
{
    char note[4][64];
    int lang = pv.lang, row, i = pv.top, state = 0, nnote = pv.capped ? note_lines(w, note, 4) : 0;
    if (i < pv.nl)
        state = state_at(i, lang);
    for (row = 0; row < h && i < pv.nl; row++, i++) {
        const char *s;
        int len = text_line(i, &s), x = 0, j;
        state = syn_line(lang, s, len, state, roles);
        if (i + 1 == pv.nstate && i + 1 <= pv.nl)
            pv.state[pv.nstate++] = (unsigned char)state;
        for (j = 0; j < len && x < w; j++) {
            int ch = (unsigned char)s[j], k = 1, a = tk_attr[roles[j]];
            if (ch == '\t') {
                k = TAB - x % TAB;
                ch = ' ';
            } else if (ch == 0)
                ch = ' ';
            else
                ch = tk_safe(ch);
            for (; k > 0 && x < w; k--)
                tk_put(r + row, c + x++, ch, a);
        }
    }
    for (; row < h && i - pv.nl < nnote; row++, i++)
        tk_text(r + row, c, note[i - pv.nl], tk_attr[TK_A_TEXT], w);
}

/* Kind, size, date and time, attributes; and why there is no more. */
static void draw_facts(int r, int c, int h, int w, const TK_Entry *e)
{
    char s[80], n[32];
    int row = 0, a = tk_attr[TK_A_TEXT];
    time_t t = (time_t)e->mtime;
    struct tm *tm = localtime(&t);
    tk_text(r + row++, c, kind_name_of(pv.kind, e), a, w);
    tk_commas(e->size, n);
    snprintf(s, sizeof s, "%s byte%s", n, e->size == 1 ? "" : "s");
    tk_text(r + row++, c, s, a, w);
    if (tm && strftime(s, sizeof s, "%Y-%m-%d %H:%M", tm))
        tk_text(r + row++, c, s, a, w);
    if (e->attr & FA_SPECIAL) {
        attr_words(e->attr, "system", s, sizeof s);
        tk_text(r + row++, c, s, a, w);
    }
    row++;
    if (row < h && pv.failed)
        tk_text(r + row, c, "It can't be read.", a, w);
    else if (row < h && pv.binary)
        tk_text(r + row, c, "This file isn't text.", a, w);
}

/* Line i of a folder's or project's preview: a project's facts ("DOSDev
 * project", then "Name      Wireframe demo" and the other fields that
 * have a value, then a blank line), then the entries. */
static void list_line(int r, int c, int w, int i)
{
    const char *label[3] = { "Name", "Output", "Template" }, *value[3];
    char s[100];
    int nf = facts_lines(), k, f, a = tk_attr[TK_A_TEXT], ka;
    value[0] = pv.name;
    value[1] = pv.output;
    value[2] = pv.tmpl;
    if (i < nf) {
        if (i == 0)
            tk_text(r, c, "DOSDev project", tk_attr[TK_A_KEYWORD], w);
        for (k = f = 0; k < 3; k++)
            if (value[k][0] && ++f == i) {
                snprintf(s, sizeof s, "%-10s%s", label[k], value[k]);
                tk_text(r, c, s, a, w);
            }
        return;                        /* the last one is the blank line */
    }
    i -= nf;
    if (pv.failed)
        tk_text(r, c, "(can't be read)", a, w);
    else if (!pv.ne)
        tk_text(r, c, "(empty)", a, w);
    else {
        if (pv.ekind[i] == 0xFF)
            pv.ekind[i] = (unsigned char)kind_of(pv.path, &pv.e[i]);
        ka = kind_attr(pv.ekind[i]);
        icon_put(r, c, pv.ekind[i], ka);
        tk_text(r, c + 2, pv.e[i].name, ka, w - 2);
    }
}

/* A folder's or project's lines from top, as many as fit; if some below
 * don't, the last row says how many more there are. */
static void draw_list(int r, int c, int h, int w)
{
    char s[64], n[32];
    int all = total(), more = pv.top + h < all, rows = more ? h - 1 : all - pv.top, i;
    for (i = 0; i < rows; i++)
        list_line(r + i, c, w, pv.top + i);
    if (more) {
        tk_commas(all - pv.top - rows, n);
        snprintf(s, sizeof s, "and %s more", n);
        tk_text(r + rows, c, s, tk_attr[TK_A_TEXT], w);
    }
}

/* The selection and its path, or NULL in an empty folder. */
static const TK_Entry *selection(char *path)
{
    const TK_Entry *e = panel_sel();
    if (e)
        fs_join(mid.dir, e->name, path);
    return e;
}

int preview_ready(int h, int force)
{
    char path[TK_PATH];
    const TK_Entry *e = selection(path);
    if (!e || h <= 0)
        return 0;
    ph = h;
    if (!kept(path, e, h)) {
        int same = pv.valid && !strcmp(pv.path, path), was = pv.top;
        if (tk_pending() && !force)
            return 0;
        load(path, e, panel_sel_kind(), h);
        /* the same file read again (after DE, or Ctrl+R): it keeps its place */
        if (same && was) {
            read_all();
            pv.top = was < max_top() ? was : max_top();
        }
    }
    return 1;
}

/* Is what is kept the selection's, read for the rows last drawn? */
static int current(void)
{
    char path[TK_PATH];
    const TK_Entry *e = selection(path);
    return e && ph > 0 && kept(path, e, ph);
}

int preview_can_scroll(void)
{
    return current() && (total() > ph || (pv.what == P_TEXT && !pv.all));
}

int preview_bar(int *top, int *n)
{
    if (!preview_can_scroll())
        return 0;
    *top = pv.top;
    *n = total() > ph ? total() : ph + 1;   /* a file only partly read has more: its top is in view */
    return 1;
}

int preview_top(void)
{
    return current() ? pv.top : 0;
}

int preview_lines(void)
{
    if (!current())
        return 0;
    read_all();
    return total();
}

void preview_to(int top)
{
    if (!current())
        return;
    if (top > 0)
        read_all();
    if (top > max_top())
        top = max_top();
    pv.top = top < 0 ? 0 : top;
}

int preview_key(int k)
{
    int page = ph > 2 ? ph - 1 : 1;
    switch (k) {
    case TK_UP: preview_to(pv.top - 1); break;
    case TK_DOWN: preview_to(pv.top + 1); break;
    case TK_PGUP: preview_to(pv.top - page); break;
    case TK_PGDN: preview_to(pv.top + page); break;
    case TK_HOME: preview_to(0); break;
    case TK_END: preview_to(PV_MAX * 2); break;      /* past any end: it stops at the end */
    default: return 0;
    }
    return 1;
}

void preview_draw(int r, int c, int h, int w)
{
    const TK_Entry *e = panel_sel();
    if (!e || h <= 0 || w <= 2)
        return;
    c++;                               /* a blank column each side */
    w -= 2;
    pw = w;
    if (!preview_ready(h, 0))
        return;
    if (pv.top > max_top())            /* the file got shorter */
        pv.top = max_top();
    switch (pv.what) {
    case P_TEXT: draw_text(r, c, h, w); break;
    case P_FOLDER:
    case P_PROJECT: draw_list(r, c, h, w); break;
    default: draw_facts(r, c, h, w, e); break;
    }
}
