/* DLTK.C: the Learner in a program made with TK. DLTK.H says how it
 * is used.
 *
 * All of the Learner's behaviour is DL's reader (DL.H): which document
 * shows, what each action does, where the places are kept. What is
 * here is the two things only a program with a screen can do:
 *
 *   1. turn TK's keys and mouse into the reader's actions;
 *   2. draw what the reader says is showing, in TK's colours.
 *
 * The Learner is drawn as a window over the program, as TK's manual
 * is, and has the keys until it is left. A program that wants the
 * Learner beside its work instead (as DE has it) draws the same
 * things in a panel of its own. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "TK.H"
#include "DL.H"
#include "DLTK.H"

static DL_Reader *reader;       /* kept between calls, so the place on the screen is too */

/* Where the window is, and the text inside it. The text is never
 * wider than 78 columns: a line longer than that is tiring to read,
 * however wide the screen. */
static int wr, wc, ww, wh;      /* the window: row, column, width, height */
static int tx, tw;              /* the text: its first column, its width */

static void place(void)
{
    ww = tk_cols - 4 > 84 ? 84 : tk_cols - 4;
    wh = TK_DESK_ROWS - 1;
    wr = TK_DESK_TOP;
    wc = (tk_cols - ww) / 2;
    tx = wc + 3;
    tw = ww - 6;
}

/* Rows of a step's text: under the frame, the step's line and a blank
 * one. Rows of the list: all inside the frame. */
static int text_rows(void) { return wh - 4 > 1 ? wh - 4 : 1; }
static int list_rows(void) { return wh - 2 > 1 ? wh - 2 : 1; }
static int rows(void) { return dl_reader_listing(reader) ? list_rows() : text_rows(); }

/* The colour of a character: by the kind of row it is in, then by its
 * own style. Code is in the colours an editor shows it in, and what a
 * program prints is grey on black, as DOS shows it. */
static int colour(int style, int row)
{
    if (row == DL_ROW_OUTPUT)
        return 0x07;
    if (row == DL_ROW_FILE)
        return tk_attr[TK_A_GUTTERCUR];
    if (row == DL_ROW_CODE)
        return tk_attr[style == DL_ADD ? TK_A_STRING : style == DL_DEL ? TK_A_COMMENT : TK_A_TEXT];
    switch (style) {
    case DL_STRONG: case DL_SOFT: case DL_HEAD: case DL_NOTE: return tk_attr[TK_A_HELPHEAD];
    case DL_CODE: {
        /* A name in a sentence: on the page's own background, in the
         * colour code panels are filled with, so it reads as code
         * without being a block in the middle of the words. (A theme
         * where the two are one colour shows it as strong instead.) */
        int page = tk_attr[TK_A_HELP] >> 4 & 7, ink = tk_attr[TK_A_TEXT] >> 4 & 7;
        return ink == page ? tk_attr[TK_A_HELPHEAD] : (tk_attr[TK_A_HELP] & 0xF0) | ink;
    }
    default: return tk_attr[TK_A_HELP];
    }
}

static void frame(const char *title, const char *keys)
{
    char t[100];

    tk_paint();
    tk_box(wr, wc, wh, ww, tk_attr[TK_A_HELPHEAD], 1);
    tk_boxed = 1;
    tk_fill(wr + 1, wc + 1, wh - 2, ww - 2, ' ', tk_attr[TK_A_HELP]);
    snprintf(t, sizeof t, " %.*s ", ww - 8 > 90 ? 90 : ww - 8, title);
    tk_text(wr, wc + (ww - (int)strlen(t)) / 2, t, tk_attr[TK_A_HELPHEAD], ww - 4);
    tk_text(wr + wh - 1, wc + 2, keys, tk_attr[TK_A_HELPHEAD], ww - 4);
    tk_shadow(wr, wc, wh, ww);
}

static void draw_list(void)
{
    int top = dl_reader_list_top(reader, list_rows()), n = dl_reader_count(reader), r;
    const DL_Item *now = dl_reader_now(reader);

    frame("Learner", now ? " Enter Read   Esc Back " : " Enter Read   Esc Close ");
    for (r = 0; r < list_rows() && top + r < n; r++) {
        const DL_Item *it = dl_reader_item(reader, top + r);
        int lit = top + r == dl_reader_lit(reader);

        if (it->head) {
            tk_text(wr + 1 + r, tx, it->title, tk_attr[TK_A_HELPHEAD], tw);
            continue;
        }
        if (lit)
            tk_fill(wr + 1 + r, tx, 1, tw, ' ', tk_attr[TK_A_LISTSEL]);
        if (now && !strcmp(it->path, now->path))    /* an arrow: the one being read */
            tk_put(wr + 1 + r, tx, 0x10, tk_attr[lit ? TK_A_LISTSEL : TK_A_HELPHEAD]);
        tk_text(wr + 1 + r, tx + 2, it->title, tk_attr[lit ? TK_A_LISTSEL : TK_A_HELP], tw - 2);
    }
    if (top > 0) tk_put(wr + 1, wc + ww - 1, 0x18, tk_attr[TK_A_HELPHEAD]);
    if (top + list_rows() < n) tk_put(wr + wh - 2, wc + ww - 1, 0x19, tk_attr[TK_A_HELPHEAD]);
}

