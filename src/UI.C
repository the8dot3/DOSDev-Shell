/* DS - the menu bar, the status and key rows, and dialogs. A dialog runs
 * its own little loop until it has an answer, drawing DS beneath it.
 *
 * This file began as DE's DIALOG.C (the DOSDev Editor's); see SHARED.md. */
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "DS.H"

/* ---- the menu bar ---------------------------------------------------------------- */
/* The menus open from Task 5 on; for now the bar is only drawn. The first
 * is the system menu, shown as its mark. */

static const char *const bar_names[] = { "\xF0", "~F~ile", "~E~dit", "~G~o", "~V~iew", "~H~elp" };
#define NMENUS ((int)(sizeof bar_names / sizeof bar_names[0]))

void ui_bar(void)
{
    int i, c = 0;
    fill(ROW_BAR, 0, 1, SC, ' ', attr[A_MENU]);
    for (i = 0; i < NMENUS; i++) {
        hot(ROW_BAR, c + 1, bar_names[i], attr[A_MENU], attr[A_MENUHOT]);
        c += hotlen(bar_names[i]) + 2;
    }
}

/* ---- the status row and the key row ----------------------------------------------- */

/* The left text from column 1, the right text ending a column from the
 * edge; the left one is cut so as never to cover the right one, and when
 * the right one fills the row the left one isn't drawn at all. */
void ui_status(const char *left, const char *right)
{
    int r = ROW_STATUS, rw = (int)strlen(right), rc = SC - 1 - rw, lw;
    fill(r, 0, 1, SC, ' ', attr[A_STATUS]);
    if (rc < 1) {
        rc = 1;
        rw = SC - 2;
    }
    text(r, rc, right, attr[A_STATUS], rw);
    lw = rw ? rc - 2 : SC - 2;         /* a space between the two */
    if (lw > 0)
        text(r, 1, left, attr[A_STATUS], lw);
}

void ui_keys(const char *spec)
{
    int r = ROW_KEYS, c = 0;
    const char *s = spec;
    fill(r, 0, 1, SC, ' ', attr[A_STATUS]);
    while (*s) {
        const char *end = strchr(s, '|');
        int n = end ? (int)(end - s) : (int)strlen(s);
        int k = 0, w = n + 2;
        while (k < n && s[k] != ' ')
            k++;
        if (c + w > SC)
            break;
        /* " F1 Help ": the key in the key colour, the rest in the row's */
        put(r, c, ' ', attr[A_STATUS]);
        text(r, c + 1, s, attr[A_STATUSKEY], k);
        text(r, c + 1 + k, s + k, attr[A_STATUS], n - k);
        put(r, c + 1 + n, ' ', attr[A_STATUS]);
        c += w;
        s += end ? n + 1 : n;
    }
}

/* ---- dialog parts ---------------------------------------------------------------- */

static void frame(int r, int c, int h, int w, const char *title)
{
    char t[80];
    box(r, c, h, w, attr[A_DIALOGFRAME], 1);
    fill(r + 1, c + 1, h - 2, w - 2, ' ', attr[A_DIALOG]);
    snprintf(t, sizeof t, " %.60s ", title);
    text(r, c + (w - (int)strlen(t)) / 2, t, attr[A_DIALOGFRAME], -1);
    shadow(r, c, h, w);
}

/* A button; returns its width. */
static int button(int r, int c, const char *label, int focus)
{
    char t[40];
    snprintf(t, sizeof t, " %.30s ", label);
    hot(r, c, t, attr[focus ? A_BUTTONSEL : A_BUTTON], attr[focus ? A_BUTTONSEL : A_BUTTON]);
    return hotlen(t);
}

/* Words wrapped into lines of at most w characters; '\n' starts a line. */
static int wrap(const char *s, int w, char lines[][72], int max)
{
    int n = 0;
    while (*s && n < max) {
        int len = 0, last = -1;
        while (s[len] && s[len] != '\n' && len < w) {
            if (s[len] == ' ')
                last = len;
            len++;
        }
        if (s[len] && s[len] != '\n' && last > 0)
            len = last;
        memcpy(lines[n], s, len);
        lines[n][len] = 0;
        n++;
        s += len;
        if (*s == ' ' || *s == '\n')
            s++;
    }
    return n;
}

/* ---- a message and buttons -------------------------------------------------------- */

/* A text in a box with buttons (~X~ marks a button's hot key), until one
 * is chosen: returns its number, or -1 for Esc. Left, Right and Tab move
 * between them; Enter takes the one lit. */
