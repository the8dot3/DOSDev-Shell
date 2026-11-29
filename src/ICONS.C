/* DS - the icons: two characters in front of each name, whose shapes DS
 * draws itself, so that a folder looks like a folder while the screen
 * stays in text mode.
 *
 * Which characters. A VGA text cell is 9 dots wide in the 80-column
 * modes, and the ninth column is blank, but for the codes C0h-DFh, where
 * it repeats the eighth (so that line-drawing characters join). The left
 * half of an icon must join its right half, so each left half is one of
 * those codes; each right half is a code outside them, or one whose
 * eighth column is blank anyway, which leaves a gap before the name. Of
 * the codes C0h-DFh, DS draws the single and the double lines (frames,
 * menus, dialogs: C0h-C5h, C8h-CEh, D9h, DAh) and the blocks (DBh-DFh,
 * the scroll bars); the lines that mix single and double ones it never
 * draws, so the left halves are eight of those: C6h, C7h and CFh-D4h.
 * The right halves are B5h-B9h, BDh, BEh (lines DS never draws either)
 * and D5h, whose pictures leave the eighth column blank. The 8-dot cells some VGA
 * modes have would also join the halves, but would change the width of
 * the whole screen; they are not used. The tests check that no other
 * part of DS draws these codes.
 *
 * The pictures are 16 dots wide: the left 8 are the left character, the
 * right 8 the right one. Each has 16 rows, for 25 lines (the 8x16 font),
 * and 8 rows, for 50 lines (the 8x8 font). A dot is drawn in the cell's
 * colour, so an icon takes the colour of its name, in every theme. On a
 * VGA screen a dot is taller than it is wide, so upright lines are two
 * dots wide. */
#include <string.h>
#include "DS.H"


/* Each kind's two codes: its left half, then its right half. */
static const unsigned char codes[2 * K_COUNT] = {
    0xC6, 0xB5,                        /* K_FOLDER */
    0xC7, 0xB6,                        /* K_PROJECT */
    0xCF, 0xB7,                        /* K_SOURCE */
    0xD0, 0xB8,                        /* K_TEXT */
    0xD1, 0xB9,                        /* K_PROGRAM */
    0xD2, 0xBD,                        /* K_BATCH */
    0xD3, 0xBE,                        /* K_OTHER */
    0xD4, 0xD5,                        /* K_DRIVE */
};

/* The pictures, in the order of the K_ kinds: a folder (its tab at the
 * top left); a project (a folder with a mark); a source file (a page with
 * a folded corner and < >); text (a page with lines); a program (a
 * window); a batch file (a page with a prompt, >_); any other file (a
 * page with a folded corner); a drive (a slab with a light). */
