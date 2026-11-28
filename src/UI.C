/* DS - the menu bar and its menus, the status and key rows, dialogs, and
 * the manual. Each of the menus, dialogs and the manual runs its own
 * little loop until it has an answer, drawing DS beneath it.
 *
 * They act on a single press of the mouse button (M_PRESS) and do
 * nothing with a double press (M_DOUBLE). The first press of a double
 * one has already answered a box or opened a menu; the second is not
 * meant as an answer to the next box, which may ask something else.
 *
 * This file began as DE's DIALOG.C and HELP.C (the DOSDev Editor's); see
 * SHARED.md. */
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "DS.H"
#include "MANUAL.H"

/* ---- the menu bar and its menus ------------------------------------------------- */
/* The first menu is the system menu, shown as its mark. Each item has a
 * label (~X~ marks its letter), the key that does the same, and its
 * command. The Go menu's drives, and Your projects (in DOSDev only), are
 * added when it opens. */

typedef struct { const char *label; const char *keys; int cmd; } Item;
#define SEP { NULL, NULL, 0 }
#define END { NULL, NULL, -1 }

static const Item m_system[] = {
    { "~A~bout DS", "", C_ABOUT }, { "~D~OS prompt", "", C_SHELL },
#ifdef DS_TEST_CRASH
    { "~C~rash now (a test build)", "Alt+F12", C_CRASH },
#endif
    END
};
static const Item m_file[] = {
    { "~O~pen", "Enter", C_OPEN }, { "~E~dit", "F4", C_EDIT }, { "~R~un", "", C_RUN },
    { "~B~uild project", "F9", C_BUILD }, SEP, { "~N~ew folder", "F7", C_NEWDIR },
    { "Rena~m~e", "F6", C_RENAME }, { "~D~elete", "F8", C_DELETE }, SEP, { "E~x~it", "Alt+X", C_EXIT }, END
};
static const Item m_edit[] = {
    { "~M~ark", "Space", C_MARK }, { "Mark ~a~ll", "", C_MARKALL }, SEP, { "~C~opy", "Ctrl+C", C_COPY },
    { "Cu~t~", "Ctrl+X", C_CUT }, { "~P~aste", "Ctrl+V", C_PASTE }, { "~D~rop what is being carried", "", C_DROP }, END
};
#define DRIVES { NULL, NULL, C_DRIVE }   /* where the drives go */
static const Item m_go[] = {
    { "~U~p", "Backspace", C_UP }, SEP, DRIVES, SEP, { "~G~o to a folder by name", "", C_GOTO }, END
};
static const Item m_view[] = {
    { "~5~0 lines", "", C_LINES50 }, { "~I~cons", "", C_ICONS }, { "~H~idden files", "", C_HIDDEN }, SEP,
    { "~R~ead the folder again", "Ctrl+R", C_REREAD }, END
};
static const Item m_help[] = {
    { "The ~m~anual", "F1", C_MANUAL }, { "The ~k~eys", "", C_KEYS }, END
};
static const struct { const char *name; const Item *items; } menus[] = {
    { S_SYSTEM, m_system }, { "~F~ile", m_file }, { "~E~dit", m_edit }, { "~G~o", m_go },
    { "~V~iew", m_view }, { "~H~elp", m_help },
};
#define NMENUS ((int)(sizeof menus / sizeof menus[0]))
#define MAXITEMS 40

static int bar_x[NMENUS], bar_w[NMENUS];
static char dyn[MAXITEMS][32];

void ui_bar(void)
{
    int i, c = 0;
    fill(ROW_BAR, 0, 1, SC, ' ', attr[A_MENU]);
    for (i = 0; i < NMENUS; i++) {
        bar_x[i] = c;
        bar_w[i] = hotlen(menus[i].name) + 2;
        hot(ROW_BAR, c + 1, menus[i].name, attr[A_MENU], attr[A_MENUHOT]);
        c += bar_w[i];
    }
}

/* The menu whose name is at that column of the bar, or -1. */
static int menu_at(int col)
{
    int i;
    ui_bar();
    for (i = 0; i < NMENUS; i++)
        if (col >= bar_x[i] && col < bar_x[i] + bar_w[i])
            return i;
    return -1;
}