static int box_run(const char *title, const char *msgtext, const char *const *buttons, int nb)
{
    char lines[12][72];
    int n = wrap(msgtext, 52, lines, 12), w = 34, h, r, c, i, sel = 0, k, bw = 0, bx[8];
    if (nb > 8)
        nb = 8;
    for (i = 0; i < n; i++)
        if ((int)strlen(lines[i]) + 6 > w)
            w = (int)strlen(lines[i]) + 6;
    for (i = 0; i < nb; i++)            /* each " label " in its own spaces, 2 between */
        bw += hotlen(buttons[i]) + 4 + (i ? 2 : 0);
    if (bw + 4 > w)
        w = bw + 4;
    h = n + 6;
    r = (SR - h) / 2;
    c = (SC - w) / 2;
    for (;;) {
        int x = c + (w - bw) / 2;
        ds_paint();
        frame(r, c, h, w, title);
        for (i = 0; i < n; i++)
            text(r + 2 + i, c + 3, lines[i], attr[A_DIALOG], w - 6);
        for (i = 0; i < nb; i++) {
            char t[40];
            snprintf(t, sizeof t, " %.30s ", buttons[i]);
            bx[i] = x;
            x += button(r + h - 3, x, t, i == sel) + 2;
        }
        show(0, 0, 0);
        k = plat_key();
        if (k == DK_ENTER)
            return sel;
        if (k == DK_ESC)
            return -1;
        if (k == DK_LEFT || k == (KM_SHIFT | DK_TAB))
            sel = (sel + nb - 1) % nb;
        else if (k == DK_RIGHT || k == DK_TAB)
            sel = (sel + 1) % nb;
        else if (k == DK_MOUSE) {
            if (mouse.event == M_PRESS && mouse.row == r + h - 3)
                for (i = 0; i < nb; i++)
                    if (mouse.col >= bx[i] && mouse.col < bx[i] + hotlen(buttons[i]) + 4)
                        return i;
        } else {
            int ch = KBASE(k) < 256 ? toupper(KBASE(k)) : 0;
            for (i = 0; i < nb; i++)
                if (hotkey(buttons[i]) && hotkey(buttons[i]) == ch)
                    return i;
        }
    }
}

int ui_message(const char *title, const char *msgtext)
{
    static const char *const ok[] = { "   OK   " };
    return box_run(title, msgtext, ok, 1);
}

int ui_ask(const char *title, const char *msgtext, const char *buttons)
{
    char names[8][32];
    const char *v[8];
    const char *s = buttons;
    int n = 0;
    while (*s && n < 8) {
        const char *end = strchr(s, '|');
        int len = end ? (int)(end - s) : (int)strlen(s);
        snprintf(names[n], sizeof names[n], "%.*s", len < 31 ? len : 31, s);
        v[n] = names[n];
        n++;
        s += end ? len + 1 : len;
    }
    return n ? box_run(title, msgtext, v, n) : -1;
}

/* ---- a short list ---------------------------------------------------------------- */

int ui_list(const char *title, const char *const *items, int n, int sel, int r, int c)
{
    int w = (int)strlen(title) + 6, h, rows, top = 0, i, k;
    if (n <= 0)
        return -1;
    for (i = 0; i < n; i++)
        if ((int)strlen(items[i]) + 4 > w)
            w = (int)strlen(items[i]) + 4;
    if (w > SC - 4)
        w = SC - 4;
    rows = n < DESK_ROWS - 3 ? n : DESK_ROWS - 3;
    h = rows + 2;
    if (r + h + 1 > ROW_STATUS)
        r = ROW_STATUS - h - 1;
    if (r < DESK_TOP)
        r = DESK_TOP;
    if (c + w + 2 > SC)
        c = SC - w - 2;
    if (c < 0)
        c = 0;
    if (sel < 0 || sel >= n)
        sel = 0;
    for (;;) {
        if (sel < top)
            top = sel;
        if (sel >= top + rows)
            top = sel - rows + 1;
        ds_paint();
        frame(r, c, h, w, title);
        for (i = 0; i < rows; i++) {
            int a = attr[top + i == sel ? A_LISTSEL : A_DIALOG];
            fill(r + 1 + i, c + 1, 1, w - 2, ' ', a);
            text(r + 1 + i, c + 2, items[top + i], a, w - 4);
        }
        show(0, 0, 0);
        k = plat_key();
        if (k == DK_ENTER)
            return sel;
        if (k == DK_ESC)
            return -1;
        if (k == DK_UP && sel > 0)
            sel--;
        else if (k == DK_DOWN && sel < n - 1)
            sel++;
        else if (k == DK_HOME || k == DK_PGUP)
            sel = 0;
        else if (k == DK_END || k == DK_PGDN)
            sel = n - 1;
        else if (k > ' ' && k < 256) {
            for (i = 0; i < n; i++)
                if (toupper((unsigned char)items[i][0]) == toupper(k))
                    return i;
        }
    }
}
