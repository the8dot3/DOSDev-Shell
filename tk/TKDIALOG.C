/* Part of TK, the DOSDev Toolkit. zlib licence: see LICENSE. */
/* TK - dialogs: a message, a question with buttons, a line to type, a
 * short list, a manual, and the parts they are made of (a frame, a
 * button, a field), and a list in a window.
 *
 * Each dialog runs its own small loop until it has an answer:
 *
 *     for (;;) {
 *         tk_paint();            the program, as the main loop draws it
 *         draw the box over it;
 *         tk_show(...);
 *         k = tk_plat_key();     wait
 *         act on k: return an answer, or go round again
 *     }
 *
 * They act on a single press of the mouse button (TK_PRESS) and do
 * nothing with a double press (TK_DOUBLE). The first press of a double
 * one has already answered a box; the second is not meant as an answer
 * to the next box, which may ask something else.
 *
 * This file began as the dialogs and the manual of DS's UI.C (DE's
 * DIALOG.C and HELP.C before it); see SHARED.md. */
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "TK.H"

/* ---- the parts -------------------------------------------------------------------- */

/* The title, in the top edge: cut, ending with "...", if it is longer
 * than w - 4. */
void tk_frame(int r, int c, int h, int w, const char *title)
{
    char t[200];
    int max = w - 4 < (int)sizeof t - 3 ? w - 4 : (int)sizeof t - 3;
    tk_box(r, c, h, w, tk_attr[TK_A_DIALOGFRAME], 1);
    tk_boxed = 1;                      /* a box over the program, until it next draws */
    tk_fill(r + 1, c + 1, h - 2, w - 2, ' ', tk_attr[TK_A_DIALOG]);
    if (max < 4)
        t[0] = 0;
    else if ((int)strlen(title) > max)
        snprintf(t, sizeof t, " %.*s... ", max - 3, title);
    else
        snprintf(t, sizeof t, " %s ", title);
    tk_text(r, c + (w - (int)strlen(t)) / 2, t, tk_attr[TK_A_DIALOGFRAME], -1);
    tk_shadow(r, c, h, w);
}

/* The lit button (focus), the one Enter takes, has a mark at each end,
 * \x10 label \x11, in its own colour; the others are in the list's
 * colours, on another background. (DE drew both on green, which made
 * them hard to tell apart.) */
int tk_button(int r, int c, const char *label, int focus)
{
    char t[40];
    int a = tk_attr[focus ? TK_A_BUTTONSEL : TK_A_LIST], n;
    snprintf(t, sizeof t, " %.30s ", label);
    n = tk_hot(r, c, t, a, a);
    if (focus && n > 2) {
        tk_put(r, c, 0x10, a);
        tk_put(r, c + n - 1, 0x11, a);
    }
    return n;
}

#define MSG_LINES 52                   /* the most lines a message keeps: 60 rows less 8 */
/* Words wrapped into lines of at most w characters; '\n' starts a line.
 * Returns how many lines. If the text needs more than max, the last line
 * ends with "...". */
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
    if (*s && n == max) {              /* more than fits: say so */
        char *last = lines[n - 1];
        if ((int)strlen(last) > w - 3)
            last[w - 3] = 0;
        strcat(last, "...");
    }
    return n;
}

/* ---- a field: a line to type ------------------------------------------------------------ */
/* What is shown first is lit, and the first character typed (or Backspace,
 * or Del) replaces all of it; after a key that moves, typing edits it.
 * edited says which: 0 until a key has been used. */

int tk_field_draw(TK_Field *f, int r, int c, int w)
{
    int len = (int)strlen(f->buf), i;
    if (!f->edited)
        f->pos = len;
    if (f->pos > len)
        f->pos = len;
    if (f->pos < f->off)
        f->off = f->pos;
    if (f->pos >= f->off + w)
        f->off = f->pos - w + 1;
    f->r = r;
    f->c = c;
    f->w = w;
    tk_fill(r, c, 1, w, ' ', tk_attr[TK_A_INPUT]);
    for (i = 0; i < w && f->off + i < len; i++)
        tk_put(r, c + i, tk_safe((unsigned char)f->buf[f->off + i]), tk_attr[!f->edited ? TK_A_SELECT : TK_A_INPUT]);
    return c + f->pos - f->off;
}