/* The menu Alt and this letter opens, or -1. */
static int menu_for_key(int k)
{
    int i, base = KBASE(k);
    if (base >= 'a' && base <= 'z')
        base -= 32;
    for (i = 0; i < NMENUS; i++)
        if (hotkey(menus[i].name) && hotkey(menus[i].name) == base)
            return i;
    return -1;
}

/* A menu's items as they are now. In Go, the drives, each with its
 * letter (unless an item of Go has that letter already), then Your
 * projects when DS is inside DOSDev. A drive shows no key: F2 is the
 * drives list, not one drive. View's settings show On or Off. */
static int build(int m, Item *out)
{
    const Item *it = menus[m].items;
    int n = 0, i;
    for (; it->cmd != -1; it++) {
        if (it->label || it->cmd != C_DRIVE) {
            out[n] = *it;
            if (it->cmd == C_LINES50)
                out[n].keys = SR >= 50 ? "On" : "Off";
            else if (it->cmd == C_ICONS)
                out[n].keys = icons_on ? "On" : "Off";
            else if (it->cmd == C_HIDDEN)
                out[n].keys = cfg_hidden ? "On" : "Off";
            n++;
        } else {
            char letters[27];
            int nd = fs_drives(letters);
            for (i = 0; i < nd && n < MAXITEMS - 4; i++) {
                int taken = letters[i] == 'U' || letters[i] == 'G' || letters[i] == 'Y';
                snprintf(dyn[n], sizeof dyn[n], taken ? "%c:" : "~%c~:", letters[i]);
                out[n].label = dyn[n];
                out[n].keys = "";
                out[n].cmd = C_DRIVE + letters[i] - 'A';
                n++;
            }
            if (in_dosdev()) {
                out[n].label = "~Y~our projects";
                out[n].keys = "";
                out[n].cmd = C_PROJECTS;
                n++;
            }
        }
    }
    return n;
}

/* The bar with menu m lit (on: in the open menu's colours). */
static void bar_lit(int m)
{
    ui_bar();
    fill(ROW_BAR, bar_x[m], 1, bar_w[m], ' ', attr[A_MENUSEL]);
    hot(ROW_BAR, bar_x[m] + 1, menus[m].name, attr[A_MENUSEL], attr[A_MENUSELHOT]);
}

/* Menu m, open, until an item is chosen (its command) or none (C_NONE).
 * Left and Right open the menu beside it; a letter chooses an item; the
 * mouse chooses by a press and release on an item. */
static int menu_run(int m)
{
    int sel = 0, k, i;
    Item items[MAXITEMS];
    for (;;) {
        int n = build(m, items), w = 20, r = DESK_TOP, c, h;
        for (i = 0; i < n; i++)
            if (items[i].label) {
                int iw = hotlen(items[i].label) + (int)strlen(items[i].keys) + 7;
                if (iw > w)
                    w = iw;
            }
        if (sel >= n)
            sel = 0;
        while (!items[sel].label)
            sel = (sel + 1) % n;
        h = n + 2;
        ds_paint();
        bar_lit(m);
        c = bar_x[m];
        if (c + w + 2 > SC)
            c = SC - w - 2;
        box(r, c, h, w, attr[A_MENU], 0);
        for (i = 0; i < n; i++) {
            int row = r + 1 + i, on = i == sel;
            if (!items[i].label) {
                put(row, c, CH_LT, attr[A_MENU]);
                fill(row, c + 1, 1, w - 2, CH_H, attr[A_MENU]);
                put(row, c + w - 1, CH_RT, attr[A_MENU]);
                continue;
            }
            fill(row, c + 1, 1, w - 2, ' ', attr[on ? A_MENUSEL : A_MENU]);
            hot(row, c + 2, items[i].label, attr[on ? A_MENUSEL : A_MENU], attr[on ? A_MENUSELHOT : A_MENUHOT]);
            text(row, c + w - 2 - (int)strlen(items[i].keys), items[i].keys, attr[on ? A_MENUSEL : A_MENU], -1);
        }
        shadow(r, c, h, w);
        show(0, 0, 0);
        k = plat_key();
        if (k == DK_ESC || k == DK_F10)
            return C_NONE;
        if (k == DK_ENTER)
            return items[sel].cmd;
        if (k == DK_LEFT || k == DK_RIGHT) {
            m = (m + (k == DK_LEFT ? NMENUS - 1 : 1)) % NMENUS;
            sel = 0;
            continue;
        }
        if (k == DK_HOME || k == DK_END) {
            /* the first item, or the last; a line between items is passed over */
            int d = k == DK_HOME ? 1 : -1;
            sel = k == DK_HOME ? 0 : n - 1;
            while (!items[sel].label)
                sel += d;
            continue;
        }
        if (k == DK_UP || k == DK_DOWN) {
            /* the item above or below, past a line between items; from the
             * last, Down goes round to the first, and Up from the first to
             * the last */
            int d = k == DK_UP ? -1 : 1;
            do
                sel = (sel + d + n) % n;
            while (!items[sel].label);
            continue;
        }
        if (k == DK_MOUSE) {
            int row = mouse.row - r - 1;
            if (mouse.row == ROW_BAR) {
                int mm = menu_at(mouse.col);
                if (mouse.event == M_PRESS && mm == m)
                    return C_NONE;
                if (mm >= 0 && mm != m) {
                    m = mm;
                    sel = 0;
                }
                continue;
            }
            if (mouse.col > c && mouse.col < c + w - 1 && row >= 0 && row < n && items[row].label) {
                sel = row;
                if (mouse.event == M_RELEASE)
                    return items[sel].cmd;      /* press, then let go on it */
                continue;
            }
            if (mouse.event == M_PRESS)
                return C_NONE;
            continue;
        }
        if ((k & KM_ALT) && menu_for_key(k) >= 0) {
            m = menu_for_key(k);
            sel = 0;
            continue;
        }
        if (k >= 32 && k < 127) {
            int ch = toupper(k);
            for (i = 0; i < n; i++)
                if (items[i].label && hotkey(items[i].label) == ch)
                    return items[i].cmd;
        }
    }
}

