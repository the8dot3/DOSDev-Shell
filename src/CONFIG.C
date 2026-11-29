/* DS - the settings, in DS.INI beside DS.EXE: the screen's size, whether
 * the icons are drawn, whether hidden files are shown. View's items
 * change them, and DS writes them back at once.
 *
 *     screen = 132x50
 *     icons = yes
 *     hidden = no
 *
 * "screen = default" (or no screen line) means no size of DS's own: then
 * DOSDev's (DOSDEV_SCREEN), else DOS's own (TK.H, tk_size_default). An
 * old "lines = 50", from DS 0.2, with no screen line, is 80 x 50.
 *
 * TK's .ini reader (tk/TKINI.C) keeps every line: a line DS doesn't know
 * (a comment, another key, a [section]) is written back as it was. A
 * known key's line is written with its new value where it was (every
 * line of it, if the key is there twice), and one the file didn't have
 * is added. The file is written under another name first, TK$INI.TMP,
 * and given its own name only once it is whole. Inside DOSDev, DS.EXE is
 * on E:, which can't be written: the write goes to DOSDev's overlay, as
 * any other. A file that can't be read means the defaults; one that
 * can't be written means the settings last until DS ends, and nothing is
 * said about it. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "DS.H"

int cfg_cols, cfg_rows, cfg_icons = 1, cfg_hidden;

static char folder[TK_PATH];           /* where DS.EXE is, "E:\BIN"; empty: no DS.INI */

void config_where(const char *argv0)
{
    const char *end = tk_base_name(argv0);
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
    return tk_eq_nocase(w, "yes") ? 1 : tk_eq_nocase(w, "no") ? 0 : -1;
}

/* "132x50": 1 and the size, digits only around one x; else 0. */
static int size_of(const char *v, int *cols, int *rows)
{
    int c = 0, r = 0, n;
    for (n = 0; isdigit((unsigned char)*v) && n < 4; v++, n++)
        c = c * 10 + (*v - '0');
    if (!n || (*v != 'x' && *v != 'X'))
        return 0;
    for (v++, n = 0; isdigit((unsigned char)*v) && n < 4; v++, n++)
        r = r * 10 + (*v - '0');
    if (!n || *v || c < 80 || r < 25)
        return 0;
    *cols = c;
    *rows = r;
    return 1;
}

static void path_of(char *out)
{
    tk_join(folder, "DS.INI", out);
}

void config_load(void)
{
    TK_Ini ini = { 0 };
    char path[TK_PATH];
    const char *v;
    cfg_cols = cfg_rows = 0;
    cfg_icons = 1;
    cfg_hidden = 0;
    if (!folder[0])
        return;
    path_of(path);
    if (tk_ini_load(&ini, path))
        return;
    if ((v = tk_ini_get(&ini, NULL, "screen")) != NULL)
        size_of(v, &cfg_cols, &cfg_rows);
    else if ((v = tk_ini_get(&ini, NULL, "lines")) != NULL && atoi(v) == 50) {
        cfg_cols = 80;                 /* DS 0.2's View > 50 lines */
        cfg_rows = 50;
    }
    if ((v = tk_ini_get(&ini, NULL, "icons")) != NULL && yes_no(v) >= 0)
        cfg_icons = yes_no(v);
    if ((v = tk_ini_get(&ini, NULL, "hidden")) != NULL && yes_no(v) >= 0)
        cfg_hidden = yes_no(v);
    tk_ini_free(&ini);
}

void config_save(void)
{
    TK_Ini ini = { 0 };
    char path[TK_PATH], s[32];
    if (!folder[0])
        return;
    path_of(path);
    tk_ini_load(&ini, path);           /* none yet: an empty one */
    if (cfg_cols)
        snprintf(s, sizeof s, "%dx%d", cfg_cols, cfg_rows);
    else
        snprintf(s, sizeof s, "default");
    tk_ini_set(&ini, NULL, "screen", s);
    tk_ini_set(&ini, NULL, "icons", cfg_icons ? "yes" : "no");
    tk_ini_set(&ini, NULL, "hidden", cfg_hidden ? "yes" : "no");
    tk_ini_save(&ini, path);
    tk_ini_free(&ini);
}
