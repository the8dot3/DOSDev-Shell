# A tour of DS 0.2.1

This tour is for reading beside the source. It explains what each part of
DS does, how it does it, and why it is done that way. Where a decision came
from a review of the code, the tour says so, because those are often the
best lessons: the first design looked right and was not.

Every file and line number in this tour is as of commit `1ef0a66` (DS
0.2.1) on the branch `claude/charming-turing-ul7ctz`. The first version of
the tour described DS 0.1 at `6699472`; the second, DS 0.2 at `bc52713`,
added the preview that scrolls (chapter 3.5), the new names in `WORK.C`,
and what 0.2 fixed (chapter 7). This one adds what 0.2.1 changed: DE
0.7's `SCREEN.C` and `SYNTAX.C`, so the preview colours C++ as DE does
(chapters 0 and 3.5). If the code changes later, the line numbers drift,
but the function names stay useful: search for them.

A word in **bold** the first time it appears is explained there, or in the
glossary at the end (section 6).

## Contents

- [0. What DS is, in one page](#0-what-ds-is-in-one-page)
- [0b. The C you will meet](#0b-the-c-you-will-meet)
- [1. The map](#1-the-map)
- [2. The journey of one key press](#2-the-journey-of-one-key-press)
- [3. The parts, one chapter each](#3-the-parts-one-chapter-each)
  - [3.1 The platform split](#31-the-platform-split)
  - [3.2 The screen as an array of cells](#32-the-screen-as-an-array-of-cells)
  - [3.3 The three columns and the List type](#33-the-three-columns-and-the-list-type)
  - [3.4 Reading a folder, and DOS's critical errors](#34-reading-a-folder-and-doss-critical-errors)
  - [3.5 Kinds and the preview](#35-kinds-and-the-preview)
  - [3.6 Opening things and running programs](#36-opening-things-and-running-programs)
  - [3.7 Menus, dialogs and the mouse](#37-menus-dialogs-and-the-mouse)
  - [3.8 The file-work engine and its safety rules](#38-the-file-work-engine-and-its-safety-rules)
  - [3.9 Icons, 50 lines, and putting everything back](#39-icons-50-lines-and-putting-everything-back)
  - [3.10 Settings: DS.INI](#310-settings-dsini)
- [4. How to change it: exercises](#4-how-to-change-it-exercises)
- [5. How the tests work](#5-how-the-tests-work)
- [6. Glossary](#6-glossary)
- [7. What I would do differently](#7-what-i-would-do-differently)

---

## 0. What DS is, in one page

DS is a file navigator for DOS. It runs in **text mode**: the screen is a
grid of 80 by 25 character cells, not pixels. It shows three columns:

```
 ≡ File  Edit  Go  View  Help                                        <- row 0: the menu bar
┌ D:\ ──────────┐╔ D:\PROJ ════════════════════╗┌ MAIN.C ───────────────────────┐
│ ▒▒BIG         │║ ▒▒LIBS                Jan  2║│ /* MAIN.C: where it starts.  ↑
│▸▒▒PROJ        │║ ▒▒GFX.C          212  Jan  2║│  * The second line of the co █
│ ▒▒TEXTS       │║▸▒▒MAIN.C         9 K   today║│  */                          ↓
└───────────────┘╚═════════════════════════════╝└───────────────────────────────┘
 C source · 9,214 bytes · Enter opens it in DE                4 folders, 7 files  <- status row
 F1 Help  Enter Open  F2 Drives  F4 Edit  Tab Preview  F10 Menu  Alt+X Exit  ...   <- key row
   left: the folder above   middle: where you are      right: a preview
```

(A sketch, not an exact screen. `▒▒` stands for a two-cell icon and `▸`
for the marker on the selected row. The double frame marks the column
that has the keys; the preview has a scroll bar when its file is longer
than the column, and Tab moves the keys to it.)

It is written in C99 and built with **DJGPP**, a version of GCC that makes
32-bit DOS programs. Such a program runs in **protected mode** under a
**DPMI** server (CWSDPMI), and reaches the PC's **BIOS** by briefly
dropping back to **real mode**. All of that lives in one file, `DOS.C`.
Everything else is plain C, which is why the whole program can also be
built and tested on Linux.

DS came from DE, the DOSDev Editor: `SCREEN.C` and `SYNTAX.C` are DE's
files, byte for byte, and `DOS.C`, `UI.C` and the tests began as copies of
DE's. Since DS 0.2.1 the two shared files are DE 0.7's (DE's commit
`c328330`), in which C++ is a language of its own. `DE.H` is one line that
includes `DS.H`, and `DS.H` declares what those two files need, as their
first comment lists; for DE 0.7 that meant `L_CPP` and three more
functions (`src/DS.H:234-239`). The others are forks of DE's files as they
were when DS began. `SHARED.md` lists exactly what came from where.

---

## 0b. The C you will meet

Each piece of C below appears in DS. One short example of each, copied
from `src/`, with its file and function. Read this first, or come back
to it when a line puzzles you.

**Header guards and `extern`.** Every file includes `DS.H`, wrapped in
`#ifndef DS_H` / `#define DS_H` / `#endif` so a second inclusion is
skipped; DE's two files include `DE.H`, whose one line is `#include
"DS.H"`. `extern` in a header says a variable exists in some other
file. `PANEL.C` makes the two lists, and every file can use them
(`DS.H`, at the top level): `extern List mid, left;`.

**`enum` as bits, and masks.** Each of a file's attributes is one bit,
so the `enum` gives them 1, 2, 4, 8 and 16, and one byte holds them
all. `&` asks whether a bit is set; `|` puts bits together, as
`FA_SPECIAL` does (`DS.H`, at the top level):

```c
enum { FA_DIR = 1, FA_RDONLY = 2, FA_HIDDEN = 4, FA_SYSTEM = 8, FA_LINK = 16 };
#define FA_SPECIAL (FA_RDONLY | FA_HIDDEN | FA_SYSTEM)
```

`gather` in `FS.C` leaves out hidden entries with `e->attr & FA_HIDDEN`.

**Macros with arguments.** The preprocessor pastes the argument in as
text, so each use of it is in brackets (`DS.H`, at the top level):

```c
#define M_PRESSED(ev) ((ev) == M_PRESS || (ev) == M_DOUBLE)
```

**Structs, and `->`.** An `Entry` is one name in a folder: its name,
size, time and attribute bits. A struct can be copied whole with `=`.
`g->v[g->n++] = *e;` in `gather` copies the entry `e` points to into
the next place of the array. From `DS.H`, at the top level:

```c
typedef struct { char name[DS_PATH]; long size; long mtime; unsigned char attr; } Entry;
```

**A pointer to a pointer.** A C function returns one value. `fs_read`
returns 0 or -1, and also gives back an array it made, by writing
through `Entry **out`: `out` is where the caller keeps its pointer
(`FS.C`, `fs_read`):

```c
*out = g.v;
*n = g.n;
```

**A callback with `void *ctx`, and `realloc` growth.** `plat_dir` reads
a folder and calls a function for each entry; it does not know what
the caller keeps. So it passes along a `void *`, an address of any
type, which `gather` turns back into its own `Gather *`. When the array
is full, its room is doubled (`FS.C`, `gather`):

```c
Gather *g = ctx;
...
    g->cap = g->cap ? g->cap * 2 : 64;
    g->v = xrealloc(g->v, g->cap * sizeof *g->v);
```

**`qsort` and a comparison function.** C's `qsort` sorts any array.
It is given the size of one element and a function that compares two
of them, as `const void *`; that function turns them back into entries
(`FS.C`, `entry_cmp`):

```c
const Entry *x = a, *y = b;
int d = fs_order(x, y);
return d ? d : strcmp(x->name, y->name);
```

**A struct of pointers to functions.** `OPS.C` does file work and never
draws. When it must ask ("replace it?"), it calls a function it was
given in an `OpsAsk`. `WORK.C` gives it functions that show boxes;
`test/DSTEST.C` gives it functions that answer as the test set them to
(`WORK.C`, at the top level):

```c
static const OpsAsk asker = { ask_exists, ask_special, ask_progress, ask_original };
```

`OPS.C` calls one only if it is there: `r->ask->progress &&
r->ask->progress(path)`.

**`unsigned char`, and why bytes are unsigned.** A plain `char` is
signed in DJGPP, so a name with the byte 82h (an e with an accent in
code page 437) would hold -126, and `toupper` wants 0 to 255. So the
names are read as unsigned bytes (`FS.C`, `fs_order`):

```c
const unsigned char *s = (const unsigned char *)x->name, *t = (const unsigned char *)y->name;
```

**`static`, on functions and on variables.** At the top of a file,
`static` keeps a function or variable inside that file. Inside a
function, a `static` variable keeps its value between calls: in
`out_of_memory` (`MAIN.C`), `static int busy;` makes sure the screen is
put back only once.

**`const char *const *`.** `ops_run` (declared in `DS.H`) takes a list
of paths as `const char *const *paths`: a pointer to the first of
several pointers, and `ops_run` changes neither those pointers nor the
characters they point to.

**`#ifdef` for the tests, and `(void)x`.** The tests build DS on Linux
with `-DDS_TEST`, and a few lines differ there. On DOS a path is the
file's name; in the tests it is mapped to a folder on the host. The
array `h` is used only in a test build, so `(void)h;` keeps the
compiler from warning that it is unused (`FS.C`, `fs_open`):

```c
char h[DS_PATH + 64];
(void)h;
return fopen(HOST(path, h), mode);
```

`HOST(p, buf)` is `(p)` on DOS and a call to `t_host` in the tests.

**Signals, and `volatile sig_atomic_t`.** `signal` names a function to
run when the program crashes. `crashed` puts the screen back, then
lets the crash go on as it would have. A variable a signal handler
changes is `volatile sig_atomic_t`: a type C promises can be written in
one step, read from memory every time (`MAIN.C`, `crashed`):

```c
static volatile sig_atomic_t busy;
signal(sig, SIG_DFL);
```

**Reaching the hardware: ports and DOS memory.** `outportb` and
`inportb` talk to the VGA's registers, which are I/O ports, not memory
(`DOS.C`, `font_block_0`):

```c
outportb(0x3C4, 0x03);             /* sequencer: character map select */
return (inportb(0x3C5) & 0x3F) == 0;
```

The critical-error handler is 16 bytes of real-mode code, `static const
unsigned char crit_code[16]`, that `crit_install` copies below 1 MB
with `dosmemput`, where DOS can run it.

Where each is met first: a mask (`KBASE`) in chapter 2; `#ifdef
DS_TEST` in 3.1; `extern`, `List` and `unsigned char *mark` in 3.3;
the callback, `qsort` and interrupt 24h in 3.4; `M_PRESSED` in 3.7;
`OpsAsk` in 3.8; `crashed` and the VGA's ports in 3.9.

---

## 1. The map

### What each file is for

| File | Lines | Responsibility |
| --- | ---: | --- |
| `src/DS.H` | 507 | Every shared declaration: keys, the mouse, the platform's calls, the screen, the types (`Entry`, `List`, `OpsAsk`, `OpsResult`), and one comment per call saying what it promises. Read this first. |
| `src/DE.H` | 1 | `#include "DS.H"`, so DE's two files compile unchanged. |
| `src/MAIN.C` | 416 | Start, the main loop, the table of commands (`do_command`), the keys beside the menu items, crash handling, and small helpers (`xrealloc`, `commas`, `mouse_press`). |
| `src/DOS.C` | 987 | The only file that knows about DOS: the BIOS screen and keyboard, the mouse driver, the colour registers, the font, 50 lines, running programs, reading folders, DOS's critical-error handler. |
| `src/SCREEN.C` | 241 | DE's. The screen as an array of cells in memory, the drawing calls (`put`, `text`, `fill`, `box`), and the colour themes. |
| `src/SYNTAX.C` | 1001 | DE 0.7's. Syntax colours for C, C++, assembly, Pascal, BASIC, batch, make and .ini, a line at a time, and which language a file is (`lang_of`, and `lang_of_text` for a `.H`). DS uses it in the preview. |
| `src/FS.C` | 357 | Paths, reading and sorting a folder, reading the start of a file, the one `.ini` reader, and thin wrappers over C's file calls for the file work. |
| `src/PANEL.C` | 764 | The three columns: the two `List`s, going in and up, type to find, the drives list, the mouse over the columns, which column has the focus, drawing them, and the status row. |
| `src/KIND.C` | 151 | What a file is, from its name: its kind, what DS calls it, what Enter does, its colour. |
| `src/PREVIEW.C` | 526 | The right column's contents, the cache that keeps it from reading the disk on every draw, and scrolling it. |
| `src/OPEN.C` | 233 | Enter on a file, F4 (DE), F9 (build), File > Run, the DOS prompt, and leaving DOS in the shown folder. |
| `src/UI.C` | 810 | The menu bar and menus, the status and key rows, message boxes and questions, the progress line, a short list, a line to type, the manual viewer. |
| `src/WORK.C` | 462 | File work's talking side: marks, carrying, the questions, the reports, paste, delete, rename, new folder. |
| `src/OPS.C` | 1026 | File work's doing side, with no screen code: copy, move, delete, rename, new folder, and all the safety rules. |
| `src/ICONS.C` | 338 | The icon pictures, which character codes carry them, and `icon_put`. |
| `src/CONFIG.C` | 188 | `DS.INI`: read at start, written when a View setting changes. |
| `src/MANUAL.H` | 421 | `DS.TXT` as C strings, made by `make`. Never edit it by hand. |
| `test/HOSTPLAT.C` | 406 | A stand-in for `DOS.C` on Linux: scripted keys, a remembered screen, drives that are folders. |
| `test/DSTEST.C` | 4453 | 719 checks, in one section per part of DS. |
| `test/run.sh`, `Makefile` | | How the tests and DS are built. |

### How they depend on each other

```
                 MAIN.C  (the loop, do_command)
                /   |    \          \
           UI.C  PANEL.C  OPEN.C   WORK.C ---- OPS.C
             |    |   \      |        |          |
             |  PREVIEW.C  KIND.C    |          |
             |    |    \    |        |          |
             +----+-- SCREEN.C ICONS.C          |
                  |    SYNTAX.C                  |
                  +------------ FS.C ------------+
                                 |
          ---------------- the platform (DS.H) ----------------
                DOS.C on DOS            test/HOSTPLAT.C on Linux
```

Everything above the dashed line is plain C. Only the bottom row knows
what machine it runs on.

### The order to read them in

1. `src/DS.H`, whole. It is the table of contents of the program.
2. `src/MAIN.C`: `ds_main` (line 381), `ds_step` (350), `ds_key` (309).
3. `src/SCREEN.C`: `put`, `text`, `fill`, `show`. Short, and everything
   draws through it.
4. `src/PANEL.C`, then `src/FS.C` and `src/KIND.C`, then `src/PREVIEW.C`.
5. `src/UI.C`: `box_run` (408) and `menu_run` (151) are the patterns every
   dialog follows.
6. `src/OPEN.C`, then the running-programs part of `src/DOS.C`
   (`plat_run`, line 724).
7. `src/OPS.C` (top comment first), then `src/WORK.C`. Chapter 3.8 is a
   guide.
8. `src/ICONS.C`, then the character-shapes part of `src/DOS.C`
   (lines 196-309), then `src/CONFIG.C`.
9. `test/HOSTPLAT.C`, then the harness at the top of `test/DSTEST.C`
   (lines 1-224).

---

## 2. The journey of one key press

Follow one press of the Down arrow, from the keyboard to the screen.

```
keyboard -> BIOS buffer -> plat_key (DOS.C) -> translate -> DK_DOWN
         -> ds_step (MAIN.C) -> ds_key -> ui_menu_key: not mine (-1)
         -> panel_key (PANEL.C) -> panel_move: mid.cur + 1
         -> next ds_step: ds_paint -> panel_draw -> column, preview_draw
            (all into the array scr)
         -> show (SCREEN.C) -> plat_show (DOS.C) -> only changed rows to video memory
```

### Step 1: the keyboard (DOS.C)

The BIOS keeps keys in a small ring buffer in low memory, with a "head"
(next key to read) and a "tail" (where the next key goes). DS reads those
two words directly from memory instead of asking the BIOS, because every
BIOS call from protected mode is a trip to real mode and back, which is
slow, under DOSBox-X most of all (the comment at `src/DOS.C:8-12` says so).

`plat_key` loops until something happens (`src/DOS.C:624-636`):

```c
int plat_key(void)
{
    for (;;) {
        __dpmi_regs r;
        if (key_waiting()) {
            int k;
            memset(&r, 0, sizeof r);
            r.h.ah = 0x10;             /* read it, extended keys too */
            bios(0x16, &r);
            k = translate(r.x.ax);
            if (k != DK_NONE)
                return k;
            continue;
        }
```

`__dpmi_regs` holds a copy of the processor's registers. (DJGPP declares
it as a union of **struct**s, so `r.x.ax` and `r.h.ah` are two views of the
same bytes: the whole 16-bit `AX`, and its high byte `AH`.)
DS fills in `AH = 10h` and calls **interrupt** 16h, the BIOS keyboard
service, through `bios()` (`src/DOS.C:65`), which uses `__dpmi_int` to run
the interrupt in real mode. The answer comes back in `AX`: the **scan
code** (which physical key) in the high byte, the character in the low
byte. If no key is waiting, the same loop polls the mouse driver
(`src/DOS.C:638-671`) and then calls `__dpmi_yield()` so DOSBox-X can rest.

`translate` (`src/DOS.C:548`) turns the BIOS's pair into one of DS's key
codes. Arrows have no character (0, or E0h on the separate arrow keys), so
the scan code decides (`src/DOS.C:550-556`):

```c
    int scan = (ax >> 8) & 0xFF, ch = ax & 0xFF, f = shift_flags();
    int shift = (f & 3) ? KM_SHIFT : 0;
    if (ch == 0 || (ch == 0xE0 && scan != 0)) {
        int a;
        switch (scan) {
        case 0x48: return DK_UP | shift;
        case 0x50: return DK_DOWN | shift;
```

DS's keys are plain `int`s, defined in `src/DS.H:17-34`. A character is
itself (32-255); special keys start at `DK_UP = 0x100`; and Shift, Ctrl
and Alt are added as separate bits: `KM_SHIFT 0x1000`, `KM_CTRL 0x2000`,
`KM_ALT 0x4000`. So a key is a small number with flag bits on top, and
`KBASE(k)` (`k & 0x0FFF`) strips the flags. This is why Ctrl+C can be
written `KM_CTRL | 'C'`: the BIOS gives Ctrl+C as character 3, and
`src/DOS.C:605` maps every control character back to its letter:

```c
    if (ch < 32) return KM_CTRL | ('@' + ch) | shift;     /* Ctrl-A is 1 */
```

(`'@'` is 64 and `'A'` is 65, so `'@' + 1` is `'A'`, and `'@' + 3` is `'C'`.)

### Step 2: the main loop (MAIN.C)

The whole program is this loop, run until `running` is 0
(`src/MAIN.C:350-357`, called from `ds_main` at line 403):

```c
void ds_step(void)
{
    if (!plat_pending()) {
        ds_paint();
        show(0, 0, 0);
    }
    ds_key(plat_key());
}
```

Draw, then wait for a key, then act on it. The `if` is a small but
important idea: DS draws only when no key is already waiting. If you hold
Down, keys arrive faster than a full screen can be drawn; DS takes them
all first and draws once, so the selection never runs on after you let go
(`plat_pending`'s comment, `src/DOS.C:610-612`).

`ds_key` decides who gets the key, in a fixed order
(`src/MAIN.C:309-322`):

```c
void ds_key(int k)
{
    int cmd = ui_menu_key(k), i;
    if (cmd >= 0) {                    /* the menus had the key */
        if (cmd != C_NONE)
            do_command(cmd);
        return;
    }
    if (k == DK_MOUSE) {
        ds_mouse();
        return;
    }
    if (panel_key(k))
        return;
```

1. The menus (`ui_menu_key`, `src/UI.C:277`). For F10, Alt+F and the
   like it runs the menu and returns the command chosen; for any other
   key it returns -1 and does nothing.
2. A mouse event goes to `ds_mouse`.
3. The columns (`panel_key`): moving, finding, going in and up.
4. Last, the table `shortcuts` (`src/MAIN.C:227-236`): the keys shown
   beside menu items, such as F8 for Delete. Each maps to a **command**
   (`C_DELETE`), and `do_command` (`src/MAIN.C:166`) is one `switch` over
   all commands. A menu item and its key therefore run exactly the same
   code.

### Step 3: the panel (PANEL.C)

`panel_key` (`src/PANEL.C:530`) first checks which column has the
**focus** (since 0.2 the preview can take it, to be scrolled; chapter
3.5). With the file list's focus, as here, it handles Down in one line
(`src/PANEL.C:562`), `case DK_DOWN: panel_move(mid.cur + 1); break;`,
and `panel_move` keeps the number inside the list (`src/PANEL.C:273-280`):

```c
void panel_move(int i)
{
    if (i > mid.n - 1)
        i = mid.n - 1;
    if (i < 0)
        i = 0;
    mid.cur = i;
}
```

That is all a key does: it changes a number. `mid` is the middle column's
`List` (chapter 3.3) and `cur` is the selected entry. Nothing is drawn
yet. The next time round the loop, drawing reads `mid.cur` and draws what
it says. This split (keys change the **model**, drawing reads it) is why
DS can draw the same screen under any dialog, at any time, without the
dialog knowing anything about the columns.

### Step 4: drawing (MAIN.C, PANEL.C, SCREEN.C)

`ds_paint` (`src/MAIN.C:268`) draws everything, from nothing, every time:
the bar (`ui_bar`), the desktop (`fill`), the columns (`panel_draw`), the
status row (`panel_status`) and the key row (`ui_keys`). `panel_draw`
(`src/PANEL.C:718-731`) draws the three columns:

```c
void panel_draw(void)
{
    int r = DESK_TOP, h = DESK_ROWS, rc = LEFT_W + MID_W, rw = SC - rc, top, n;
    const Entry *e = panel_sel();
    check_focus();
    column(&left, r, 0, h, LEFT_W, 0, !mid.dir[0] ? "" : left.dir[0] ? left.dir : "Drives", 0);
    column(&mid, r, LEFT_W, h, MID_W, 1, mid.dir, !panel_focus);
    fill(r + 1, rc + 1, h - 2, rw - 2, ' ', attr[A_TEXT]);
    border(r, rc, h, rw, attr[panel_focus ? A_ACTIVE : A_FRAME], panel_focus);
    title(r, rc, rw, e ? e->name : "");
    preview_draw(r + 1, rc + 1, h - 2, rw - 2);
    if (preview_bar(&top, &n))
        scroll_bar(r + 1, rc + rw - 1, h - 2, n, top);
}
```

The last argument of `column` and `border` says whether that column has
the focus: its frame is then drawn with double lines (chapter 3.5).

None of this touches the real screen. Every drawing call ends in `put`
(`src/SCREEN.C:135-139`), which writes one cell into the array `scr`:

```c
void put(int r, int c, int ch, int a)
{
    if (r >= 0 && r < SR && c >= 0 && c < SC)
        scr[r * SC + c] = (unsigned short)((ch & 0xFF) | (a & 0xFF) << 8);
}
```

### Step 5: the screen (SCREEN.C, DOS.C)

`show` (`src/SCREEN.C:238-241`) hands the whole array to the platform:

```c
void show(int row, int col, int cursor)
{
    plat_show(scr, row, col, cursor);
}
```

and `plat_show` (`src/DOS.C:482-498`) writes only the rows that changed
since last time:

```c
void plat_show(const unsigned short *cells, int row, int col, int cursor)
{
    int r, hidden = 0, n = cols * 2;
    for (r = 0; r < rows; r++) {
        const unsigned short *line = cells + r * cols;
        if (shown && !memcmp(shown + r * cols, line, n))
            continue;
        if (has_mouse && !hidden) {
            mouse_call(2, NULL, NULL, NULL);
            hidden = 1;
        }
        ScreenUpdateLine(line, r);
        if (shown)
            memcpy(shown + r * cols, line, n);
    }
    if (hidden)
        mouse_call(1, NULL, NULL, NULL);
```

`shown` is a copy of what is on the glass. A row that is the same is
skipped; a changed row is copied to video memory with DJGPP's
`ScreenUpdateLine`. The mouse pointer is hidden (driver function 2) while
rows are written and shown again (function 1) after, because the mouse
driver draws its pointer into video memory itself and would otherwise
leave a stale pointer behind. For one Down press, usually only two list
rows, the preview, the status row and perhaps the scroll bar change.

So "draw everything, show only the difference" gives simple drawing code
and a fast screen at once.

---

## 3. The parts, one chapter each

### 3.1 The platform split

**The problem.** DS must talk to DOS, the BIOS, the VGA and a mouse
driver. None of that exists on Linux, where the tests run. If DOS calls
were spread through the program, no part of it could be tested without a
real DOS.

**How.** `src/DS.H:53-79`, `131` and `136-168` declare a short list of
platform calls: `plat_init`, `plat_done`,
`plat_rows`, `plat_cols`, `plat_show`, `plat_key`, `plat_pending`,
`plat_ms`, `plat_palette`, `plat_shapes`, `plat_shapes_done`,
`plat_lines`, `plat_dir`, `plat_stat`, `plat_set_attr`, `plat_free`,
`plat_long_names`, `plat_drives`, `plat_cwd`, `plat_drive_dir`,
`plat_true_name`, `plat_run`, `plat_chdir`, `plat_which`. Each has a
comment saying what it promises. Two files keep those promises:

- `src/DOS.C`, with BIOS interrupts, VGA ports and DJGPP's library.
- `test/HOSTPLAT.C`, with Linux calls and test hooks.

The Makefile links `DOS.C` into `DS.EXE`; `test/run.sh` links
`HOSTPLAT.C` into the test program instead. The rest of the source is the
same in both.

```
             DS.H  (the promises)
            /                  \
       DOS.C                    HOSTPLAT.C
  INT 10h, 16h, 21h, 33h        keys from a script
  VGA ports, DJGPP libc         a remembered screen
  real DOS folders              drives = folders under a test root
```

**Why this way.** It is the oldest trick for testable programs: put the
outside world behind a small interface, and give the tests a fake one.
The cost is discipline: anything DOS-specific must go into `DOS.C`, even a
small thing. Task 2 added four platform calls (`plat_dir`, `plat_drives`,
`plat_cwd`, `plat_drive_dir`) rather than let `FS.C` call DOS directly
(`docs/superpowers/records/task-2-report.md`, "Differences from the
brief").

Two smaller points:

- `DOS.C` cannot be run on Linux, but `test/run.sh` still compiles it
  with `-fsyntax-only` against **stubs** of DJGPP's headers
  (`test/stubs/`), so a typo in `DOS.C` is caught on Linux.
- A few places outside the platform know about the tests, under
  `#ifdef DS_TEST`: `FS.C`'s `open_file` and `HOST` macros
  (`src/FS.C:129-136`, `227-232`) map a DS path to a host path, and the
  fault hooks of chapter 5 live in `FS.C` and `OPS.C`. A normal build
  compiles none of that.

### 3.2 The screen as an array of cells

**The problem.** Drawing must be cheap, easy to reason about, and the same
on DOS and in the tests.

**How.** The PC's text screen is already an array: in mode 3, video memory
at B8000h holds one 16-bit **cell** per character position, the character
in the low byte and its **attribute** (colour) in the high byte. DS keeps
its own array of the same shape, `scr` (`src/SCREEN.C:9`), of `SR` rows by
`SC` columns, and draws only into that.

The cell for row `r`, column `c` is element `r * SC + c`, row after row.
On 80 columns, row 2, column 5 is cell 2 · 80 + 5 = 165.

An attribute is a foreground colour plus 16 times a background colour
(`src/SCREEN.C:2-3`): 16 colours each, so 4 bits each.

```
 attribute 0x1E  =  0001 1110
                    ^^^^ ^^^^
                    bg 1 fg 14   (yellow on blue: DS's normal text in Borland blue)
 cell = 'A' | 0x1E << 8 = 0x1E41
```

The drawing calls (`src/SCREEN.C:135-236`) are all built on `put`:
`text` writes a string, `fill` a rectangle (clipped to the screen,
`src/SCREEN.C:183-186`), `border` and `box` a frame, `hot` a label with a
`~X~` hot letter in a second colour, and `shadow` darkens the cells under
and right of a window by keeping each cell's character and setting its
attribute to 08h, dark grey on black (`src/SCREEN.C:228`).

**Colours and themes.** The colours are named by role, not value: `attr[A_TEXT]`,
`attr[A_MENU]` and so on (`src/DS.H:182-189`). `theme_set`
(`src/SCREEN.C:95`) fills `attr[]` from one of three rows of a table
(`src/SCREEN.C:21-30`). Inside DOSDev, `DOSDEV_PALETTE` holds 96 hex
digits (16 colours × 3 bytes) and DS gives the VGA's 16 colours those
values with `plat_palette`. Whether the palette is light or dark is
decided by a weighted sum of squares (`src/SCREEN.C:78-82`):

```
 light  if  0.2126 R² + 0.7152 G² + 0.0722 B²  >  0.5 · 255²
```

with the weights multiplied by 10,000 so the sum stays in integers
(2126 + 7152 + 722 = 10,000). Green counts most because the eye is most
sensitive to it; squaring stands in for the screen's gamma. On the DOS
side, the VGA's colour registers (its **DAC**) take 6-bit values, so
`pal_show` divides each 8-bit value by 4 with `>> 2`
(`src/DOS.C:154`).

**Why this way.** A buffer in memory makes drawing order irrelevant (a
dialog simply draws over the columns), lets the tests read the "screen"
as an array (`t_screen` in `HOSTPLAT.C`), and lets `plat_show` send only
the difference. `SCREEN.C` is DE's file, kept byte-identical so both
programs share one tested implementation (`test/shared.sh` checks).

### 3.3 The three columns and the List type

**The problem.** Show a folder of any size, with the folder above it, and
move through thousands of entries with no delay.

**How: the List.** `src/DS.H:413`:

```c
typedef struct { char dir[DS_PATH]; Entry *e; int n, cur, top; unsigned char *mark, *kind; } List;
extern List mid, left;
```

- `dir` is the folder's path, `"D:\PROJ"`.
- `e` is a **pointer** to an array of `n` entries (`Entry`, `src/DS.H:86`:
  name, size, time, attribute bits), read once and sorted.
- `cur` is the selected entry and `top` the first one on screen.
- `mark` has one byte per entry, 1 when marked.
- `kind` has one byte per entry, its `K_` kind once known, `0xFF` before.

`set_list` (`src/PANEL.C:91-104`) fills one in; `panel_go`
(`src/PANEL.C:167-200`) reads the folder into `mid` and its parent into
`left`, and selects in `left` the folder you are in. At a drive's root,
`left` is the list of drives instead (`drives_list`, line 117), with an
empty `dir`, and that is how the rest of the code knows it is looking at
drives.

The `kind` array is a **cache**. Finding a folder's kind means asking the
disk whether it holds `project.ini`. `list_kind` (`src/PANEL.C:109-114`)
does that only the first time a row is drawn:

```c
static int list_kind(List *l, int i)
{
    if (l->kind[i] == 0xFF)
        l->kind[i] = (unsigned char)kind_of(l->dir, &l->e[i]);
    return l->kind[i];
}
```

So a folder of 5,000 entries costs at most 20 disk checks (the rows you
see), not 5,000; files need none. The header of `PANEL.C` (`src/PANEL.C:8-11`) states the rule: a
folder is read once, keys only move the cursor, and only the rows on the
screen are drawn.

`panel_gen` (`src/PANEL.C:20`) goes up by one every time a folder is read
into the lists. Other parts keep the value they last saw and compare: if
it changed, what they cached is stale. `OPEN.C` uses it for the project
lookup (`src/OPEN.C:141-171`), and `PREVIEW.C` for its cache (3.5).

**How: the layout, with the arithmetic.** On 80 columns the widths are
fixed, `LEFT_W 16` and `MID_W 31` (`src/PANEL.C:34-35`), and the preview
gets the rest: `rw = SC - (16 + 31)`, which is 33 on 80 columns and
more on a wider screen. Each column has a one-cell frame on each side, so
the middle column's inside is 31 − 2 = 29 cells, and `column`
(`src/PANEL.C:667`) divides them:

```
 middle row, 29 cells:   ▸ ▒▒ NAME........ _ SIZE. __ DATE..
                         1  2      12      1   5   2    6     = 29
 so the name gets  nw = iw - 17 = 29 - 17 = 12   (exactly an 8.3 name: 8 + 1 + 3)
 left column inside:  16 - 2 = 14 = 1 marker + 2 icon + 11 name   (nw = iw - 3)
```

The size is right-aligned to end 8 cells before the right edge
(`x + iw - 8 - strlen(s)`, `src/PANEL.C:705`) and the date to end at the
edge (`x + iw - strlen(s)`, line 708). The test harness writes the same
numbers down as screen columns: name at 20-31, size at 33-37, date at
40-45 (`test/DSTEST.C:562-564`).

Vertically (`src/DS.H:247-253`): row 0 is the bar, the last row the keys,
the one above it the status row, and the desktop the `SR − 3` rows
between. A column's frame takes the desktop's height, and its list has two
rows fewer (`list_rows`, `src/PANEL.C:43-46`):

```
 25 lines: desktop 25 - 3 = 22 rows, list 22 - 2 = 20 rows
 50 lines: desktop 50 - 3 = 47 rows, list 47 - 2 = 45 rows   (25 more; test_lines checks this)
```

**How: keeping the cursor in view.** `column` adjusts `top` before
drawing (`src/PANEL.C:675-684`): if `cur` is above the window, `top =
cur`; if below, `top = cur − rows + 1`; then `top` is clamped to
`0 … n − rows`. Keys never touch `top`; drawing fixes it. This is why
`panel_move` can be four lines.

**How: the scroll bar thumb, in half rows.** `scroll_bar`
(`src/PANEL.C:639-657`) draws arrows at both ends and a track between,
`h − 2` cells tall. The thumb is one cell tall, but it moves in half
cells: at a half-way place it is drawn as the lower half block (DCh) in
one cell over the upper half block (DFh) in the next.

```c
        span = 2L * (h - 2) - 2;       /* the half rows the thumb's top can be at */
        pos = (span * top + (n - rows) / 2) / (n - rows);
        if (pos % 2 == 0)
            put(r + 1 + (int)(pos / 2), c, CH_BLOCK, a);
        else {
            put(r + 1 + (int)(pos / 2), c, CH_LOWER, a);
            put(r + 2 + (int)(pos / 2), c, CH_UPPER, a);
        }
```

`n` is how many lines there are and `top` the first in view. Since 0.2,
`scroll_bar` takes those two numbers rather than a `List`, so the same
function draws the preview's scroll bar too (`panel_draw`, above).

The arithmetic: the track has `2(h − 2)` half rows. The thumb is 2 half
rows tall, so its top can be at half row 0 up to `2(h − 2) − 2`; call that
`span`. `top` runs from 0 to `n − rows`. A straight-line map from one
range to the other is

```
 pos = span · top / (n - rows)
```

and adding half the divisor, `(n − rows)/2`, before the integer division
rounds to the nearest whole number instead of down. An even `pos` is a
whole cell (`pos/2` cells down the track); an odd one straddles two.

A worked example from the tests (`test_scroll_halves`,
`test/DSTEST.C:4218`): the folder BIG has `n = 5000`, the list has
`rows = 20`, so the track is 18 cells and `span = 2 · 18 − 2 = 34`. After
eight PgDn, `cur = 160` and `top = 141`:

```
 pos = (34 · 141 + 4980/2) / 4980 = (4794 + 2490) / 4980 = 7284 / 4980 = 1
```

`pos` is odd, so the thumb is half in the track's first cell and half in
its second (rows 3 and 4 on the screen), which is exactly what the test
checks. At End, `top = 4980` and `pos = 34`: a whole block in the last
cell.

The mouse runs the map the other way: a press on track cell `row − 1`
(of `rows − 2` cells, numbered 0 to `rows − 3`) selects entry
`(row − 1)(n − 1)/(rows − 3)` (`src/PANEL.C:361`).

**How: type to find.** A printable key other than Space is added to
`find` if some name starts with the result (`find_key`,
`src/PANEL.C:513-528`), and the selection jumps there. The text is
forgotten after `FIND_MS` (1000 ms) with no key, by comparing `plat_ms()`
values (`src/PANEL.C:545-546`). Space is never part of it: by a ruling
before the build, Space always marks (`docs/superpowers/records/ledger.md`,
pre-flight table). The cost, written in the ruling: you cannot type-find
past a space in a long name.

**How: reading again.** `panel_reread` (`src/PANEL.C:220`) reads the shown
folder again after anything that may have changed it, keeping the
selection by name and the marks on names still there. The marks are
matched in one pass (`src/PANEL.C:246-256`), like two sorted card piles:
both lists are in `fs_order`, so whichever entry comes first steps on.
That is `n + m` steps instead of `n · m`. This merge came from the final
review (`final-findings.md` item 6): the first version looked up each
marked name separately. If the folder is gone, `panel_reread` climbs to
the nearest folder above that can be read.

### 3.4 Reading a folder, and DOS's critical errors

**The problem.** Read a folder's entries, sorted folders first and then
by name, from DOS's own calls on DOS and from Linux's in the tests. And
never let DOS stop the program to ask "Abort, Retry, Fail?".

**How: a callback.** The platform does not build an array. It calls a
function you give it once per entry (`src/DS.H:140`):

```c
int  plat_dir(const char *dir, int (*each)(const Entry *e, void *ctx), void *ctx);
```

`each` is a **function pointer**, and `ctx` a `void *` passed through to
it untouched, so the callback can find its own data. `fs_read`
(`src/FS.C:92-107`) passes `gather` (`src/FS.C:58-69`) with a `Gather`
struct as `ctx`; `gather` appends to a growing array, doubling its
capacity when full, so 5,000 entries need eight
`xrealloc` calls (64, 128, ... 8,192), not 5,000. `fs_ready` (`src/FS.C:116`) passes
`first_only`, which returns 1 at once, so "can this folder be read?"
costs one entry.

On DOS, `plat_dir` (`src/DOS.C:835`) uses DJGPP's `findfirst` and
`findnext`, which give the name, size, date and attributes in one call,
with long names where DOS has them. DOS's date and time are packed into
16-bit words; `dos_time` (`src/DOS.C:796-808`) unpacks them with shifts
and masks (the year is 7 bits counted from 1980, the seconds 5 bits
counting in twos).

**How: sorting.** `fs_read` sorts with C's `qsort` and `entry_cmp`
(`src/FS.C:85-90`), which uses `fs_order` (folders first, then names
compared by their capitals) and breaks ties with `strcmp`, so two names
that differ only in case always come out in the same order. `fs_order`
alone (no tie-break) is public because `panel_reread`'s merge needs the
same order.

**How: no "Abort, Retry, Fail".** When a drive is not ready (an empty
floppy drive), DOS calls interrupt 24h, the **critical-error** handler.
The usual one prints "Abort, Retry, Fail?" over whatever is on the screen
and waits. DS replaces it, while DS has the screen, with 16 bytes of
real-mode machine code (`src/DOS.C:379-390`):

```
    test ah, 08h ; jnz fail ; test ah, 20h ; jnz ignore
    fail: mov al, 3 ; iret
    ignore: mov al, 0 ; iret
```

DOS passes, in AH, which answers it allows; bit 3 (08h) means Fail is
allowed and bit 5 (20h) Ignore. The handler answers Fail (AL = 3) when it
can, so the DOS call that met the error simply fails, and DS shows its
own message ("can't be read"). `crit_install` (`src/DOS.C:394-413`)
copies those bytes into a block of DOS memory below 1 MB
(`__dpmi_allocate_dos_memory`, `dosmemput`) and points interrupt vector
24h at it.

**Why this way.** The handler must be real-mode code because DOS calls it
in real mode; a C function compiled by DJGPP is 32-bit protected-mode
code. It is installed for the whole time DS has the screen, not only
around folder reads, so the preview's file reads and the file work are
covered too (`task-2-report.md`, "Differences from the brief"). It is
taken out while a program DS starts is running (`leave_screen`,
`src/DOS.C:696-700`), so that program sees DOS's usual question, and put
back after (`come_back`, line 721). DOS itself restores vector 24h from
the program's **PSP** when DS ends, in any way.

Drives are found without touching a disk: `plat_drives`
(`src/DOS.C:870-884`) asks DOS to make each letter current and checks
whether it did. B: is listed only when the BIOS equipment word says there
are two floppy drives, because on a one-floppy PC DOS treats B: as a
second name for A: and asks you to swap disks.

### 3.5 Kinds and the preview

**The problem.** Say what each file is, what Enter will do with it, and
show its inside on the right, without making the keys slow.

**How: kinds.** `kind_of` (`src/KIND.C:47-68`) decides from the name
alone, except for one disk check: a folder holding `project.ini` is a
DOSDev project. The extension lists are strings with a space on each
side of every entry, `" C H CPP CXX CC HPP HH HXX ASM INC S PAS PP BAS MAK "`
(`src/KIND.C:44`; the C++ extensions are DE's, since 0.2.1), and `ext_in` (`src/KIND.C:23-39`) looks for the
extension with a space before and after it, so `C` does not match inside
`CPP`. An extension that holds a space matches nothing (a fix in 0.2,
chapter 7.3). The kind then answers three questions in three small `switch`es:
its name (`kind_name`), what Enter does (`kind_enter`, one of `E_ENTER`,
`E_EDIT`, `E_RUN`, `E_ASK`, `E_SHOW`), and its colour (`kind_attr`).

The status row joins these (`panel_status`, `src/PANEL.C:736`):
`C source · 9,214 bytes · Enter opens it in DE`. The thousands commas come
from `commas` (`src/MAIN.C:69-79`), which writes a comma after a digit
when the number of digits still to come is a multiple of 3:
`(n − 1 − i) % 3 == 0`.

**How: the preview and its cache.** `preview_draw`
(`src/PREVIEW.C:508-526`) shows one of four things: a file's lines, in
syntax colours; a folder's entries; a project's `name`, `output` and
`template`, then its entries; or the facts (kind, size, date, attributes).
What it read is kept in one static struct, `pv` (`src/PREVIEW.C:50-78`),
and is used again as long as `kept` (`src/PREVIEW.C:106-111`) says it is
still the same thing:

```c
    return pv.valid && pv.gen == panel_gen && !strcmp(pv.path, path) && pv.size == e->size && pv.mtime == e->mtime
           && pv.attr == e->attr && (pv.what != P_TEXT || pv.all || pv.lines >= lines)
           && ((pv.what != P_FOLDER && pv.what != P_PROJECT) || pv.hidden == cfg_hidden);
```

Same path, size, time and attributes, read for at least as many lines as
needed, read with the same hidden setting, and read since the last folder
read (`panel_gen`). The `panel_gen` part came from the 0.1 final review
(`final-findings.md` item 3): on a FAT drive a folder's date does not
change when a file is added to it, so size and time alone left a folder's
preview stale after Ctrl+R.

This matters because DS draws a lot. Every dialog and menu draws the whole
of DS beneath itself on every key (3.7). Without the cache, each of those
draws would read the file again. A test counts it: drawing the same
selection under a dialog, twice, reads the file once
(`test_preview_limits`, `test/DSTEST.C:1088-1089`).

**How: reading a new selection.** `load` (`src/PREVIEW.C:188-216`) calls
`read_text` (`src/PREVIEW.C:151-186`), which asks `fs_load`
(`src/FS.C:140-164`) for at most `PV_MAX`, 65,536 bytes
(`src/PREVIEW.C:41`), and only for as many lines as the column has rows.
`fs_load` reads in 4,096-byte pieces and stops as soon as it has that many
line ends. A normal source file costs one piece. A one-megabyte file with
no line ends costs exactly 64 KB, never the whole file; a test checks
that exactly 65,536 bytes are read (`test/DSTEST.C:1080-1083`). Two more
rules in `read_text`: a zero byte in the first 512 bytes means "not text"
(`PV_TEXT`, lines 42 and 165-169), and byte 1Ah, DOS's old end-of-text
mark, ends the text (lines 177-183). Then `index_lines`
(`src/PREVIEW.C:127-147`) records where each line starts, in `pv.start`.

**How: never holding up keys.** If the selection changed and a key is
already waiting, the preview is not read at all; the column stays blank
until the keys stop (`preview_ready`, `src/PREVIEW.C:433-437`):

```c
    if (!kept(path, e, h)) {
        int same = pv.valid && !strcmp(pv.path, path), was = pv.top;
        if (plat_pending() && !force)
            return 0;
        load(path, e, panel_sel_kind(), h);
```

(`force` is for Tab, which needs the answer now; see below.)

**Why this way.** The rule from `task-3-report.md` ("The plat_pending
choice"): keys that are waiting never wait on a preview read. Holding
Down through a folder of source files reads only the file you stop on.
One ruling worth knowing: batch files are previewed as text, though the
brief listed only source and text, because their lines are what you want
to see when choosing between Run and Edit (`ledger.md`, Task 3).

`draw_text` (`src/PREVIEW.C:314-341`) expands a tab to the next multiple
of 4 columns: a tab at column `x` becomes `4 − x mod 4` spaces. It colours
each line with `syn_line` from `SYNTAX.C`, which takes the state at the
start of the line (inside a comment or not) and returns the state at its
end, so a comment that spans lines stays coloured.

**How: which language (new in 0.2.1).** The colours depend on the
language, and DS takes DE's choice so that a file looks the same in both.
For most files the name decides (`lang_of`: `.CPP` and the other C++
extensions are C++, `.C` is C). A `.H` can be either, so DE 0.7 looks at
its text: `lang_of_text` calls it C++ when a line in its first 4 KB starts
with `class`, `namespace`, `template <` or `#include <name>` with no dot,
outside a comment. `read_text` asks it once the file is read
(`src/PREVIEW.C:170`) and keeps the answer in `pv.lang`, which `draw_text`
and `state_at` use (`src/PREVIEW.C:317`). The preview reads only the start
of a file at first, so is the start enough? It is: `fs_load` reads in
4,096-byte pieces and only then checks for line ends, so even the first
read holds the first 4 KB, or the whole of a smaller file, and the choice
is the one DE makes from the whole file. It is made again whenever the
file is read again (on the first scroll, or after Ctrl+R), from the same
first 4 KB. A test (`test_preview_cpp`, `test/DSTEST.C:2323`) shows both
edges: a `.H` longer than 4 KB with `class` on line 300 is C++ from its
first screen, and one with `class` only after its first 4 KB stays C.
The choice is made before a 1Ah byte cuts the text, as DE's `buf_load`
also looks at the bytes as they are on the disk.

**How: C++ raw strings.** C++ has strings that run over lines,
`R"x( ... )x"`, ended only by `)` and the same delimiter (`x` here). DE
0.7's `syn_line` gives each delimiter its own state number, from 4
(`S_RAW`) up to 255, so a line's state says not only "inside a raw string"
but which one. That is why `pv.state` must hold a whole byte, as it
already did (`unsigned char`, `src/PREVIEW.C:71`), and why nothing in
`PREVIEW.C` may assume a state is small: it never does, it only stores
and passes them back. The numbers are kept in a table inside `SYNTAX.C`
for as long as DS runs, so a state means the same on every line, and the
kept states stay right while the preview is scrolled.

#### Scrolling the preview (new in 0.2)

**The problem.** In 0.1 the preview showed a file's first screen and no
more. In 0.2 you can scroll it, without the keys that move the file list
getting new meanings, and without making the list slower.

**How: the focus.** `panel_focus` (`src/PANEL.C:21`, declared in
`src/DS.H:434-437`) says which column gets the moving keys: 0 the file
list, 1 the preview. Tab gives the preview the focus through `give_focus`
(`src/PANEL.C:54-62`), but only when it can scroll, that is when it holds
more than fits (`preview_can_scroll`, `src/PREVIEW.C:455-458`); the facts
of a program never do, and on them Tab does nothing. `give_focus` remembers
the path of the selection it was given on, in `focus_path`, and clears the
find text. While the preview has the focus, the top of `panel_key`
(`src/PANEL.C:533-544`) sends the moving keys to it:

```c
    focus_moved();
    if (panel_focus) {
        /* The preview has the focus: the keys that move scroll it, and
         * the list's own keys (letters to find, Space, Backspace, Right)
         * do nothing. Enter, F2 and the rest act as from the list. */
        if (k == DK_TAB || k == DK_LEFT || k == DK_ESC) {
            panel_focus = 0;
            return 1;
        }
        if (preview_key(k) || (k >= ' ' && k < 256) || k == DK_BACKSPACE || k == DK_RIGHT)
            return 1;
    }
```

Tab, Left and Esc give the focus back. `preview_key`
(`src/PREVIEW.C:493-506`) takes Up, Down, PgUp, PgDn, Home and End. The
list's own keys (letters, Space, Backspace, Right) are swallowed, since
each would change the selection or the folder, which the design keeps to
the list (`ds-0.2-report.md`, "Where I differed"). Every other key falls
through, so Enter, F4, the menus and Alt+X work as from the list.

**How: scrolling by lines.** What the preview shows is a list of lines,
and `pv.top` is the first in view. For a file the lines are its lines
(found by `index_lines`); for a folder, its entries, with a project's facts
as its first lines, so they scroll away (`total`, `src/PREVIEW.C:264-273`).
`preview_to` (`src/PREVIEW.C:482-491`) moves `top` and keeps it between 0
and `max_top` (`src/PREVIEW.C:276-280`), which is `total − rows`: at the
end, the last line is on the last row. PgUp and PgDn move a screen less
one line (`page = ph − 1`), so one line of the old view stays as a
landmark. End asks for line `PV_MAX × 2`, past any possible end, and lets
the clamp stop it.

**How: reading more only when asked.** A new selection is still read only
for its first screen, exactly as in 0.1, so moving through a folder costs
the same. The first scroll that moves down calls `read_all`
(`src/PREVIEW.C:219-226`), which reads all of the first 64 KB, once
(`preview_to`, `if (top > 0) read_all();`). The tests count it: Tab alone
reads nothing, the first scroll reads 65,536 more bytes once, and more
scrolling reads nothing (`test/DSTEST.C:2098-2108`). The implementer read
all 64 KB at once rather than a piece at a time because the scroll bar
needs the number of lines, and End and the track need all of them
(`ds-0.2-report.md`). A file longer than 64 KB ends with a note,
`PV_NOTE`, "(the first 64 KB; F4 opens it all in DE)"
(`src/PREVIEW.C:45`), wrapped to the column by `note_lines`
(`src/PREVIEW.C:232-254`).

**How: colours when scrolled.** A line's colours depend on the lines
above it: line 31 is grey if a comment began on line 30. Starting the
colouring at the top of the view would get that wrong; starting at the
top of the file on every draw would be slow. So `pv.state` keeps, for each
line, the syntax state it starts in, worked out from the top only as far
as the view has gone, and never again (`state_at`,
`src/PREVIEW.C:303-311`):

```c
static int state_at(int i, int lang)
{
    while (pv.nstate <= i) {
        const char *s;
        int k = pv.nstate - 1, len = text_line(k, &s);
        pv.state[pv.nstate++] = (unsigned char)syn_line(lang, s, len, pv.state[k], roles);
    }
    return pv.state[i];
}
```

`draw_text` also stores the state of each line it draws, as it goes
(`src/PREVIEW.C:324-325`). This is the same idea as a prefix sum in
mathematics: each value depends on the one before, so you keep them all
once computed, and any later question is a lookup. Scrolling back costs
nothing. The cost is memory: on DOS about 5 bytes a line (a 4-byte `long` start and a
`char` state), at most about 330 KB for 64 KB of empty lines, freed at the
next selection (`ds-0.2-report.md`, concerns).

**How: the mouse and the scroll bar.** The wheel scrolls the column under
the pointer: over the middle column it moves the list, over the right one
it scrolls the preview 3 lines without moving the focus, over the left one
nothing (`panel_mouse`, `src/PANEL.C:390-413`). A press in the preview
gives it the focus (if it can scroll), and a press in the middle column
gives it back. The preview's scroll bar is drawn on the right column's
right edge by the same `scroll_bar` as the list's (3.3), when
`preview_bar` (`src/PREVIEW.C:460-467`) says there is one, and its arrows
and track work as the list's, in lines.

**How: the focus cue.** The column with the focus has a double frame
(`border(..., focus)`), in the role `A_ACTIVE`, which is `A_TYPE`
(`src/PANEL.C:41`); the others have single frames in `A_FRAME`. While the
preview has the focus, the file list's selected row keeps its marker but
loses its bright bar (`src/PANEL.C:690`, `if (k == l->cur && (!middle ||
focus))`). The first version used the colour alone. The 0.2 review
(`ds-0.2-findings-1.md` item 2) found it too faint: light cyan against
white thin frames, the same to the eye in Borland blue, and the list's
bright bar stayed lit while the keys went elsewhere. Double lines work in
any theme and on a monochrome screen; the colour is now a second cue. (The
double-line characters are not icon codes, chapter 3.9.)

**Why the focus is checked on every key: a lesson from review.** The focus
belongs to one selection. If the selection changes (Enter into a folder,
Edit > Mark moving down, F2, a click in the left column), the focus must
go back to the list. The first version checked that only in `panel_draw`.
But DS draws only when no key is waiting (chapter 2). With keys typed
ahead, `ma<Tab><Enter><Down>` went into the folder MANY and then gave
Down to the preview, which still had the focus: Down was swallowed, and
the list stayed on its first entry. One key at a time, the same keys
worked, because a draw came between them. The review
(`ds-0.2-findings-1.md` item 1, rated Important) asked for one check in
one place, run before every key and mouse event. That is `focus_moved`
(`src/PANEL.C:64-79`):

```c
static void focus_moved(void)
{
    char p[DS_PATH];
    const Entry *e = panel_sel();
    if (!panel_focus)
        return;
    if (e)
        fs_join(mid.dir, e->name, p);
    if (!e || strcmp(p, focus_path))
        panel_focus = 0;
}
```

It is called at the top of `panel_key` and of `panel_mouse`, and from
`check_focus` at each draw (`src/PANEL.C:82-87`), which also drops the
focus when the same file, read again, now fits. The tests replay the
reviewer's keys with all of them waiting (`t_batch = 1`,
`test/DSTEST.C:2206-2217`). The general lesson: a rule that must hold
before each event belongs where the events arrive, not where the screen is
drawn, because the screen is not drawn after every event.

**Keeping the place.** A new selection starts at its top (`forget` sets
`pv.top = 0`). The same file read again, after DE or Ctrl+R, keeps its
place, clamped if it got shorter (`src/PREVIEW.C:438-442` and `518-519`);
tests for both clamps came from the review (`ds-0.2-findings-1.md` item 3).

### 3.6 Opening things and running programs

**The problem.** Run DE, a program, a batch file or a build, give it the
whole screen as DOS had it, and come back with DS's screen exactly as it
was, even if the program changed the video mode, the colours or the
folder.

**How: choosing.** `open_enter` (`src/OPEN.C:91-111`) switches on
`kind_enter`: `E_EDIT` runs `DE NAME`, `E_RUN` runs the program, `E_ASK`
asks "Run it, or open it in DE?", `E_SHOW` says what the file is. F9's
`open_build` (`src/OPEN.C:179`) finds the project at or above the shown
folder (`open_project`, line 146) and runs `build` from `project.ini`
when `build_on = dos`, else the project's `BUILD.BAT`. It reads those two
keys from any section of `project.ini`, because that is DE's contract,
while the preview reads `[project]` only (`src/OPEN.C:129-132`).

A name with a space is put in double quotes (`quoted`, line 16). A
command longer than `CMD_MAX` (126) is refused with a message (`fits`,
line 23), because DOS keeps a program's command line in a 128-byte area
of its PSP: one length byte, at most 126 characters, and a carriage
return.

**How: running.** Every run goes through `run_in`
(`src/OPEN.C:36-54`):

```c
    if (plat_chdir(in)) {
        ...
    }
    plat_shapes_done();                /* the program gets the display's own shapes */
    st = plat_run(cmd, flags);
    ds_screen();                       /* the program may have left another size, and DOS's shapes */
    panel_reread();
```

1. `plat_chdir`: DOS's own current drive and folder become the shown
   folder, so the program runs where you are.
2. `plat_shapes_done`: the icon characters get their normal shapes back.
3. `plat_run` (`src/DOS.C:724-742`):
   - `leave_screen` (line 696): DOS's critical-error handler back, then
     `give_screen` (line 456): mouse pointer off, shapes, DOS's number of
     lines, blinking, DOS's colours, the normal cursor, and the screen
     DOS showed before DS started.
   - `system(cmd)` runs the program.
   - `keep_user_screen` (line 176) keeps what the program left, so that
     is what DOS shows when DS ends.
   - With `PR_PAUSE`, "Press a key to go back to DS." and `wait_key`
     (line 680), which first throws away keys typed while the program
     ran (they were for it).
   - `come_back` (line 706): DS's video mode again if the program
     changed it, DS's number of lines, `take_screen` (screen size read
     again, colours, mouse), and DS's critical-error handler.
4. `ds_screen` (`src/MAIN.C:114-118`): `scr` is made again at the
   current size, and the icons given again.
5. `panel_reread`: the program may have changed anything on disk.

`take_screen` (`src/DOS.C:343-376`) fills `shown` with FFh bytes, a value
DS never draws, so the next `plat_show` finds every row different and
writes the whole screen.

**Why this way.** A DOS program owns the whole machine while it runs; DS
just waits inside `system()`. So everything DS changed must be undone
before, and redone after, and DS must not assume anything about the
screen it gets back. The shapes are given back by DS's own code
(`run_in` and `ds_screen`), not inside `plat_run`, so the host tests check
DS's code rather than the stand-in (`task-7-report.md`, "src/OPEN.C").
The final review added one more fix: at start, DS calls `plat_lines`
even when the screen already has the right number of lines
(`src/MAIN.C:393-396`), so the platform remembers DS's lines and puts them
back after a program that leaves 50 (`final-findings.md` item 4).

`open_leave` (`src/OPEN.C:229`) is Alt+X's last step: a `plat_chdir` to
the shown folder, so the DOS prompt is where you were in DS.

### 3.7 Menus, dialogs and the mouse

**The problem.** Menus, questions, an input line, a list and the manual,
all drawn over DS, all usable with keys and the mouse.

**How: each dialog is its own little loop.** Look at `box_run`
(`src/UI.C:408-460`), which every message and question uses. It works out
its size once, then loops:

```
 for (;;) {
     ds_paint();             draw all of DS, as the main loop would
     frame(...); text...;    draw the box over it
     show(0, 0, 0);
     k = plat_key();         wait
     Enter -> return sel;  Esc -> return -1;  Left/Right/Tab move;  a hot letter or a press chooses
 }
```

`menu_run` (`src/UI.C:151`), `bar_run` (254), `ui_list` (513),
`ui_input` (580) and `ui_manual` (715) all have the same shape. Because
each one calls `ds_paint` first, a dialog needs no idea what is under it.
The caller simply waits for the answer: `ui_ask_def(...)` returns the
button chosen, like any function. That is why `WORK.C` can ask a question
in the middle of a copy with one line of code.

`ui_menu_key` (`src/UI.C:277-287`) is the entry point from the main loop:
F10 lights the bar alone (`bar_run`), Alt with a menu's letter opens that
menu (`menu_run`), a press on a menu's name opens it, and anything else
returns -1. The menus are plain tables of `Item` (`src/UI.C:24-58`): a
label with `~X~` around its hot letter, the key shown at its right, and
its command. The Go menu's drives are added when it opens (`build`,
`src/UI.C:104`).

The button that Enter takes first is chosen per question. Wherever
something would be replaced or removed, it is the one that does nothing:
Cancel in the Delete question (`ui_ask_def(..., 1)`, `src/WORK.C:402`),
Stop in "already there" (`..., 3)`, line 143). Esc is -1, treated the same
way. So Enter alone, or Esc, never loses a file (`src/WORK.C:8-9`). The
lit button has a marker at each end and its own colour (`button`,
`src/UI.C:360-376`), because in DE both buttons were green and hard to
tell apart (a look note in `ledger.md`, Task 6).

**How: the mouse, and single versus double presses.** The platform
reports the button's changes as events: `M_PRESS`, `M_RELEASE`, `M_DRAG`,
`M_WHEEL`, and `M_DOUBLE` (`src/DS.H:39`). Both platforms send every press
through one function, `mouse_press` (`src/MAIN.C:94-106`), so the rule
lives in one place:

```c
int mouse_press(int row, int col)
{
    long now = plat_ms();
    mouse_presses++;
    if (row == press_row && col == press_col && now - press_ms < DOUBLE_MS) {
        press_row = press_col = -1;    /* a third press is a single one */
        return M_DOUBLE;
    }
    press_row = row;
    press_col = col;
    press_ms = now;
    return M_PRESS;
}
```

A second press on the same cell within 400 ms is a double press; then the
memory is cleared, so a third press is single again.

The rule for dialogs and menus is the comment at the top of `UI.C`
(`src/UI.C:5-8`): they act on `M_PRESS` only and ignore `M_DOUBLE`.

**Why: a lesson from the final review.** At first every dialog accepted
both, through `M_PRESSED` (press or double). The final review
(`final-findings.md` item 2, rated Important) found what that did. A
double click on Replace: the first press answers "ONE.TXT is already
there", the box closes, the next box ("TWO.TXT is already there") opens
in the same place, and the second press answers that one too, a question
you never read. A double click on Delete: the first press deletes, the
box closes, and the second press lands on the list under it and opens
whatever row is there, which could run a program. The mouse driver knows
nothing of dialogs; only DS can tell that the two presses belong to
different questions.

The fix has two parts. Dialogs ignore `M_DOUBLE`. And the middle column
opens a row on a double press only if the press before was the column's
own (`src/PANEL.C:366-375`):

```c
        open = mouse.event == M_DOUBLE && mid.cur == mid.top + row && own_press == mouse_presses - 1;
        mid.cur = mid.top + row;
        if (mouse.event == M_PRESS)
            own_press = mouse_presses;
        return open ? 2 : 1;
```

`mouse_presses` counts every press anywhere. The column keeps the count
at its own last single press in `own_press`. If that is exactly one less
than now, the previous press was on this column; if not, it was on a
dialog. The brief had asked only for "the row was already selected"; the
implementer showed with a test that this still opened a row when the
Delete button sat over the row that was selected after the delete, and
added the counter (`final-fix-report.md` item 2b). One case was left in
0.1 by a ruling: the key row still took a double press. In 0.2, `ds_mouse`
acts on `M_PRESS` only too (`src/MAIN.C:298`), so with a menu open a
double click on a key-row item closes the menu and runs nothing
(`test_key_row_double`, `test/DSTEST.C:2395`).

Other mouse details: the driver counts 8 units per text cell in both
directions, so a cell is `x / 8`, `y / 8` (`src/DOS.C:644-645`); at 50
lines DS sets the driver's range to the screen with functions 7 and 8,
because some drivers keep the 25-line range after a font change
(`src/DOS.C:363-372`). The wheel is read only from a driver that answers
CuteMouse's function 11h with "WM" (574Dh) (`src/DOS.C:357-362`).

### 3.8 The file-work engine and its safety rules

This is the part of DS that can lose your files, so it is the part that
was reviewed hardest: the move alone went through three rounds of
review fixes. Read the comment at the top of `src/OPS.C:1-21` first; it
lists every rule.

**The problem.** Copy, move and delete files and whole folders, so that
nothing is written over or deleted without a question, a failure at any
moment never leaves a half file under a real name or damages an original,
and what DS reports afterwards is true.

**How: two files, one interface.** `OPS.C` has no screen code. When it
needs an answer it calls a function the caller gave it, through a struct
of function pointers (`src/DS.H:314-323`):

```c
typedef struct {
    int  (*exists)(const char *path);           /* already there: ANS_YES replaces, ANS_SKIP, ANS_STOP, ANS_ALL */
    int  (*special)(const char *path, int attr);/* read-only, hidden or system, about to be replaced or
                                                 * deleted (a move's original too) */
    int  (*progress)(const char *path);         /* before each file: 1 stops here */
    ...
    int  (*original)(const char *path, int attr);
} OpsAsk;
```

`WORK.C` fills it with functions that show boxes (`asker`,
`src/WORK.C:178`); the tests fill it with functions that answer from a
script (`test/DSTEST.C:2607`). The engine cannot tell the difference,
which is why every safety rule can be tested on real folders without a
screen. If a callback is missing, the answer is Stop
(`ask`, `src/OPS.C:153-164`).

**How: the four steps.** `ops_run_states` (`src/OPS.C:882-924`) is four
calls in a row, each run only if the one before said `GO`:

```
 1. check_first        (line 686)  every check that needs nothing touched
 2. work_each          (line 738)  copy / delete / rename, one thing at a time
 3. remove_originals   (line 819)  a move's originals, only if all was copied, nothing skipped
 4. count_states       (line 841)  a move: what each thing is now, looked up on the disk
```

The condition for step 3 is written in `ops_run_states` itself, where it
can be seen (`src/OPS.C:908-911`):

```c
    /* A move's originals go only if all was copied, nothing skipped and
     * nothing stopped: else every original stays. */
    if (op == OP_MOVE && st == GO && res->skipped == 0)
        st = remove_originals(&r, paths, n, dest, se, fl);
```

These four were one function of about 210 lines until the final review
asked for them to be split, for readability (`final-findings.md` item
15).

**Step 1, check_first: refuse before touching anything.** In order
(`src/OPS.C:686-731`):

1. Each thing given is still there (`fs_stat`).
2. Each can be walked to its end with no path too long (`count`). The
   reason: `fs_join` cuts a path at 260 characters, and a path cut short
   can name a different, real file. `OPS.C` builds paths only with its
   own `join` (`src/OPS.C:115-126`), which refuses instead of cutting,
   and walks every tree before starting so such a path is found before
   anything is deleted.
3. For copy and move: the destination folder exists; no folder goes into
   itself (`same_place`, `inside`, which also compare the drive's own
   names for the paths, `fs_true_name`, so a short alias or a link to the
   same folder is caught, a fix from review round 1 of Task 6, item 3);
   no two of the things have one name; none is inside another; and there
   is room on the drive.
4. For a move: every read-only, hidden or system original is asked about
   now (`ask_originals`), before anything is copied or removed.

"No two have one name" came from the final review, rated Critical
(`final-findings.md` item 1): copying `A\ONE.TXT` and `B\one.txt` into one
folder made the second replace the first, and a move then deleted both
originals and reported "2 moved". DS's own screens can't produce such a
list (what you carry always comes from one folder), but the engine is a
public function and must be safe by itself. The check sorts the names and
compares neighbours (`same_name_twice`, `src/OPS.C:626-637`), so 5,000
names cost one sort, about 5,000 × log₂5,000 ≈ 61,000 comparisons,
instead of 5,000²/2 = 12.5 million for every pair (`final-fix-report.md`
item 1).

**Step 2, copying a file: the temporary name.** `copy_file`
(`src/OPS.C:256-335`) and `write_copy` (line 207):

```
 0. if a file called NAME is there: ask (exists; then special, if it is
    read-only, hidden or system). Skip or Stop end here, nothing written.
 1. DS$TMP.nnn  <- the bytes of the original   (write_copy; the first free nnn, temp_name)
 2. check: DS$TMP.nnn's size == the original's size; else remove it, fail
 3. if a file called NAME is there (the user said Replace):
        old file -> another DS$TMP.nnn         (renamed aside, not deleted)
 4. DS$TMP.nnn -> NAME                         (fs_rename)
        if that fails: the old file is renamed back to NAME
 5. the old file's DS$TMP.nnn is removed
```

Why a temporary name: at every moment, `NAME` is either the old file,
whole, or the new file, whole. A full disk, a crash or a power cut during
step 1 leaves only a `DS$TMP` file, which `DS.TXT` tells you is safe to
delete; the original is never opened for writing. Why rename the old file
aside instead of deleting it first: if step 4 fails, the old file can
still be put back (`task-6-report.md`, "Replace keeps the old file under a
temporary name ... safer than remove the old file, then rename"). If even
the put-back fails, the message names both temporary files, so you can
find them (`src/OPS.C:317-323`); review round 1 of Task 6 (item 2) is
where every such put-back got its result checked.

One guard sits below the engine: `fs_rename` (`src/FS.C:261-280`) refuses
when the new name exists. C's `rename()`, on DJGPP as on Linux, silently
removes a file that already has the new name. DS never wants that.

**Step 2, a move.** On one drive, to a name nothing has, a move is a
rename: instant, and nothing is copied (`src/OPS.C:773-786`). Otherwise
it is a copy now and a delete later, in step 3. As it works, `work_each`
records flags for each thing (`F_RENAMED`, `F_WROTE`, `F_SKIP`, `F_WHOLE`,
`src/OPS.C:662`), for step 4.

**Step 3, removing a move's originals.** `remove_moved`
(`src/OPS.C:538-599`) removes a file only once its copy is there, is a
file, and has the same size. And it removes it in two moves: rename the
original to a temporary name, then check that the copy is still there.
If the copy vanished when the original was renamed, the two were one file
under two names (a drive that is another drive's folder, through SUBST
or a mount), and the original is put back. Only then is it deleted.

**Why the move asks about read-only originals before touching anything.**
This took three tries, and the record is worth reading in order:

1. Task 6's first version did not ask at all: "the user asked to move it"
   (`task-6-report.md`, "Where this differs from the brief").
2. Review round 1 ruled that a move is a delete of the original, so the
   question that protects a read-only file from a delete must protect it
   from a move (`ledger.md`, Task 6 ruling). The question was added where
   the original is removed, in step 3.
3. Review round 2 (`task-6-findings-2.md` item 2) found that this made
   the report false: if you answered Skip or Stop at the third original,
   two were already gone, but DS said "no original was removed". The fix
   was "at the root": ask about every such original in step 1, before
   anything is copied or removed (`ask_originals`, `src/OPS.C:501-530`).
   Now a Skip or Stop at that question happens with nothing touched.
4. Round 3 closed the gaps that remained. An original that becomes
   read-only after the question is kept, not removed unasked:
   `remove_moved` reads its attributes again from the disk and removes it
   only if it is on the list of approved ones (`src/OPS.C:544-548`). And a
   thing that was going to be a rename but turns into a copy (DOS refused
   the rename) is asked about then, before it is touched (`F_ASKED`,
   `src/OPS.C:793-802`).

The lesson: a question whose answer can be "stop" must come before the
first thing it would stop.

**Step 4, why the report after a move is written from the disk.** A move
can end in many ways: done, skipped, stopped, a copy that failed half way,
an original that could not be removed, a file left under a temporary
name. Rounds 1 and 2 of the review each found the message saying
something false in one of those ways: first silence after a skip, then
"the copies are in D:\X" when a skipped file meant the thing there was
your own other file (`task-6-findings-2.md` item 1: "A user who believes
it may delete the original and lose it"). Round 2's fix worked the state
out from which code path ran, and round 3 found two more false sentences.
The controller's direction for round 3 (`task-6-findings-3.md`): "Make
the report say only what DS has just CHECKED on disk. ... A simpler,
always-true message is better than a detailed one that can be wrong."

So `count_states` (`src/OPS.C:841-878`) looks at the disk for each thing:
is the original there? is something there at the destination under its
name? Then it combines that with what DS itself recorded, and picks one
state:

```
 original gone,  copy there, renamed or written whole   -> OS_MOVED
 original gone,  no copy found                          -> OS_GONE
 original gone,  left under DS$TMP (put-back failed)    -> OS_TMP
 original there, DS removed part of it                  -> OS_RMPART
 original there, every file written, copy there now     -> OS_COPIED
 original there, DS wrote some                          -> OS_PART  ("may not be complete")
 original there, nothing written because of a skip      -> OS_NOTCOPIED
 original there, nothing touched                        -> OS_UNREACHED
 already in that folder                                 -> OS_HERE
```

`move_report` (`src/WORK.C:235-294`) turns those counts into sentences,
and names the originals left in place when there are few enough. What was
not moved stays carried, so you can put it down again
(`src/WORK.C:346-353`).

The general lesson, as the controller put it: states inferred from
control flow go wrong with every new exit path; facts read from the disk
at the end do not.

**Deleting.** `delete_item` (`src/OPS.C:411-470`) walks a folder depth
first, asks about read-only, hidden and system files (`special`), clears
the read-only bit only after a yes and puts it back if the remove fails,
and leaves a folder in place if anything inside it was skipped. A link
(the host's tests have them; DOS has none) is removed as a link, never
followed (`is_dir` is false for a link, `src/OPS.C:130-133`).

**The talking side, WORK.C.** Marks are a byte per entry in `mid.mark`.
Ctrl+C and Ctrl+X copy the chosen entries' whole paths into `carry`
(`work_pick`, `src/WORK.C:102`), so what you carry survives going to
other folders. Ctrl+V (`work_paste`, line 298) drops carried paths that
no longer exist, runs the engine, reads the folder again, and reports.
`WORK.C` was split out of `PANEL.C` by the final review, because
`PANEL.C` did two jobs (`final-findings.md` item 10). In 0.1 its
functions kept their old `panel_...` names; in 0.2 they are `work_mark`,
`work_pick`, `work_paste`, `work_delete` and so on (`src/DS.H:448-457`),
so a name says which file it lives in. The 0.1 records in
`docs/superpowers/records/` keep the old names, as history.

`ui_progress` (`src/UI.C:495-509`), called before each file, shows
"Copying NAME" on the status row and checks for Esc. It is only called
between files, so a file is never stopped half written.

### 3.9 Icons, 50 lines, and putting everything back

**The problem.** Show small pictures (a folder, a page) while staying in
text mode, at 25 or 50 lines, and leave the PC exactly as DS found it, on
every way out, a crash included.

**How: redefining a character.** In text mode the VGA draws each
character from a **font**: for each of 256 codes, a bitmap of 16 rows (at
25 lines) or 8 rows (at 50 lines), one byte per row, 8 dots per byte, the
leftmost dot in the top bit. The font is stored in plane 2 of the video
memory, 32 bytes per character whatever its height. Change those bytes
and every cell on screen holding that code changes shape at once. DS uses
16 codes (2 per kind, `K_COUNT` = 8 kinds) as icons, each icon two cells
wide.

The pictures are in the source as strings of `#` and `.`
(`src/ICONS.C:49-276`), so the picture is the data. `row_bytes`
(`src/ICONS.C:282-292`) turns one 16-dot row into two bytes:

```
 "..####.........."   ->  left  00111100 = 3Ch,  right 00000000 = 00h
  ^ dot i of the left half sets bit 0x80 >> i
```

`icons_set` (`src/ICONS.C:296`) builds all 16 characters' bytes for the
current height and calls `plat_shapes`.

On DOS, `plat_shapes` (`src/DOS.C:272-297`) first checks that it can: a
VGA, a text mode, the BIOS's character height equal to the one asked for,
and the first font block shown. The first time, it saves the original
shapes by reading plane 2 directly (`font_get`, line 249). Plane 2 is not
normally visible to the processor, so `plane2` (`src/DOS.C:217-239`)
reprograms the **VGA registers** for a moment:

```c
        outportw(0x3C4, 0x0402);       /* write plane 2 only */
        outportw(0x3C4, 0x0704);       /* sequential, not odd/even */
        ...
        outportw(0x3CE, 0x0204);       /* graphics controller: read plane 2 */
        outportw(0x3CE, 0x0005);       /* not odd/even */
        outportw(0x3CE, 0x0406);       /* the planes at A0000h */
```

Each `outportw(port, value)` writes an index register and a data register
at once: the low byte is the register's number, the high byte its value.
So `outportw(0x3CE, 0x0204)` sets the graphics controller's register 4
("read map select") to 2. While plane 2 is mapped at A0000h, the text
memory is not where it should be, so interrupts are held off between the
two calls, and the registers are put back to text-mode values after.
Character `code` is then at address `A0000h + code × 32`.

New shapes are written through the BIOS instead (`font_put`, line 257:
INT 10h AX=1100h, "load user font", one character at a time from DJGPP's
**transfer buffer** `__tb`, a block of DOS memory below 1 MB that the BIOS
can see).

**How: the ninth dot column, and why these codes.** In the 80-column text
modes a VGA cell is 9 dots wide, not 8. The ninth column is blank, except
for codes C0h to DFh, where the VGA copies the eighth dot into it (the
"line graphics" feature, on by default), so that box-drawing lines join
from cell to cell. An icon is two cells side by side, so its left half
must join its right half:

```
 left cell (8 dots + 9th)      right cell (8 dots + 9th)
 [d1 d2 ... d8][d8]            [d1 d2 ... d8][blank]   -> a gap before the name
                ^ copied: only for codes C0h-DFh
```

So each left half must be a code in C0h-DFh, and it must be one DS never
draws for itself. DS uses the single lines (C0h-C5h, D9h, DAh), the double
lines (C8h-CEh) and the blocks (DBh-DFh) for frames, menus and the scroll
bar. The box-drawing characters that mix single and double lines are
never drawn, so the left halves are eight of those: C6h, C7h, CFh-D4h
(`src/ICONS.C:5-19`, `33-42`). The right halves are other line characters
DS never draws (B5h-B9h, BDh, BEh) and D5h; for those the ninth column is
blank, or (for D5h) a copy of an eighth column that every picture leaves
blank. Either way there is a gap before the name. A test checks that each
left half is in C0h-DFh and each right half's last column is blank
(`test/DSTEST.C:4038-4052`; since 0.2 also for the 8-row pictures,
lines 4053-4065), and another scans every kind of screen DS
draws for an icon code anywhere but in an icon (`scan_snap`, line 3995).

Since an icon code could also appear in a file's name or text, `icon_safe`
(`src/ICONS.C:327-330`) draws such a character as `.` while the icons are
on; `text_safe` is `text` with that rule, and is used for every name and
title.

The left half's eighth dot is drawn twice, so the joined picture is 17
dots wide: column 8 appears doubled. The pictures use upright lines two
dots wide (`##`) because a VGA text dot is taller than it is wide
(`src/ICONS.C:24-26`).

**How: 50 lines.** `set_lines` (`src/DOS.C:324-340`) sets video mode 3
again (INT 10h AH=0) and, for 50 lines, loads the BIOS's 8×8 font
(AX=1112h): a VGA has 400 scan lines in text mode, and 400 / 8 = 50 rows.
Setting a mode reloads the BIOS's colours and font, so DS learns DOS's
colours first (`pal_learn`) to put them back later, and marks its own
shapes as gone (`sh_live = 0`); `ds_screen` then gives them again, 8 rows
high (`icons_set` picks the height from `SR`).

**How: putting everything back, on every way out.** One function,
`restore_screen` (`src/MAIN.C:15-20`):

```c
static void restore_screen(void)
{
    plat_shapes_done();
    theme_done();
    plat_done();
}
```

and `plat_done` (`src/DOS.C:469`) removes the critical-error handler and
calls `give_screen`. The ways out:

| Way out | Where | What runs |
| --- | --- | --- |
| File > Exit, Alt+X | `ds_main`, `src/MAIN.C:405` | `restore_screen` |
| Out of memory | `out_of_memory`, `src/MAIN.C:25-34` | `restore_screen` once, then `exit(3)` |
| A crash: SIGSEGV, SIGFPE, SIGABRT, SIGILL | `crashed`, `src/MAIN.C:367-376` | `restore_screen` once, then the signal again |
| Running a program | `run_in`, `src/OPEN.C:46-48` | shapes, then `plat_run`'s `leave_screen` and `come_back` |
| Ctrl+C, Ctrl+Break | `plat_init`, `src/DOS.C:433-434` | nothing: they are not a way out |

The crash handler (`src/MAIN.C:367-376`):

```c
static void crashed(int sig)
{
    static volatile sig_atomic_t busy;
    signal(sig, SIG_DFL);
    if (!busy) {
        busy = 1;
        restore_screen();
    }
    raise(sig);
}
```

It sets the signal back to its default action, puts the screen back
(once: if putting it back crashes too, `busy` stops a loop), and raises
the same signal again, so DJGPP still prints its usual report of what
happened, now on a normal screen. One more detail from the final review
(`final-findings.md` item 7): `plat_shapes` sets `sh_live = 1` before
writing the first shape, not after the last (`src/DOS.C:288-291`), so a
crash part way through still finds the originals to put back.

**Why Ctrl+C is a key and not a signal.** In C on DOS, Ctrl+C normally
raises the signal SIGINT, which ends the program. DS uses Ctrl+C as Copy.
The plan said the crash handlers would also catch SIGINT and Ctrl+Break;
the pre-flight check before the build found that this clashed with Task
6's Ctrl+C (`ledger.md`, pre-flight table: "CONFLICT. Ruling: SIGINT
ignored, break off (as DE); crash handlers SEGV/FPE/ABRT/ILL only — Ctrl+C
must be a key"). So `plat_init` turns DJGPP's Ctrl+C handling off and
ignores SIGINT (`src/DOS.C:433-434`):

```c
    __djgpp_set_ctrl_c(0);             /* Ctrl+C is a key (Copy), and Ctrl+Break */
    signal(SIGINT, SIG_IGN);           /* ... doesn't end DS */
```

and Ctrl+C reaches `plat_key` as character 3, which `translate` turns into
`KM_CTRL | 'C'` (chapter 2). A related limit, noted in the ledger (Task 4)
and in `TESTING.md`: Ctrl+Break does not stop a program DS started.

A test build can crash on purpose: built with `-DDS_TEST_CRASH`, Alt+F12
(or the system menu's "Crash now") runs `ud2`, an instruction the
processor does not have (`crash_now`, `src/MAIN.C:153-164`). The host
tests do this in a child process and check, through a pipe, that the
shapes were put back before the screen (chapter 5).

### 3.10 Settings: DS.INI

**The problem.** Remember three settings (lines, icons, hidden files)
between runs, without losing anything else a person wrote in the file.

**How.** `config_where` (`src/CONFIG.C:34-51`) takes the folder of
`argv[0]`, the path DS.EXE was started from (DJGPP gives
`e:/bin/ds.exe`, which becomes `E:\BIN`). `config_load` (line 97) reads
the file line by line, keeps every line as it was in `kept[]`, and sets
`cfg_lines`, `cfg_icons`, `cfg_hidden` from the lines it knows; a value it
does not know means the default. `config_save` (line 145) writes the kept
lines back, with a known key's line rewritten in place and a missing one
added at the end, to `DS$INI.TMP` first. Only when that file is whole is
the old `DS.INI` removed and the new one renamed into place
(`src/CONFIG.C:181-187`), the same temporary-name rule as the file work.

**Why.** Inside DOSDev, DS.EXE is on E:, which DOSDev records in an
overlay; writing is still allowed, and a file that can't be written is no
error: the settings last until DS ends (`src/CONFIG.C:15-19`). DS.INI has
its own line reader rather than `ini_value` (`src/FS.C:189`) because it
must keep every line to write it back (`src/CONFIG.C:95-96`). If a key is
in the file twice, `config_load` takes the last line, so since 0.2
`config_save` rewrites every line of a known key, not only the first
(`src/CONFIG.C:11-14`, `163`); in 0.1 the stale second line won at the
next start (chapter 7.3).

---

## 4. How to change it: exercises

Each exercise names the function to change and the test to run or add.
Run the tests with `make test` (or `sh test/run.sh`); they take a few
seconds. Change one thing at a time, run the tests, and read the first
FAIL line: it says what was expected, and its line number.

### 4.1 Easy: a new file extension with its own name

Make `.LUA` files "Lua source", opened in DE.

- Change: `SOURCE_EXTS` in `src/KIND.C:44` (add ` LUA`, keeping a space on
  each side) and `kind_name` (`src/KIND.C:70`): add
  `if (ext_in(ext, " LUA ")) return "Lua source";` before the final
  `return "C source";`.
- Test: add a row to the table in `test_kinds` (`test/DSTEST.C:954`),
  such as `{ "D:\\PROJ", "game.lua", 0, K_SOURCE, "Lua source", "Enter opens it in DE" },`.
- Notice: the preview will show a `.LUA` file without colours. The
  colours come from `lang_of` in `SYNTAX.C`, which is DE's file and must
  stay identical (`SHARED.md`). Changing it is a decision, not an edit.
- Notice: `ext_of` (`src/KIND.C:11-21`) gives up on extensions longer than
  7 characters.

### 4.2 Easy: a new key

Make F3 read the folder again, like Ctrl+R.

- Change: add `{ DK_F3, C_REREAD },` to `shortcuts` in
  `src/MAIN.C:227-236`. Nothing else takes F3: `ui_menu_key` and
  `panel_key` both pass it on.
- Test: add `{ "<F3>", C_REREAD },` to the table in `test_commands`
  (`test/DSTEST.C:1537`). `command_of` runs the keys with a hook that
  records the command instead of doing it.
- Also: the keys table in `DS.TXT` ("The keys"). `make test` then makes
  `src/MANUAL.H` again, and the test "src/MANUAL.H is DS.TXT as it is now"
  checks it. If you also add F3 to the key row (`key_row`,
  `src/MAIN.C:249-255`, with `KR_ALWAYS` as its `when`), `test_manual`
  (`test/DSTEST.C:2474-2489`) walks that same table through `t_key_row`
  and fails until the keys table in `DS.TXT` has a line for F3.
- Mind the focus: while the preview has it, `panel_key` swallows only
  letters, Space, Backspace and Right, so F3 still reaches `shortcuts`.

### 4.3 Medium: a new line in the preview's facts

Under the date, show how many days ago the file changed: "12 days ago".

- Change: `draw_facts` (`src/PREVIEW.C:344-365`). After the date line:

  ```c
  long days = (long)(difftime(time(NULL), t) / 86400);   /* 86,400 seconds in a day */
  snprintf(s, sizeof s, "%ld day%s ago", days, days == 1 ? "" : "s");
  text(r + row++, c, s, a, w);
  ```

  `row` counts the lines drawn, and every line after yours moves down by
  one.
- Test: `test_preview_facts` (`test/DSTEST.C:1133`). Run it before you
  add a check: two existing checks will fail, because they expect the
  attributes on screen row 5 (`pv_row(5)`), and your line is there now.
  That is a lesson in itself: a test pins down layout too. Move those
  checks to row 6, and add one for your line on row 5. The test tree's
  `DATA.BIN` has a known time, `t_thisyear` (2 or 3 January this year at
  noon, `test/DSTEST.C:491-496`), so you can work out the expected number
  in the test the same way.
- Think about: a file dated in the future (a wrong clock) gives a
  negative number.

### 4.4 Medium: a new menu item

Add Go > "Root of this drive", hot letter R, which goes to `X:\`.

1. A command: in `src/DS.H:257-263`, add `C_ROOT` anywhere before
   `C_DRIVE`. It must be before, because `C_DRIVE + 0` is A:, `C_DRIVE + 2`
   is C:, and so on: the drives are the numbers after `C_DRIVE`.
2. What it does: in `do_command` (`src/MAIN.C:166`), add
   `case C_ROOT: panel_visit("\\"); break;`. `panel_visit` already
   understands a path that starts with `\` as "on the shown drive"
   (`whole_path`, `src/PANEL.C:449-483`).
3. The item: in `m_go` (`src/UI.C:45-47`), add
   `{ "~R~oot of this drive", "", C_ROOT },`.
4. A clash: the Go menu gives each drive a hot letter, except the letters
   its own items use: U, G and Y (`src/UI.C:122`). With your item, R is
   taken too: add `|| letters[i] == 'R'` there, or a drive R: would have
   the same hot letter.
5. Tests: add `{ "<Alt-G>r", C_ROOT },` to `test_commands`, and to
   `test_command_work` (`test/DSTEST.C:1580`) a check in the style of
   `start_in("D/PROJ/LIBS", "<Alt-G>r<Alt-X>"); CHECK(col_of(1, " D:\\ ") == 17, ...)`.
6. The manual: `DS.TXT`, "The menus", says what Go has.
   `test/package.sh` (run by `make package`, which needs the DOS
   compiler) checks that the manual names every command's menu item.

### 4.5 Medium: a new icon picture

Give "any other file" (`K_OTHER`) a new picture.

- Change: `big[K_OTHER]` (16 rows) and `small[K_OTHER]` (8 rows) in
  `src/ICONS.C:158-175` and `256-265`. Each row is 16 characters: the
  first 8 are the left cell, the last 8 the right cell.
- Rules: the right cell's last column (character 16) must stay `.`, so
  there is a gap before the name. The left cell's eighth dot (character
  8) is repeated by the VGA into the ninth column, so a line through
  characters 8 and 9 joins smoothly. Upright lines look best two dots
  wide.
- Test: `test_icons` (`test/DSTEST.C:4020`) checks the last-column rule
  for the 16-row pictures (lines 4038-4052) and, since 0.2, for the 8-row
  ones (lines 4053-4065). Read the second check: it starts DS with
  `<Alt-V>5` and looks at `t_shape_dots` with `t_shape_height == 8`.
- See it for real: the only true test of a picture is a VGA, or DOSBox-X.

### 4.6 Medium: PgDn in the preview by half a page

Make PgUp and PgDn move the preview by half a screen instead of a screen
less one line.

- Change: `preview_key` (`src/PREVIEW.C:493-506`). The page is
  `int page = ph > 2 ? ph - 1 : 1;`, where `ph` is the rows the preview
  was last drawn in. Half a page is `ph / 2`, but think about the small
  cases: with `ph` of 1, `ph / 2` is 0 and PgDn would do nothing, so
  keep at least 1.
- Notice: the preview's scroll bar arrows use a page too, in
  `panel_mouse` (`src/PANEL.C:394`, `page = rows > 2 ? rows - 1 : 1`).
  Decide whether a click on the arrow should match the key, and if so
  change both, or better, give PREVIEW.C one function that says what a
  page is.
- Test: `test_preview_scroll` (`test/DSTEST.C:1945`). The checks
  "PgDn scrolls a screen, less one line" and "...PgUp back"
  (lines 1978-1983) expect `int v020;` on row 2 after one PgDn, with 20
  rows. Work out the new answer. `make_scroll` (`test/DSTEST.C:1868`)
  writes LONG.C with its first line `/* LONG.C */` and line i (counting
  from 1) `int v` and i in three digits. Today PgDn sets `top` to 19
  (0-based), which shows the file's line 20, `int v020;`. With `ph = 20`,
  half a page is 10: `top` 10 shows line 11, `int v011;`. Change the
  expectation, run the test and see it fail, then change the code.
- Also: `DS.TXT`, "Scrolling the preview", says "A screen up or down, less
  a line".

### 4.7 Harder: undo a fix, and watch the test catch it

A good way to learn what a test protects is to break the code on purpose
(this is called mutation testing; the build records do it often). Two of
0.2's fixes have small tests:

- In `config_save` (`src/CONFIG.C:163`), put back `&& !done[j]`, so only
  the first line of a key is rewritten. Run the tests: the check "...and
  a change is written to every line of it, so it lasts"
  (`test/DSTEST.C:4315`) fails. Then put the code back.
- In `ds_mouse` (`src/MAIN.C:298`), change `mouse.event == M_PRESS` back to
  `M_PRESSED(mouse.event)`. `test_key_row_double` (`test/DSTEST.C:2395`)
  fails: with a menu open, a double click on F1 Help closes the menu and
  then opens the manual.
- In `focus_moved`'s caller `panel_key` (`src/PANEL.C:533`), remove the
  call. Which tests fail, and why do the one-key-at-a-time tests still
  pass? (Chapter 3.5, "Why the focus is checked on every key".)

### 4.8 Hardest: a new kind

A new kind, say `K_IMAGE` for `.BMP` and `.PCX` files, touches most of
DS. That is the point of the exercise: follow the compiler and the tests.

- `src/DS.H:365`: add `K_IMAGE` before `K_COUNT`. `K_COUNT` sizes several
  arrays, so the compiler will now point at some of what must change.
- `src/KIND.C`: `kind_of`, `kind_name`, `kind_enter`, `kind_attr`.
- `src/ICONS.C`: `codes[]` needs two more codes, in the order of the
  enum. Left half: one of D6h-D8h (mixed lines DS never draws, in
  C0h-DFh). Right half: another of them, with a picture that leaves its
  last column blank. Then a `big` and a `small` picture.
- `src/DOS.C`: `MAXSHAPES` is 32 (line 204), so up to 16 kinds fit.
- `test/DSTEST.C:999-1004`: the table `enter[]` lists what Enter does for
  each kind, and a check fails when it doesn't have `K_COUNT` values. (In
  0.1 it was `enter[K_COUNT]`, and C silently filled a missing value with
  0; 0.2 made it fail instead.) Add the value.

---

## 5. How the tests work

### Running them

```
make test                              # all host tests (719 checks at 1ef0a66)
make test DE=/path/to/dosdev-editor    # also: SCREEN.C and SYNTAX.C still equal DE's
sh test/run.sh                         # the same as make test, without make
```

`test/run.sh` does three things:

1. Type-checks `src/DOS.C` against the stub headers in `test/stubs/`
   (`gcc -fsyntax-only`). DOS.C is never run on Linux.
2. Builds one test program from every source file except `DOS.C`, plus
   `test/HOSTPLAT.C` and `test/DSTEST.C`, with
   `-fsanitize=address,undefined`. The **sanitizers** stop the run at
   the first memory error (reading past an array, using freed memory) or
   undefined behaviour (a signed overflow), with the line. It defines
   `DS_TEST` (the test hooks), `DS_NO_MAIN` (so `MAIN.C`'s `main` is left
   out and `DSTEST.C`'s is used) and `DS_TEST_CRASH` (the crash key).
3. Runs it, with a scratch folder and `DS.TXT`'s path. It prints one line
   per section, a line for each FAIL, and the totals.

### The stand-in platform

`test/HOSTPLAT.C` keeps every promise of `DS.H`'s platform calls, Linux's
way:

- **Keys** come from an array, `t_keys` (`test/HOSTPLAT.C:22`).
  `plat_key` (line 139) returns the next one. When the script runs out,
  it returns Esc, to close whatever is still open, and after 2,000 of
  those it stops the run ("DS kept asking for keys after the script
  ended"), so a dialog that never closes can't hang the tests.
- **The screen** is kept: `plat_show` (line 125) copies the cells into
  `t_screen`, which the tests read.
- **The clock** moves on 50 ms each time it is read (`plat_ms`, line
  121), so time passes as DS works, and a test can jump it forward.
- **Drives are folders**: with `fs_test_root` set to a scratch folder,
  `D:\PROJ\MAIN.C` is `<root>/D/PROJ/MAIN.C` (`host_path`, line 180). A
  name starting with a dot counts as hidden, and a file no one may write
  as read-only (`host_entry`, line 195).
- **Programs don't run**: `plat_run` (line 356) records the command, its
  flags and the folder, and can call a test's function while it "runs"
  (`t_run_hook`: delete a file, change the screen size).
- **Shapes and lines** are counted and kept; a pipe can report "S" for
  each `plat_shapes_done` and "D" for `plat_done`, which is how the crash
  test sees what was put back.

### Scripted keys

`keys` (`test/DSTEST.C:103`) turns a string into keys: characters are
typed as they are, `\n` is Enter, `<Name>` is a key by name (`<Down>`,
`<F8>`, `<Alt-X>`, `<Ctrl-Shift-F>`), and `<<` is a `<`. `mouse_ev`
(line 126) queues a mouse event, `wait_ms` (line 135) moves the clock.
Two script-only keys never reach DS: `<Snap>` keeps the screen as it is at
that moment in `t_snap` (useful to see a dialog before it closes), and
`T_WAIT`.

`start(script)` (line 162) runs all of DS, `ds_main`, on the script;
`start_in(folder, script)` (line 553) first changes to a folder of the
test tree, because DS starts in the current folder. A script normally
ends with `<Alt-X>`.

### Reading the screen

`row_text(r)` (line 174) is screen row `r` as a string; `screen_has(r,
s)`, `screen_find(s)` and `col_of(r, s)` search it; `char_at` and
`attr_at` read one cell's character and colour; `snap_has` searches the
snapped screen. Helpers for the columns build on these: `sel_name`
(line 604) is the name under the middle column's highlight, and `pv_row`
(line 937) is a row of the preview.

A typical test (`test_status_kind`, `test/DSTEST.C:1026-1028`):

```c
    start_in("D/PROJ", "ma<Esc><Alt-X>");
    CHECK(!strcmp(sel_name(), "MAIN.C") && col_of(23, "C source \xFA 9,214 bytes \xFA Enter opens it in DE") == 1,
          "MAIN.C, 9,214 bytes: C source \xFA 9,214 bytes \xFA Enter opens it in DE");
```

Type "ma" (type to find), Esc, Alt+X; then check the selection and the
status row's text and its column. `CHECK(cond, what)` (line 51) counts a
pass, or prints "FAIL what (line N)".

### The file-work tests, on real folders

`make_tree` (line 469) builds a tree of real files under the scratch
folder: drives C, D and E, a project, a folder of 5,000 files, a 1 MB
text file, a read-only file, a file with a zero byte, and more. The file
work tests use a fresh small tree each time (`make_ops`, line 2501).

The engine is tested directly, without the screen: `run1` and `ops_run`
are called with the test's own `OpsAsk`, `asker` (line 2607), whose
functions take their answers from arrays set by `answers()` and count
the questions. After each run, the test looks at the disk: `holds(rel,
text)` (a file is there with that content), `there(rel)`, `temps(rel)`
(no `DS$TMP` file was left), `inode(rel)` (a move on one drive was a
rename, the same file).

### The fault hooks

To test what happens when something fails half way, the tests make it
fail, at a chosen moment:

| Hook | Where | What it does |
| --- | --- | --- |
| `fs_test_rename_fail_at`, `fs_test_rename_fails` | `src/FS.C:248`, `272-277` | the Nth `fs_rename` from now fails, and so many after it |
| `fs_test_remove_fail_at`, `fs_test_rmdir_fail_at` | `src/FS.C:248-258` | the Nth remove or rmdir fails |
| `ops_test_fail_after_bytes` | `src/OPS.C:31`, `225-229` | a copy fails, as if the disk were full, after this many bytes |
| `ops_test_before_removal` | `src/OPS.C:32`, `905-906` | a function called once a move has copied all, before its originals go |
| `t_free`, `t_lfn`, `t_true_name_off` | `test/HOSTPLAT.C` | free space, long names, true names, as a test wants them |
| `t_dir_fail` | `test/HOSTPLAT.C:176` | a folder that can't be read |
| `t_batch` | `test/HOSTPLAT.C:24` | every key of the script is waiting at once, as when keys are typed ahead: `plat_pending` says so, and DS draws nothing until they run out |
| `t_command_hook` | `src/MAIN.C:111` | sees each command first; can stop it |
| `t_run_hook` | `test/HOSTPLAT.C:353` | runs while a program "runs" |

For example, in `test_ops_failing` (`test/DSTEST.C:3194-3198`):

```c
    fs_test_rename_fail_at = 2;        /* #1 the old one aside, #2 the new one into place, #3 the old one back */
    fs_test_rename_fails = 1;
    st = run1(OP_COPY, "D:\\OPS\\A\\ONE.TXT", "D:\\OPS\\B", &res);
    CHECK(st == -1 && holds("D/OPS/B/ONE.TXT", "old") && temps("D/OPS/B") == 0,
          "a replace whose new copy can't take the name puts the old file back");
```

The comment counts the renames `copy_file` does, which is a good way to
read `copy_file` itself.

### The crash test

`test_icons_run` (`test/DSTEST.C:4153-4187`) forks a child process,
which starts DS and presses Alt+F12. The child dies of SIGILL; the parent
reads from a pipe what the stand-in platform reported, and checks "SD":
the shapes were put back, then the screen.

### Adding a test

1. Find the section for the part you change (`test/DSTEST.C` has one
   function per section, called in order from `main`, line 4385).
2. Write the check first, run `make test`, and see it fail for the right
   reason. The build records do this for every behaviour.
3. Use `reset()` (or `look_reset()`, `run_reset()`) before `start_in`,
   so counts and hooks from earlier tests don't leak in.
4. Check both what the screen says and, for file work, what is on the
   disk.
5. For a new section, write a `static void test_...(void)` and call it
   from `main`.

What the host tests cannot check: anything in `DOS.C` (the BIOS, the
VGA, the mouse driver, DOS's errors). `TESTING.md` is the checklist for a
real machine.

---

## 6. Glossary

**Array.** A row of values of one type, one after another in memory.
`scr[165]` is the 166th element, counting from 0.

**Attribute.** The colour byte of a text cell: foreground + 16 ×
background. 1Eh is yellow (14) on blue (1).

**BIOS.** The PC's built-in software, in ROM. Programs call it through
interrupts for the screen (10h), the keyboard (16h) and more.

**Cache.** A copy of something slow to get, kept to be used again. It
must be thrown away when the original may have changed, which is the hard
part.

**Callback.** A function you hand to another function, for it to call
later. `plat_dir` calls `gather` once for each entry.

**Code page 437.** The PC's original set of 256 characters, with box
lines and blocks at B0h-DFh. DS draws with it.

**Critical error.** DOS's name for a device error, such as a drive that
is not ready. DOS calls interrupt 24h to ask what to do.

**DAC.** The VGA's colour registers. Each of the 16 text colours shows
the red, green and blue values in one of them, 6 bits each.

**DJGPP.** GCC and a C library for DOS. Its programs are 32-bit and run in
protected mode under a DPMI server.

**DPMI.** The DOS Protected Mode Interface: the rules by which a program
runs in protected mode on DOS and still calls DOS and the BIOS. CWSDPMI
is the server DJGPP programs use.

**enum.** A list of named integer constants. `K_FOLDER` is 0, `K_PROJECT`
1, and so on, in order.

**errno.** A global number that C's library calls set when they fail.
`OPS.C` turns it into a sentence (`errno_text`).

**FAT, 8.3, LFN.** FAT is DOS's file system. Its names are "8.3": up to 8
characters, a dot, up to 3. LFN (long file names) is an extension that
some DOS systems have.

**Font plane.** The VGA keeps text-mode video memory in four planes. Plane
2 holds the character shapes, 32 bytes per character.

**Function pointer.** A variable holding the address of a function, which
can be called through it. `OpsAsk` is a struct of them.

**Focus.** The part of the screen that gets the keys. In DS 0.2 it is
the file list or the preview (`panel_focus`), shown by a double frame.

**Header file.** A `.H` file of declarations, included by `.C` files so
they agree on names and types. `DS.H` is DS's.

**Interrupt.** A numbered entry point into the BIOS or DOS (INT 10h, INT
21h), or a signal from hardware. A program calls one with the `INT`
instruction and registers set up.

**Macro.** A name `#define`d to stand for text, replaced before compiling.
`#ifdef DS_TEST` keeps code only when `DS_TEST` is defined.

**Model.** The data that says what the program is showing (`mid.cur`),
separate from the code that draws it.

**Pointer.** A variable holding a memory address. `Entry *e` points at an
`Entry`; `e[i]` is the i-th one from there.

**Protected mode, real mode.** Two modes of the 386. Real mode is the
8086's: 1 MB of memory, as DOS and the BIOS expect. Protected mode gives
32-bit addresses and more memory; DJGPP programs run there.

**PSP.** The Program Segment Prefix: 256 bytes DOS puts before each
program, holding its command line and the vectors to restore when it
ends.

**qsort.** C's sort function. You give it the array, the size of an
element, and a function that compares two elements.

**Sanitizer.** A compiler option that adds checks to the program, so it
stops at the first memory error or undefined behaviour and says where.

**Scan code.** The number of a physical key, which the keyboard sends.
Arrows have scan codes but no character.

**Signal.** A message to a running C program, such as SIGSEGV (a bad
memory access) or SIGINT (Ctrl+C). A handler function can catch it.

**static.** Two meanings in C. On a function or a global, "only this
file can see it". On a variable inside a function, "keep its value
between calls" (`busy` in `crashed`).

**String.** In C, an array of `char` ending with a 0 byte.

**struct.** A record of named fields of any types. `Entry` is a struct
of a name, a size, a time and attribute bits.

**Stub.** A stand-in with the same declarations and no real work, so code
can be compiled without the real thing.

**Text mode.** A display mode where the screen is a grid of character
cells, drawn by the video card from a font. Mode 3 is 80 × 25 in colour.

**Transfer buffer.** A block of memory below 1 MB that DJGPP keeps, so
data can be passed to DOS and the BIOS, which can see only that memory.

**typedef.** A new name for a type. `typedef struct {...} List;` lets the
code say `List` instead of the whole struct.

**VGA register.** A setting inside the VGA, reached through I/O ports: one
port takes the register's number, the next its value. `0x3C4`/`0x3C5` is
the sequencer, `0x3CE`/`0x3CF` the graphics controller.

**void \*.** A pointer to anything. It must be turned back into a pointer
to the right type before use, as `gather` does with `ctx`.

---

## 7. What I would do differently

### 7.1 Where the reviews found the first design wrong

Each item: what was built first, what the review found, what changed.

1. **A move's report** (Task 6, three review rounds). First: a move that
   kept its originals said nothing. Then: messages built from which code
   path ran, which said "the copies are in D:\X" when there were none.
   Finally: each thing's state read from the disk at the end
   (`count_states`). Lesson: report facts you just checked, not what you
   believe happened. (3.8)
2. **Asking about read-only originals** (Task 6). First: no question.
   Then: a question at removal time, which made "no original was removed"
   false. Finally: all questions before anything is touched. (3.8)
3. **Two things with one name** (final review, Critical). The engine
   let two sources with one name replace each other and then deleted
   both originals. Now refused before anything is touched.
4. **The double press** (final review, Important). Dialogs took a double
   press as an answer, so a double click answered two questions, or
   opened the row under a closed box. Now dialogs take single presses
   only, and the column checks that the press before was its own. The
   fix the reviewer proposed was not enough on its own; the implementer
   showed why with a test. (3.7)
5. **Same folder, two names** (Task 6, round 1). `inside()` compared paths
   as text, so a short alias of a folder let a copy recurse into its own
   output. Now both sides are also compared by the drive's own names.
6. **Silent put-backs** (Task 6, round 1). Three places renamed a file
   back after a failure without checking that the rename worked; a
   failure would leave your file as `DS$TMP.nnn` with no message. Now
   each is checked and the message names the file.
7. **The preview cache** (final review). Size and date alone missed a
   changed folder on FAT. Now `panel_gen` is part of the key.
8. **Lines after a program** (final review). A program leaving 50 lines
   left DS at 50 while View said 25. Now DS tells the platform its lines
   at start.
9. **Structure** (final review, readability). `PANEL.C` did two jobs
   (split into `WORK.C`); three `.ini` readers became `ini_value`; the
   restore sequence was written three times (now `restore_screen`); one
   210-line function became four.
10. **"Your projects"** (Task 2 review). The drives list called D: "Your
    projects" everywhere, which is false outside DOSDev. Now only when
    DOSDev's variables are set (`in_dosdev`, `src/MAIN.C:81`).
11. **The manual's facts** (Task 8 review). How to bring back a file
    deleted in DOSDev was wrong in DS.TXT; the wording had come from the
    controller's own brief. It was checked on a real DOSDev and
    rewritten. Lesson: documentation is code too, and needs the same
    checking.

12. **The preview's focus and typed-ahead keys** (0.2 review, Important).
    The focus was checked against the selection only when DS drew, and DS
    does not draw while keys wait, so keys typed after Enter went to the
    preview and were lost. Now `focus_moved` runs before every key and
    mouse event. Lesson: a rule about events belongs where events arrive.
    (3.5)
13. **The focus cue** (0.2 review, Important). A frame colour alone was
    too faint, and the list's bright bar stayed lit while the keys went to
    the preview. Now the focused column has a double frame, and the list's
    bar is off while the preview has the focus. (3.5)

### 7.2 Rough edges left in 0.2

Most are from the ledger's "deferred" notes and residuals, the task
reports' concerns, and the 0.2 report's concerns; the room-check item is
my own. I checked each one against the code at `bc52713`: they are all
still there. (The 0.1 residual about the key row and a double press is
fixed in 0.2: chapter 3.7.)

- **On the host only**, marks can move between two names that differ only
  in case, after a re-read (`ledger.md`). DOS can't have two such names.
- **GC register 6** is put back as B0000h or B8000h by the display type,
  not read and written back (`src/DOS.C:236`).
- **`plat_shapes_done` does not hide the mouse pointer** while it writes
  shapes; `run_in` calls it with the pointer shown.
- **DOS's 28 or 43 lines** come back as 50 once View > 50 lines has
  changed the lines (`give_screen`, `src/DOS.C:461-462`,
  `user_rows > 25 ? 50 : 25`). Since 0.2, `DS.TXT` says so plainly; the
  code is as it was.
- **DS.INI** is cut at 8 KB and 200 lines when DS writes it, and if the
  final rename fails, DS.INI is gone and the next start uses the defaults
  (`src/CONFIG.C:181-187`, which says so).
- **The crash path calls `free`** (`plat_done`, `src/DOS.C:473`). After a
  bad memory access the heap may be damaged.
- **The host tests always define `DS_TEST_CRASH`**, so the test program
  is never quite the normal build.
- **`plat_which` doesn't look in the current folder**, which
  COMMAND.COM searches first (`task-4-report.md`).
- **`open_leave` ignores `plat_chdir`'s result** (`src/OPEN.C:232`).
- **"Find: ma" stays on the status row** until the next key, because DS
  draws only after a key (`task-2-report.md`).
- **A critical error that allows neither Fail nor Ignore** gets Fail
  anyway, which DOS turns into Abort: DS would end without putting the
  screen back (`task-2-report.md`, concerns).
- **The room check** counts bytes, not the drive's clusters, so a copy
  of many small files can still fill a drive that "had room"; the copy
  then fails safely, file by file.
- **Move reports** in a few rare cases, deferred by the ledger and still
  as written: an original held back because it turned read-only is shown
  as "where it was" with no reason; a "Not renamed" failure is counted as
  "not reached" though DS wrote two temporary files (the "Stopped at"
  line names them); and a folder whose empty subfolder could not be made
  can still count as "copied whole" (`src/OPS.C:808`).
- **Ctrl+Break and programs**: it doesn't stop a program DS started
  (`ledger.md`, Task 4).
- **Tab on a full key row** (new in 0.2). In a project's folder on 80
  columns, with F9 Build and Tab Preview shown, Alt+X Exit is the item
  left out of the key row; File > Exit and Alt+X itself still work
  (`src/MAIN.C:240-247`, `ds-0.2-report.md`, fix round 1 item 6).
- **The preview's line index** (new in 0.2) costs about 5 bytes a line on
  DOS, up to about 330 KB for 64 KB of empty lines, until the next
  selection (`ds-0.2-report.md`, concerns).
- **Whether the focused column is plain at a glance** in all four themes
  still needs a real screen (`TESTING.md`, the 0.2 steps).

### 7.3 Found while writing the first tour, and fixed in 0.2

The first version of this tour listed nine things in the 0.1 code that
were not in the records. All of them went to the 0.2 implementer as a
list of extra fixes (`docs/superpowers/records/ds-0.2-extra.md`), each
with a test written first where behaviour changed
(`ds-0.2-report.md`, "The extra list"). I checked each against the code
at `bc52713`:

1. **An out-of-bounds read in `ext_in`.** A name like `"a. c"` made
   `p[-1]` read the byte before the extension list (the sanitizer stopped
   with "global-buffer-overflow"), and `"x.C H"` was a C source. Fixed:
   an extension holding a space matches nothing, and a match is accepted
   only past the list's start (`src/KIND.C:23-39`). Test: both names are
   "File".
2. **DS.INI with a key written twice.** Load took the last line, save
   rewrote the first, so a change did not last. Fixed: save rewrites every
   line of the key (`src/CONFIG.C:163`). Test in `test_settings`
   (`test/DSTEST.C:4307-4314`).
3. **A stale comment** in `do_command` said PANEL.C asks; it now says
   WORK.C (`src/MAIN.C:205`).
4. **Unused names in DS.H.** `CH_TRACK` and `CH_THUMB` are gone; the two
   characters written inside strings are named `S_DOT` and `S_SYSTEM`
   (`src/DS.H:229-231`) and used by PANEL.C's status row and UI.C's bar.
5. **A read-only bit lost** on `copy_file`'s "Not renamed" path: the old
   file kept under its `DS$TMP` name now gets its read-only bit back
   (`src/OPS.C:319-320`). Test with the rename-failure hook.
6. **Test tables that couldn't notice a change.** `enter[]` is unsized
   and checked against `K_COUNT` (`test/DSTEST.C:999-1004`), and
   `test_manual` walks the key row's own table through `t_key_row`
   (`src/MAIN.C:262-265`, `test/DSTEST.C:2474-2489`) instead of a fixed
   list. Also the icons' right-half check now covers the 8-row pictures.
7. **Icon codes on other code pages.** `DS.TXT` now says which characters
   show as a dot while the icons are on, that on other code pages some are
   accented letters, and that View > Icons off shows them as themselves.
8. **`SHARED.md` and `msg_box`.** It now says DE's `msg_box` is called
   `box_run` here.
9. **`panel_...` names in WORK.C.** Renamed `work_...` (chapter 3.8).

The lesson for a reader: writing an explanation of code, and checking
each sentence against it, is itself a kind of review. Every one of these
was found by trying to say plainly what a line does.