/* F10: the bar alone, File lit. Left and Right move along it; Enter, Down
 * or a menu's letter opens one. */
static int bar_run(void)
{
    int m = 1, k;
    for (;;) {
        ds_paint();
        bar_lit(m);
        show(0, 0, 0);
        k = plat_key();
        if (k == DK_ESC || k == DK_F10)
            return C_NONE;
        if (k == DK_LEFT || k == DK_RIGHT)
            m = (m + (k == DK_LEFT ? NMENUS - 1 : 1)) % NMENUS;
        else if (k == DK_ENTER || k == DK_DOWN || k == DK_UP)
            return menu_run(m);
        else if (k == DK_MOUSE) {
            int mm = mouse.row == ROW_BAR ? menu_at(mouse.col) : -1;
            if (mouse.event == M_PRESS)
                return mm >= 0 ? menu_run(mm) : C_NONE;
        } else if (!(k & (KM_SHIFT | KM_CTRL)) && KBASE(k) < 256 && menu_for_key(k) >= 0)
            return menu_run(menu_for_key(k));
    }
}

int ui_menu_key(int k)
{
    int m;
    if (k == DK_F10)
        return bar_run();
    if ((k & KM_ALL) == KM_ALT && (m = menu_for_key(k)) >= 0)
        return menu_run(m);
    if (k == DK_MOUSE && mouse.row == ROW_BAR && mouse.event == M_PRESS && (m = menu_at(mouse.col)) >= 0)
        return menu_run(m);
    return -1;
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
    text_safe(r, rc, right, attr[A_STATUS], rw);
    lw = rw ? rc - 2 : SC - 2;         /* a space between the two */
    if (lw > 0)
        text_safe(r, 1, left, attr[A_STATUS], lw);
}

/* Where each item of the key row was drawn, for the mouse. */
static int key_from[16], key_to[16], nkeys_drawn;

int ui_key_at(int col)
{
    int i;
    for (i = 0; i < nkeys_drawn; i++)
        if (col >= key_from[i] && col < key_to[i])
            return i;
    return -1;
}

void ui_keys(const char *spec)
{
    int r = ROW_KEYS, c = 0;
    const char *s = spec;
    fill(r, 0, 1, SC, ' ', attr[A_STATUS]);
    nkeys_drawn = 0;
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
        if (nkeys_drawn < 16) {
            key_from[nkeys_drawn] = c;
            key_to[nkeys_drawn++] = c + w;
        }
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
    text_safe(r, c + (w - (int)strlen(t)) / 2, t, attr[A_DIALOGFRAME], -1);
    shadow(r, c, h, w);
}

