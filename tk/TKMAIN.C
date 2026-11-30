/* Part of TK, the DOSDev Toolkit. zlib licence: see LICENSE. */
/* TK - taking the screen and giving it back on every way out, the main
 * loop, the status row and the key row, running another program, and
 * small helpers the other files share.
 *
 * This file began as DS's MAIN.C, and the status and key rows as DS's
 * UI.C; see SHARED.md. */
#include <ctype.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "TK.H"

const TK_App *tk_app;
static int taken;                      /* TK has the screen */
static int running;                    /* tk_run goes on while this is set */
int tk_boxed;                          /* a box or menu drawn over the program since tk_paint (TK.H) */

/* ---- putting the screen back --------------------------------------------------------- */
/* What TK changed on the display, put back: the character shapes, the
 * colours TK found, then DOS's screen (TKDOS.C: the lines, the mouse, the
 * cursor, the critical-error handler). On tk_done, when memory runs out,
 * and on a crash. */
static void restore_screen(void)
{
    tk_screen_done();
    tk_plat_done();
}

/* A crash (a bad pointer, a division by zero, abort, an instruction the
 * processor doesn't have): the screen is put back, then the signal does
 * what it would have done, so DOS (DJGPP) still says what happened, on a
 * normal screen. busy stops a loop if putting it back crashes too.
 * Ctrl+C and Ctrl+Break are not crashes: SIGINT is ignored while TK has
 * the screen, so Ctrl+C reaches the program as a key. */
static const int crash_signals[] = { SIGSEGV, SIGFPE, SIGABRT, SIGILL };
#define NCRASH ((int)(sizeof crash_signals / sizeof crash_signals[0]))
static void (*was[NCRASH])(int);
static void (*was_int)(int);

static void crashed(int sig)
{
    static volatile sig_atomic_t busy;
    signal(sig, SIG_DFL);
    if (!busy && taken) {
        busy = 1;
        restore_screen();
    }
    raise(sig);
}

int tk_init(const TK_App *app)
{
    static int at_exit;
    int i;
    if (taken)
        return 0;
    if (tk_plat_init())
        return -1;
    tk_app = app;
    taken = 1;
    running = 1;
    if (!at_exit)                      /* exit() or a return from main, without tk_done */
        at_exit = !atexit(tk_done);
    was_int = signal(SIGINT, SIG_IGN);
    for (i = 0; i < NCRASH; i++)
        was[i] = signal(crash_signals[i], crashed);
    tk_screen_again();
    tk_theme_set(0);
    return 0;
}

void tk_done(void)
{
    int i;
    if (!taken)
        return;
    restore_screen();
    taken = 0;
    for (i = 0; i < NCRASH; i++)       /* DOS's screen is back: a crash now is an ordinary one */
        signal(crash_signals[i], was[i] == SIG_ERR ? SIG_DFL : was[i]);
    signal(SIGINT, was_int == SIG_ERR ? SIG_DFL : was_int);
    tk_cells_free();
}

/* ---- memory and small helpers ---------------------------------------------------------- */

/* Out of memory: put the screen back, say so, and end. */
static void out_of_memory(void)
{
    static int busy;
    if (!busy && taken) {
        busy = 1;
        restore_screen();
        taken = 0;                     /* so tk_done, run by exit, does nothing more */
    }
    fputs("Out of memory.\n", stderr);
    exit(3);
}

void *tk_alloc(void *p, size_t n)
{
    void *q = realloc(p, n ? n : 1);
    if (!q)
        out_of_memory();
    return q;
}

char *tk_strdup(const char *s)
{
    size_t n = strlen(s) + 1;
    return memcpy(tk_alloc(NULL, n), s, n);
}

int tk_eq_nocase(const char *a, const char *b)
{
    for (; *a && *b; a++, b++)
        if (toupper((unsigned char)*a) != toupper((unsigned char)*b))
            return 0;
    return *a == *b;
}

void tk_commas(long v, char *out)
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

/* ---- the mouse -------------------------------------------------------------------------- */

