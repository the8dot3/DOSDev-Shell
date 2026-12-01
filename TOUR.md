# A tour of DS 0.4

This tour is for reading beside the source. It explains what each part of
DS does, how it does it, and why it is done that way. Where a decision came
from a review of the code, the tour says so, because those are often the
best lessons: the first design looked right and was not.

It describes DS 0.4, on the branch `claude/charming-turing-ul7ctz`. DS
is built on TK, the DOSDev Toolkit, whose files are in `tk/`
(`SHARED.md` names TK's commit). The screen, the keys, the mouse, the
menus, the dialogs, the manual viewer, `.ini` files and every call to DOS
are TK's now, and TK has its own tour, `TOUR.md` in TK's repository
(DOSDev-Toolkit). Where DS 0.2.1 had its own code for those, this tour
says what DS asks of TK and points to the chapter of TK's tour that
explains it. What is still DS's (the columns, the file work, the preview,
the kinds, the icons and what Enter does) is explained here, as before.

The tour names files and functions, not line numbers, so it stays true
when lines move: search for the names. The first version described DS
0.1 at `6699472`, the second DS 0.2 at `bc52713`, the third DS 0.2.1 at
`1ef0a66`.

A word in **bold** the first time it appears is explained there, or in the
glossary at the end (section 6).

## Contents

