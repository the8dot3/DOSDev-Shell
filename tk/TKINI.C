/* Part of TK, the DOSDev Toolkit. zlib licence: see LICENSE. */
/* TK - .ini files, read and written line by line. Every line is kept as
 * it was: a line TK does not understand (a comment, an odd line) is
 * written back unchanged, in its place.
 *
 *     # my settings
 *     lines = 50
 *     [colours]
 *     theme = midnight
 *
 * A key's line is changed where it is (every line of it, if the key is
 * there twice: tk_ini_get takes the last one, so each must say the new
 * value), and a key the file didn't have is added at the end of its
 * section. The file is written under another name first, TK$INI.TMP, and
 * given its own name only once it is whole.
 *
 * This file began as DS's CONFIG.C and FS.C's ini_value; see SHARED.md. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "TK.H"

/* The part of s from its first character that is not a space or a tab. */
static const char *skip(const char *s)
{
    while (*s == ' ' || *s == '\t')
        s++;
    return s;
}

/* "[name]": 1 and the name, without spaces around it, in out. */
static int section_of(const char *line, char *out, int size)
{
    const char *s = skip(line), *e;
    int n;
    if (*s != '[' || !(e = strchr(s, ']')))
        return 0;
    s = skip(s + 1);
    n = (int)(e - s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t'))
        n--;
    snprintf(out, size, "%.*s", n < size - 1 ? n : size - 1, s);
    return 1;
}

/* "key = value": 1, the key in out (without spaces around it), and in
 * *value where the value starts. Not for a comment or a section. */
static int key_of(const char *line, char *out, int size, const char **value)
{
    const char *s = skip(line), *eq = strchr(line, '=');
    int n;
    if (!eq || *s == '#' || *s == ';' || *s == '[' || s >= eq)
        return 0;
    n = (int)(eq - s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t'))
        n--;
    snprintf(out, size, "%.*s", n < size - 1 ? n : size - 1, s);
    *value = skip(eq + 1);
    return 1;
}

int tk_ini_load(TK_Ini *ini, const char *path)
{
    FILE *f = tk_fopen(path, "rb");
    char *buf, *line, *next;
    long n;
    tk_ini_free(ini);
    if (!f)
        return -1;
    buf = tk_alloc(NULL, TK_INI_MAX + 1);
    n = (long)fread(buf, 1, TK_INI_MAX, f);
    fclose(f);
    buf[n] = 0;
    for (line = buf; *line; line = next) {
        size_t len;
        next = strchr(line, '\n');
        if (next)
            *next++ = 0;
        else
            next = line + strlen(line);
        len = strlen(line);
        if (len && line[len - 1] == '\r')
            line[--len] = 0;
        ini->line = tk_alloc(ini->line, (ini->n + 1) * sizeof *ini->line);
        ini->line[ini->n++] = tk_strdup(line);
    }
    free(buf);
    return 0;
}

/* Does line i belong to section? NULL is any section. */
static int in_section(const TK_Ini *ini, int i, const char *section)
{
    char name[80];
    if (!section)
        return 1;
    for (; i >= 0; i--)
        if (section_of(ini->line[i], name, sizeof name))
            return tk_eq_nocase(name, section);
    return 0;
}

const char *tk_ini_get(const TK_Ini *ini, const char *section, const char *key)
{
    static char value[512];
    const char *found = NULL, *v;
    char k[80];
    int i, n;
    for (i = 0; i < ini->n; i++)
        if (key_of(ini->line[i], k, sizeof k, &v) && tk_eq_nocase(k, key) && in_section(ini, i, section))
            found = v;
    if (!found)
        return NULL;
    n = (int)strlen(found);
    while (n > 0 && (found[n - 1] == ' ' || found[n - 1] == '\t'))
        n--;
    snprintf(value, sizeof value, "%.*s", n < (int)sizeof value - 1 ? n : (int)sizeof value - 1, found);
    return value;
}

/* A line put in at i. */
static void insert(TK_Ini *ini, int i, const char *text)
{
    ini->line = tk_alloc(ini->line, (ini->n + 1) * sizeof *ini->line);
    memmove(ini->line + i + 1, ini->line + i, (ini->n - i) * sizeof *ini->line);
    ini->line[i] = tk_strdup(text);
    ini->n++;
}

void tk_ini_set(TK_Ini *ini, const char *section, const char *key, const char *value)
{
    char k[80], name[80], *s;
    const char *v;
    int i, done = 0, from = -1, to, last;
    size_t size;
    for (i = 0; i < ini->n; i++)
        if (key_of(ini->line[i], k, sizeof k, &v) && tk_eq_nocase(k, key) && in_section(ini, i, section)) {
            size = strlen(k) + strlen(value) + 4;
            s = tk_alloc(NULL, size);
            snprintf(s, size, "%s = %s", k, value);   /* the key as the line wrote it */
            free(ini->line[i]);
            ini->line[i] = s;
            done = 1;
        }
    if (done)
        return;
    /* None: the section's lines are from + 1 to to - 1 (from is its
     * [line], or -1 for the lines before the first section). */
    if (section)
        for (i = 0; i < ini->n && from < 0; i++)
            if (section_of(ini->line[i], name, sizeof name) && tk_eq_nocase(name, section))
                from = i;
    size = strlen(key) + strlen(value) + 4;
    s = tk_alloc(NULL, size);
    snprintf(s, size, "%s = %s", key, value);
    if (section && from < 0) {
        size_t sz = strlen(section) + 3;
        char *head = tk_alloc(NULL, sz);
        snprintf(head, sz, "[%s]", section);
        insert(ini, ini->n, head);
        insert(ini, ini->n, s);
        free(head);
        free(s);
        return;
    }
    for (to = from + 1; to < ini->n && !section_of(ini->line[to], name, sizeof name); to++)
        ;
    for (last = to; last > from + 1 && !skip(ini->line[last - 1])[0]; last--)
        ;                              /* after its last line that isn't blank */
    insert(ini, last, s);
    free(s);
}

int tk_ini_save(const TK_Ini *ini, const char *path)
{
    char tmp[TK_PATH];
    int i, bad = 0, n = (int)(tk_base_name(path) - path);
    FILE *f;
    if (n + 10 >= (int)sizeof tmp)
        return -1;                     /* "TK$INI.TMP" would not fit beside it */
    snprintf(tmp, sizeof tmp, "%.*sTK$INI.TMP", n, path);
    tk_remove(tmp);                    /* one left by a program that stopped half way */
    if (!(f = tk_fopen(tmp, "wb")))
        return -1;
    for (i = 0; i < ini->n; i++)
        if (fprintf(f, "%s\r\n", ini->line[i]) < 0)
            bad = 1;
    if (fclose(f) || bad) {
        tk_remove(tmp);
        return -1;
    }
    /* Only now, with the new file whole, is the old one let go. Should the
     * new one then not take its name, it is kept as TK$INI.TMP: the only
     * copy of the settings left. */
    tk_remove(path);
    if (tk_plat_rename(tmp, path))
        return -1;
    return 0;
}

void tk_ini_free(TK_Ini *ini)
{
    int i;
    for (i = 0; i < ini->n; i++)
        free(ini->line[i]);
    free(ini->line);
    ini->line = NULL;
    ini->n = 0;
}