/* A button; returns its width. The lit one (focus), the one Enter takes,
 * is in the lit button's colours with a marker at each end, \x10 label
 * \x11; the others are in the list's colours, on another background
 * (Borland blue: white on green, and black on cyan). DE draws both on
 * green, which made them hard to tell apart. */
static int button(int r, int c, const char *label, int focus)
{
    char t[40];
    int a = attr[focus ? A_BUTTONSEL : A_LIST], n;
    snprintf(t, sizeof t, " %.30s ", label);
    n = hot(r, c, t, a, a);
    if (focus && n > 2) {
        put(r, c, 0x10, a);
        put(r, c + n - 1, 0x11, a);
    }
    return n;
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

static int boxed;                      /* a box was drawn since ui_progress last drew all */

/* A text in a box with buttons (~X~ marks a button's hot key), until one
 * is chosen: returns its number, or -1 for Esc. Left, Right and Tab move
 * between them; Enter takes the one lit, button def at first. */
static int box_run(const char *title, const char *msgtext, const char *const *buttons, int nb, int def)
{
    char lines[12][72];
    int n = wrap(msgtext, 52, lines, 12), w = 34, h, r, c, i, sel, k, bw = 0, bx[8];
    if (nb > 8)
        nb = 8;
    sel = def >= 0 && def < nb ? def : 0;
    boxed = 1;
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
            text_safe(r + 2 + i, c + 3, lines[i], attr[A_DIALOG], w - 6);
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
    return box_run(title, msgtext, ok, 1, 0);
}

int ui_ask(const char *title, const char *msgtext, const char *buttons)
{
    return ui_ask_def(title, msgtext, buttons, 0);
}

int ui_ask_def(const char *title, const char *msgtext, const char *buttons, int def)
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
    return n ? box_run(title, msgtext, v, n, def) : -1;
}

/* ---- the progress line ------------------------------------------------------------ */
/* DS beneath is drawn again only after a question, so a long copy costs
 * a status row a file. Keys pressed meanwhile are let go, but for Esc,
 * which asks; a file being written is never stopped half way, as this is
 * called only between files. */
int ui_progress(const char *doing, const char *path)
{
    char s[DS_PATH + 40];
    if (boxed) {
        ds_paint();
        boxed = 0;
    }
    snprintf(s, sizeof s, "%s %s", doing, path);
    ui_status(s, "Esc stops");
    show(0, 0, 0);
    while (plat_pending())
        if (plat_key() == DK_ESC)      /* one question, then on to the next file */
            return ui_ask_def("Stop", "Stop here? What is done so far stays done.", "~S~top|~G~o on", 0) != 1;
    return 0;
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
            text_safe(r + 1 + i, c + 2, items[top + i], a, w - 4);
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
        else if (k == DK_MOUSE && mouse.event == M_PRESS) {
            int at = mouse.row - r - 1;
            if (at >= 0 && at < rows && mouse.col > c && mouse.col < c + w - 1)
                return top + at;
            if (mouse.row < r || mouse.row >= r + h || mouse.col < c || mouse.col >= c + w)
                return -1;
        } else if (k > ' ' && k < 256) {
            for (i = 0; i < n; i++)
                if (toupper((unsigned char)items[i][0]) == toupper(k))
                    return i;
        }
    }
}

/* ---- a line of text to type ------------------------------------------------------ */
/* DE's input box. What is shown first is lit, and the first character
 * typed (or Backspace, or Del) replaces all of it; after a key that moves,
 * typing edits it. */