- [0. What DS is, in one page](#0-what-ds-is-in-one-page)
- [0b. The C you will meet](#0b-the-c-you-will-meet)
- [1. The map](#1-the-map)
- [2. The journey of one key press](#2-the-journey-of-one-key-press)
- [3. The parts, one chapter each](#3-the-parts-one-chapter-each)
  - [3.1 The platform split, and the screen: TK's](#31-the-platform-split-and-the-screen-tks)
  - [3.3 The three columns and the List type](#33-the-three-columns-and-the-list-type)
  - [3.4 Reading a folder](#34-reading-a-folder)
  - [3.5 Kinds and the preview](#35-kinds-and-the-preview)
  - [3.6 Opening things and running programs](#36-opening-things-and-running-programs)
  - [3.7 Menus, dialogs and the mouse](#37-menus-dialogs-and-the-mouse)
  - [3.8 The file-work engine and its safety rules](#38-the-file-work-engine-and-its-safety-rules)
  - [3.9 Icons, and the screen's size](#39-icons-and-the-screens-size)
  - [3.10 Settings: DS.INI](#310-settings-dsini)
- [4. How to change it: exercises](#4-how-to-change-it-exercises)
- [5. How the tests work](#5-how-the-tests-work)
- [6. Glossary](#6-glossary)
- [7. What I would do differently](#7-what-i-would-do-differently)

(Chapter 3.2, the screen as an array of cells, is now in TK's tour:
chapter 3.1 here says where.)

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
dropping back to **real mode**. All of that lives in one file, TK's
`tk/TKDOS.C`. Everything else, DS's files and the rest of TK's, is plain
C, which is why the whole program can also be built and tested on Linux.

DS came from DE, the DOSDev Editor: its screen, menu, dialog and platform
code began as copies of DE's. In DS 0.2.1 that code was taken out of DS
to make TK, the DOSDev Toolkit, and DS 0.3 is built on TK, with TK's
files copied unchanged into `tk/`. `SYNTAX.C`, the preview's colours, is
still DE's file, byte for byte (DE 0.10's, at DE's commit `8f557f6`), in
which C++ is a language of its own. `DE.H` is one line that includes
`DS.H`, and `DS.H` declares what `SYNTAX.C` needs, as its first comment
lists: DE's colour role names (TK's roles under DE's names; the four TK
has no roles for in the nearest of TK's), `xrealloc`
and `base_name` (TK's `tk_alloc` and `tk_base_name`), and the language
declarations. `SHARED.md` lists exactly what came from where.

---

## 0b. The C you will meet

Each piece of C below appears in DS, or in TK where DS hands the work to
it. One short example of each, copied from the source, with its file and
function. Read this first, or come back to it when a line puzzles you.

**Header guards and `extern`.** Every file includes `DS.H`, wrapped in
`#ifndef DS_H` / `#define DS_H` / `#endif` so a second inclusion is
skipped; `DS.H` includes `TK.H`, and `SYNTAX.C` includes `DE.H`, whose
one line is `#include "DS.H"`. `extern` in a header says a variable
exists in some other file. `PANEL.C` makes the two lists, and every file
can use them (`DS.H`, at the top level):

```c
extern List mid, left;
```

**`enum` as bits, and masks.** Each of a file's attributes is one bit,
so TK's `enum` gives them 1, 2, 4, 8 and 16, and one byte holds them
all. `&` asks whether a bit is set; `|` puts bits together, as DS's
`FA_SPECIAL` does (`tk/TK.H` and `src/DS.H`, at the top level):

```c
enum { TK_FA_DIR = 1, TK_FA_RDONLY = 2, TK_FA_HIDDEN = 4, TK_FA_SYSTEM = 8, TK_FA_LINK = 16 };
#define FA_SPECIAL (TK_FA_RDONLY | TK_FA_HIDDEN | TK_FA_SYSTEM)
```

**Macros with arguments.** The preprocessor pastes the argument in as
text, so each use of it is in brackets (`DS.H`, at the top level):

```c
#define M_PRESSED(ev) ((ev) == TK_PRESS || (ev) == TK_DOUBLE)
```

**Structs, and `->`.** A `TK_Entry` is one name in a folder: its name,
size, time and attribute bits. A struct can be copied whole with `=`.
From `tk/TK.H`, at the top level:

```c
typedef struct { char name[TK_PATH]; long size; long mtime; unsigned char attr; } TK_Entry;
```

**A pointer to a pointer.** A C function returns one value. `fs_read`
(`FS.C`) asks TK's `tk_dir_read`, which returns 0 or -1, and also gives
back an array it made, by writing through `TK_Entry **out`: `out` is
where the caller keeps its pointer (`tk/TKFILES.C`, `tk_dir_read`):

```c
    *out = g.v;
    *n = g.n;
```

**A callback with `void *ctx`, and `realloc` growth.** The platform's
`tk_plat_dir` reads a folder and calls a function for each entry; it does
not know what the caller keeps. So it passes along a `void *`, an address
of any type, which TK's `gather` turns back into its own `Gather *`.
When the array is full, its room is doubled (`tk/TKFILES.C`, `gather`):

```c
    Gather *g = ctx;
    ...
        g->cap = g->cap ? g->cap * 2 : 64;
        g->v = tk_alloc(g->v, g->cap * sizeof *g->v);
```

DS's own callback is the smallest one there is: `first_only` (`FS.C`)
returns 1 at once, so `fs_ready` asks "can this folder be read?" for the
cost of one entry.

**`qsort` and a comparison function.** C's `qsort` sorts any array.
It is given the size of one element and a function that compares two
of them, as `const void *`; that function turns them back into what they
are. `same_name_twice` (`OPS.C`) sorts the names of the paths it was
given, so two with one name are side by side:

```c
    qsort(names, n, sizeof *names, name_cmp);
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
function, a `static` variable keeps its value between calls, and lives
as long as the program, not on the stack: `icons_set` (`ICONS.C`) builds
its pictures' bytes, 16 for each of 16 characters, in `static unsigned
char dots16[...]`.

**`const char *const *`.** `ops_run` (declared in `DS.H`) takes a list
of paths as `const char *const *paths`: a pointer to the first of
several pointers, and `ops_run` changes neither those pointers nor the
characters they point to.

**`#ifdef` for the tests.** The tests build DS on Linux with
`-DDS_TEST`, and a few lines differ there: `FS.C`'s fault hooks, which
make the Nth rename or remove fail on purpose, are compiled only then
(`FS.C`, `test_fail`):

```c
    if (*at <= 0)
        return 0;
```

A normal build compiles none of that.

**Signals, ports and DOS memory** are TK's now: TK's tour explains its
crash handler (chapter 7, "A safe exit, on every way out") and how
`TKDOS.C` reaches the VGA's ports and DOS's memory (chapter 1).

Where each is met first: `extern`, `List` and `unsigned char *mark` in
3.3; the callback and `qsort` in 3.4; `M_PRESSED` in 3.7; `OpsAsk` in
3.8.

---

## 1. The map

### What each file is for

DS's own files, in `src/`:

| File | Lines | Responsibility |
| --- | ---: | --- |
| `src/DS.H` | 321 | DS's shared declarations, on `TK.H`: the types (`List`, `OpsAsk`, `OpsResult`), the commands, the parts' calls, and what `SYNTAX.C` needs. One comment per call saying what it promises. Read this first. |
| `src/DE.H` | 1 | `#include "DS.H"`, so DE's `SYNTAX.C` compiles unchanged. |
| `src/MAIN.C` | 355 | Start (`ds_main`), the menus and the key row as TK's tables, the commands (`do_command`), the screen-size rule, and DS's key function (`ds_key`). |
| `src/SYNTAX.C` | 1001 | DE 0.7's. Syntax colours for C, C++, assembly, Pascal, BASIC, batch, make and .ini, a line at a time, and which language a file is (`lang_of`, and `lang_of_text` for a `.H`). DS uses it in the preview. |
| `src/FS.C` | 261 | DS's calls for folders and files, over TK's: the order folders are sorted in, reading the start of a file, `.ini` values, `fs_rename`'s rule never to write over anything, and the tests' fault hooks. |
| `src/PANEL.C` | 765 | The three columns: the two `List`s, going in and up, type to find, the drives list, the mouse over the columns, which column has the focus, drawing them, and the status row. |
| `src/KIND.C` | 151 | What a file is, from its name: its kind, what DS calls it, what Enter does, its colour. |
| `src/PREVIEW.C` | 526 | The right column's contents, the cache that keeps it from reading the disk on every draw, and scrolling it. |
| `src/OPEN.C` | 231 | Enter on a file, F4 (DE), F9 (build), File > Run, the DOS prompt, and leaving DOS in the shown folder. |
| `src/WORK.C` | 464 | File work's talking side: marks, carrying, the questions, the reports, paste, delete, rename, new folder. |
| `src/OPS.C` | 1026 | File work's doing side, with no screen code: copy, move, delete, rename, new folder, and all the safety rules. |
| `src/ICONS.C` | 323 | The icon pictures, which character codes carry them, and `icon_put`. |
| `src/CONFIG.C` | 130 | `DS.INI`, through TK's `TK_Ini`: read at start, written when a View setting changes. |
| `src/MANUAL.H` | 438 | `DS.TXT` as C strings, made by `make`. Never edit it by hand. |
| `test/DSTEST.C` | 4663 | 775 checks, in one section per part of DS, on TK's stand-in for DOS. |
| `test/run.sh`, `Makefile` | | How the tests and DS are built. |

TK's files, in `tk/`, unchanged from TK's repository (TK's own tour
explains each):

| File | What DS takes from it |
| --- | --- |
| `tk/TK.H` | Every call DS makes to TK, with a comment on each. |
| `tk/TKSCREEN.C` | The cells, the drawing calls, the colour roles and themes, character shapes, the mouse pointer. |
| `tk/TKMAIN.C` | Taking the screen and giving it back on every way out, the main loop (`tk_run`), the status and key rows, the screen sizes, the progress line, running a program. |
| `tk/TKMENU.C` | The menu bar, from DS's tables. |
| `tk/TKDIALOG.C` | The message box, the question, the line to type, the drives list (`tk_pick`), the manual viewer. |
| `tk/TKFILES.C` | Reading a folder, paths, the file calls. |
| `tk/TKINI.C` | `.ini` files, kept line by line (`DS.INI`). |
| `tk/TKDOS.C` | The only file that knows DOS. |
| `tk/host/TKHOST.C`, `tk/host/TKTEST.H` | The stand-in for `TKDOS.C` that DS's tests run on. |

### How they depend on each other

```
                 MAIN.C  (ds_main, do_command, the tables)
                /   |    \          \
           PANEL.C  OPEN.C  WORK.C ---- OPS.C
             |   \     |      |          |
        PREVIEW.C KIND.C      |          |
             |    \    |      |          |
          SYNTAX.C ICONS.C    |          |
             +------- FS.C ---+----------+
                       |
      ------------------ TK (tk/TK.H) ------------------
       TKSCREEN TKMAIN TKMENU TKDIALOG TKFILES TKINI
      ------------- the platform (tk/TK.H) -------------
           tk/TKDOS.C on DOS     tk/host/TKHOST.C on Linux
```

Everything above the last dashed line is plain C. Only the bottom row
knows what machine it runs on.

### The order to read them in

1. `src/DS.H`, whole, then `tk/TK.H`'s comments for the calls DS uses.
2. `src/MAIN.C`: `ds_main`, the tables (`menus`, `key_row`), `ds_key`,
   `do_command`.
3. `src/PANEL.C`, then `src/FS.C` and `src/KIND.C`, then `src/PREVIEW.C`.
4. `src/OPEN.C`.
5. `src/OPS.C` (top comment first), then `src/WORK.C`. Chapter 3.8 is a
   guide.
6. `src/ICONS.C`, then `src/CONFIG.C`.
7. The harness at the top of `test/DSTEST.C`, and `tk/host/TKTEST.H`.
8. TK's tour, for the screen, the loop, the menus and dialogs, and DOS.

---

## 2. The journey of one key press

Follow one press of the Down arrow, from the keyboard to the screen.

```
keyboard -> BIOS buffer -> tk_plat_key (TKDOS.C) -> TK_DOWN
         -> tk_run (TKMAIN.C) -> tk_handle: the menus? an item's F, Ctrl or Alt key? no
         -> ds_key (MAIN.C) -> panel_key (PANEL.C) -> panel_move: mid.cur + 1
         -> tk_run, no key waiting: tk_paint -> ds_paint -> panel_draw, panel_status
            (all into the array tk_cells)
         -> tk_show (TKSCREEN.C) -> tk_plat_show (TKDOS.C): only changed rows to video memory
```

The first and the last steps are TK's, and TK's tour follows them in
detail: how `TKDOS.C` reads the BIOS's keyboard buffer and turns its scan
codes into TK's key codes (chapter 1, "The platform split"), and how the
cells reach the screen (chapter 2, "Cells and colour roles"). A key is a
plain `int`: a character is itself (32-255), special keys start at
`TK_UP = 0x100`, and Shift, Ctrl and Alt are bits on top (`TK_SHIFT`,
`TK_CTRL`, `TK_ALT`), so Ctrl+C is `TK_CTRL | 'C'`.

### Step 1: who gets the key (TKMAIN.C, MAIN.C)

DS's `ds_main` gives TK its menus, its key row and three functions, and
calls `tk_run`, TK's main loop (`MAIN.C`):

```c
static const TK_App app = { menus, key_row, ds_paint, ds_command, ds_key, 1 };
```

`tk_run` draws only when no key is waiting, so keys that come faster than
the screen can be drawn are all taken first, and a key held down never
runs on after it is let go (TK's tour, chapter 3, "The event loop"). For
each key it calls `tk_handle`, which decides who gets it, in a fixed
order (`tk/TKMAIN.C`):

```c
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
```

1. The menus: F10, Alt with a menu's letter, a press on the bar.
2. A menu item's F key, Ctrl key or Alt key, such as F8 for File >
   Delete or Ctrl+C for Edit > Copy. Each item has a **command**
   (`C_DELETE`), and TK calls `ds_command`, which is `do_command`
   (`MAIN.C`), one `switch` over all commands. A menu item and its key
   therefore run exactly the same code.
3. DS's own key function, `ds_key` (`MAIN.C`): a mouse event for the
   columns, then the columns' keys (`panel_key`), then Del, which does
   what F8 does (a TK item has one key, and File > Delete shows F8).
4. Last, an item's other keys: Enter (File > Open) and Space (Edit >
   Mark), so that the columns can take Enter on a folder first.

Since DS 0.3 the order is TK's: in DS 0.2.1, DS's columns had the key
before any item's key. The columns take no F key but F2 (the drives,
which is no item's key) and no Ctrl or Alt key, so no key does anything
else than it did (`test_key_order` checks every key in each place it can
land: the columns, the preview with the focus, a dialog, the drives
list, an open menu).

### Step 2: the panel (PANEL.C)

`panel_key` first checks which column has the **focus** (since 0.2 the
preview can take it, to be scrolled; chapter 3.5). With the file list's
focus, as here, it handles Down in one line,
`case TK_DOWN: panel_move(mid.cur + 1); break;`, and `panel_move` keeps
the number inside the list (`PANEL.C`):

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
yet. When no key is waiting, TK draws, and drawing reads `mid.cur` and
draws what it says. This split (keys change the **model**, drawing reads
it) is why TK can draw DS's screen under any dialog, at any time, without
the dialog knowing anything about the columns.

### Step 3: drawing (TKMAIN.C, MAIN.C, PANEL.C)

`tk_paint` (TK) draws the menu bar, clears the desktop and the status
row, calls DS's `ds_paint`, and draws the key row last. `ds_paint` draws
the columns and the status row (`MAIN.C`):

```c
void ds_paint(void)
{
    panel_draw();
    panel_status();
```

and `panel_draw` (`PANEL.C`) draws the three columns:

```c
void panel_draw(void)
{
    int r = TK_DESK_TOP, h = TK_DESK_ROWS, rc = LEFT_W + MID_W, rw = tk_cols - rc, top, n;
    const TK_Entry *e = panel_sel();
    check_focus();
    column(&left, r, 0, h, LEFT_W, 0, !mid.dir[0] ? "" : left.dir[0] ? left.dir : "Drives", 0);
    column(&mid, r, LEFT_W, h, MID_W, 1, mid.dir, !panel_focus);
    tk_fill(r + 1, rc + 1, h - 2, rw - 2, ' ', tk_attr[TK_A_TEXT]);
    tk_border(r, rc, h, rw, tk_attr[panel_focus ? A_ACTIVE : TK_A_FRAME], panel_focus);
    title(r, rc, rw, e ? e->name : "");
    preview_draw(r + 1, rc + 1, h - 2, rw - 2);
    if (preview_bar(&top, &n))
        scroll_bar(r + 1, rc + rw - 1, h - 2, n, top);
}
```

Every size in it comes from `tk_rows` and `tk_cols`, through
`TK_DESK_ROWS`, `LEFT_W` and `MID_W` (chapter 3.3), so the same code
draws 80 x 25 and 132 x 60. The last argument of `column` and
`tk_border` says whether that column has the focus: its frame is then
drawn with double lines (chapter 3.5).

None of this touches the real screen. Every drawing call ends in
`tk_put`, which writes one cell into TK's array `tk_cells`; `tk_show`
then sends only the rows that changed to the screen, and puts TK's own
mouse pointer on the copy it sends (TK's tour, chapters 2 and 8). For
one Down press, usually only two list rows, the preview, the status row
and perhaps the scroll bar change.

So "draw everything, show only the difference" gives simple drawing code
and a fast screen at once.

---

## 3. The parts, one chapter each

### 3.1 The platform split, and the screen: TK's

**The problem.** DS must talk to DOS, the BIOS, the VGA and a mouse
driver. None of that exists on Linux, where the tests run. If DOS calls
were spread through the program, no part of it could be tested without a
real DOS.

**How.** Until DS 0.2.1, DS had its own platform split: `DOS.C` on DOS,
`test/HOSTPLAT.C` in the tests, and `DS.H` declaring the calls both kept.
That split, and the screen as an array of cells with colour roles and
themes (DS 0.2.1's `SCREEN.C`, DE's file), are TK's now, and TK's tour
explains both: chapter 1 ("The platform split, and why") and chapter 2
("Cells and colour roles"). In short:

```
             tk/TK.H  (the promises: the tk_plat_ calls)
            /                  \
     tk/TKDOS.C                 tk/host/TKHOST.C
  INT 10h, 16h, 21h, 33h        keys from a script
  VGA ports, DJGPP libc         a remembered screen
  real DOS folders              drives = folders under a test root
```

The Makefile builds `DS.EXE` with `TKDOS.C`; `test/run.sh` builds the
test program with `TKHOST.C` instead. DS's own files are the same in
both, and none of them calls DOS: the file work's calls that DS 0.2.1 had
in its `DOS.C` (a file's attributes, free space, long names, a path's
true name, each drive's current folder, a program on the PATH) are TK
0.3's `tk_set_attr`, `tk_free`, `tk_long_names`, `tk_true_name`,
`tk_drive_dir` and `tk_which`. `FS.C` puts DS's names on them
(`fs_set_attr` and the rest), so `OPS.C` reads as it did.

DS draws with TK's calls (`tk_put`, `tk_text`, `tk_fill`, `tk_border`)
into TK's cells, in TK's colour roles (`tk_attr[TK_A_TEXT]` and the
rest). Two places outside TK still know about the tests, under `#ifdef
DS_TEST`: `FS.C`'s fault hooks (chapter 5) and the hooks in `MAIN.C` that
let a test see each command first. A normal build compiles none of that.

**Why this way.** It is the oldest trick for testable programs: put the
outside world behind a small interface, and give the tests a fake one.
Since DS 0.3 that interface is shared: DS, DX and later programs keep the
same promises, tested once, in TK's repository, where `TKDOS.C` is also
run against a pretend DOS that writes down every change it makes to the
machine.

### 3.3 The three columns and the List type

**The problem.** Show a folder of any size, with the folder above it, and
move through thousands of entries with no delay.

**How: the List.** `src/DS.H`:

```c
typedef struct { char dir[TK_PATH]; TK_Entry *e; int n, cur, top; unsigned char *mark, *kind; } List;
extern List mid, left;
```

- `dir` is the folder's path, `"D:\PROJ"`.
- `e` is a **pointer** to an array of `n` entries (`TK_Entry`, `src/DS.H`:
  name, size, time, attribute bits), read once and sorted.
- `cur` is the selected entry and `top` the first one on screen.
- `mark` has one byte per entry, 1 when marked.
- `kind` has one byte per entry, its `K_` kind once known, `0xFF` before.

`set_list` (`src/PANEL.C`) fills one in; `panel_go`
(`src/PANEL.C`) reads the folder into `mid` and its parent into
`left`, and selects in `left` the folder you are in. At a drive's root,
`left` is the list of drives instead (`drives_list`), with an
empty `dir`, and that is how the rest of the code knows it is looking at
drives.

The `kind` array is a **cache**. Finding a folder's kind means asking the
disk whether it holds `project.ini`. `list_kind` (`src/PANEL.C`)
does that only the first time a row is drawn:

```c
static int list_kind(List *l, int i)
{
    if (l->kind[i] == 0xFF)
        l->kind[i] = (unsigned char)kind_of(l->dir, &l->e[i]);
    return l->kind[i] & 0x3F;          /* (0x80, 0x40: read, and text: see panel_sel_kind) */
}
```

So a folder of 5,000 entries costs at most 20 disk checks (the rows you
see), not 5,000; files need none, but one: the selected file, when its
name says nothing DS knows (`.gitignore`, `NOTES`, `LIST.IGN`).
`panel_sel_kind` reads its first 512 bytes once (`kind_is_text`, in
`src/KIND.C`); if they are text, the preview, the status row and Enter
take it as `K_TEXT`. The answer is kept in the same array, in bits 0x80
(read) and 0x40 (text) that `list_kind` leaves out: the list still draws
the file by its name, as its neighbours, and it is not read again. The header of `PANEL.C` (`src/PANEL.C`) states the rule: a
folder is read once, keys only move the cursor, and only the rows on the
screen are drawn.

`panel_gen` (`src/PANEL.C`) goes up by one every time a folder is read
into the lists. Other parts keep the value they last saw and compare: if
it changed, what they cached is stale. `OPEN.C` uses it for the project
lookup (`src/OPEN.C`), and `PREVIEW.C` for its cache (3.5).

**How: the layout, with the arithmetic.** The widths are shares of the
screen's: `LEFT_W` is `tk_cols * 16 / 80` and `MID_W` `tk_cols * 31 / 80`
(`src/PANEL.C`), so on 80 columns they are 16 and 31, as in DS 0.2.1, and
on 132 they are 26 and 51. The preview gets the rest: `rw = tk_cols -
(LEFT_W + MID_W)`, 33 on 80 columns and 55 on 132. Each column has a one-cell frame on each side, so
the middle column's inside is 31 − 2 = 29 cells, and `column`
(`src/PANEL.C`) divides them:

```
 middle row, 29 cells:   ▸ ▒▒ NAME........ _ SIZE. __ DATE..
                         1  2      12      1   5   2    6     = 29
 so the name gets  nw = iw - 17 = 29 - 17 = 12   (exactly an 8.3 name: 8 + 1 + 3)
 left column inside:  16 - 2 = 14 = 1 marker + 2 icon + 11 name   (nw = iw - 3)
```

The size is right-aligned to end 8 cells before the right edge
(`x + iw - 8 - strlen(s)`, `src/PANEL.C`) and the date to end at the
edge (`x + iw - strlen(s)`). The test harness writes the same
numbers down as screen columns: name at 20-31, size at 33-37, date at
40-45 (`test/DSTEST.C`).

Vertically (`src/DS.H`): row 0 is the bar, the last row the keys,
the one above it the status row, and the desktop the `tk_rows − 3` rows
between. A column's frame takes the desktop's height, and its list has two
rows fewer (`list_rows`, `src/PANEL.C`):

```
 25 lines: desktop 25 - 3 = 22 rows, list 22 - 2 = 20 rows
 50 lines: desktop 50 - 3 = 47 rows, list 47 - 2 = 45 rows   (25 more; test_lines checks this)
 60 lines: desktop 60 - 3 = 57 rows, list 57 - 2 = 55 rows   (at 80 and 132 columns; test_sizes)
```

**How: keeping the cursor in view.** `column` adjusts `top` before
drawing (`src/PANEL.C`): if `cur` is above the window, `top =
cur`; if below, `top = cur − rows + 1`; then `top` is clamped to
`0 … n − rows`. Keys never touch `top`; drawing fixes it. This is why
`panel_move` can be four lines.

**How: the scroll bar thumb, in half rows.** `scroll_bar`
(`src/PANEL.C`) draws arrows at both ends and a track between,
`h − 2` cells tall. The thumb is one cell tall, but it moves in half
cells: at a half-way place it is drawn as the lower half block (DCh) in
one cell over the upper half block (DFh) in the next.

```c
        span = 2L * (h - 2) - 2;       /* the half rows the thumb's top can be at */
        pos = (span * top + (n - rows) / 2) / (n - rows);
        if (pos % 2 == 0)
            tk_put(r + 1 + (int)(pos / 2), c, CH_BLOCK, a);
        else {
            tk_put(r + 1 + (int)(pos / 2), c, CH_LOWER, a);
            tk_put(r + 2 + (int)(pos / 2), c, CH_UPPER, a);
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
`test/DSTEST.C`): the folder BIG has `n = 5000`, the list has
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
`(row − 1)(n − 1)/(rows − 3)` (`src/PANEL.C`).

**How: type to find.** A printable key other than Space is added to
`find` if some name starts with the result (`find_key`,
`src/PANEL.C`), and the selection jumps there. The text is
forgotten after `FIND_MS` (1000 ms) with no key, by comparing `tk_ms()`
values (`src/PANEL.C`). Space is never part of it: by a ruling
before the build, Space always marks (`docs/superpowers/records/ledger.md`,
pre-flight table). The cost, written in the ruling: you cannot type-find
past a space in a long name.

**How: reading again.** `panel_reread` (`src/PANEL.C`) reads the shown
folder again after anything that may have changed it, keeping the
selection by name and the marks on names still there. The marks are
matched in one pass (`src/PANEL.C`), like two sorted card piles:
both lists are in `fs_order`, so whichever entry comes first steps on.
That is `n + m` steps instead of `n · m`. This merge came from the final
review (`final-findings.md` item 6): the first version looked up each
marked name separately. If the folder is gone, `panel_reread` climbs to
the nearest folder above that can be read.

### 3.4 Reading a folder

**The problem.** Read a folder's entries, sorted folders first and then
by name, from DOS's own calls on DOS and from Linux's in the tests. And
never let DOS stop the program to ask "Abort, Retry, Fail?".

**How.** `fs_read` (`FS.C`) asks TK's `tk_dir_read`, with
`TK_DIR_HIDDEN` when View > Hidden files is on. TK reads the folder with
a callback that gathers the entries into a growing array, doubling its
room when full, so 5,000 entries need eight `tk_alloc` calls (64, 128,
... 8,192), not 5,000; then it sorts them with `qsort`: folders first,
then names compared by their capitals, ties broken with `strcmp`, so two
names that differ only in case always come out in the same order (TK's
`TKFILES.C`, `gather` and `entry_cmp`; chapter 0b shows the lines).

DS keeps its own `fs_order` (`FS.C`), the same order without the
tie-break, because `panel_reread`'s merge (chapter 3.3) walks the old and
the new list side by side in that order. And `fs_ready` passes
`first_only`, which stops at the first entry, so "can this folder be
read?" costs one entry.

On DOS, TK's `tk_plat_dir` uses DJGPP's `findfirst` and `findnext`, with
long names where DOS has them; the drives are found without touching a
disk, and B: is listed only when the BIOS says there are two floppy
drives. That is DS 0.2.1's code, moved into `TKDOS.C`.

**No "Abort, Retry, Fail".** When a drive is not ready, DOS calls
interrupt 24h, the **critical-error** handler, whose usual answer prints
"Abort, Retry, Fail?" over the screen and waits. While TK has the screen,
TK's own handler (16 bytes of real-mode code, DS 0.2.1's, in `TKDOS.C`)
answers Fail, so the DOS call simply fails and DS says "can't be read".
It is taken out while a program DS starts is running, so that program
sees DOS's usual question, and put back after. TK's tour, chapter 7,
explains it.

### 3.5 Kinds and the preview

**The problem.** Say what each file is, what Enter will do with it, and
show its inside on the right, without making the keys slow.

**How: kinds.** `kind_of` (`src/KIND.C`) decides from the name
alone, except for one disk check: a folder holding `project.ini` is a
DOSDev project. The extension lists are strings with a space on each
side of every entry, `" C H CPP CXX CC HPP HH HXX ASM INC S PAS PP BAS MAK "`
(`src/KIND.C`; the C++ extensions are DE's, since 0.2.1), and `ext_in` (`src/KIND.C`) looks for the
extension with a space before and after it, so `C` does not match inside
`CPP`. An extension that holds a space matches nothing (a fix in 0.2,
chapter 7.3). The kind then answers three questions in three small `switch`es:
its name (`kind_name`), what Enter does (`kind_enter`, one of `E_ENTER`,
`E_EDIT`, `E_RUN`, `E_ASK`, `E_SHOW`, `E_DX`), and its colour
(`kind_attr`). Since 0.4 a file of no other kind is `E_DX` when DX, the
file inspector, is there (`dx_here`, which `open_find_dx` sets once at
the start), else `E_SHOW`:

```c
    default: return dx_here ? E_DX : E_SHOW;   /* a picture, an archive, any other file */
```

The status row joins these (`panel_status`, `src/PANEL.C`):
`C source · 9,214 bytes · Enter opens it in DE`. The thousands tk_commas come
from `tk_commas` (`src/MAIN.C`), which writes a comma after a digit
when the number of digits still to come is a multiple of 3:
`(n − 1 − i) % 3 == 0`.

**How: the preview and its cache.** `preview_draw`
(`src/PREVIEW.C`) shows one of four things: a file's lines, in
syntax colours; a folder's entries; a project's `name`, `output` and
`template`, then its entries; or the facts (kind, size, date, attributes).
What it read is kept in one static struct, `pv` (`src/PREVIEW.C`),
and is used again as long as `kept` (`src/PREVIEW.C`) says it is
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
(`test_preview_limits`, `test/DSTEST.C`).

**How: reading a new selection.** `load` (`src/PREVIEW.C`) calls
`read_text` (`src/PREVIEW.C`), which asks `fs_load`
(`src/FS.C`) for at most `PV_MAX`, 65,536 bytes
(`src/PREVIEW.C`), and only for as many lines as the column has rows.
`fs_load` reads in 4,096-byte pieces and stops as soon as it has that many
line ends. A normal source file costs one piece. A one-megabyte file with
no line ends costs exactly 64 KB, never the whole file; a test checks
that exactly 65,536 bytes are read (`test/DSTEST.C`). Two more
rules in `read_text`: a zero byte in the first 512 bytes means "not text"
(`PV_TEXT`, lines 42 and 165-169), and byte 1Ah, DOS's old end-of-text
mark, ends the text. Then `index_lines`
(`src/PREVIEW.C`) records where each line starts, in `pv.start`.

**How: never holding up keys.** If the selection changed and a key is
already waiting, the preview is not read at all; the column stays blank
until the keys stop (`preview_ready`, `src/PREVIEW.C`):

```c
    if (!kept(path, e, h)) {
        int same = pv.valid && !strcmp(pv.path, path), was = pv.top;
        if (tk_pending() && !force)
            return 0;
        load(path, e, panel_sel_kind(), h);
```

(`force` is for Tab, which needs the answer now; see below.)

**Why this way.** The rule from `task-3-report.md` ("The tk_pending
choice"): keys that are waiting never wait on a preview read. Holding
Down through a folder of source files reads only the file you stop on.
One ruling worth knowing: batch files are previewed as text, though the
brief listed only source and text, because their lines are what you want
to see when choosing between Run and Edit (`ledger.md`, Task 3).

`draw_text` (`src/PREVIEW.C`) expands a tab to the next multiple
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
(`src/PREVIEW.C`) and keeps the answer in `pv.lang`, which `draw_text`
and `state_at` use (`src/PREVIEW.C`). The preview reads only the start
of a file at first, so is the start enough? It is: `fs_load` reads in
4,096-byte pieces and only then checks for line ends, so even the first
read holds the first 4 KB, or the whole of a smaller file, and the choice
is the one DE makes from the whole file. It is made again whenever the
file is read again (on the first scroll, or after Ctrl+R), from the same
first 4 KB. A test (`test_preview_cpp`, `test/DSTEST.C`) shows both
edges: a `.H` longer than 4 KB with `class` on line 300 is C++ from its
first screen, and one with `class` only after its first 4 KB stays C.
The choice is made before a 1Ah byte cuts the text, as DE's `buf_load`
also looks at the bytes as they are on the disk.

**How: C++ raw strings.** C++ has strings that run over lines,
`R"x( ... )x"`, ended only by `)` and the same delimiter (`x` here). DE
0.7's `syn_line` gives each delimiter its own state number, from 4
(`S_RAW`) up to 255, so a line's state says not only "inside a raw string"
but which one. That is why `pv.state` must hold a whole byte, as it
already did (`unsigned char`, `src/PREVIEW.C`), and why nothing in
`PREVIEW.C` may assume a state is small: it never does, it only stores
and passes them back. The numbers are kept in a table inside `SYNTAX.C`
for as long as DS runs, so a state means the same on every line, and the
kept states stay right while the preview is scrolled.

#### Scrolling the preview (new in 0.2)

**The problem.** In 0.1 the preview showed a file's first screen and no
more. In 0.2 you can scroll it, without the keys that move the file list
getting new meanings, and without making the list slower.

**How: the focus.** `panel_focus` (`src/PANEL.C`, declared in
`src/DS.H`) says which column gets the moving keys: 0 the file
list, 1 the preview. Tab gives the preview the focus through `give_focus`
(`src/PANEL.C`), but only when it can scroll, that is when it holds
more than fits (`preview_can_scroll`, `src/PREVIEW.C`); the facts
of a program never do, and on them Tab does nothing. `give_focus` remembers
the path of the selection it was given on, in `focus_path`, and clears the
find text. While the preview has the focus, the top of `panel_key`
(`src/PANEL.C`) sends the moving keys to it:

```c
    focus_moved();
    if (panel_focus) {
        /* The preview has the focus: the keys that move scroll it, and
         * the list's own keys (letters to find, Space, Backspace, Right)
         * do nothing. Enter, F2 and the rest act as from the list. */
        if (k == TK_TAB || k == TK_LEFT || k == TK_ESC) {
            panel_focus = 0;
            return 1;
        }
        if (preview_key(k) || (k >= ' ' && k < 256) || k == TK_BACKSPACE || k == TK_RIGHT)
            return 1;
    }
```

Tab, Left and Esc give the focus back. `preview_key`
(`src/PREVIEW.C`) takes Up, Down, PgUp, PgDn, Home and End. The
list's own keys (letters, Space, Backspace, Right) are swallowed, since
each would change the selection or the folder, which the design keeps to
the list (`ds-0.2-report.md`, "Where I differed"). Every other key falls
through, so Enter, F4, the menus and Alt+X work as from the list.

**How: scrolling by lines.** What the preview shows is a list of lines,
and `pv.top` is the first in view. For a file the lines are its lines
(found by `index_lines`); for a folder, its entries, with a project's facts
as its first lines, so they scroll away (`total`, `src/PREVIEW.C`).
`preview_to` (`src/PREVIEW.C`) moves `top` and keeps it between 0
and `max_top` (`src/PREVIEW.C`), which is `total − rows`: at the
end, the last line is on the last row. PgUp and PgDn move a screen less
one line (`page = ph − 1`), so one line of the old view stays as a
landmark. End asks for line `PV_MAX × 2`, past any possible end, and lets
the clamp stop it.

**How: reading more only when asked.** A new selection is still read only
for its first screen, exactly as in 0.1, so moving through a folder costs
the same. The first scroll that moves down calls `read_all`
(`src/PREVIEW.C`), which reads all of the first 64 KB, once
(`preview_to`, `if (top > 0) read_all();`). The tests count it: Tab alone
reads nothing, the first scroll reads 65,536 more bytes once, and more
scrolling reads nothing (`test/DSTEST.C`). The implementer read
all 64 KB at once rather than a piece at a time because the scroll bar
needs the number of lines, and End and the track need all of them
(`ds-0.2-report.md`). A file longer than 64 KB ends with a note,
`PV_NOTE`, "(the first 64 KB; F4 opens it all in DE)"
(`src/PREVIEW.C`), wrapped to the column by `note_lines`
(`src/PREVIEW.C`).

**How: colours when scrolled.** A line's colours depend on the lines
above it: line 31 is grey if a comment began on line 30. Starting the
colouring at the top of the view would get that wrong; starting at the
top of the file on every draw would be slow. So `pv.state` keeps, for each
line, the syntax state it starts in, worked out from the top only as far
as the view has gone, and never again (`state_at`,
`src/PREVIEW.C`):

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
(`src/PREVIEW.C`). This is the same idea as a prefix sum in
mathematics: each value depends on the one before, so you keep them all
once computed, and any later question is a lookup. Scrolling back costs
nothing. The cost is memory: on DOS about 5 bytes a line (a 4-byte `long` start and a
`char` state), at most about 330 KB for 64 KB of empty lines, freed at the
next selection (`ds-0.2-report.md`, concerns).

**How: the mouse and the scroll bar.** The wheel scrolls the column under
the pointer: over the middle column it moves the list, over the right one
it scrolls the preview 3 lines without moving the focus, over the left one
nothing (`panel_mouse`, `src/PANEL.C`). A press in the preview
gives it the focus (if it can scroll), and a press in the middle column
gives it back. The preview's scroll bar is drawn on the right column's
right edge by the same `scroll_bar` as the list's (3.3), when
`preview_bar` (`src/PREVIEW.C`) says there is one, and its arrows
and track work as the list's, in lines.

**How: the focus cue.** The column with the focus has a double frame
(`tk_border(..., focus)`), in the role `A_ACTIVE`, which is `TK_A_TYPE`
(`src/PANEL.C`); the others have single frames in `TK_A_FRAME`. While the
preview has the focus, the file list's selected row keeps its marker but
loses its bright bar (`src/PANEL.C`, `if (k == l->cur && (!middle ||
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
(`src/PANEL.C`):

```c
static void focus_moved(void)
{
    char p[TK_PATH];
    const TK_Entry *e = panel_sel();
    if (!panel_focus)
        return;
    if (e)
        fs_join(mid.dir, e->name, p);
    if (!e || strcmp(p, focus_path))
        panel_focus = 0;
}
```

It is called at the top of `panel_key` and of `panel_mouse`, and from
`check_focus` at each draw (`src/PANEL.C`), which also drops the
focus when the same file, read again, now fits. The tests replay the
reviewer's keys with all of them waiting (`t_batch = 1`,
`test/DSTEST.C`). The general lesson: a rule that must hold
before each event belongs where the events arrive, not where the screen is
drawn, because the screen is not drawn after every event.

**Keeping the place.** A new selection starts at its top (`forget` sets
`pv.top = 0`). The same file read again, after DE or Ctrl+R, keeps its
place, clamped if it got shorter (`src/PREVIEW.C` and `518-519`);
tests for both clamps came from the review (`ds-0.2-findings-1.md` item 3).

### 3.6 Opening things and running programs

**The problem.** Run DE, a program, a batch file or a build, give it the
whole screen as DOS had it, and come back with DS's screen exactly as it
was, even if the program changed the video mode, the colours or the
folder.

**How: choosing.** `open_enter` (`src/OPEN.C`) switches on
`kind_enter`: `E_EDIT` runs `DE NAME`, `E_RUN` runs the program, `E_ASK`
asks "Run it, or open it in DE?", `E_SHOW` says what the file is, and
`E_DX` runs DX on it (`show_in_dx`), as DE is run, with no pause. File >
F3, File > View in DX (`open_view_dx`), runs DX on the selected file
whatever it is; a picture (`.BMP`, `.PCX`) goes as `DX /SHOW NAME`, so
DX shows the picture first (`show_in_dx`); if DX ends with 1, as DX 0.3
and older do on a switch they don't know, DS runs `DX NAME` again
without it. Open with (`open_with`)
offers Editor (DE) or Inspector (DX) for any file, with different first letters, as `tk_pick` takes the first item
with the letter typed. When DE or DX ends with a code other than 0, DS
says so (`edit`, `show_in_dx`): what the program wrote went with DOS's
screen. A name that begins with `@` or `-` goes as `.\NAME`
(`quoted_arg`): DJGPP's start-up reads `@NAME` as a file of arguments. F9's
`open_build` (`src/OPEN.C`) finds the project at or above the shown
folder (`open_project`) and runs `build` from `project.ini`
when `build_on = dos`, else the project's `BUILD.BAT`. It reads those two
keys from any section of `project.ini`, because that is DE's contract,
while the preview reads `[project]` only (`src/OPEN.C`).

A name with a space is put in double quotes (`quoted`). A
command longer than `CMD_MAX` (126) is refused with a message (`fits`,
line 23), because DOS keeps a program's command line in a 128-byte area
of its PSP: one length byte, at most 126 characters, and a carriage
return.

**How: running.** Every run goes through `run_in` (`OPEN.C`):

```c
    if (tk_chdir(in)) {
        ...
    }
    st = tk_exec(cmd, flags);          /* TK gives it DOS's screen, and takes DS's back after */
```

1. `tk_chdir`: DOS's own current drive and folder become the shown
   folder, so the program runs where you are.
2. `tk_exec` (TK): the icons' characters get their own shapes back, then
   TK gives the program the screen as DOS had it (DOS's critical-error
   handler, DOS's size, colours and cursor, and the screen DOS showed
   before DS started), runs the command, keeps what the program left on
   the screen (so that is what DOS shows when DS ends), and with
   `PR_PAUSE` says "Press a key to go back." and waits. Then it takes the
   screen back: DS's size again whatever size the program left, the
   cells made again, the colours, the mouse, the icons.
3. `panel_reread`: the program may have changed anything on disk.

**Why this way.** A DOS program owns the whole machine while it runs; DS
just waits inside `system()`. So everything DS changed must be undone
before, and redone after, and DS must not assume anything about the
screen it gets back. In DS 0.2.1, DS did half of this itself (the shapes
before and after, the screen made again), so that its own tests checked
it; it is all TK's now, and TK's tests check it, against the pretend DOS
too (TK's tour, chapter 7). One behaviour changed with the move: after a
program that left another size, DS 0.2.1 drew on the program's size when
the display could not set lines; TK always sets DS's own size again.

`open_leave` (`OPEN.C`) is Alt+X's last step: a `tk_chdir` to the shown
folder, so the DOS prompt is where you were in DS. Since 0.4 the File
menu ends with TK's `TK_EXIT_ITEMS(C_EXIT)`: started from DOSDev's menu,
Exit to DOSDev (Alt+X) and Exit to DOS, else the one Exit; all give
`C_EXIT`, and `ds_main` ends with TK's choice of exit code:

```c
    return tk_exit_code();             /* 100: back to DOSDev's menu (it started DS); 0: DOS */
```

### 3.7 Menus, dialogs and the mouse

**The problem.** Menus, questions, an input line, a list and the manual,
all drawn over DS, all usable with keys and the mouse.

**How: DS's tables, TK's code.** DS's menus are tables of `TK_Item`
(`MAIN.C`): a label with `~X~` around its hot letter, the key text shown
at its right, the key itself, and the command:

```c
    { "~O~pen", "Enter", TK_ENTER, C_OPEN, NULL, NULL }, { "~E~dit", "F4", TK_F4, C_EDIT, NULL, NULL },
```

Two menus are made each time they open, by a `build` function that TK
0.3 calls (`TK_Menu`'s third field): Go, which lists the drives there are
now (`build_go`), and View, which shows "On" or "Off" at the right of
Icons and Hidden files (`build_view`):

```c
    out[1].keys = icons_on ? "On" : "Off";
    out[2].keys = cfg_hidden ? "On" : "Off";
```

The first menu is the system menu, its title the character F0h; `TK_App`'s
last field, 1, tells TK that F10 lights the menu after it, File, as DS
0.2.1 did.

TK draws the bar and the menus, and runs every dialog: the message box
and the question (`tk_message`, `tk_ask`), the line to type
(`tk_input`), the drives list (`tk_pick`), the size list
(`tk_pick_size`) and the manual (`tk_manual`, which DS calls with its own
`MANUAL` and a topic). Each dialog is a small loop inside the big one:
it draws all of DS first (`tk_paint`, which calls `ds_paint`), its box
over it, and waits for a key; so a dialog needs no idea what is under
it, and the caller simply waits for the answer: `tk_ask(...)` returns the
button chosen, like any function. That is why `WORK.C` can ask a
question in the middle of a copy with one line of code. TK's tour
explains the menus (chapter 4) and the dialogs (chapter 5).

The button that Enter takes first is chosen per question. Wherever
something would be replaced or removed, it is the one that does nothing:
Cancel in the Delete question (`tk_ask(..., 1)`, `WORK.C`), Stop in
"already there". Esc is -1, treated the same way. So Enter alone, or
Esc, never loses a file (the comment at the top of `WORK.C`). The lit
button has a marker at each end and its own colour, because in DE both
buttons were green and hard to tell apart (a look note in `ledger.md`,
Task 6); TK kept that.

**How: the mouse, and single versus double presses.** The platform
reports the button's changes as events: `TK_PRESS`, `TK_RELEASE`,
`TK_DRAG`, `TK_WHEEL`, and `TK_DOUBLE`. Every press goes through one
function, TK's `tk_mouse_press` (DS 0.2.1's `mouse_press`): a second
press on the same cell within 400 ms is a double press; then the memory
is cleared, so a third press is single again. TK draws the mouse pointer
itself, because the mouse driver draws none in the VESA text modes (80 x
60 and 132 columns); TK's tour, chapter 8, says how.

The rule for dialogs and menus: they act on `TK_PRESS` only and ignore
`TK_DOUBLE`. TK keeps that rule for every dialog it has.

**Why: a lesson from the final review.** At first every dialog accepted
both, through `M_PRESSED` (press or double). The final review
(`final-findings.md` item 2, rated Important) found what that did. A
double click on Replace: the first press answers "ONE.TXT is already
there", the box closes, the next box ("TWO.TXT is already there") opens
in the same place, and the second press answers that one too, a question
you never read. A double click on Delete: the first press deletes, the
box closes, and the second press lands on the list under it and opens
whatever row is there, which could run a program. The mouse driver knows
nothing of dialogs; only the program can tell that the two presses
belong to different questions.

The fix has two parts. Dialogs ignore `TK_DOUBLE`. And the middle column
opens a row on a double press only if the press before was the column's
own (`PANEL.C`, `panel_mouse`):

```c
        open = tk_mouse.event == TK_DOUBLE && mid.cur == mid.top + row && own_press == tk_mouse_presses - 1;
        mid.cur = mid.top + row;
        if (tk_mouse.event == TK_PRESS)
            own_press = tk_mouse_presses;
        return open ? 2 : 1;
```

`tk_mouse_presses` counts every press anywhere. The column keeps the count
at its own last single press in `own_press`. If that is exactly one less
than now, the previous press was on this column; if not, it was on a
dialog. The brief had asked only for "the row was already selected"; the
implementer showed with a test that this still opened a row when the
Delete button sat over the row that was selected after the delete, and
added the counter (`final-fix-report.md` item 2b). A press on the key
row is TK's: TK turns a single press on an item into its key, and a
double press into nothing, so with a menu open a double click on a
key-row item closes the menu and runs nothing (`test_key_row_double`).

The wheel scrolls the column under the mouse three lines a step
(`panel_mouse`, `3 * tk_mouse.wheel`); TK reads it from a driver that
has CuteMouse's wheel, one event a step.

### 3.8 The file-work engine and its safety rules

This is the part of DS that can lose your files, so it is the part that
was reviewed hardest: the move alone went through three rounds of
review fixes. Read the comment at the top of `src/OPS.C` first; it
lists every rule.

**The problem.** Copy, move and delete files and whole folders, so that
nothing is written over or deleted without a question, a failure at any
moment never leaves a half file under a real name or damages an original,
and what DS reports afterwards is true.

**How: two files, one interface.** `OPS.C` has no screen code. When it
needs an answer it calls a function the caller gave it, through a struct
of function pointers (`src/DS.H`):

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
`src/WORK.C`); the tests fill it with functions that answer from a
script (`test/DSTEST.C`). The engine cannot tell the difference,
which is why every safety rule can be tested on real folders without a
screen. If a callback is missing, the answer is Stop
(`ask`, `src/OPS.C`).

**How: the four steps.** `ops_run_states` (`src/OPS.C`) is four
calls in a row, each run only if the one before said `GO`:

```
 1. check_first         every check that needs nothing touched
 2. work_each           copy / delete / rename, one thing at a time
 3. remove_originals    a move's originals, only if all was copied, nothing skipped
 4. count_states        a move: what each thing is now, looked up on the disk
```

The condition for step 3 is written in `ops_run_states` itself, where it
can be seen (`src/OPS.C`):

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
(`src/OPS.C`):

1. Each thing given is still there (`fs_stat`).
2. Each can be walked to its end with no path too long (`count`). The
   reason: `fs_join` cuts a path at 260 characters, and a path cut short
   can name a different, real file. `OPS.C` builds paths only with its
   own `join` (`src/OPS.C`), which refuses instead of cutting,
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
compares neighbours (`same_name_twice`, `src/OPS.C`), so 5,000
names cost one sort, about 5,000 × log₂5,000 ≈ 61,000 comparisons,
instead of 5,000²/2 = 12.5 million for every pair (`final-fix-report.md`
item 1).

**Step 2, copying a file: the temporary name.** `copy_file`
(`src/OPS.C`) and `write_copy`:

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
find them (`src/OPS.C`); review round 1 of Task 6 (item 2) is
where every such put-back got its result checked.

One guard sits below the engine: `fs_rename` (`src/FS.C`) refuses
when the new name exists. C's `rename()`, on DJGPP as on Linux, silently
removes a file that already has the new name. DS never wants that.

**Step 2, a move.** On one drive, to a name nothing has, a move is a
rename: instant, and nothing is copied (`src/OPS.C`). Otherwise
it is a copy now and a delete later, in step 3. As it works, `work_each`
records flags for each thing (`F_RENAMED`, `F_WROTE`, `F_SKIP`, `F_WHOLE`,
`src/OPS.C`), for step 4.

**Step 3, removing a move's originals.** `remove_moved`
(`src/OPS.C`) removes a file only once its copy is there, is a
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
   anything is copied or removed (`ask_originals`, `src/OPS.C`).
   Now a Skip or Stop at that question happens with nothing touched.
4. Round 3 closed the gaps that remained. An original that becomes
   read-only after the question is kept, not removed unasked:
   `remove_moved` reads its attributes again from the disk and removes it
   only if it is on the list of approved ones (`src/OPS.C`). And a
   thing that was going to be a rename but turns into a copy (DOS refused
   the rename) is asked about then, before it is touched (`F_ASKED`,
   `src/OPS.C`).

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

So `count_states` (`src/OPS.C`) looks at the disk for each thing:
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

`move_report` (`src/WORK.C`) turns those counts into sentences,
and names the originals left in place when there are few enough. What was
not moved stays carried, so you can put it down again
(`src/WORK.C`).

The general lesson, as the controller put it: states inferred from
control flow go wrong with every new exit path; facts read from the disk
at the end do not.

**Deleting.** `delete_item` (`src/OPS.C`) walks a folder depth
first, asks about read-only, hidden and system files (`special`), clears
the read-only bit only after a yes and puts it back if the remove fails,
and leaves a folder in place if anything inside it was skipped. A link
(the host's tests have them; DOS has none) is removed as a link, never
followed (`is_dir` is false for a link, `src/OPS.C`).

**The talking side, WORK.C.** Marks are a byte per entry in `mid.mark`.
Ctrl+C and Ctrl+X copy the chosen entries' whole paths into `carry`
(`work_pick`, `src/WORK.C`), so what you carry survives going to
other folders. Ctrl+V (`work_paste`) drops carried paths that
no longer exist, runs the engine, reads the folder again, and reports.
A copy into the folder its original is in (`ops_here`) needs a name of
its own: `copy_names` asks it, offering `copy_suggest`'s free DOS name
(MAIN2.C), and hands the names to the engine in `OpsAsk.as`. A typed
name goes through `ops_name_problem`, as Rename's and New folder's do
(valid, no device's name, 8.3 where long names are off); the original
under any of its names (`ops_same_file`, DOS's true names: its short
alias too) is refused; and a folder's copy is never given a name that
is there, which would merge it into that folder. Before any of the
checks that follow it, `ops_name_case` chooses the spelling, by DE
0.10.1's rules N1-N4 (`src/DS.H` lists them): a new 8.3 name in
capitals, a name the folder has in one other case in the folder's
spelling. Rename and New folder use it too. It only spells: the
questions and refusals come after it, by DOS's own look.

Ctrl+R and the folder read again after DE, DX or a program first call
TK's `tk_rescan` for the shown folder's drive: in DOSDev that runs
DOSBox-X's `RESCAN X: /Q`, without which DOSBox-X's own list of a host
folder hides a file put there from Linux (a lookup by its exact name
too). DS's own file work needs none: DOSBox-X keeps its list right for
what DOS does.
`WORK.C` was split out of `PANEL.C` by the final review, because
`PANEL.C` did two jobs (`final-findings.md` item 10). In 0.1 its
functions kept their old `panel_...` names; in 0.2 they are `work_mark`,
`work_pick`, `work_paste`, `work_delete` and so on (`src/DS.H`),
so a name says which file it lives in. The 0.1 records in
`docs/superpowers/records/` keep the old names, as history.

`ask_progress` (`src/WORK.C`), called before each file, calls TK's
`tk_progress`, which shows "Copying" and the file's whole path on the
status row and checks for Esc (DS 0.2.1's `ui_progress`, now in TK). It
is only called between files, so a file is never stopped half written.
If a question was answered since the last file, it draws DS again first,
so the box is gone before the work goes on (TK's `tk_boxed`; the review
of 0.3 found that 0.3 at first redrew only after its own question). And
every question in the middle of the work goes through `ask` (`WORK.C`),
which first lets go of keys typed before the question was on the screen
(`tk_keys_drop`), so a second press meant for the question before can't
answer the next one unseen.

`move_report` and `report` say the facts first, a file by its name and
the folder shown as "here", and the folder's path once, last ("Here is
C:\OPSC."), with where the file it stopped at is when that is elsewhere
(`where_line`). The review of 0.3 found that a long folder, said in
three lines, pushed "These originals are where they were" out of the
box.

### 3.9 Icons, and the screen's size

**The problem.** Show small pictures (a folder, a page) while staying in
text mode, at every size the display has; and leave the PC exactly as DS
found it, on every way out, a crash included.

**How: redefining a character.** In text mode the VGA draws each
character from a **font**: for each of 256 codes, a bitmap of 16 rows (at
25 lines) or 8 rows (at 43 or 50 lines), one byte per row, 8 dots per
byte, the leftmost dot in the top bit. Change those bytes and every cell
on screen holding that code changes shape at once. DS uses 16 codes (2
per kind, `K_COUNT` = 8 kinds) as icons, each icon two cells wide.

The pictures are in the source as strings of `#` and `.` (`ICONS.C`), so
the picture is the data. `row_bytes` (`ICONS.C`) turns one 16-dot row
into two bytes:

```
 "..####.........."   ->  left  00111100 = 3Ch,  right 00000000 = 00h
  ^ dot i of the left half sets bit 0x80 >> i
```

`icons_set` (`ICONS.C`) builds all 16 characters' bytes at both heights
and gives them to TK in one call:

```c
    tk_shapes(codes, 2 * K_COUNT, dots16, dots8);
```

TK keeps a copy, and gives the shapes again whenever the screen is set up
again: a new size (the 16-row ones up to 30 rows, the 8-row ones above),
after a program, after `tk_screen_take`. So DS no longer gives them
again itself, as DS 0.2.1 did after 50 lines and after a program. TK
writes them to the VGA's font memory (plane 2), and puts the originals
back on every way out; TK's tour explains how (chapter 2, and chapter 7).
In the VESA text modes (80 x 60, 132 columns) the font cannot be changed
this way, so TK keeps the shapes and shows none: `tk_shapes_on` is 0,
and `icon_put` draws DS's plain characters instead, a small arrow in
front of a folder, a project or a drive. Back at a VGA size, the icons
come back.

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
draws for itself. DS and TK use the single lines (C0h-C5h, D9h, DAh), the
double lines (C8h-CEh) and the blocks (DBh-DFh) for frames, menus and the
scroll bar. The box-drawing characters that mix single and double lines
are never drawn, so the left halves are eight of those: C6h, C7h,
CFh-D4h (`ICONS.C`, its first comment and `codes`). The right halves are
other line characters never drawn (B5h-B9h, BDh, BEh) and D5h; for those
the ninth column is blank, or (for D5h) a copy of an eighth column that
every picture leaves blank. Either way there is a gap before the name. A
test checks that each left half is in C0h-DFh and each right half's last
column is blank, for the 16-row and the 8-row pictures (`test_icons`),
and another scans every kind of screen DS draws for an icon code anywhere
but in an icon (`scan_snap`).

Since an icon code could also appear in a file's name or text, TK draws
such a character as `.` while the shapes are on: `tk_text`, which every
name and title goes through, uses `tk_safe` (DS 0.2.1's `text_safe` and
`icon_safe`, now TK's). Only `tk_put`, which `icon_put` uses, draws the
codes as they are.

The left half's eighth dot is drawn twice, so the joined picture is 17
dots wide: column 8 appears doubled. The pictures use upright lines two
dots wide (`##`) because a VGA text dot is taller than it is wide.

**How: the screen's size.** View > Screen size (`view_size`, `MAIN.C`)
is TK's list, `tk_pick_size`. It answers 0 when the screen is now the
size chosen, which DS saves as its own; `TK_SIZE_DEFAULT` when the first
entry, the default, was chosen, and DS forgets its own; -1 for Esc or a
size the display refused (TK has said so):

```c
    int r = tk_pick_size();
    if (r == 0 && (tk_cols != cfg_cols || tk_rows != cfg_rows)) {
        cfg_cols = tk_cols;
        cfg_rows = tk_rows;
        config_save();
    } else if (r == TK_SIZE_DEFAULT && cfg_cols) {
        cfg_cols = cfg_rows = 0;
        config_save();
    }
```

At the start, `ds_main` follows the rule every DOSDev program follows:
its own saved size wins; else DOSDev's (`tk_size_default`, which reads
`DOSDEV_SCREEN`, such as `132x50`, and answers 0 only when it is well
formed and a size this display offers); else DOS's own:

```c
    if ((!cfg_cols || tk_set_size(cfg_cols, cfg_rows)) && !tk_size_default(&cols, &rows))
        tk_set_size(cols, rows);       /* DS's own size, else DOSDev's, else DOS's */
```

Read it as: when DS has no size of its own, or the display refuses it
(`tk_set_size` answers -1), take DOSDev's if it set one. A size the
display can't set leaves DOS's, and nothing is said: DS is still
usable, and the size list shows what there is. DOS gets its own
size back when DS ends and around a program (TK's tour, chapter 8).

**How: putting everything back, on every way out.** That is TK's whole
job at the end: on File > Exit, out of memory, a crash (SIGSEGV, SIGFPE,
SIGABRT, SIGILL) and `exit()` without `tk_done`, TK puts back the
character shapes, the colours, DOS's size and text mode, the mouse and
the critical-error handler, then lets the crash go on, so DJGPP still
prints its report on a normal screen. Ctrl+C is a key (Copy), not a
signal, and Ctrl+Break does nothing. TK's tour, chapter 7 ("A safe exit,
on every way out"), walks through it.

A test build can crash on purpose: built with `-DDS_TEST_CRASH`, Alt+F12
(or the system menu's "Crash now") runs `ud2`, an instruction the
processor does not have (`crash_now`, `MAIN.C`). DS's host tests do this
in a child process and check, through a pipe, that the shapes were put
back before the screen (chapter 5).

### 3.10 Settings: DS.INI

**The problem.** Remember three settings (the screen's size, icons,
hidden files) between runs, without losing anything else a person wrote
in the file.

**How.** `config_where` (`CONFIG.C`) takes the folder of `argv[0]`, the
path DS.EXE was started from (DJGPP gives `e:/bin/ds.exe`, which becomes
`E:\BIN`). `config_load` reads the file with TK's `TK_Ini`
(`tk_ini_load`, then `tk_ini_get` for `screen`, `icons` and `hidden`); a
value it does not know means the default. `screen = 132x50` is DS's own
size, `screen = default` none; an old `lines = 50`, from DS 0.2, with no
`screen` line, is read as 80 x 50. `config_save` sets the three keys
with `tk_ini_set` and writes the file with `tk_ini_save`.

TK keeps every line of the file as it was: a comment, another key or a
`[section]` is written back unchanged, in its place. A known key's line
is changed where it is, every line of it if the key is there twice
(`tk_ini_get` takes the last one, so each must say the new value), and a
key the file didn't have is added. The file is written to `TK$INI.TMP`
first, and given its own name only when it is whole: the same
temporary-name rule as the file work. In DS 0.2.1, `CONFIG.C` did all of
this itself, in 188 lines; TK's `TKINI.C` began as that code.

**Why.** Inside DOSDev, DS.EXE is on E:, which DOSDev records in an
overlay; writing is still allowed, and a file that can't be written is no
error: the settings last until DS ends (the comment at the top of
`CONFIG.C`). The key written twice was a real bug in 0.1: load took the
last line, save rewrote the first, so a change did not last (chapter
7.3).

---

---

## 4. How to change it: exercises

Each exercise names the function to change and the test to run or add.
Run the tests with `make test` (or `sh test/run.sh`); they take a few
seconds. Change one thing at a time, run the tests, and read the first
FAIL line: it says what was expected, and its line number.

### 4.1 Easy: a new file extension with its own name

Make `.LUA` files "Lua source", opened in DE.

- Change: `SOURCE_EXTS` in `src/KIND.C` (add ` LUA`, keeping a space on
  each side) and `kind_name` (`src/KIND.C`): add
  `if (ext_in(ext, " LUA ")) return "Lua source";` before the final
  `return "C source";`.
- Test: add a row to the table in `test_kinds` (`test/DSTEST.C`),
  such as `{ "D:\\PROJ", "game.lua", 0, K_SOURCE, "Lua source", "Enter opens it in DE" },`.
- Notice: the preview will show a `.LUA` file without colours. The
  colours come from `lang_of` in `SYNTAX.C`, which is DE's file and must
  stay identical (`SHARED.md`). Changing it is a decision, not an edit.
- Notice: `ext_of` (`src/KIND.C`) gives up on extensions longer than
  7 characters.

### 4.2 Easy: a new key

Make F3 read the folder again, like Ctrl+R.

- Change: an item has one key in TK (View > Read the folder again has
  Ctrl+R), so F3 goes where Del goes: in `ds_key` (`src/MAIN.C`), add
  `if (k == TK_F3) { do_command(C_REREAD); return 1; }`. Nothing else
  takes F3: TK's menus and items and `panel_key` all pass it on.
- Test: add `{ "<F3>", C_REREAD },` to the table in `test_commands`
  (`test/DSTEST.C`). `command_of` runs the keys with a hook that
  records the command instead of doing it.
- Also: the keys table in `DS.TXT` ("The keys"). `make test` then makes
  `src/MANUAL.H` again, and the test "src/MANUAL.H is DS.TXT as it is now"
  checks it. If you also add F3 to the key row (`key_row`,
  `src/MAIN.C`, a `TK_KeyItem` with no `shown` hook), `test_manual`
  (`test/DSTEST.C`) walks that same table through `t_key_row`
  and fails until the keys table in `DS.TXT` has a line for F3.
- Mind the focus: while the preview has it, `panel_key` swallows only
  letters, Space, Backspace and Right, so F3 still reaches `ds_key`'s
  last lines.

### 4.3 Medium: a new line in the preview's facts

Under the date, show how many days ago the file changed: "12 days ago".

- Change: `draw_facts` (`src/PREVIEW.C`). After the date line:

  ```c
  long days = (long)(difftime(time(NULL), t) / 86400);   /* 86,400 seconds in a day */
  snprintf(s, sizeof s, "%ld day%s ago", days, days == 1 ? "" : "s");
  tk_text(r + row++, c, s, a, w);
  ```

  `row` counts the lines drawn, and every line after yours moves down by
  one.
- Test: `test_preview_facts` (`test/DSTEST.C`). Run it before you
  add a check: two existing checks will fail, because they expect the
  attributes on screen row 5 (`pv_row(5)`), and your line is there now.
  That is a lesson in itself: a test pins down layout too. Move those
  checks to row 6, and add one for your line on row 5. The test tree's
  `DATA.BIN` has a known time, `t_thisyear` (2 or 3 January this year at
  noon, `test/DSTEST.C`), so you can work out the expected number
  in the test the same way.
- Think about: a file dated in the future (a wrong clock) gives a
  negative number.

### 4.4 Medium: a new menu item

Add Go > "Root of this drive", hot letter R, which goes to `X:\`.

1. A command: in `src/DS.H`, add `C_ROOT` anywhere before
   `C_DRIVE`. It must be before, because `C_DRIVE + 0` is A:, `C_DRIVE + 2`
   is C:, and so on: the drives are the numbers after `C_DRIVE`.
2. What it does: in `do_command` (`src/MAIN.C`), add
   `case C_ROOT: panel_visit("\\"); break;`. `panel_visit` already
   understands a path that starts with `\` as "on the shown drive"
   (`whole_path`, `src/PANEL.C`).
3. The item: Go is made as it opens, by `build_go` (`src/MAIN.C`), TK's
   `build` hook. Add your item after Up, as Up is added:
   `out[n].label = "~R~oot of this drive"; out[n].keys = ""; out[n++].cmd = C_ROOT;`
   (and one more to the room it checks for, `max < 34`).
4. A clash: the Go menu gives each drive a hot letter, except the letters
   its own items use: U, G and Y (`taken`, in `build_go`). With your item,
   R is taken too: add `|| letters[i] == 'R'` there, or a drive R: would
   have the same hot letter.
5. Tests: add `{ "<Alt-G>r", C_ROOT },` to `test_commands`, and to
   `test_command_work` (`test/DSTEST.C`) a check in the style of
   `start_in("D/PROJ/LIBS", "<Alt-G>r<Alt-X>"); CHECK(col_of(1, " D:\\ ") == 17, ...)`.
6. The manual: `DS.TXT`, "The menus", says what Go has.
   `test/package.sh` (run by `make package`, which needs the DOS
   compiler) checks that the manual names every command's menu item.

### 4.5 Medium: a new icon picture

Give "any other file" (`K_OTHER`) a new picture.

- Change: `big[K_OTHER]` (16 rows) and `small[K_OTHER]` (8 rows) in
  `src/ICONS.C` and `256-265`. Each row is 16 characters: the
  first 8 are the left cell, the last 8 the right cell.
- Rules: the right cell's last column (character 16) must stay `.`, so
  there is a gap before the name. The left cell's eighth dot (character
  8) is repeated by the VGA into the ninth column, so a line through
  characters 8 and 9 joins smoothly. Upright lines look best two dots
  wide.
- Test: `test_icons` (`test/DSTEST.C`) checks the last-column rule
  for the 16-row pictures and, since 0.2, for the 8-row
  ones. Read the second check: it starts DS with `TO50` (View > Screen
  size, 80 x 50) and looks at `t_shape_dots` with `t_shape_height == 8`.
- See it for real: the only true test of a picture is a VGA, or DOSBox-X.

### 4.6 Medium: PgDn in the preview by half a page

Make PgUp and PgDn move the preview by half a screen instead of a screen
less one line.

- Change: `preview_key` (`src/PREVIEW.C`). The page is
  `int page = ph > 2 ? ph - 1 : 1;`, where `ph` is the rows the preview
  was last drawn in. Half a page is `ph / 2`, but think about the small
  cases: with `ph` of 1, `ph / 2` is 0 and PgDn would do nothing, so
  keep at least 1.
- Notice: the preview's scroll bar arrows use a page too, in
  `panel_mouse` (`src/PANEL.C`, `page = rows > 2 ? rows - 1 : 1`).
  Decide whether a click on the arrow should match the key, and if so
  change both, or better, give PREVIEW.C one function that says what a
  page is.
- Test: `test_preview_scroll` (`test/DSTEST.C`). The checks
  "PgDn scrolls a screen, less one line" and "...PgUp back"
  expect `int v020;` on row 2 after one PgDn, with 20
  rows. Work out the new answer. `make_scroll` (`test/DSTEST.C`)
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

- In `fs_rename` (`src/FS.C`), take out the check that the new name is
  free (`if (!tk_stat(to, &e))`). Run the tests: the checks of a copy
  that must never write over a file fail. Then put the code back.
- In `view_size` (`src/MAIN.C`), take out the `else if` that forgets
  DS's own size. The check "...which takes DOSDev's size and forgets DS's
  own" (`test_size_rule`) fails: the next start would not follow
  DOSDev.
- In `focus_moved`'s caller `panel_key` (`src/PANEL.C`), remove the
  call. Which tests fail, and why do the one-key-at-a-time tests still
  pass? (Chapter 3.5, "Why the focus is checked on every key".)

### 4.8 Hardest: a new kind

A new kind, say `K_IMAGE` for `.BMP` and `.PCX` files, touches most of
DS. That is the point of the exercise: follow the compiler and the tests.

- `src/DS.H`: add `K_IMAGE` before `K_COUNT`. `K_COUNT` sizes several
  arrays, so the compiler will now point at some of what must change.
- `src/KIND.C`: `kind_of`, `kind_name`, `kind_enter`, `kind_attr`.
- `src/ICONS.C`: `codes[]` needs two more codes, in the order of the
  enum. Left half: one of D6h-D8h (mixed lines DS never draws, in
  C0h-DFh). Right half: another of them, with a picture that leaves its
  last column blank. Then a `big` and a `small` picture.
- TK takes up to 32 characters' shapes (`tk_shapes`, `TK.H`), so up to
  16 kinds fit.
- `test/DSTEST.C`: the table `enter[]` lists what Enter does for
  each kind, and a check fails when it doesn't have `K_COUNT` values. (In
  0.1 it was `enter[K_COUNT]`, and C silently filled a missing value with
  0; 0.2 made it fail instead.) Add the value.

---

## 5. How the tests work

### Running them

```
make test                              # all host tests (775 checks) and the files' checks
make test DE=/path/to/dosdev-editor TK=/path/to/dosdev-toolkit
                                       # also: SYNTAX.C still equals DE's, tk/ is TK's at its commit
sh test/run.sh                         # the host tests alone, without make
```

`test/run.sh` builds one test program from DS's files, TK's files but
`TKDOS.C`, TK's stand-in `tk/host/TKHOST.C` and `test/DSTEST.C`, with
`-fsanitize=address,undefined`. The **sanitizers** stop the run at the
first memory error (reading past an array, using freed memory) or
undefined behaviour (a signed overflow), with the line. It defines
`DS_TEST` (the test hooks), `DS_NO_MAIN` (so `MAIN.C`'s `main` is left
out and `DSTEST.C`'s is used) and `DS_TEST_CRASH` (the crash key). Then
it runs it, with a scratch folder and `DS.TXT`'s path. It prints one line
per section, a line for each FAIL, and the totals.

`TKDOS.C` is not built here: it is tested in TK's repository, where it is
type-checked against stand-ins for DJGPP's headers and run against a
pretend DOS. `test/files.sh` checks the repository's files: that `tk/`
holds TK's files unchanged (`tk/TK.SHA`), that `FILES.RSP` lists every
source file, and that `BUILD.BAT` and `FILES.RSP` have DOS's line ends.

### The stand-in platform

`tk/host/TKHOST.C` is TK's, and keeps every promise of `TK.H`'s platform
calls, Linux's way. DS's tests use what DS 0.2.1's `test/HOSTPLAT.C` had,
under TK's names (`tk/host/TKTEST.H` lists them):

- **Keys** come from a script, queued by `t_keys`. When the script runs
  out, the stand-in returns Esc, to close whatever is still open, and
  after 2,000 of those it stops the run ("the program kept asking for
  keys after the script ended"), so a dialog that never closes can't hang
  the tests.
- **The screen** is kept: `tk_plat_show` copies the cells into
  `t_screen`, which the tests read, at the size the screen has
  (`t_rows`, `t_cols`: a test sets them before DS starts to give DOS
  another size, such as 132 x 60).
- **The clock** moves on 50 ms each time it is read, so time passes as DS
  works, and a test can jump it forward.
- **Drives are folders**: with `t_root` set to a scratch folder,
  `D:\PROJ\MAIN.C` is `<root>/D/PROJ/MAIN.C`. A name starting with a dot
  counts as hidden, and a file no one may write as read-only.
- **Programs don't run**: `tk_plat_run` records the command, its flags
  and the folder, and can call a test's function while it "runs"
  (`t_run_hook`: delete a file, change the screen size).
- **Shapes and sizes** are counted and kept (`t_shape_calls`,
  `t_shape_height`; `t_lines_ok` says whether the display can change
  size, `t_size_fail` makes a change fail); a pipe can report "S" for
  each time the shapes are put back and "D" for the end, which is how
  the crash test sees what was put back.

DS's harness, at the top of `test/DSTEST.C`, keeps DS 0.2.1's names for
TK's helpers, so its 719 old checks read as they did: `keys` is
`t_keys`, `screen_has` `t_has`, `char_at` `t_char`, and so on. Where TK
draws something differently by design, the check was changed, and
`docs/superpowers/records/ds-0.3-report.md` lists each one with the
reason.

### Scripted keys

`keys` (`test/DSTEST.C`) turns a string into keys: characters are
typed as they are, `\n` is Enter, `<Name>` is a key by name (`<Down>`,
`<F8>`, `<Alt-X>`, `<Ctrl-Shift-F>`), and `<<` is a `<`. `mouse_ev`
(line 126) queues a mouse event, `wait_ms` moves the clock.
Two script-only keys never reach DS: `<Snap>` keeps the screen as it is at
that moment in `t_snap` (useful to see a dialog before it closes), and
`T_WAIT`.

`start(script)` runs all of DS, `ds_main`, on the script;
`start_in(folder, script)` first changes to a folder of the
test tree, because DS starts in the current folder. A script normally
ends with `<Alt-X>`.

### Reading the screen

`row_text(r)` is screen row `r` as a string; `screen_has(r,
s)`, `screen_find(s)` and `col_of(r, s)` search it; `char_at` and
`attr_at` read one cell's character and colour; `snap_has` searches the
snapped screen. Helpers for the columns build on these: `sel_name`
(line 604) is the name under the middle column's highlight, and `pv_row`
(line 937) is a row of the preview.

A typical test (`test_status_kind`, `test/DSTEST.C`):

```c
    start_in("D/PROJ", "ma<Esc><Alt-X>");
    CHECK(!strcmp(sel_name(), "MAIN.C") && col_of(23, "C source \xFA 9,214 bytes \xFA Enter opens it in DE") == 1,
          "MAIN.C, 9,214 bytes: C source \xFA 9,214 bytes \xFA Enter opens it in DE");
```

Type "ma" (type to find), Esc, Alt+X; then check the selection and the
status row's text and its column. `CHECK(cond, what)` counts a
pass, or prints "FAIL what (line N)".

### The file-work tests, on real folders

`make_tree` builds a tree of real files under the scratch
folder: drives C, D and E, a project, a folder of 5,000 files, a 1 MB
text file, a read-only file, a file with a zero byte, and more. The file
work tests use a fresh small tree each time (`make_ops`).

The engine is tested directly, without the screen: `run1` and `ops_run`
are called with the test's own `OpsAsk`, `asker`, whose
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
| `fs_test_rename_fail_at`, `fs_test_rename_fails` | `src/FS.C` | the Nth `fs_rename` from now fails, and so many after it |
| `fs_test_remove_fail_at`, `fs_test_rmdir_fail_at` | `src/FS.C` | the Nth remove or rmdir fails |
| `ops_test_fail_after_bytes` | `src/OPS.C` | a copy fails, as if the disk were full, after this many bytes |
| `ops_test_before_removal` | `src/OPS.C` | a function called once a move has copied all, before its originals go |
| `t_free`, `t_lfn`, `t_true_name_off` | `tk/host/TKHOST.C` | free space, long names, true names, as a test wants them |
| `t_dir_fail` | `tk/host/TKHOST.C` | a folder that can't be read |
| `t_batch` | `tk/host/TKHOST.C` | every key of the script is waiting at once, as when keys are typed ahead: `tk_pending` says so, and DS draws nothing until they run out |
| `t_command_hook` | `src/MAIN.C` | sees each command first; can stop it |
| `t_run_hook` | `tk/host/TKHOST.C` | runs while a program "runs" |
| `t_dir_reads`, `t_file_reads`, `t_file_bytes` | `tk/host/TKHOST.C`, `src/FS.C` | count the folders read and the files the preview read, so a test can check that moving never reads the disk again |

For example, in `test_ops_failing` (`test/DSTEST.C`):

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

`test_icons_run` (`test/DSTEST.C`) forks a child process, which starts DS
and presses Alt+F12. The child dies of SIGILL; the parent reads from a
pipe, to its end, what the stand-in platform reported, and checks "SD":
TK put the shapes back, then the screen.

### Adding a test

1. Find the section for the part you change (`test/DSTEST.C` has one
   function per section, called in order from `main`).
2. Write the check first, run `make test`, and see it fail for the right
   reason. The build records do this for every behaviour.
3. Use `reset()` (or `look_reset()`, `run_reset()`) before `start_in`,
   so counts and hooks from earlier tests don't leak in.
4. Check both what the screen says and, for file work, what is on the
   disk.
5. For a new section, write a `static void test_...(void)` and call it
   from `main`.

What the host tests cannot check: how a real BIOS, VGA, mouse driver and
DOS behave. TK's repository runs `TKDOS.C` against a pretend DOS, but
only a real machine (or DOSBox-X) shows the screen. `TESTING.md` is the checklist for a
real machine.

---

## 6. Glossary

**Array.** A row of values of one type, one after another in memory.
`tk_cells[165]` is the 166th element, counting from 0.

**Attribute.** The colour byte of a text cell: foreground + 16 ×
background. 1Eh is yellow (14) on blue (1).

**BIOS.** The PC's built-in software, in ROM. Programs call it through
interrupts for the screen (10h), the keyboard (16h) and more.

**Cache.** A copy of something slow to get, kept to be used again. It
must be thrown away when the original may have changed, which is the hard
part.

**Callback.** A function you hand to another function, for it to call
later. TK's `tk_plat_dir` calls `gather` once for each entry.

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

**Pointer.** A variable holding a memory address. `TK_Entry *e` points at an
`TK_Entry`; `e[i]` is the i-th one from there.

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

**struct.** A record of named fields of any types. `TK_Entry` is a struct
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

### 7.0 The first item, now done: one copy of the screen code

The first thing I would have done differently was to keep DS's screen,
menu, dialog and DOS code out of DS. DS carried its own copy of it
(`SCREEN.C`, `DOS.C`, `UI.C` and the stand-in `test/HOSTPLAT.C`, 2,444
lines, and parts of `MAIN.C`, `FS.C` and `CONFIG.C`), DE carried an older
copy, and every fix to one had to be made again in the other, or the two
drifted apart (DE 0.8's screen sizes and mouse pointer never reached DS
0.2.1). DS 0.2.1's
copy became TK, and DS 0.3 is built on TK: those files are gone from DS,
and `tk/` holds TK's, checked by checksum against TK's repository.

What the move taught:

- **Rename, don't map.** The plan in TK's `MIGRATE.md` suggested a header
  of `#define put tk_put` lines first. Renaming DS's code to TK's names
  in one pass, with a script that renamed only whole words (and drawing
  calls only as calls), and then building, was quicker and left nothing
  half named. The only aliases left are the ones `SYNTAX.C` needs, so it
  can stay DE's file.
- **The tests carried the move.** DS's 719 checks drive DS through keys
  and read the screen; almost none named a function that moved. Ported to
  TK's stand-in, they all ran, and the few that changed are the ones
  where TK does something differently on purpose (the size list in place
  of 50 lines, DOS's size back after DS ends, TK's own size after a
  program). Tests that check behaviour, not code, survive a rewrite.
- **What a library should take, and what not.** TK took what any program
  needs (the file calls, menus built as they open, the progress line,
  the screen size rule) and nothing that only DS knows: the columns, the
  file work, the preview, the kinds, the icons and the open rules stayed
  in DS, on TK's public calls. Where DS needed something only for itself
  (Del as a second key for Delete), it stayed in DS's `ds_key`.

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
    DOSDev's variables are set (`tk_in_dosdev`, `src/MAIN.C`).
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
- (DS 0.3: four items that were here were about DS's own DOS code, and
  went to TK with it: GC register 6, the shapes put back with the pointer
  shown, DOS's 28 or 43 lines coming back as 50, and the crash path
  calling `free`. TK's `SHARED.md` and its reports say what became of
  each; DOS's size now always comes back as it was.)
- **DS.INI** is read up to 16 KB (TK's `TK_INI_MAX`); a longer file is
  cut there when DS writes it.
- **The host tests always define `DS_TEST_CRASH`**, so the test program
  is never quite the normal build.
- **`tk_which` doesn't look in the current folder**, which
  COMMAND.COM searches first (`task-4-report.md`).
- **`open_leave` ignores `tk_chdir`'s result** (`src/OPEN.C`).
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
  can still count as "copied whole" (`src/OPS.C`).
- **Ctrl+Break and programs**: it doesn't stop a program DS started
  (`ledger.md`, Task 4).
- **Tab on a full key row** (new in 0.2). In a project's folder on 80
  columns, with F9 Build and Tab Preview shown, Alt+X Exit is the item
  left out of the key row; File > Exit and Alt+X itself still work
  (`src/MAIN.C`, `ds-0.2-report.md`, fix round 1 item 6).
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
   only past the list's start (`src/KIND.C`). Test: both names are
   "File".
2. **DS.INI with a key written twice.** Load took the last line, save
   rewrote the first, so a change did not last. Fixed: save rewrites every
   line of the key (`src/CONFIG.C` then; in 0.3 TK's `TKINI.C` does it). Test in `test_settings`
   (`test/DSTEST.C`).
3. **A stale comment** in `do_command` said PANEL.C asks; it now says
   WORK.C (`src/MAIN.C`).
4. **Unused names in DS.H.** `CH_TRACK` and `CH_THUMB` are gone; the two
   characters written inside strings are named `S_DOT` and `S_SYSTEM`
   (`src/DS.H`) and used by PANEL.C's status row and the bar (in 0.3,
   the system menu's title in MAIN.C).
5. **A read-only bit lost** on `copy_file`'s "Not renamed" path: the old
   file kept under its `DS$TMP` name now gets its read-only bit back
   (`src/OPS.C`). Test with the rename-failure hook.
6. **Test tables that couldn't notice a change.** `enter[]` is unsized
   and checked against `K_COUNT` (`test/DSTEST.C`), and
   `test_manual` walks the key row's own table through `t_key_row`
   (`src/MAIN.C`, `test/DSTEST.C`) instead of a fixed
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
