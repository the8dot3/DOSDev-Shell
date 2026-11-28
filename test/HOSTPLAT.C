/* DS tests: a platform for Linux, in place of DOS.C. It plays keys from a
 * script, keeps the last screen shown, and counts the calls DS makes, so
 * the tests can look at what DS did. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "DS.H"

Mouse mouse;

/* The keys to play: DSTEST.C fills these in. */
int t_keys[100000], t_nkeys, t_kpos, t_extra;
int t_rows = 25, t_cols = 80, t_shift;
int t_batch;                           /* keys come faster than drawing: all are waiting */
long t_ms;

/* The screen: the last one shown, and the one showing when the keys ran
 * out (a dialog still open, waiting). */
unsigned short t_screen[132 * 60], t_snap[132 * 60];
int t_crow, t_ccol, t_cursor, t_shows, t_snapped;

/* Calls counted. */
int t_init_fail;                       /* plat_init says the screen is too small */
int t_inits, t_dones;
int t_pal_calls, t_pal_set, t_pal_restores;
unsigned char t_pal[48];

/* The colours DS asked for: every call counted, the last set kept. */
void plat_palette(const unsigned char rgb[48])
{
    t_pal_calls++;
    if (rgb) {
        memcpy(t_pal, rgb, 48);
        t_pal_set = 1;
    } else {
        t_pal_set = 0;
        t_pal_restores++;
    }
}

int plat_init(void)
{
    t_inits++;
    return t_init_fail;
}

void plat_done(void) { t_dones++; }
int plat_rows(void) { return t_rows; }
int plat_cols(void) { return t_cols; }
int plat_shift(void) { return t_shift; }

/* A clock that moves on 50 ms each time it's read. */
long plat_ms(void) { return t_ms += 50; }

int plat_pending(void) { return t_batch && t_kpos < t_nkeys; }

void plat_show(const unsigned short *cells, int row, int col, int cursor)
{
    memcpy(t_screen, cells, t_rows * t_cols * sizeof *cells);
    t_shows++;
    t_crow = row;
    t_ccol = col;
    t_cursor = cursor;
}

/* A mouse event is DK_MOUSE followed by its event, row and column. When
 * the script has run out, Esc closes whatever is still open; a program
 * that keeps asking after that is stuck, and the tests stop. */
int plat_key(void)
{
    if (t_kpos < t_nkeys) {
        int k = t_keys[t_kpos++];
        if (k == DK_MOUSE) {
            mouse.event = t_keys[t_kpos++];
            mouse.row = t_keys[t_kpos++];
            mouse.col = t_keys[t_kpos++];
        }
        return k;
    }
    if (!t_extra) {
        memcpy(t_snap, t_screen, sizeof t_snap);
        t_snapped = 1;
    }
    if (++t_extra > 2000) {
        fprintf(stderr, "test: DS kept asking for keys after the script ended\n");
        abort();
    }
    return DK_ESC;
}