int ui_input(const char *title, const char *label, char *buf, int max)
{
    int w = SC - 16 > 64 ? 64 : SC - 16, h = 8, r = (SR - h) / 2, c = (SC - w) / 2;
    int len = (int)strlen(buf), pos = len, fresh = 1, off = 0, fw = w - 6, k, i;
    int okx = c + w / 2 - 11, cax = c + w / 2 + 1;
    if (len > max - 1) {
        len = pos = max - 1;
        buf[len] = 0;
    }
    for (;;) {
        if (pos < off) off = pos;
        if (pos >= off + fw) off = pos - fw + 1;
        ds_paint();
        frame(r, c, h, w, title);
        text_safe(r + 2, c + 3, label, attr[A_DIALOG], w - 6);
        fill(r + 3, c + 3, 1, fw, ' ', attr[A_INPUT]);
        for (i = 0; i < fw && off + i < len; i++)
            put(r + 3, c + 3 + i, icon_safe((unsigned char)buf[off + i]), attr[fresh && len ? A_SELECT : A_INPUT]);
        button(r + 5, okx, "    OK    ", 1);
        button(r + 5, cax, "  Cancel  ", 0);
        show(r + 3, c + 3 + pos - off, 1);
        k = plat_key();
        if (k == DK_ENTER)
            return 0;
        if (k == DK_ESC)
            return -1;
        if (k == DK_MOUSE) {
            if (mouse.event == M_PRESS && mouse.row == r + 5) {
                if (mouse.col >= okx && mouse.col < okx + 12) return 0;
                if (mouse.col >= cax && mouse.col < cax + 12) return -1;
            }
            if (mouse.event == M_PRESS && mouse.row == r + 3 && mouse.col >= c + 3 && mouse.col < c + 3 + fw) {
                pos = off + mouse.col - c - 3;
                if (pos > len) pos = len;
                fresh = 0;
            }
            continue;
        }
        switch (k) {
        case DK_LEFT: if (pos > 0) pos--; break;
        case DK_RIGHT: if (pos < len) pos++; break;
        case DK_HOME: pos = 0; break;
        case DK_END: pos = len; break;
        case DK_BACKSPACE:
            if (fresh) {
                len = pos = 0;
                buf[0] = 0;
            } else if (pos > 0) {
                memmove(buf + pos - 1, buf + pos, len - pos + 1);
                pos--;
                len--;
            }
            break;
        case DK_DEL:
            if (fresh) {
                len = pos = 0;
                buf[0] = 0;
            } else if (pos < len) {
                memmove(buf + pos, buf + pos + 1, len - pos);
                len--;
            }
            break;
        default:
            if (k >= 32 && k <= 255) {
                if (fresh) {
                    len = pos = 0;
                    buf[0] = 0;
                }
                if (len < max - 1) {
                    memmove(buf + pos + 1, buf + pos, len - pos + 1);
                    buf[pos++] = (char)k;
                    len++;
                }
            }
            break;
        }
        fresh = 0;
    }
}

/* ---- the manual ------------------------------------------------------------------ */
/* DE's manual viewer (HELP.C). The manual is DS.TXT, built in as MANUAL.H
 * by make: a line underlined with dashes starts a topic. The contents
 * show the manual's first paragraph, then the topics. */

#define MAXTOPICS 40

static int topics[MAXTOPICS], ntopics, nlines;

static int is_rule(const char *s, char ch)
{
    int n = 0;
    for (; *s; s++, n++)
        if (*s != ch)
            return 0;
    return n >= 3;
}

static void index_manual(void)
{
    int i;
    if (nlines)
        return;
    for (i = 0; MANUAL[i]; i++)
        if (MANUAL[i + 1] && MANUAL[i][0] && is_rule(MANUAL[i + 1], '-') && ntopics < MAXTOPICS)
            topics[ntopics++] = i;
    nlines = i;
}

static int topic_end(int t)
{
    int e = t + 1 < ntopics ? topics[t + 1] : nlines;
    while (e > topics[t] + 2 && !MANUAL[e - 1][0])
        e--;                                    /* no blank lines at the end */
    return e;
}

/* The manual's window, over DS, with its keys on the frame's bottom: on
 * the desktop, its shadow too, above the status row. */
static void page(const char *title, const char *keys, int *r, int *c, int *w, int *h)
{
    char t[80];
    *w = SC - 4 > 76 ? 76 : SC - 4;
    *h = DESK_ROWS - 1;
    *r = 1;
    *c = (SC - *w) / 2;
    ds_paint();
    box(*r, *c, *h, *w, attr[A_HELPHEAD], 1);
    fill(*r + 1, *c + 1, *h - 2, *w - 2, ' ', attr[A_HELP]);
    snprintf(t, sizeof t, " %.70s ", title);
    text(*r, *c + (*w - (int)strlen(t)) / 2, t, attr[A_HELPHEAD], *w - 4);
    hot(*r + *h - 1, *c + 2, keys, attr[A_HELPHEAD], attr[A_HELPHEAD]);
    shadow(*r, *c, *h, *w);
}