TK_Mouse tk_mouse;                     /* the platform fills it in before it returns TK_MOUSE */
int tk_mouse_presses;
static int press_row = -1, press_col = -1;
static long press_ms;

int tk_mouse_press(int row, int col)
{
    long now = tk_plat_ms();
    tk_mouse_presses++;
    if (row == press_row && col == press_col && now - press_ms < TK_DOUBLE_MS) {
        press_row = press_col = -1;    /* a third press is a single one */
        return TK_DOUBLE;
    }
    press_row = row;
    press_col = col;
    press_ms = now;
    return TK_PRESS;
}

/* ---- the status row and the key row ------------------------------------------------------ */

void tk_status(const char *left, const char *right)
{
    int r = TK_ROW_STATUS, rw = (int)strlen(right), rc = tk_cols - 1 - rw, lw;
    tk_fill(r, 0, 1, tk_cols, ' ', tk_attr[TK_A_STATUS]);
    if (rc < 1) {
        rc = 1;
        rw = tk_cols - 2;
    }
    tk_text(r, rc, right, tk_attr[TK_A_STATUS], rw);
    lw = rw ? rc - 2 : tk_cols - 2;    /* a space between the two */
    if (lw > 0)
        tk_text(r, 1, left, tk_attr[TK_A_STATUS], lw);
}

void tk_status_parts(const char *const *parts, int n, const char *right)
{
    char s[512];
    int room = tk_cols - 2, rw, keep, i, len;
    if (!right)
        right = "";
    rw = (int)strlen(right);
    if (rw)
        room = tk_cols - 1 - rw - 2;   /* as tk_status leaves for the left text */
    for (keep = n; keep > 1; keep--) {  /* the last dropped until the rest fit */
        int shown = 0;
        for (i = 0, len = 0; i < keep; i++)
            if (parts[i] && parts[i][0])
                len += (int)strlen(parts[i]) + (shown++ ? 2 : 0);
        if (len <= room)
            break;
    }
    s[0] = 0;
    for (i = 0; i < keep; i++)          /* an empty or NULL part is passed over */
        if (parts[i] && parts[i][0])
            snprintf(s + strlen(s), sizeof s - strlen(s), "%s%s", s[0] ? "  " : "", parts[i]);
    tk_status(s, right);
}

/* Where each item of the key row was drawn, and its key, for the mouse. */
#define MAXKEYS 24
static int key_from[MAXKEYS], key_to[MAXKEYS], key_of[MAXKEYS], nkeys_drawn;

/* " F1 Help ": the key in the key colour, the rest in the row's. Items
 * that don't fit are left out, whole. */
static void key_row(void)
{
    const TK_KeyItem *it = tk_app ? tk_app->keys : NULL;
    int r = TK_ROW_KEYS, c = 0;
    tk_fill(r, 0, 1, tk_cols, ' ', tk_attr[TK_A_STATUS]);
    nkeys_drawn = 0;
    for (; it && it->text; it++) {
        int n = (int)strlen(it->text), k = 0, w = n + 2;
        if (it->shown && !it->shown())
            continue;
        if (c + w > tk_cols || nkeys_drawn == MAXKEYS)
            break;
        while (k < n && it->text[k] != ' ')
            k++;
        tk_text(r, c + 1, it->text, tk_attr[TK_A_STATUSKEY], k);
        tk_text(r, c + 1 + k, it->text + k, tk_attr[TK_A_STATUS], n - k);
        key_from[nkeys_drawn] = c;
        key_to[nkeys_drawn] = c + w;
        key_of[nkeys_drawn++] = it->key;
        c += w;
    }
}

/* ---- the main loop ------------------------------------------------------------------------ */

void tk_paint(void)
{
    tk_boxed = 0;
    tk_menu_bar();
    tk_fill(TK_DESK_TOP, 0, TK_DESK_ROWS, tk_cols, ' ', tk_attr[TK_A_TEXT]);
    tk_fill(TK_ROW_STATUS, 0, 1, tk_cols, ' ', tk_attr[TK_A_STATUS]);
    if (tk_app && tk_app->draw)
        tk_app->draw();
    key_row();
}