int tk_field_key(TK_Field *f, int k)
{
    int len = (int)strlen(f->buf), fresh = !f->edited;
    if (fresh)
        f->pos = len;
    if (k == TK_MOUSE) {
        if (tk_mouse.event != TK_PRESS || tk_mouse.row != f->r || tk_mouse.col < f->c || tk_mouse.col >= f->c + f->w)
            return 0;
        f->pos = f->off + tk_mouse.col - f->c;
        if (f->pos > len)
            f->pos = len;
        f->edited = 1;
        return 1;
    }
    switch (k) {
    case TK_LEFT: if (f->pos > 0) f->pos--; break;
    case TK_RIGHT: if (f->pos < len) f->pos++; break;
    case TK_HOME: f->pos = 0; break;
    case TK_END: f->pos = len; break;
    case TK_BACKSPACE:
        if (fresh) {
            f->buf[0] = 0;
            f->pos = 0;
        } else if (f->pos > 0) {
            memmove(f->buf + f->pos - 1, f->buf + f->pos, len - f->pos + 1);
            f->pos--;
        }
        break;
    case TK_DEL:
        if (fresh) {
            f->buf[0] = 0;
            f->pos = 0;
        } else if (f->pos < len)
            memmove(f->buf + f->pos, f->buf + f->pos + 1, len - f->pos);
        break;
    default:
        if (k < 32 || k > 255)
            return 0;
        if (fresh) {
            f->buf[0] = 0;
            f->pos = len = 0;
        }
        if (len < f->max - 1) {
            memmove(f->buf + f->pos + 1, f->buf + f->pos, len - f->pos + 1);
            f->buf[f->pos++] = (char)k;
        }
        break;
    }
    f->edited = 1;
    return 1;
}

/* ---- a message and buttons ------------------------------------------------------------- */

/* A text in a box with buttons (~X~ marks a button's hot key), until one
 * is chosen: returns its number, or -1 for Esc. Left, Right and Tab move
 * between them; Enter takes the one lit, button def at first. The text is
 * wrapped at 52 columns on 80, wider on a wider screen (tk_cols - 28, at
 * most 70), and keeps up to tk_rows - 9 lines (16 on 25 rows). */
