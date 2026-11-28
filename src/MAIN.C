/* DS - starting and stopping, the main loop, and small helpers the other
 * files share. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "DS.H"

int running;

/* ---- memory and names ------------------------------------------------------------- */

/* Out of memory: put the screen and colours back, say so, and end. */
static void out_of_memory(void)
{
    static int busy;
    if (!busy) {
        busy = 1;
        theme_done();
        plat_done();
    }
    fputs("DS: out of memory\n", stderr);
    exit(3);
}

void *xrealloc(void *p, size_t n)
{
    void *q = realloc(p, n ? n : 1);
    if (!q)
        out_of_memory();
    return q;
}

char *xstrdup(const char *s)
{
    size_t n = strlen(s) + 1;
    return memcpy(xrealloc(NULL, n), s, n);
}

int eq_nocase(const char *a, const char *b)
{
    for (; *a && *b; a++, b++)
        if (toupper((unsigned char)*a) != toupper((unsigned char)*b))
            return 0;
    return *a == *b;
}

const char *base_name(const char *path)
{
    const char *a = strrchr(path, '/'), *b = strrchr(path, '\\'), *c = strrchr(path, ':');
    const char *p = path;
    if (a && a + 1 > p) p = a + 1;
    if (b && b + 1 > p) p = b + 1;
    if (c && c + 1 > p) p = c + 1;
    return p;
}

/* 9214 as 9,214. */
void commas(long v, char *out)
{
    char d[24];
    int n = snprintf(d, sizeof d, "%ld", v), i, j = 0;
    for (i = 0; i < n; i++) {
        out[j++] = d[i];
        if (d[i] != '-' && (n - 1 - i) % 3 == 0 && i < n - 1)
            out[j++] = ',';
    }
    out[j] = 0;
}

/* ---- the screen and the main loop -------------------------------------------------- */

void ds_paint(void)
{
    char p[DS_PATH];
    ui_bar();
    fill(DESK_TOP, 0, DESK_ROWS, SC, ' ', attr[A_TEXT]);
    panel_draw();
    panel_status();
    ui_keys(open_project(p) ? "F1 Help|Enter Open|F2 Drives|F4 Edit|F9 Build|Alt-X Exit"
                            : "F1 Help|Enter Open|F2 Drives|F4 Edit|Alt-X Exit");
}

/* The columns take the keys they move by (and Enter on a folder); the
 * rest are DS's. */
void ds_key(int k)
{
    if (k == (KM_ALT | 'X')) {
        open_leave();
        running = 0;
    } else if (!panel_key(k)) {
        if (k == DK_ENTER)
            open_enter();
        else if (k == DK_F4)
            open_edit();
        else if (k == DK_F9)
            open_build();
    }
}

/* DS starts in the current folder; if that can't be read, at its
 * drive's root, else at the first drive that can be read. */
static void start_folder(void)
{
    char d[DS_PATH], letters[27];
    int i;
    plat_cwd(d);
    if (!panel_go(d))
        return;
    snprintf(d + 1, sizeof d - 1, ":\\");
    if (!panel_go(d))
        return;
    fs_drives(letters);
    for (i = 0; letters[i]; i++) {
        snprintf(d, sizeof d, "%c:\\", letters[i]);
        if (!panel_go(d))
            return;
    }
}

void ds_step(void)
{
    if (!plat_pending()) {
        ds_paint();
        show(0, 0, 0);
    }
    ds_key(plat_key());
}

/* DS from start to end: take the screen, set DOSDev's colours if it gave
 * some, run until Alt+X, then put both back. Returns the exit status. */
int ds_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    if (plat_init()) {
        fputs("DS needs a text screen of at least 80 columns and 25 rows.\n", stderr);
        return 1;
    }
    scr_init();
    theme_set(0);
    start_folder();
    running = 1;
    while (running)
        ds_step();
    theme_done();
    plat_done();
    return 0;
}

#ifndef DS_NO_MAIN
int main(int argc, char **argv)
{
    return ds_main(argc, argv);
}
#endif