/* A press on the key row is that item's key: a single press only, as in
 * the menus and dialogs. The first press of a double one may have closed
 * a menu; the second is not meant as a key. */
int tk_key(void)
{
    int k = tk_plat_key(), i;
    if (k == TK_MOUSE && tk_mouse.event == TK_PRESS && tk_mouse.row == TK_ROW_KEYS)
        for (i = 0; i < nkeys_drawn; i++)
            if (tk_mouse.col >= key_from[i] && tk_mouse.col < key_to[i])
                return key_of[i];
    return k;
}

int tk_pending(void)
{
    return tk_plat_pending();
}

int tk_peek(void)
{
    return tk_plat_peek();
}

/* An F key, or a key with Ctrl or Alt: a menu item's key of this kind is
 * looked for before the program's key function. */
static int accelerator(int k)
{
    int base = TK_KBASE(k);
    return (k & (TK_CTRL | TK_ALT)) || (base >= TK_F1 && base <= TK_F12);
}

static int to_dos;                     /* the last exit item chosen was "Exit to DOS" */
static int said;                       /* tk_exit_code wrote its line at the DOS prompt */

/* A command to the program. If the program is still running after it (an
 * exit it declined: "Save changes?", Cancel), the Exit to DOS chosen is
 * forgotten, so a later tk_quit ends as Alt+X would. */
static void give_command(int cmd)
{
    if (!tk_app || !tk_app->command)
        return;
    tk_app->command(cmd);
    if (running)
        to_dos = 0;
}

/* A shown item whose key is k: its command given to the program. Only
 * the menus' tables are looked in, never a build hook, so a key costs no
 * menu made (TK.H, TK_Menu). */
static int item_key(int k)
{
    const TK_Menu *m;
    int i;
    for (m = tk_app ? tk_app->menus : NULL; m && m->title; m++)
        for (i = 0; m->items && m->items[i].cmd != -1; i++) {
            const TK_Item *it = &m->items[i];
            if (it->label && it->key && it->key == k && (!it->shown || it->shown(it->cmd))) {
                give_command(tk_item_cmd(it->cmd));
                return 1;
            }
        }
    return 0;
}

/* The menus first (F10, Alt+F ...), then the items' accelerators, then
 * the program, then the items' other keys (TK.H says why). */
int tk_handle(int k)
{
    int cmd = tk_menu_key(k);
    if (cmd >= 0) {
        if (cmd > 0)
            give_command(cmd);
        return 1;
    }
    if (k != TK_MOUSE && accelerator(k) && item_key(k))
        return 1;
    if (tk_app && tk_app->key && tk_app->key(k))
        return 1;
    return k != TK_MOUSE && !accelerator(k) && item_key(k);
}

/* Draw, then a key, until tk_quit. The screen is drawn only when no key is
 * waiting, so keys that come faster than the screen can be drawn are all
 * taken first, and a key held down never runs on after it is let go. */
int tk_run(void)
{
    running = 1;
    to_dos = said = 0;
    tk_paint();
    tk_show(0, 0, 0);
    while (tk_running()) {
        tk_handle(tk_key());
        if (tk_running() && !tk_pending()) {
            tk_paint();
            tk_show(0, 0, 0);
        }
    }
    return 0;
}

void tk_quit(void)
{
    running = 0;
}

/* ---- two ways out (TK.H) -------------------------------------------------------------------- */

int tk_host_back(void)
{
    const char *s = getenv("DOSDEV_BACK");
    return s && s[0] == '1' && !s[1];
}

int tk_exit_back_shown(int cmd)
{
    (void)cmd;
    return tk_host_back();
}

int tk_exit_plain_shown(int cmd)
{
    (void)cmd;
    return !tk_host_back();
}

/* An item's command, as the program sees it: the TK_EXIT_DOS bit noted
 * and taken off. */
int tk_item_cmd(int cmd)
{
    if (cmd <= 0)
        return cmd;
    to_dos = (cmd & TK_EXIT_DOS) != 0;
    return cmd & ~TK_EXIT_DOS;
}