static int box_run(const char *title, const char *msg, const char *const *buttons, int nb, int def)
{
    static char lines[MSG_LINES][72];
    int tw = tk_cols - 28 < 52 ? 52 : tk_cols - 28 > 70 ? 70 : tk_cols - 28;
    int maxl = tk_rows - 9 < 12 ? 12 : tk_rows - 9 > MSG_LINES ? MSG_LINES : tk_rows - 9;
    int n = wrap(msg, tw, lines, maxl), w = 34, h, r, c, i, sel, k, bw = 0, bx[8], brow[8], nrows = 1, rw[8], rowx;
    if (nb > 8)
        nb = 8;
    sel = def >= 0 && def < nb ? def : 0;
    for (i = 0; i < n; i++)
        if ((int)strlen(lines[i]) + 6 > w)
            w = (int)strlen(lines[i]) + 6;
    for (i = 0; i < nb; i++)           /* each " label " in its own spaces, 2 between */
        bw += tk_hotlen(buttons[i]) + 4 + (i ? 2 : 0);
    if (bw + 4 > w)
        w = bw + 4;
    if ((int)strlen(title) + 6 > w)    /* the title, up to the screen's width less 4 */
        w = (int)strlen(title) + 6;
    if (w > tk_cols - 4)
        w = tk_cols - 4;
    /* The buttons in rows that fit inside the box (w - 4): rw[] holds each
     * row's width, brow[] each button's row. */
    rw[0] = 0;
    for (i = 0; i < nb; i++) {
        int bi = tk_hotlen(buttons[i]) + 4;
        if (rw[nrows - 1] && rw[nrows - 1] + 2 + bi > w - 4) {
            nrows++;
            rw[nrows - 1] = 0;
        }
        rw[nrows - 1] += (rw[nrows - 1] ? 2 : 0) + bi;
        brow[i] = nrows - 1;
    }
    h = n + 5 + nrows;
    r = (tk_rows - h) / 2;
    c = (tk_cols - w) / 2;
    for (;;) {
        tk_paint();
        tk_frame(r, c, h, w, title);
        for (i = 0; i < n; i++)
            tk_text(r + 2 + i, c + 3, lines[i], tk_attr[TK_A_DIALOG], w - 6);
        for (i = 0, rowx = -1; i < nb; i++) {
            char t[40];
            if (i == 0 || brow[i] != brow[i - 1])
                rowx = c + (w - rw[brow[i]]) / 2;
            snprintf(t, sizeof t, " %.30s ", buttons[i]);
            bx[i] = rowx;
            rowx += tk_button(r + n + 3 + brow[i], rowx, t, i == sel) + 2;
        }
        tk_show(0, 0, 0);
        k = tk_plat_key();
        if (k == TK_ENTER)
            return sel;
        if (k == TK_ESC)
            return -1;
        if (k == TK_LEFT || k == (TK_SHIFT | TK_TAB))
            sel = (sel + nb - 1) % nb;
        else if (k == TK_RIGHT || k == TK_TAB)
            sel = (sel + 1) % nb;
        else if (k == TK_HOME || k == TK_END)  /* as in a list or a menu */
            sel = k == TK_HOME ? 0 : nb - 1;
        else if (k == TK_MOUSE) {
            if (tk_mouse.event == TK_PRESS)
                for (i = 0; i < nb; i++)
                    if (tk_mouse.row == r + n + 3 + brow[i] && tk_mouse.col >= bx[i]
                        && tk_mouse.col < bx[i] + tk_hotlen(buttons[i]) + 4)
                        return i;
        } else {
            int ch = TK_KBASE(k) < 256 && !(k & TK_MODS) ? toupper(TK_KBASE(k)) : 0;
            for (i = 0; i < nb; i++)
                if (ch && tk_hotkey(buttons[i]) == ch)
                    return i;
        }
    }
}

int tk_message(const char *title, const char *text)
{
    static const char *const ok[] = { "   OK   " };
    return box_run(title, text, ok, 1, 0);
}

int tk_ask(const char *title, const char *text, const char *buttons, int def)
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
    return n ? box_run(title, text, v, n, def) : -1;
}

/* ---- a line of text to type -------------------------------------------------------------- */

int tk_input(const char *title, const char *label, char *buf, int max)
{
    int w = tk_cols - 16 > 64 ? 64 : tk_cols - 16, h = 8, r = (tk_rows - h) / 2, c = (tk_cols - w) / 2, k, x;
    int okx = c + w / 2 - 11, cax = c + w / 2 + 1;
    TK_Field f;
    if (max < 1)
        return -1;
    memset(&f, 0, sizeof f);
    f.buf = buf;
    f.max = max;
    if ((int)strlen(buf) > max - 1)
        buf[max - 1] = 0;
    for (;;) {
        tk_paint();
        tk_frame(r, c, h, w, title);
        tk_text(r + 2, c + 3, label, tk_attr[TK_A_DIALOG], w - 6);
        x = tk_field_draw(&f, r + 3, c + 3, w - 6);
        tk_button(r + 5, okx, "    OK    ", 1);
        tk_button(r + 5, cax, "  Cancel  ", 0);
        tk_show(r + 3, x, 1);
        k = tk_plat_key();
        if (k == TK_ENTER)
            return 0;
        if (k == TK_ESC)
            return -1;
        if (k == TK_MOUSE && tk_mouse.event == TK_PRESS && tk_mouse.row == r + 5) {
            if (tk_mouse.col >= okx && tk_mouse.col < okx + 12)
                return 0;
            if (tk_mouse.col >= cax && tk_mouse.col < cax + 12)
                return -1;
        }
        tk_field_key(&f, k);
    }
}

/* ---- a short list ------------------------------------------------------------------------- */

