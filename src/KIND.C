/* DS - what a file is: its kind, from its name (and for a folder, from
 * whether it holds a project.ini), what DS calls it, and what Enter does
 * with it. The icon drawn for each kind is ICONS.C's (icon_put). */
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "DS.H"

/* The extension of a name in capitals ("C" for MAIN.c), or "" if it has
 * none or one longer than 7 characters. */
static void ext_of(const char *name, char *out)
{
    const char *dot = strrchr(name, '.');
    int i;
    out[0] = 0;
    if (!dot || dot == name || strlen(dot + 1) > 7)
        return;
    for (i = 0; dot[1 + i]; i++)
        out[i] = (char)toupper((unsigned char)dot[1 + i]);
    out[i] = 0;
}

/* Is the extension one of a list such as " C H CPP "? The list's words
 * are between spaces, so an extension with a space in it ("a. c") is
 * none of them; and a word is matched only after a space, so the search
 * never looks before the list's start. */
static int ext_in(const char *ext, const char *list)
{
    const char *p = list;
    size_t n = strlen(ext);
    if (!n || strchr(ext, ' '))
        return 0;
    while ((p = strstr(p, ext)) != NULL) {
        if (p > list && p[-1] == ' ' && p[n] == ' ')
            return 1;
        p++;
    }
    return 0;
}

/* C++'s are DE's (SYNTAX.C's lang_of): CPP CXX CC HPP HH HXX. */
#define CPP_EXTS    " CPP CXX CC "
#define HPP_EXTS    " HPP HH HXX "
#define SOURCE_EXTS " C H CPP CXX CC HPP HH HXX ASM INC S PAS PP BAS MAK "
#define TEXT_EXTS   " TXT INI CFG LOG LSM MD DIZ NFO CONF ME "

int kind_of(const char *dir, const TK_Entry *e)
{
    char ext[8], p[TK_PATH], ini[TK_PATH];
    if (e->attr & TK_FA_DIR) {
        if (!dir[0] && isalpha((unsigned char)e->name[0]) && e->name[1] == ':' && !e->name[2])
            return K_DRIVE;
        fs_join(dir, e->name, p);
        fs_join(p, "project.ini", ini);
        return fs_exists(ini) ? K_PROJECT : K_FOLDER;
    }
    ext_of(e->name, ext);
    if (tk_eq_nocase(e->name, "Makefile") || ext_in(ext, SOURCE_EXTS))
        return K_SOURCE;
    if (tk_eq_nocase(e->name, "README") || tk_eq_nocase(e->name, "LICENSE") || tk_eq_nocase(e->name, "COPYING")
        || ext_in(ext, TEXT_EXTS))
        return K_TEXT;
    if (ext_in(ext, " EXE COM "))
        return K_PROGRAM;
    if (ext_in(ext, " BAT "))
        return K_BATCH;
    return K_OTHER;
}

int kind_is_text(const char *path)
{
    char b[512];
    long n = fs_load(path, b, sizeof b, 0), i, odd = 0;
    if (n <= 0)
        return 0;
    for (i = 0; i < n; i++) {
        unsigned char c = (unsigned char)b[i];
        if (c == 0)
            return 0;
        if (c < 32 && c != '\t' && c != '\r' && c != '\n' && c != '\f' && c != 0x1A)
            odd++;
    }
    return odd * 20 <= n;              /* at most one in twenty */
}

const char *kind_name(int kind, const char *name)
{
    char ext[8];
    switch (kind) {
    case K_FOLDER: return "Folder";
    case K_PROJECT: return "DOSDev project";
    case K_TEXT: return "Text";
    case K_PROGRAM: return "Program";
    case K_BATCH: return "Batch file";
    case K_DRIVE: return "Drive";
    case K_SOURCE:
        ext_of(name, ext);
        if (tk_eq_nocase(name, "Makefile") || ext_in(ext, " MAK "))
            return "Makefile";
        if (ext_in(ext, " H "))
            return "C header";
        if (ext_in(ext, CPP_EXTS))
            return "C++ source";
        if (ext_in(ext, HPP_EXTS))
            return "C++ header";
        if (ext_in(ext, " ASM INC S "))
            return "Assembly source";
        if (ext_in(ext, " PAS PP "))
            return "Pascal source";
        if (ext_in(ext, " BAS "))
            return "BASIC source";
        return "C source";
    default: return "File";
    }
}

int kind_enter(int kind)
{
    switch (kind) {
    case K_FOLDER: case K_PROJECT: case K_DRIVE: return E_ENTER;
    case K_SOURCE: case K_TEXT: return E_EDIT;
    case K_PROGRAM: return E_RUN;
    case K_BATCH: return E_ASK;
    default: return dx_here ? E_DX : E_SHOW;   /* a picture, an archive, any other file */
    }
}

const char *kind_enter_text(int kind)
{
    switch (kind_enter(kind)) {
    case E_ENTER: return "Enter goes in";
    case E_EDIT: return "Enter opens it in DE";
    case E_RUN: return "Enter runs it";
    case E_ASK: return "Enter asks: run or edit";
    case E_DX: return "Enter shows it in DX";
    default: return "";
    }
}

void attr_words(int attr, const char *system, char *out, size_t n)
{
    const char *w[3];
    int k = 0, i;
    size_t len = 0;
    if (attr & TK_FA_RDONLY)
        w[k++] = "read-only";
    if (attr & TK_FA_HIDDEN)
        w[k++] = "hidden";
    if (attr & TK_FA_SYSTEM)
        w[k++] = system;
    out[0] = 0;
    for (i = 0; i < k && len < n; i++)   /* "a", "a and b", "a, b and c" */
        len += (size_t)snprintf(out + len, n - len, "%s%s", i == 0 ? "" : i == k - 1 ? " and " : ", ", w[i]);
}

/* Roles of SCREEN.C's themes, chosen for how they look on the column's
 * background in all of them: bright white for folders and drives, the
 * theme's yellow for projects, green for programs and batch files, and
 * the quiet gray of comments for the rest. */
int kind_attr(int kind)
{
    switch (kind) {
    case K_FOLDER: case K_DRIVE: return tk_attr[TK_A_KEYWORD];
    case K_PROJECT: return tk_attr[TK_A_TEXT];
    case K_PROGRAM: case K_BATCH: return tk_attr[TK_A_STRING];
    default: return tk_attr[TK_A_COMMENT];
    }
}