int tk_exit_code(void)
{
    if (!tk_host_back())
        return 0;
    if (!to_dos)
        return 100;
    if (!said) {                       /* DOSDev's menu started it, and the user chose the prompt */
        said = 1;
        tk_plat_say("This is a DOS prompt: type EXIT to go back to DOSDev.");
    }
    return 0;
}

int tk_running(void)
{
    return running;
}

/* ---- screen sizes, and other programs ------------------------------------------------------ */

int tk_sizes(TK_Size *out, int max)
{
    return tk_plat_sizes(out, max);
}

/* Failed or not, the cells follow the size the screen has now: a change
 * that fails leaves DOS's own size (DE 0.8's review found the cells left
 * at the old size). */
int tk_set_size(int cols, int rows)
{
    TK_Size v[TK_MAX_SIZES];
    int n = tk_sizes(v, TK_MAX_SIZES), i, r;
    for (i = 0; i < n && !(v[i].cols == cols && v[i].rows == rows); i++)
        ;
    if (i == n && (cols || rows))
        return -1;                     /* not offered: nothing changes, not even the pointer */
    r = tk_plat_set_size(cols, rows);
    tk_screen_again();
    return r == 0 && (tk_rows == rows || !rows) && (tk_cols == cols || !cols) ? 0 : -1;
}

/* "COLSxROWS" (or X), digits only, nothing before or after. */
int tk_size_default(int *cols, int *rows)
{
    const char *s = getenv("DOSDEV_SCREEN");
    TK_Size v[TK_MAX_SIZES];
    long c = 0, r = 0;
    int n, i, digits;
    if (!s)
        return -1;
    for (digits = 0; *s >= '0' && *s <= '9' && digits < 4; s++, digits++)
        c = c * 10 + (*s - '0');
    if (!digits || (*s != 'x' && *s != 'X'))
        return -1;
    s++;
    for (digits = 0; *s >= '0' && *s <= '9' && digits < 4; s++, digits++)
        r = r * 10 + (*s - '0');
    if (!digits || *s)
        return -1;
    for (n = tk_sizes(v, TK_MAX_SIZES), i = 0; i < n; i++)
        if (v[i].cols == c && v[i].rows == r) {
            *cols = (int)c;
            *rows = (int)r;
            return 0;
        }
    return -1;
}

void tk_screen_give(void)
{
    if (!taken || tk_given)
        return;
    tk_plat_shapes_done();
    tk_plat_give();
    tk_given = 1;
}

void tk_screen_take(void)
{
    if (!taken || !tk_given)
        return;
    tk_plat_take();
    tk_given = 0;
    tk_screen_again();
    tk_paint();
    tk_show(0, 0, 0);
}

/* ---- the progress line ---------------------------------------------------------------------- */
/* The program beneath is drawn again only when a box or a menu was
 * drawn over it since it last was (a question of the job's, or this
 * line's own), so a long job costs a status row a step, and no answered
 * question stays on the screen inviting a second key. Keys pressed
 * meanwhile are let go, but for Esc, which asks. */
int tk_progress(const char *text, const char *ask)
{
    if (tk_boxed)
        tk_paint();
    tk_status(text, "Esc stops");
    tk_show(0, 0, 0);
    while (tk_pending())
        if (tk_key() == TK_ESC) {
            if (!ask)
                return 1;
            return tk_ask("Stop", ask, "~S~top|~G~o on", 0) != 1;
        }
    return 0;
}

/* PROGRAM /CHECK FILE (or -check, in any capitals): the screen taken and
 * given back, no key waited for, and "NAME ok" written in FILE. */
int tk_check(int argc, char **argv, const char *name_and_version)
{
    const char *a;
    FILE *f;
    if (argc < 2 || !argv[1] || (argv[1][0] != '/' && argv[1][0] != '-'))
        return -1;
    a = argv[1] + 1;
    if (!tk_eq_nocase(a, "check"))
        return -1;
    if (argc != 3) {
        fprintf(stderr, "%s: /CHECK needs the name of a file to write.\n", name_and_version);
        return 1;
    }
    if (tk_init(NULL)) {
        fprintf(stderr, "%s needs a text screen of at least 80 columns and 25 rows.\n", name_and_version);
        return 1;
    }
    tk_done();
    f = tk_plat_fopen(argv[2], "wb");  /* "\n" only, whatever the platform */
    if (!f || fprintf(f, "%s ok\n", name_and_version) < 0 || fclose(f)) {
        fprintf(stderr, "%s: can't write %s\n", name_and_version, argv[2]);
        return 1;
    }
    return 0;
}

