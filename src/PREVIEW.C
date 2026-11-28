/* DS - the right column's inside: a preview of what is selected. PANEL.C
 * draws the column's frame and title (the selected name) and clears the
 * inside; this draws into rows r to r + h - 1, columns c to c + w - 1.
 *
 * What is shown depends on the kind (KIND.C):
 *   source and text   the first lines, source in its syntax colours
 *   a folder          its entries
 *   a project         what its project.ini says, then its entries
 *   anything else     the facts: kind, size, date and time, attributes
 *
 * A file or folder is read when the selection changes to it, and kept;
 * drawing again (each key, a dialog over DS) uses what was kept. It is
 * read again when the folder shown is read again (panel_gen), even if
 * its size and date are the same: on a FAT drive a folder's date doesn't
 * change when a file is added in it. A file
 * is read in pieces until there are enough lines for the column, and
 * never past its first 64 KB. When a key is already waiting, a new
 * selection is not read: the column stays blank until the keys stop, so
 * keys that are already waiting are not held up by reading. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "DS.H"

#define PV_MAX  65536L                 /* never more of a file than this */
#define PV_TEXT 512                    /* a zero byte in this many first bytes: not text */
#define PV_INI  8192L                  /* the most of a project.ini read */
#define TAB 4

enum { P_TEXT, P_FACTS, P_FOLDER, P_PROJECT };

/* What was read for the selection, and what it was read for. */
static struct {
    int valid;
    int gen;                           /* panel_gen when it was read */
    char path[DS_PATH];
    long size, mtime;
    unsigned char attr;
    int kind, what;                    /* K_ kind; P_ what is shown */
    char *buf;                         /* P_TEXT: the start of the file */
    long n;
    int lines, all;                    /* read for this many lines; all: there is no more to read */
    int failed;                        /* the file or folder can't be read */
    int binary;                        /* a source or text file that isn't text */
    Entry *e;                          /* P_FOLDER, P_PROJECT: the entries */
    int ne, hidden;                    /* hidden: read with hidden entries */
    unsigned char *ekind;              /* each one's kind, 0xFF until drawn */
    char name[80], output[80], tmpl[80];   /* P_PROJECT: from project.ini */
} pv;

static unsigned char *roles;           /* syntax roles of one line */
static int rolecap;

/* ---- reading ------------------------------------------------------------------------ */

static void forget(void)
{
    free(pv.e);
    free(pv.ekind);
    pv.e = NULL;
    pv.ekind = NULL;
    pv.ne = 0;
    pv.n = 0;
    pv.failed = pv.binary = pv.all = 0;
    pv.name[0] = pv.output[0] = pv.tmpl[0] = 0;
    pv.valid = 0;
}

/* Is this what was read, for at least this many lines? */
static int kept(const char *path, const Entry *e, int lines)
{
    return pv.valid && pv.gen == panel_gen && !strcmp(pv.path, path) && pv.size == e->size && pv.mtime == e->mtime
           && pv.attr == e->attr && (pv.what != P_TEXT || pv.all || pv.lines >= lines)
           && ((pv.what != P_FOLDER && pv.what != P_PROJECT) || pv.hidden == cfg_hidden);
}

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

/* name, output and template from the [project] section of project.ini:
 * "key = value" lines; # and ; start a comment line. */
static void read_ini(const char *dir)
{
    char path[DS_PATH], *buf = xrealloc(NULL, PV_INI + 1), *line, *next;
    long n;
    int in = 0;
    fs_join(dir, "project.ini", path);
    n = fs_load(path, buf, PV_INI, 0);
    buf[n > 0 ? n : 0] = 0;
    for (line = buf; line; line = next) {
        char *eq, *key, *s;
        next = strchr(line, '\n');
        if (next)
            *next++ = 0;
        s = trim(line);
        if (*s == '#' || *s == ';' || !*s)
            continue;
        if (*s == '[') {
            char *close = strchr(s, ']');
            if (close)
                *close = 0;
            in = eq_nocase(trim(s + 1), "project");
            continue;
        }
        eq = strchr(s, '=');
        if (!in || !eq)
            continue;
        *eq = 0;
        key = trim(s);
        s = trim(eq + 1);
        if (eq_nocase(key, "name"))
            snprintf(pv.name, sizeof pv.name, "%s", s);
        else if (eq_nocase(key, "output"))
            snprintf(pv.output, sizeof pv.output, "%s", s);
        else if (eq_nocase(key, "template"))
            snprintf(pv.tmpl, sizeof pv.tmpl, "%s", s);
    }
    free(buf);
}

static void load(const char *path, const Entry *e, int kind, int lines)
{
    long i;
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
        pv.ekind = xrealloc(NULL, pv.ne);
        memset(pv.ekind, 0xFF, pv.ne);
        if (kind == K_PROJECT)
            read_ini(path);
        return;
    }
    pv.what = P_FACTS;
    if (kind != K_SOURCE && kind != K_TEXT && kind != K_BATCH)
        return;
    if (!pv.buf)
        pv.buf = xrealloc(NULL, PV_MAX);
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
    /* fs_load stopped early only if it found the lines it was asked for */
    for (i = 0, pv.all = 1; i < pv.n; i++)
        if (pv.buf[i] == '\n' && --lines <= 0) {
            pv.all = 0;
            break;
        }
    for (i = 0; i < pv.n; i++)
        if (pv.buf[i] == 0x1A) {       /* DOS's end of text */
            pv.n = i;
            pv.all = 1;
            break;
        }
    pv.what = P_TEXT;
}