void ui_manual(const char *name)
{
    int topic = -1, sel = 0, top = 0, k, i;
    index_manual();
    for (i = 0; name && i < ntopics; i++)
        if (!strcmp(MANUAL[topics[i]], name))
            topic = sel = i;
    for (;;) {
        int r, c, w, h, lh;
        if (topic < 0) {
            /* the contents: the introduction's first paragraph, then the topics */
            int intro_end = ntopics ? topics[0] : nlines, row;
            page(MANUAL[0], " Enter Read   Esc Close ", &r, &c, &w, &h);
            row = r + 2;
            for (i = 3; i < intro_end && MANUAL[i][0] && row < r + h - 3 - ntopics; i++)
                text(row++, c + 2, MANUAL[i], attr[A_HELP], w - 4);
            row++;
            lh = r + h - 1 - row;
            if (lh < 1)
                lh = 1;
            if (sel < top) top = sel;
            if (sel >= top + lh) top = sel - lh + 1;
            for (i = 0; i < lh && top + i < ntopics; i++) {
                char t[80];
                int on = top + i == sel;
                snprintf(t, sizeof t, " %2d  %.60s ", top + i + 1, MANUAL[topics[top + i]]);
                fill(row + i, c + 2, 1, w - 4, ' ', attr[A_HELP]);
                text(row + i, c + 4, t, attr[on ? A_LISTSEL : A_HELPHEAD], w - 8);
            }
            show(0, 0, 0);
            k = plat_key();
            if (k == DK_ESC || k == DK_F1)
                return;
            if (k == DK_UP && sel > 0) sel--;
            else if (k == DK_DOWN && sel < ntopics - 1) sel++;
            else if (k == DK_HOME) sel = 0;
            else if (k == DK_END) sel = ntopics - 1;
            else if ((k == DK_ENTER || k == DK_RIGHT) && ntopics)
                topic = sel;
            else if (k == DK_MOUSE && mouse.event == M_PRESS) {
                int at = mouse.row - row;
                if (at >= 0 && at < lh && top + at < ntopics)
                    topic = sel = top + at;
                else if (mouse.row < r || mouse.row >= r + h)
                    return;
            } else if (k == DK_MOUSE && mouse.event == M_WHEEL) {
                sel += mouse.wheel;
                if (sel < 0) sel = 0;
                if (sel > ntopics - 1) sel = ntopics - 1;
            }
            if (topic >= 0)
                top = 0;
            continue;
        }
        /* a topic */
        {
            int from = topics[topic] + 2, to = topic_end(topic), n = to - from;
            char title[80];
            while (from < to && !MANUAL[from][0])
                from++, n--;                    /* no blank lines at the start */
            snprintf(title, sizeof title, "%.50s  (%d of %d)", MANUAL[topics[topic]], topic + 1, ntopics);
            page(title, " Esc Contents   \x1b \x1a Topics   PgUp PgDn ", &r, &c, &w, &h);
            lh = h - 3;
            if (top > n - lh) top = n - lh;
            if (top < 0) top = 0;
            for (i = 0; i < lh && top + i < n; i++)
                text(r + 1 + i, c + 2, MANUAL[from + top + i], attr[A_HELP], w - 4);
            show(0, 0, 0);
            k = plat_key();
            switch (k) {
            case DK_UP: top--; break;
            case DK_DOWN: top++; break;
            case DK_PGUP: top -= lh - 1; break;
            case DK_PGDN: case ' ': top += lh - 1; break;
            case DK_HOME: top = 0; break;
            case DK_END: top = n; break;
            case DK_LEFT: if (topic > 0) { topic--; top = 0; } break;
            case DK_RIGHT: if (topic < ntopics - 1) { topic++; top = 0; } break;
            case DK_ESC: case DK_BACKSPACE: case DK_F1:
                sel = topic;
                topic = -1;
                top = 0;
                break;
            case DK_MOUSE:
                if (mouse.event == M_WHEEL)
                    top += 3 * mouse.wheel;
                else if (mouse.event == M_PRESS && (mouse.row < r || mouse.row >= r + h)) {
                    sel = topic;
                    topic = -1;
                    top = 0;
                }
                break;
            }
        }
    }
}