static const char *const big[K_COUNT][16] = {
    { /* K_FOLDER */
        "................",
        "................",
        "................",
        "..####..........",
        ".##..##.........",
        ".##...#######...",
        ".##.........##..",
        ".##############.",
        ".##..........##.",
        ".##..........##.",
        ".##..........##.",
        ".##..........##.",
        ".##############.",
        "................",
        "................",
        "................",
    },
    { /* K_PROJECT */
        "................",
        "................",
        "................",
        "..####..........",
        ".##..##.........",
        ".##...#######...",
        ".##.........##..",
        ".##############.",
        ".##.....#....##.",
        ".##....###...##.",
        ".##...#####..##.",
        ".##....###...##.",
        ".##############.",
        "................",
        "................",
        "................",
    },
    { /* K_SOURCE */
        "................",
        "..########......",
        "..##.....##.....",
        "..##.....#.##...",
        "..##.....#..##..",
        "..##.....#####..",
        "..##........##..",
        "..##.#....#.##..",
        "..###......###..",
        "..##.#....#.##..",
        "..##........##..",
        "..##........##..",
        "..##........##..",
        "..############..",
        "................",
        "................",
    },
    { /* K_TEXT */
        "................",
        "..############..",
        "..##........##..",
        "..##.######.##..",
        "..##........##..",
        "..##.######.##..",
        "..##........##..",
        "..##.######.##..",
        "..##........##..",
        "..##.######.##..",
        "..##........##..",
        "..##.####...##..",
        "..##........##..",
        "..############..",
        "................",
        "................",
    },
    { /* K_PROGRAM */
        "................",
        "................",
        ".##############.",
        ".##############.",
        ".##########.#.#.",
        ".##############.",
        ".##..........##.",
        ".##..........##.",
        ".##..........##.",
        ".##..........##.",
        ".##..........##.",
        ".##..........##.",
        ".##############.",
        "................",
        "................",
        "................",
    },
    { /* K_BATCH */
        "................",
        "..############..",
        "..##........##..",
        "..##........##..",
        "..##.##.....##..",
        "..##..##....##..",
        "..##...##...##..",
        "..##..##....##..",
        "..##.##.###.##..",
        "..##........##..",
        "..##........##..",
        "..##........##..",
        "..##........##..",
        "..############..",
        "................",
        "................",
    },
    { /* K_OTHER */
        "................",
        "..########......",
        "..##.....##.....",
        "..##.....#.##...",
        "..##.....#..##..",
        "..##.....#####..",
        "..##........##..",
        "..##........##..",
        "..##........##..",
        "..##........##..",
        "..##........##..",
        "..##........##..",
        "..##........##..",
        "..############..",
        "................",
        "................",
    },
    { /* K_DRIVE */
        "................",
        "................",
        "................",
        "................",
        "................",
        "..############..",
        ".##############.",
        ".##..........##.",
        ".##..........##.",
        ".##.......##.##.",
        ".##..........##.",
        ".##############.",
        "..############..",
        "................",
        "................",
        "................",
    },
};
static const char *const small[K_COUNT][8] = {
    { /* K_FOLDER */
        "..###...........",
        ".##.#######.....",
        ".#############..",
        ".##.........##..",
        ".##.........##..",
        ".##.........##..",
        ".#############..",
        "................",
    },
    { /* K_PROJECT */
        "..###...........",
        ".##.#######.....",
        ".#############..",
        ".##....#....##..",
        ".##...###...##..",
        ".##....#....##..",
        ".#############..",
        "................",
    },
    { /* K_SOURCE */
        "..########......",
        "..##.....###....",
        "..##.....#####..",
        "..##.#....#.##..",
        "..###......###..",
        "..##.#....#.##..",
        "..############..",
        "................",
    },
    { /* K_TEXT */
        "..############..",
        "..##........##..",
        "..##.######.##..",
        "..##........##..",
        "..##.######.##..",
        "..##........##..",
        "..############..",
        "................",
    },
    { /* K_PROGRAM */
        ".#############..",
        ".#########.#.#..",
        ".#############..",
        ".##.........##..",
        ".##.........##..",
        ".##.........##..",
        ".#############..",
        "................",
    },
    { /* K_BATCH */
        "..############..",
        "..##........##..",
        "..##.##.....##..",
        "..##..##....##..",
        "..##.##.###.##..",
        "..##........##..",
        "..############..",
        "................",
    },
    { /* K_OTHER */
        "..########......",
        "..##.....###....",
        "..##.....#####..",
        "..##........##..",
        "..##........##..",
        "..##........##..",
        "..############..",
        "................",
    },
    { /* K_DRIVE */
        "................",
        "..###########...",
        ".##.........##..",
        ".##......##.##..",
        ".##.........##..",
        "..###########...",
        "................",
        "................",
    },
};


/* A picture's row as its two characters' bytes: the leftmost dot is the
 * top bit of the left one. */
static void row_bytes(const char *row, unsigned char *left, unsigned char *right)
{
    int i;
    *left = *right = 0;
    for (i = 0; i < 8; i++) {
        if (row[i] == '#')
            *left |= (unsigned char)(0x80 >> i);
        if (row[8 + i] == '#')
            *right |= (unsigned char)(0x80 >> i);
    }
}

/* The pictures for both heights at once, 16 rows (up to 30 rows on the
 * screen) and 8 (more): TK shows the ones the screen's size takes, gives
 * them again after a change of size or a program, and draws any of the
 * codes in a name as '.' (tk_safe) while they are shown. */
int icons_set(int on)
{
    static unsigned char dots16[2 * K_COUNT * 16], dots8[2 * K_COUNT * 8];
    int k, i;
    if (!on) {
        tk_shapes_off();
        return 0;
    }
    for (k = 0; k < K_COUNT; k++) {
        for (i = 0; i < 16; i++)
            row_bytes(big[k][i], &dots16[2 * k * 16 + i], &dots16[(2 * k + 1) * 16 + i]);
        for (i = 0; i < 8; i++)
            row_bytes(small[k][i], &dots8[2 * k * 8 + i], &dots8[(2 * k + 1) * 8 + i]);
    }
    tk_shapes(codes, 2 * K_COUNT, dots16, dots8);
    return icons_on;
}

void icon_put(int r, int c, int kind, int a)
{
    if (icons_on && kind >= 0 && kind < K_COUNT) {
        tk_put(r, c, codes[2 * kind], a);
        tk_put(r, c + 1, codes[2 * kind + 1], a);
        return;
    }
    tk_put(r, c, kind == K_FOLDER || kind == K_PROJECT || kind == K_DRIVE ? 0x10 : ' ', a);
    tk_put(r, c + 1, ' ', a);
}
