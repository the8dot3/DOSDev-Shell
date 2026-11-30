/* Part of TK, the DOSDev Toolkit. zlib licence: see LICENSE. */
/* TK - the menu bar and its menus, made from the program's table
 * (TK_Menu, TK_Item in TK.H). Each menu runs its own small loop until an
 * item is chosen, drawing the program beneath it (tk_paint).
 *
 * The menus act on a single press of the mouse button (TK_PRESS) and do
 * nothing with a double press (TK_DOUBLE): the first press of a double
 * one has already opened a menu or closed one.
 *
 * This file began as the menus of DS's UI.C (DE's DIALOG.C before it);
 * see SHARED.md. */
#include <ctype.h>
#include <string.h>
#include "TK.H"

#define MAXMENUS 12
#define MAXITEMS TK_MENU_MAX

static int bar_x[MAXMENUS], bar_w[MAXMENUS];

static int menu_count(void)
{
    int n = 0;
    if (tk_app && tk_app->menus)
        while (n < MAXMENUS && tk_app->menus[n].title)
            n++;
    return n;
}

/* Row 0: " File  View  Help ", each title with a space either side. */
void tk_menu_bar(void)
{
    int i, c = 0, n = menu_count();
    tk_fill(TK_ROW_BAR, 0, 1, tk_cols, ' ', tk_attr[TK_A_MENU]);
    for (i = 0; i < n; i++) {
        bar_x[i] = c;
        bar_w[i] = tk_hotlen(tk_app->menus[i].title) + 2;
        tk_hot(TK_ROW_BAR, c + 1, tk_app->menus[i].title, tk_attr[TK_A_MENU], tk_attr[TK_A_MENUHOT]);
        c += bar_w[i];
    }
}

/* The menu whose title is at that column of the bar, or -1. */
static int menu_at(int col)
{
    int i, n = menu_count();
    tk_menu_bar();
    for (i = 0; i < n; i++)
        if (col >= bar_x[i] && col < bar_x[i] + bar_w[i])
            return i;
    return -1;
}

/* The menu Alt and this letter opens, or -1. */
static int menu_for_key(int k)
{
    int i, base = TK_KBASE(k), n = menu_count();
    if (base >= 'a' && base <= 'z')
        base -= 32;
    for (i = 0; i < n; i++)
        if (tk_hotkey(tk_app->menus[i].title) && tk_hotkey(tk_app->menus[i].title) == base)
            return i;
    return -1;
}

/* A menu's items as they are now, to show: from its build hook, or its
 * table. */
int tk_menu_items(const TK_Menu *menu, TK_Item *out)
{
    const TK_Item *it = menu->items;
    int n = 0, i;
    if (menu->build) {
        n = menu->build(out, MAXITEMS);
        return n < 0 ? 0 : n > MAXITEMS ? MAXITEMS : n;
    }
    for (i = 0; it && it[i].cmd != -1 && n < MAXITEMS; i++)
        out[n++] = it[i];
    return n;
}

static int build(int m, TK_Item *out)
{
    TK_Item all[MAXITEMS];
    int n = 0, i, na = tk_menu_items(&tk_app->menus[m], all);
    for (i = 0; i < na; i++) {
        const TK_Item *it = &all[i];
        if (it->label && it->shown && !it->shown(it->cmd))
            continue;
        if (!it->label && (n == 0 || !out[n - 1].label))
            continue;                  /* no line first, nor two in a row */
        out[n++] = *it;
    }
    while (n > 0 && !out[n - 1].label)
        n--;                           /* nor last */
    if (n > TK_DESK_ROWS - 2)          /* no more than fit above the status row */
        n = TK_DESK_ROWS - 2;
    while (n > 0 && !out[n - 1].label)
        n--;
    return n;
}

/* The bar with menu m lit. */
static void bar_lit(int m)
{
    tk_boxed = 1;                      /* the bar lit: the program's screen is no longer as it drew it */
    tk_menu_bar();
    tk_fill(TK_ROW_BAR, bar_x[m], 1, bar_w[m], ' ', tk_attr[TK_A_MENUSEL]);
    tk_hot(TK_ROW_BAR, bar_x[m] + 1, tk_app->menus[m].title, tk_attr[TK_A_MENUSEL], tk_attr[TK_A_MENUSELHOT]);
}

/* Menu m, open, until an item is chosen (its command) or none (0). Left
 * and Right open the menu beside it; a letter chooses an item; the mouse
 * chooses by letting go of the button on an item. */