/* ---- drawing ------------------------------------------------------------------------ */

/* The first lines, cut to w columns; tabs to the next of every 4. */
static void draw_text(int r, int c, int h, int w)
{
    int lang = lang_of(pv.path), state = 0, row;
    const char *s = pv.buf, *end = pv.buf + pv.n;
    for (row = 0; row < h && s < end; row++) {
        const char *nl = memchr(s, '\n', (size_t)(end - s));
        int len = (int)((nl ? nl : end) - s), x = 0, i;
        if (len && s[len - 1] == '\r')
            len--;
        if (rolecap < len + 1) {
            rolecap = len + 256;
            roles = xrealloc(roles, rolecap);
        }
        state = syn_line(lang, s, len, state, roles);
        for (i = 0; i < len && x < w; i++) {
            int ch = (unsigned char)s[i], k = 1, a = attr[roles[i]];
            if (ch == '\t') {
                k = TAB - x % TAB;
                ch = ' ';
            } else if (ch == 0)
                ch = ' ';
            else
                ch = icon_safe(ch);
            for (; k > 0 && x < w; k--)
                put(r + row, c + x++, ch, a);
        }
        s = nl ? nl + 1 : end;
    }
}

/* Kind, size, date and time, attributes; and why there is no more. */
static void draw_facts(int r, int c, int h, int w, const Entry *e)
{
    char s[80], n[32];
    int row = 0, a = attr[A_TEXT];
    time_t t = (time_t)e->mtime;
    struct tm *tm = localtime(&t);
    text(r + row++, c, kind_name(pv.kind, e->name), a, w);
    commas(e->size, n);
    snprintf(s, sizeof s, "%s byte%s", n, e->size == 1 ? "" : "s");
    text(r + row++, c, s, a, w);
    if (tm && strftime(s, sizeof s, "%Y-%m-%d %H:%M", tm))
        text(r + row++, c, s, a, w);
    if (e->attr & (FA_RDONLY | FA_HIDDEN | FA_SYSTEM)) {
        snprintf(s, sizeof s, "%s%s%s%s%s", e->attr & FA_RDONLY ? "read-only" : "",
                 e->attr & FA_RDONLY && e->attr & (FA_HIDDEN | FA_SYSTEM) ? ", " : "",
                 e->attr & FA_HIDDEN ? "hidden" : "", e->attr & FA_HIDDEN && e->attr & FA_SYSTEM ? ", " : "",
                 e->attr & FA_SYSTEM ? "system" : "");
        text(r + row++, c, s, a, w);
    }
    row++;
    if (row < h && pv.failed)
        text(r + row, c, "It can't be read.", a, w);
    else if (row < h && pv.binary)
        text(r + row, c, "This file isn't text.", a, w);
}

/* A folder's entries from row r, as many as fit; if some don't, the last
 * row says how many more there are. */
static void draw_entries(int r, int c, int h, int w)
{
    char s[64], n[32];
    int i, rows = pv.ne > h ? h - 1 : pv.ne, a = attr[A_TEXT], ka;
    if (h <= 0)
        return;
    if (pv.failed) {
        text(r, c, "(can't be read)", a, w);
        return;
    }
    if (!pv.ne) {
        text(r, c, "(empty)", a, w);
        return;
    }
    for (i = 0; i < rows; i++) {
        if (pv.ekind[i] == 0xFF)
            pv.ekind[i] = (unsigned char)kind_of(pv.path, &pv.e[i]);
        ka = kind_attr(pv.ekind[i]);
        kind_icon(r + i, c, pv.ekind[i], ka);
        text_safe(r + i, c + 2, pv.e[i].name, ka, w - 2);
    }
    if (rows < pv.ne) {
        commas(pv.ne - rows, n);
        snprintf(s, sizeof s, "and %s more", n);
        text(r + rows, c, s, a, w);
    }
}

/* "Name      Wireframe demo": a label and a value, if there is one. */
static int draw_field(int r, int c, int w, const char *label, const char *value)
{
    char s[100];
    if (!value[0])
        return 0;
    snprintf(s, sizeof s, "%-10s%s", label, value);
    text_safe(r, c, s, attr[A_TEXT], w);
    return 1;
}

static void draw_project(int r, int c, int h, int w)
{
    int row = 0;
    text(r + row++, c, "DOSDev project", attr[A_KEYWORD], w);
    if (row < h)
        row += draw_field(r + row, c, w, "Name", pv.name);
    if (row < h)
        row += draw_field(r + row, c, w, "Output", pv.output);
    if (row < h)
        row += draw_field(r + row, c, w, "Template", pv.tmpl);
    row++;
    draw_entries(r + row, c, h - row, w);
}

void preview_draw(int r, int c, int h, int w)
{
    const Entry *e = panel_sel();
    char path[DS_PATH];
    int kind;
    if (!e || h <= 0 || w <= 2)
        return;
    c++;                               /* a blank column each side */
    w -= 2;
    kind = panel_sel_kind();
    fs_join(mid.dir, e->name, path);
    if (!kept(path, e, h)) {
        if (plat_pending())
            return;
        load(path, e, kind, h);
    }
    switch (pv.what) {
    case P_TEXT: draw_text(r, c, h, w); break;
    case P_FOLDER: draw_entries(r, c, h, w); break;
    case P_PROJECT: draw_project(r, c, h, w); break;
    default: draw_facts(r, c, h, w, e); break;
    }
}