int tk_pick(const char *title, const char *const *items, int n, int sel, int r, int c)
{
    int w = (int)strlen(title) + 6, h, rows, top = 0, i, k;
    if (n <= 0)
        return -1;
    for (i = 0; i < n; i++)
        if ((int)strlen(items[i]) + 4 > w)
            w = (int)strlen(items[i]) + 4;
    if (w > tk_cols - 4)
        w = tk_cols - 4;
    rows = n < TK_DESK_ROWS - 3 ? n : TK_DESK_ROWS - 3;
    h = rows + 2;
    if (r < 0)
        r = (tk_rows - h) / 2;
    if (c < 0)
        c = (tk_cols - w) / 2;
    if (r + h + 1 > TK_ROW_STATUS)
        r = TK_ROW_STATUS - h - 1;
    if (r < TK_DESK_TOP)
        r = TK_DESK_TOP;
    if (c + w + 2 > tk_cols)
        c = tk_cols - w - 2;
    if (c < 0)
        c = 0;
    if (sel < 0 || sel >= n)
        sel = 0;
    for (;;) {
        if (sel < top)
            top = sel;
        if (sel >= top + rows)
            top = sel - rows + 1;
        tk_paint();
        tk_frame(r, c, h, w, title);
        for (i = 0; i < rows; i++) {
            int a = tk_attr[top + i == sel ? TK_A_LISTSEL : TK_A_DIALOG];
            tk_fill(r + 1 + i, c + 1, 1, w - 2, ' ', a);
            tk_text(r + 1 + i, c + 2, items[top + i], a, w - 4);
        }
        tk_show(0, 0, 0);
        k = tk_plat_key();
        if (k == TK_ENTER)
            return sel;
        if (k == TK_ESC)
            return -1;
        if (k == TK_UP && sel > 0)
            sel--;
        else if (k == TK_DOWN && sel < n - 1)
            sel++;
        else if (k == TK_HOME)
            sel = 0;
        else if (k == TK_END)
            sel = n - 1;
        else if (k == TK_PGUP || k == TK_PGDN) {   /* a page, as in a list */
            sel += (k == TK_PGUP ? -1 : 1) * (rows > 1 ? rows - 1 : 1);
            sel = sel < 0 ? 0 : sel > n - 1 ? n - 1 : sel;
        } else if (k == TK_MOUSE && tk_mouse.event == TK_WHEEL) {
            sel += 3 * tk_mouse.wheel;     /* the wheel: the selection three items on */
            sel = sel < 0 ? 0 : sel > n - 1 ? n - 1 : sel;
        } else if (k == TK_MOUSE && tk_mouse.event == TK_PRESS) {
            int at = tk_mouse.row - r - 1;
            if (at >= 0 && at < rows && tk_mouse.col > c && tk_mouse.col < c + w - 1)
                return top + at;
            if (tk_mouse.row < r || tk_mouse.row >= r + h || tk_mouse.col < c || tk_mouse.col >= c + w)
                return -1;
        } else if (k > ' ' && k < 256) {
            for (i = 0; i < n; i++)
                if (toupper((unsigned char)items[i][0]) == toupper(k))
                    return i;
        }
    }
}

/* ---- a manual ------------------------------------------------------------------------------ */
/* DE's and DS's manual viewer, for any array of lines: a line underlined
 * with dashes starts a topic. The contents show the manual's first
 * paragraph, then the topics. */

#define MAXTOPICS 40

static int is_rule(const char *s, char ch)
{
    int n = 0;
    for (; *s; s++, n++)
        if (*s != ch)
            return 0;
    return n >= 3;
}

/* The manual's window, over the program, with its keys on the frame's
 * bottom, above the status row. */
static void page(const char *title, const char *keys, int *r, int *c, int *w, int *h)
{
    char t[80];
    *w = tk_cols - 4 > 76 ? 76 : tk_cols - 4;
    *h = TK_DESK_ROWS - 1;
    *r = TK_DESK_TOP;
    *c = (tk_cols - *w) / 2;
    tk_paint();
    tk_box(*r, *c, *h, *w, tk_attr[TK_A_HELPHEAD], 1);
    tk_boxed = 1;
    tk_fill(*r + 1, *c + 1, *h - 2, *w - 2, ' ', tk_attr[TK_A_HELP]);
    snprintf(t, sizeof t, " %.70s ", title);
    tk_text(*r, *c + (*w - (int)strlen(t)) / 2, t, tk_attr[TK_A_HELPHEAD], *w - 4);
    tk_hot(*r + *h - 1, *c + 2, keys, tk_attr[TK_A_HELPHEAD], tk_attr[TK_A_HELPHEAD]);
    tk_shadow(*r, *c, *h, *w);
}

