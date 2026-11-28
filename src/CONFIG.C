/* DS - the settings, in DS.INI beside DS.EXE: how many lines, whether
 * the icons are drawn, whether hidden files are shown. View's items
 * change them, and DS writes them back at once.
 *
 *     lines = 50
 *     icons = yes
 *     hidden = no
 *
 * The file is read line by line; a line DS doesn't know (a comment,
 * another key, a [section]) is kept, as it was, when DS writes the file.
 * A known key's line is written with its new value where it was (every
 * line of it, if the key is there twice: load takes the last one, so
 * each must say the new value), and one the file didn't have is added at
 * its end. The file is written under
 * another name, DS$INI.TMP, and given its own name only once it is
 * whole. Inside DOSDev, DS.EXE is on E:, which can't be written: the
 * write goes to DOSDev's overlay, as any other. A file that can't be read
 * means the defaults; one that can't be written means the settings last
 * until DS ends, and nothing is said about it. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "DS.H"

int cfg_lines = 25, cfg_icons = 1, cfg_hidden = 0;

#define CFG_LINES 200                  /* the most lines kept from DS.INI */

static char folder[DS_PATH];           /* where DS.EXE is, "E:\BIN"; empty: no DS.INI */
static char *kept[CFG_LINES];          /* the file's lines, as they were */
static int nkept;

void config_where(const char *argv0)
{
    const char *end = base_name(argv0);
    size_t n = (size_t)(end - argv0);
    char *s;
    folder[0] = 0;
    if (!n || n >= sizeof folder - 12)
        return;
    memcpy(folder, argv0, n);
    folder[n] = 0;
    for (s = folder; *s; s++)          /* DJGPP gives "e:/bin/ds.exe" */
        if (*s == '/')
            *s = '\\';
    if (isalpha((unsigned char)folder[0]) && folder[1] == ':')
        folder[0] = (char)toupper((unsigned char)folder[0]);
    while (n > 1 && folder[n - 1] == '\\' && !(n == 3 && folder[1] == ':'))
        folder[--n] = 0;
}

/* The key of a line ("lines" in " Lines = 50"), in out, and where its
 * value starts; NULL if the line has none. */
static const char *key_of(const char *line, char *out, size_t size)
{
    const char *s = line, *eq = strchr(line, '=');
    size_t n = 0;
    out[0] = 0;
    if (!eq)
        return NULL;
    while (*s == ' ' || *s == '\t')
        s++;
    while (s < eq && n < size - 1)
        out[n++] = (char)tolower((unsigned char)*s++);
    while (n && (out[n - 1] == ' ' || out[n - 1] == '\t'))
        n--;
    out[n] = 0;
    for (s = eq + 1; *s == ' ' || *s == '\t'; s++)
        ;
    return s;
}

/* yes or no (in any capitals): 1, 0, or -1 for anything else. */
static int yes_no(const char *v)
{
    char w[8];
    size_t n = 0;
    while (v[n] && v[n] != ' ' && v[n] != '\t' && n < sizeof w - 1) {
        w[n] = v[n];
        n++;
    }
    w[n] = 0;
    return eq_nocase(w, "yes") ? 1 : eq_nocase(w, "no") ? 0 : -1;
}

static void forget(void)
{
    int i;
    for (i = 0; i < nkept; i++)
        free(kept[i]);
    nkept = 0;
}

/* DS.INI is read line by line here rather than with ini_value (FS.C),
 * because every line is kept, to be written back by config_save. */
void config_load(void)
{
    char path[DS_PATH], key[16], *buf, *line, *next;
    long n;
    forget();
    cfg_lines = 25;
    cfg_icons = 1;
    cfg_hidden = 0;
    if (!folder[0])
        return;
    fs_join(folder, "DS.INI", path);
    buf = xrealloc(NULL, INI_MAX + 1);
    n = fs_load(path, buf, INI_MAX, 0);
    buf[n > 0 ? n : 0] = 0;
    for (line = n > 0 ? buf : NULL; line && *line; line = next) {
        const char *v;
        size_t len;
        next = strchr(line, '\n');
        if (next)
            *next++ = 0;
        len = strlen(line);
        if (len && line[len - 1] == '\r')
            line[--len] = 0;
        if (nkept < CFG_LINES)
            kept[nkept++] = xstrdup(line);
        if (!(v = key_of(line, key, sizeof key)))
            continue;
        if (!strcmp(key, "lines") && (atoi(v) == 25 || atoi(v) == 50))
            cfg_lines = atoi(v);
        else if (!strcmp(key, "icons") && yes_no(v) >= 0)
            cfg_icons = yes_no(v);
        else if (!strcmp(key, "hidden") && yes_no(v) >= 0)
            cfg_hidden = yes_no(v);
    }
    free(buf);
}

/* A known key's line as DS writes it. */
static void line_for(const char *key, char *out, size_t size)
{
    if (!strcmp(key, "lines"))
        snprintf(out, size, "lines = %d", cfg_lines);
    else if (!strcmp(key, "icons"))
        snprintf(out, size, "icons = %s", cfg_icons ? "yes" : "no");
    else
        snprintf(out, size, "hidden = %s", cfg_hidden ? "yes" : "no");
}

void config_save(void)
{
    static const char *const keys[] = { "lines", "icons", "hidden" };
    char path[DS_PATH], tmp[DS_PATH], key[16], s[40];
    int done[3] = { 0, 0, 0 }, i, j, bad;
    FILE *f;
    if (!folder[0])
        return;
    fs_join(folder, "DS.INI", path);
    fs_join(folder, "DS$INI.TMP", tmp);
    fs_remove(tmp);                    /* one left by a DS that stopped half way */
    if (!(f = fs_open(tmp, "wb")))
        return;
    bad = 0;
    for (i = 0; i < nkept; i++) {
        const char *line = kept[i];
        if (key_of(line, key, sizeof key))
            for (j = 0; j < 3; j++)
                if (!strcmp(key, keys[j])) {
                    line_for(keys[j], s, sizeof s);
                    line = s;
                    done[j] = 1;
                }
        if (fprintf(f, "%s\r\n", line) < 0)
            bad = 1;
    }
    for (j = 0; j < 3; j++)
        if (!done[j]) {
            line_for(keys[j], s, sizeof s);
            if (fprintf(f, "%s\r\n", s) < 0)
                bad = 1;
        }
    if (fclose(f) || bad) {
        fs_remove(tmp);
        return;
    }
    /* Only now, with the new file whole, is the old one let go (DS's
     * rename never writes over a file). Should the new one then not take
     * its name, it is removed: the next start has no DS.INI, and so the
     * defaults. */
    fs_remove(path);
    if (fs_rename(tmp, path))
        fs_remove(tmp);
}