static int menu_run(int m)
{
    int sel = 0, k, i, nm = menu_count();
    TK_Item items[MAXITEMS];
    for (;;) {
        int n = build(m, items), w = 20, r = TK_DESK_TOP, c, h;
        for (i = 0; i < n; i++)
            if (items[i].label) {
                int iw = tk_hotlen(items[i].label) + (items[i].keys ? (int)strlen(items[i].keys) : 0) + 7;
                if (iw > w)
                    w = iw;
            }
        if (sel >= n)
            sel = 0;
        while (n && !items[sel].label)
            sel = (sel + 1) % n;
        h = n + 2;
        tk_paint();
        bar_lit(m);
        c = bar_x[m];
        if (c + w + 2 > tk_cols)
            c = tk_cols - w - 2;
        tk_box(r, c, h, w, tk_attr[TK_A_MENU], 0);
        tk_boxed = 1;
        for (i = 0; i < n; i++) {
            int row = r + 1 + i, on = i == sel, a = tk_attr[on ? TK_A_MENUSEL : TK_A_MENU];
            if (!items[i].label) {
                tk_put(row, c, TK_CH_LT, tk_attr[TK_A_MENU]);
                tk_fill(row, c + 1, 1, w - 2, TK_CH_H, tk_attr[TK_A_MENU]);
                tk_put(row, c + w - 1, TK_CH_RT, tk_attr[TK_A_MENU]);
                continue;
            }
            tk_fill(row, c + 1, 1, w - 2, ' ', a);
            if (items[i].ticked && items[i].ticked(items[i].cmd))
                tk_put(row, c + 1, TK_CH_TICK, a);
            tk_hot(row, c + 2, items[i].label, a, tk_attr[on ? TK_A_MENUSELHOT : TK_A_MENUHOT]);
            if (items[i].keys)
                tk_text(row, c + w - 2 - (int)strlen(items[i].keys), items[i].keys, a, -1);
        }
        tk_shadow(r, c, h, w);
        tk_show(0, 0, 0);
        k = tk_plat_key();
        if (k == TK_ESC || k == TK_F10)
            return 0;
        if (k == TK_ENTER)
            return n ? items[sel].cmd : 0;
        if (k == TK_LEFT || k == TK_RIGHT) {
            m = (m + (k == TK_LEFT ? nm - 1 : 1)) % nm;
            sel = 0;
            continue;
        }
        if (n && (k == TK_HOME || k == TK_END)) {
            /* the first item, or the last; build leaves no line at either end */
            sel = k == TK_HOME ? 0 : n - 1;
            continue;
        }
        if (n && (k == TK_UP || k == TK_DOWN)) {
            /* the item above or below, past a line; from the last, Down goes
             * round to the first, and Up from the first to the last */
            int d = k == TK_UP ? -1 : 1;
            do
                sel = (sel + d + n) % n;
            while (!items[sel].label);
            continue;
        }
        if (k == TK_MOUSE) {
            int row = tk_mouse.row - r - 1;
            if (tk_mouse.row == TK_ROW_BAR) {
                int mm = menu_at(tk_mouse.col);
                if (tk_mouse.event == TK_PRESS && mm == m)
                    return 0;          /* a press on the open menu's title closes it */
                if (mm >= 0 && mm != m) {
                    m = mm;
                    sel = 0;
                }
                continue;
            }
            if (tk_mouse.col > c && tk_mouse.col < c + w - 1 && row >= 0 && row < n && items[row].label) {
                sel = row;
                if (tk_mouse.event == TK_RELEASE)
                    return items[sel].cmd;   /* pressed, then let go on it */
                continue;
            }
            if (tk_mouse.event == TK_PRESS)
                return 0;              /* a press outside the menu closes it */
            continue;
        }
        if ((k & TK_MODS) == TK_ALT && menu_for_key(k) >= 0) {
            m = menu_for_key(k);
            sel = 0;
            continue;
        }
        if (k >= 32 && k < 256) {
            int ch = toupper(k);
            for (i = 0; i < n; i++)
                if (items[i].label && tk_hotkey(items[i].label) == ch)
                    return items[i].cmd;
        }
    }
}

/* F10: the bar alone, the first title lit. Left and Right move along it;
 * Enter, Down, Up or a title's letter opens one. */
static int bar_run(void)
{
    int nm = menu_count(), m = tk_app->first_menu > 0 && tk_app->first_menu < nm ? tk_app->first_menu : 0, k;
    for (;;) {
        tk_paint();
        bar_lit(m);
        tk_show(0, 0, 0);
        k = tk_plat_key();
        if (k == TK_ESC || k == TK_F10)
            return 0;
        if (k == TK_LEFT || k == TK_RIGHT)
            m = (m + (k == TK_LEFT ? nm - 1 : 1)) % nm;
        else if (k == TK_ENTER || k == TK_DOWN || k == TK_UP)
            return menu_run(m);
        else if (k == TK_MOUSE) {
            int mm = tk_mouse.row == TK_ROW_BAR ? menu_at(tk_mouse.col) : -1;
            if (tk_mouse.event == TK_PRESS)
                return mm >= 0 ? menu_run(mm) : 0;
        } else if (!(k & (TK_SHIFT | TK_CTRL)) && TK_KBASE(k) < 256 && menu_for_key(k) >= 0)
            return menu_run(menu_for_key(k));
    }
}

int tk_menu_key(int k)
{
    int m;
    if (!menu_count())
        return -1;
    if (k == TK_F10)
        return tk_item_cmd(bar_run());
    if ((k & TK_MODS) == TK_ALT && (m = menu_for_key(k)) >= 0)
        return tk_item_cmd(menu_run(m));
    if (k == TK_MOUSE && tk_mouse.row == TK_ROW_BAR && tk_mouse.event == TK_PRESS && (m = menu_at(tk_mouse.col)) >= 0)
        return tk_item_cmd(menu_run(m));
    return -1;
}