static void draw_step(void)
{
    DL_Doc *doc = dl_reader_doc(reader);
    int step = dl_reader_step(reader), steps = dl_steps(doc);
    int n = dl_reader_layout(reader, tw), top = dl_reader_top(reader, text_rows()), r, i;
    const char *kind = dl_kind_name(dl_step_kind(doc, step));
    char t[40];

    frame(dl_title(doc)[0] ? dl_title(doc) : dl_reader_now(reader)->title,
          steps > 1 ? " \x1B \x1A Step   C List   Esc Close " : " C List   Esc Close ");

    /* The step's own line: what kind it is, then its title. */
    i = 0;
    if (kind[0])
        i = tk_text(wr + 1, tx, kind, tk_attr[TK_A_HELPHEAD], tw) + 2;
    if (i < tw)
        tk_text(wr + 1, tx + i, dl_step_title(doc, step), tk_attr[TK_A_HELP], tw - i);

    for (r = 0; r < text_rows() && top + r < n; r++) {
        const DL_Line *l = dl_line(doc, top + r);

        /* A panel's rows are coloured across the whole width, and a
         * little past it each side, so the panel reads as one block. */
        if (l->row != DL_ROW_TEXT)
            tk_fill(wr + 3 + r, tx - 1, 1, tw + 2, ' ', colour(DL_TEXT, l->row));
        for (i = 0; i < l->len; i++)
            tk_put(wr + 3 + r, tx + i, l->text[i], colour(l->style[i], l->row));
        if (l->more)        /* an arrow: the same line of code, carried on */
            tk_put(wr + 3 + r, tx - 1, 0x1A, tk_attr[TK_A_COMMENT]);
    }
    if (top > 0) tk_put(wr + 3, wc + ww - 1, 0x18, tk_attr[TK_A_HELPHEAD]);
    if (top + text_rows() < n) tk_put(wr + 2 + text_rows(), wc + ww - 1, 0x19, tk_attr[TK_A_HELPHEAD]);

    snprintf(t, sizeof t, " %d/%d ", step + 1, steps);
    tk_text(wr + wh - 1, wc + ww - 2 - (int)strlen(t), t, tk_attr[TK_A_HELPHEAD], -1);
}

/* A key as one of the reader's actions; -1 for a key that is none. */
static int action(int k)
{
    switch (k) {
    case TK_UP: return DL_UP;
    case TK_DOWN: return DL_DOWN;
    case TK_PGUP: return DL_PAGE_UP;
    case TK_PGDN: case ' ': return DL_PAGE_DOWN;
    case TK_HOME: return DL_TOP;
    case TK_END: return DL_END;
    case TK_RIGHT: return DL_NEXT;
    case TK_LEFT: case TK_BACKSPACE: return DL_PREV;
    case TK_ENTER: return DL_ENTER;
    case 'c': case 'C': return DL_LIST;
    case TK_ESC: return DL_BACK;
    }
    return -1;
}

/* The mouse. The wheel scrolls. A press outside the window closes it.
 * In the list, a press on a document reads it. Reading: a press on
 * the top edge, where the title is, shows the list, and one on the
 * bottom edge turns the step (the left half back, the right half on). */
static int mouse(void)
{
    int r = tk_mouse.row, c = tk_mouse.col;

    if (tk_mouse.event == TK_WHEEL) {
        dl_reader_scroll(reader, 3 * tk_mouse.wheel, rows());
        return DL_STAY;
    }
    if (tk_mouse.event != TK_PRESS)
        return DL_STAY;
    if (r < wr || r >= wr + wh || c < wc || c >= wc + ww)
        return DL_LEAVE;
    if (dl_reader_listing(reader)) {
        if (r > wr && r < wr + wh - 1)
            return dl_reader_pick(reader, dl_reader_list_top(reader, list_rows()) + r - wr - 1);
    } else if (r == wr) {
        return dl_reader_do(reader, DL_LIST, list_rows());
    } else if (r == wr + wh - 1) {
        dl_reader_step_by(reader, c < wc + ww / 2 ? -1 : 1);
    }
    return DL_STAY;
}

void dl_tk_learner(const char *folder)
{
    char project[DL_PATH];

    /* The lesson is the project's, wherever in it the work is. */
    dl_project_dir(folder, project);
    if (!reader)
        reader = dl_reader_new(project, getenv("DOSDEV_LEARN"));
    else
        dl_reader_folder(reader, project);
    if (!reader || !dl_reader_start(reader)) {
        tk_message("Learner", "There is nothing to read here.\n\n"
                              "The Learner shows a project's lesson, its README and notes, "
                              "and DOSDev's tutorials, guides and manuals when the program is started from DOSDev.");
        return;
    }
    for (;;) {
        int k, a, did = DL_STAY;

        place();
        if (dl_reader_listing(reader))
            draw_list();
        else
            draw_step();
        tk_show(0, 0, 0);
        k = tk_plat_key();
        if (k == (TK_ALT | 'L'))        /* the key that opened it closes it */
            break;
        if (k == TK_MOUSE)
            did = mouse();
        else if ((a = action(k)) >= 0)
            did = dl_reader_do(reader, a, rows());
        if (did == DL_LEAVE)
            break;
        if (did == DL_CANT)
            tk_message("Learner", "That document can't be read: its file is not there, or there is too little memory.");
    }
}

void dl_tk_done(void)
{
    dl_reader_free(reader);
    reader = NULL;
}