void tk_keys_drop(void)
{
    while (tk_plat_pending())
        tk_plat_key();
}

long tk_ms(void)
{
    return tk_plat_ms();
}

int tk_lines(int lines)
{
    tk_set_size(tk_cols, lines);
    return tk_rows;
}

int tk_pick_size(void)
{
    TK_Size v[TK_MAX_SIZES + 1];
    char names[TK_MAX_SIZES + 1][64], msg[120];
    const char *items[TK_MAX_SIZES + 1];
    int n = tk_sizes(v + 1, TK_MAX_SIZES) + 1, i, now = 1, k, dc, dr;
    /* first, the default: DOSDev's size, or DOS's own (0 x 0) */
    v[0].cols = v[0].rows = 0;
    if (!tk_size_default(&dc, &dr)) {
        v[0].cols = dc;
        v[0].rows = dr;
        snprintf(names[0], sizeof names[0], "  DOSDev's setting (%d x %d)", dc, dr);
    } else
        snprintf(names[0], sizeof names[0], tk_in_dosdev() ? "  DOSDev's setting (DOS's own size)" : "  No size of its own (DOS's)");
    items[0] = names[0];
    for (i = 1; i < n; i++) {
        int here = v[i].rows == tk_rows && v[i].cols == tk_cols;
        if (here)
            now = i;
        snprintf(names[i], sizeof names[i], "%s %3d x %-2d  %s", here ? "\x10" : " ", v[i].cols, v[i].rows, v[i].how);
        items[i] = names[i];
    }
    k = tk_pick("Screen size", items, n, now, -1, -1);
    if (k < 0)
        return -1;
    if (k == 0) {
        if (tk_set_size(v[0].cols, v[0].rows)) {
            if (v[0].cols)
                snprintf(msg, sizeof msg, "This display could not change to DOSDev's setting, %d x %d. The screen is %d x %d.",
                         v[0].cols, v[0].rows, tk_cols, tk_rows);
            else
                snprintf(msg, sizeof msg, "This display could not go back to DOS's own size. The screen is %d x %d.",
                         tk_cols, tk_rows);
            tk_message("Screen size", msg);
            return -1;
        }
        return TK_SIZE_DEFAULT;
    }
    if (k == now)
        return 0;
    if (tk_set_size(v[k].cols, v[k].rows)) {
        snprintf(msg, sizeof msg, "This display could not change to %d x %d. The screen is %d x %d.", v[k].cols, v[k].rows,
                 tk_cols, tk_rows);
        tk_message("Screen size", msg);
        return -1;
    }
    return 0;
}

/* The display's own shapes for the program; TKDOS.C gives it the rest of
 * DOS's screen, and takes TK's back after. The program may have left
 * another size, and the display's shapes: tk_screen_again. */
int tk_exec(const char *cmd, int flags)
{
    static char none[] = "DOSDEV_BACK=", back[48];
    const char *b = getenv("DOSDEV_BACK");
    char was[32];
    int st, had = b != NULL && strlen(b) < sizeof was;
    if (strlen(cmd) > TK_CMD_MAX)
        return -1;
    /* DOSDev's menu started this program, not the one it runs now: that
     * one must show the one Exit, so DOSDEV_BACK is empty while it runs,
     * and as it was after (putenv keeps the strings: they are static). */
    if (had) {
        strcpy(was, b);                /* (b may be in back itself, from the last time) */
        snprintf(back, sizeof back, "DOSDEV_BACK=%s", was);
        putenv(none);
    }
    tk_plat_shapes_done();
    st = tk_plat_run(cmd, flags);
    if (had)
        putenv(back);
    tk_screen_again();
    return st;
}