void tk_manual(const char *const *lines, const char *name)
{
    int topics[MAXTOPICS], ntopics = 0, nlines, intro, topic = -1, sel = 0, top = 0, k, i;
    for (i = 0; lines[i]; i++)
        if (lines[i + 1] && lines[i][0] && is_rule(lines[i + 1], '-') && ntopics < MAXTOPICS)
            topics[ntopics++] = i;
    nlines = i;
    if (!nlines)
        return;
    /* the first paragraph: after the title (and a line of = under it, and
     * blank lines), up to a blank line */
    for (intro = 1; intro < nlines && (!lines[intro][0] || is_rule(lines[intro], '=')); intro++)
        ;
    for (i = 0; name && i < ntopics; i++)
        if (!strcmp(lines[topics[i]], name))
            topic = sel = i;
    for (;;) {
        int r, c, w, h, lh;
        if (topic < 0) {
            int end = ntopics ? topics[0] : nlines, row;
            page(lines[0], " Enter Read   Esc Close ", &r, &c, &w, &h);
            row = r + 2;
            for (i = intro; i < end && lines[i][0] && row < r + h - 3 - ntopics; i++)
                tk_text(row++, c + 2, lines[i], tk_attr[TK_A_HELP], w - 4);
            row++;
            lh = r + h - 1 - row;
            if (lh < 1)
                lh = 1;
            if (sel < top) top = sel;
            if (sel >= top + lh) top = sel - lh + 1;
            for (i = 0; i < lh && top + i < ntopics; i++) {
                char t[80];
                int on = top + i == sel;
                snprintf(t, sizeof t, " %2d  %.60s ", top + i + 1, lines[topics[top + i]]);
                tk_fill(row + i, c + 2, 1, w - 4, ' ', tk_attr[TK_A_HELP]);
                tk_text(row + i, c + 4, t, tk_attr[on ? TK_A_LISTSEL : TK_A_HELPHEAD], w - 8);
            }
            tk_show(0, 0, 0);
            k = tk_plat_key();
            if (k == TK_ESC || k == TK_F1)
                return;
            if (k == TK_UP && sel > 0) sel--;
            else if (k == TK_DOWN && sel < ntopics - 1) sel++;
            else if (k == TK_HOME) sel = 0;
            else if (k == TK_END && ntopics) sel = ntopics - 1;
            else if ((k == TK_ENTER || k == TK_RIGHT) && ntopics)
                topic = sel;
            else if (k == TK_MOUSE && tk_mouse.event == TK_PRESS) {
                int at = tk_mouse.row - row;
                if (at >= 0 && at < lh && top + at < ntopics)
                    topic = sel = top + at;
                else if (tk_mouse.row < r || tk_mouse.row >= r + h)
                    return;
            } else if (k == TK_MOUSE && tk_mouse.event == TK_WHEEL && ntopics) {
                sel += tk_mouse.wheel;
                if (sel < 0) sel = 0;
                if (sel > ntopics - 1) sel = ntopics - 1;
            }
            if (topic >= 0)
                top = 0;
            continue;
        }
        /* a topic: its lines, without blank lines at its start or end */
        {
            int from = topics[topic] + 2, to = topic + 1 < ntopics ? topics[topic + 1] : nlines, n;
            char title[80];
            while (from < to && !lines[from][0])
                from++;
            while (to > from && !lines[to - 1][0])
                to--;
            n = to - from;
            snprintf(title, sizeof title, "%.50s  (%d of %d)", lines[topics[topic]], topic + 1, ntopics);
            page(title, " Esc Contents   \x1b \x1a Topics   PgUp PgDn ", &r, &c, &w, &h);
            lh = h - 3;
            if (top > n - lh) top = n - lh;
            if (top < 0) top = 0;
            for (i = 0; i < lh && top + i < n; i++)
                tk_text(r + 1 + i, c + 2, lines[from + top + i], tk_attr[TK_A_HELP], w - 4);
            tk_show(0, 0, 0);
            k = tk_plat_key();
            switch (k) {
            case TK_UP: top--; break;
            case TK_DOWN: top++; break;
            case TK_PGUP: top -= lh - 1; break;
            case TK_PGDN: case ' ': top += lh - 1; break;
            case TK_HOME: top = 0; break;
            case TK_END: top = n; break;
            case TK_LEFT: if (topic > 0) { topic--; top = 0; } break;
            case TK_RIGHT: if (topic < ntopics - 1) { topic++; top = 0; } break;
            case TK_ESC: case TK_BACKSPACE: case TK_F1:
                sel = topic;
                topic = -1;
                top = 0;
                break;
            case TK_MOUSE:
                if (tk_mouse.event == TK_WHEEL)
                    top += 3 * tk_mouse.wheel;
                else if (tk_mouse.event == TK_PRESS && (tk_mouse.row < r || tk_mouse.row >= r + h)) {
                    sel = topic;
                    topic = -1;
                    top = 0;
                }
                break;
            }
        }
    }
}

/* ---- a list in a window ---------------------------------------------------------------------- */

/* cur kept inside the list, and top so that cur is in view. */
static void list_fit(TK_List *l)
{
    int h = l->h > 0 ? l->h : 1;
    if (l->cur > l->n - 1) l->cur = l->n - 1;
    if (l->cur < 0) l->cur = 0;
    if (l->top > l->n - h) l->top = l->n - h;
    if (l->top < 0) l->top = 0;
    if (l->cur < l->top) l->top = l->cur;
    if (l->cur >= l->top + h) l->top = l->cur - h + 1;
}

void tk_list_draw(TK_List *l, int r, int c, int h, int w, const char *(*label)(int i, void *ctx), void *ctx,
                  int focus)
{
    int i;
    l->r = r;
    l->c = c;
    l->h = h;
    l->w = w;
    list_fit(l);
    for (i = 0; i < h; i++) {
        int at = l->top + i;
        int a = tk_attr[at == l->cur && at < l->n ? (focus ? TK_A_LISTSEL : TK_A_SELECT) : TK_A_TEXT];
        tk_fill(r + i, c, 1, w, ' ', a);
        if (at < l->n)
            tk_text(r + i, c + 1, label(at, ctx), a, w - 2);
    }
}

/* A double press opens a row only if the press before was the list's own,
 * on that row: the first press of a double one may have closed a dialog
 * above the list, and the second is not meant for it. tk_mouse_presses
 * counts every press; the list keeps the count at its own last one. */
int tk_list_key(TK_List *l, int k)
{
    int page = l->h > 1 ? l->h - 1 : 1;
    switch (k) {
    case TK_UP: l->cur--; break;
    case TK_DOWN: l->cur++; break;
    case TK_PGUP: l->cur -= page; break;
    case TK_PGDN: l->cur += page; break;
    case TK_HOME: l->cur = 0; break;
    case TK_END: l->cur = l->n - 1; break;
    case TK_ENTER: return l->n > 0 ? TK_CHOSEN : 0;
    case TK_MOUSE: {
        int row = tk_mouse.row - l->r, open;
        if (row < 0 || row >= l->h || tk_mouse.col < l->c || tk_mouse.col >= l->c + l->w)
            return 0;
        if (tk_mouse.event == TK_WHEEL) {
            l->top += 3 * tk_mouse.wheel;
            if (l->top > l->n - l->h) l->top = l->n - l->h;
            if (l->top < 0) l->top = 0;
            if (l->cur < l->top) l->cur = l->top;
            if (l->cur >= l->top + l->h) l->cur = l->top + l->h - 1;
            list_fit(l);
            return TK_USED;
        }
        if ((tk_mouse.event != TK_PRESS && tk_mouse.event != TK_DOUBLE) || l->top + row >= l->n)
            return TK_USED;
        open = tk_mouse.event == TK_DOUBLE && l->cur == l->top + row && l->own_press == tk_mouse_presses - 1;
        l->cur = l->top + row;
        if (tk_mouse.event == TK_PRESS)
            l->own_press = tk_mouse_presses;
        return open ? TK_CHOSEN : TK_USED;
    }
    default:
        return 0;
    }
    list_fit(l);
    return TK_USED;
}
