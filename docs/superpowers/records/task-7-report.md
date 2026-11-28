# Task 7 report: icons, 50 lines and settings

Commit: 8629ee7 (on 17ded93).

Status: DONE_WITH_CONCERNS. The concerns are at the end. All of them need a real DOS run, which I can't do here.

## What I built

- **src/ICONS.C** (new) draws the icons. Its parts:
  - `icons_on`, `icons_set(on)`, `icon_put(r, c, kind, a)`.
  - `icon_safe(ch)` and `text_safe()`: while the icons are shown, an icon's code in a name or a file is drawn as `.`.
  - The pictures are in the source as `"#"`/`"."` strings, one string a row, so the picture is the data. Each kind has a 16x16 picture and a 16x8 one. `icons_set` turns them into bytes (the leftmost dot is the top bit) for the screen's height: 8 rows from 50 lines, else 16.
- **Character codes.** The left halves are C6h, C7h and CFh-D4h; the right halves are B5h-B9h, BDh, BEh and D5h.
  - These are the box-drawing characters that mix single and double lines. DS never draws them.
  - A left half must be in C0h-DFh. On a VGA's 9-dot cells, only those codes repeat the eighth dot column into the ninth, so the two halves join.
  - Every right half leaves its last column blank, which gives a gap before the name. D5h repeating its eighth column is therefore harmless.
  - 8-dot cells are not used.
  - The reason is written in ICONS.C's header comment and in SHARED.md's DOS.C row. DOS.C needed no change for it.
- **Platform, DOS.C:**
  - `plat_shapes` checks for a VGA (INT 10h AX=1A00h), a text mode, a BIOS character height (40:85h) equal to the height asked for, and font block 0. If any check fails it returns -1.
  - The first time, it reads the originals from plane 2. It maps plane 2 at A0000h with the sequencer and graphics-controller registers, with interrupts held off and the mouse pointer hidden.
  - It writes the new shapes with INT 10h AX=1100h, one character at a time, through the transfer buffer.
  - `plat_shapes_done` writes the originals back if they are still in the font. A mode set or a change of lines has already reloaded the BIOS's own shapes, so it does nothing after one. It is safe to call twice.
  - `plat_lines(25|50)` works only on a VGA in mode 3. It sets mode 3 again, then the 8x8 font (AX=1112h) for 50 lines. It learns DOS's colours (the DAC) before the first mode set, so they can be put back, and then calls `take_screen` again.
  - `give_screen` is used by exit, `plat_run` and the crash handlers. It does, in order: the shapes, DOS's number of lines (only if DS changed them), the colours (also after any mode set by DS), the cursor and DOS's screen.
  - `come_back` sets DS's lines again after a program.
- **src/CONFIG.C** (new) reads and writes DS.INI.
  - It provides `config_where(argv0)`, `config_load()`, `config_save()` and `cfg_lines`, `cfg_icons`, `cfg_hidden`.
  - DS.INI is in argv[0]'s folder. DJGPP's `e:/bin/ds.exe` becomes `E:\BIN`.
  - The keys are `lines = 25|50`, `icons = yes|no` and `hidden = yes|no`, in any capitals. A value DS doesn't know means the default.
  - Lines DS doesn't know (comments, other keys, sections) are kept in place. A known key's line is rewritten where it was; a missing one is added at the end. Lines end in CRLF.
  - DS writes `DS$INI.TMP`, removes the old DS.INI, then renames. Any failure is silent.
- **src/MAIN.C:**
  - View > 50 lines, Icons and Hidden files take effect at once. DS.INI is saved only when a setting really changed. 50 lines on a screen that can't: "This screen can't show 50 lines, so DS stays as it is." Icons on a display that can't: a message too.
  - New `ds_screen()` reads the size again and gives the shapes again.
  - Exit calls `plat_shapes_done`, then `theme_done`, then `plat_done`; out of memory does the same.
  - Crash handlers for SIGSEGV, SIGFPE, SIGABRT and SIGILL only. Each puts everything back, sets SIG_DFL and raises the signal again, so DJGPP still prints its report. SIGINT stays ignored, as ruled. The handlers DS found are put back after a normal end.
  - **The crash key (`-DDS_TEST_CRASH` builds only):** Alt+F12, or the system menu's last item, "Crash now (a test build)", which is also F10, Left, Enter, Up, Enter. It runs `ud2` (an invalid opcode), so it is a real processor exception that DJGPP turns into SIGILL. A normal build has neither the key nor the item: `strings build/DS.EXE` has no "rash now".
- **src/OPEN.C:** `run_in` calls `plat_shapes_done()` before `plat_run` and `ds_screen()` after it.
  - **Differs from the brief:** the brief says `plat_run` itself re-applies the shapes. Here DS re-applies them after `plat_run` returns, so the host tests check DS's own code, not the stand-in.
  - DOS.C's `plat_run` still restores the shapes, the lines and the colours before the program, and DS's lines after it.
- **src/PANEL.C:**
  - Names are drawn in their kind's colour (`kind_attr`, KIND.C). The icon takes the same colour.
  - Names and titles go through `text_safe`.
  - Reading a folder passes `cfg_hidden`.
  - The scroll bar has a clear track. The thumb is DBh, or DCh over DFh at a half-row place.
  - **Differs from the brief:** the scroll bar is in PANEL.C, not UI.C, because that is where it was.
- **src/PREVIEW.C:**
  - The folder preview passes `cfg_hidden`. What was kept is read again when the setting changes.
  - Entries are drawn in their kind's colours.
  - Text and names go through `icon_safe` / `text_safe`.
- **src/UI.C** carries the owner's look points 2-4:
  - The lit button is `A_BUTTONSEL` with \x10 and \x11 at its ends; the others are `A_LIST` (black on cyan in Borland blue). DE uses no markers; I added them, as the dispatch allowed.
  - The manual window is `DESK_ROWS - 1` high, so it and its shadow stay on the desktop.
  - The Go menu's drives show no key, and F2 sits on no item.
  - View's items show "On" or "Off" at their right.
  - The status row, dialog text and titles, the input field, the label and list items go through `text_safe`.
- **Colours (point 1)** use SCREEN.C's roles; SCREEN.C is untouched:
  - folders and drives: `A_KEYWORD` (bright white);
  - projects: `A_TEXT` (the old yellow);
  - programs and batch files: `A_STRING` (green);
  - everything else: `A_COMMENT` (gray; the light theme's row has its own gray).

  A test checks all four themes: folders differ from plain files, on the column's background.
- **The mouse at 50 lines.** I checked DE's assumption: in text mode a mouse driver counts 8 units a cell across and down, whatever the font height, so `y / 8` is still the row at 50 lines. The risk is the driver's range. After a font change (AX=1112h is not a mode set) a driver may keep 0-199, the range for 25 lines, and could never report rows 25-49. DS resets the mouse after each change of lines (`take_screen`), as before, and now also sets the range with functions 7 and 8: 0 to cols*8-1 and 0 to rows*8-1. Needs a real run to confirm.
- **DS.TXT:**
  - new topic "How DS looks": the icons and when they are plain, the colours, the lit button, 50 lines, hidden files, DS.INI and the overlay on E:;
  - View in "The menus" describes the three settings;
  - the "do nothing yet" sentence is gone.

  src/MANUAL.H is regenerated. README.md's "The View settings do nothing yet" became true text. SHARED.md is updated (DOS.C, UI.C, HOSTPLAT, stubs, run.sh).
- **Other changes:**
  - **Makefile:** ICONS.C and CONFIG.C added to SRC. BUILD.BAT uses `src\*.C`, so it needs no change.
  - **test/run.sh:** the two new files, and the test build now uses `-DDS_TEST_CRASH`.
  - **Stubs:** `inportb`, `outportb` and `outportw` (pc.h); `dosmemget` (movedata.h); `__tb` (go32.h); the DPMI interrupt-state calls (dpmi.h).

## The icons

As drawn on screen. Each row is left 8 dots, then the ninth (a copy of the left half's eighth dot, because the left code is in C0h-DFh), then right 8 dots, then a blank ninth. All are one colour, the cell's foreground.

```
K_FOLDER (codes C6 B5)
    16x16 (25 lines)        16x8 (50 lines)
    |                  |   |  ###             |
    |                  |   | ## ########      |
    |                  |   | ##############   |
    |  ####            |   | ##          ##   |
    | ##  ##           |   | ##          ##   |
    | ##   ########    |   | ##          ##   |
    | ##          ##   |   | ##############   |
    | ###############  |   |                  |
    | ##           ##  |   
    | ##           ##  |   
    | ##           ##  |   
    | ##           ##  |   
    | ###############  |   
    |                  |   
    |                  |   
    |                  |   

K_PROJECT (codes C7 B6)
    16x16 (25 lines)        16x8 (50 lines)
    |                  |   |  ###             |
    |                  |   | ## ########      |
    |                  |   | ##############   |
    |  ####            |   | ##    ##    ##   |
    | ##  ##           |   | ##   ####   ##   |
    | ##   ########    |   | ##    ##    ##   |
    | ##          ##   |   | ##############   |
    | ###############  |   |                  |
    | ##      #    ##  |   
    | ##    ####   ##  |   
    | ##   ######  ##  |   
    | ##    ####   ##  |   
    | ###############  |   
    |                  |   
    |                  |   
    |                  |   

K_SOURCE (codes CF B7)
    16x16 (25 lines)        16x8 (50 lines)
    |                  |   |  #########       |
    |  #########       |   |  ##      ###     |
    |  ##      ##      |   |  ##      #####   |
    |  ##      # ##    |   |  ## #     # ##   |
    |  ##      #  ##   |   |  ###       ###   |
    |  ##      #####   |   |  ## #     # ##   |
    |  ##         ##   |   |  #############   |
    |  ## #     # ##   |   |                  |
    |  ###       ###   |   
    |  ## #     # ##   |   
    |  ##         ##   |   
    |  ##         ##   |   
    |  ##         ##   |   
    |  #############   |   
    |                  |   
    |                  |   

K_TEXT (codes D0 B8)
    16x16 (25 lines)        16x8 (50 lines)
    |                  |   |  #############   |
    |  #############   |   |  ##         ##   |
    |  ##         ##   |   |  ## ####### ##   |
    |  ## ####### ##   |   |  ##         ##   |
    |  ##         ##   |   |  ## ####### ##   |
    |  ## ####### ##   |   |  ##         ##   |
    |  ##         ##   |   |  #############   |
    |  ## ####### ##   |   |                  |
    |  ##         ##   |   
    |  ## ####### ##   |   
    |  ##         ##   |   
    |  ## #####   ##   |   
    |  ##         ##   |   
    |  #############   |   
    |                  |   
    |                  |   

K_PROGRAM (codes D1 B9)
    16x16 (25 lines)        16x8 (50 lines)
    |                  |   | ##############   |
    |                  |   | ########## # #   |
    | ###############  |   | ##############   |
    | ###############  |   | ##          ##   |
    | ########### # #  |   | ##          ##   |
    | ###############  |   | ##          ##   |
    | ##           ##  |   | ##############   |
    | ##           ##  |   |                  |
    | ##           ##  |   
    | ##           ##  |   
    | ##           ##  |   
    | ##           ##  |   
    | ###############  |   
    |                  |   
    |                  |   
    |                  |   

K_BATCH (codes D2 BD)
    16x16 (25 lines)        16x8 (50 lines)
    |                  |   |  #############   |
    |  #############   |   |  ##         ##   |
    |  ##         ##   |   |  ## ##      ##   |
    |  ##         ##   |   |  ##  ###    ##   |
    |  ## ##      ##   |   |  ## ##  ### ##   |
    |  ##  ###    ##   |   |  ##         ##   |
    |  ##   ###   ##   |   |  #############   |
    |  ##  ###    ##   |   |                  |
    |  ## ##  ### ##   |   
    |  ##         ##   |   
    |  ##         ##   |   
    |  ##         ##   |   
    |  ##         ##   |   
    |  #############   |   
    |                  |   
    |                  |   

K_OTHER (codes D3 BE)
    16x16 (25 lines)        16x8 (50 lines)
    |                  |   |  #########       |
    |  #########       |   |  ##      ###     |
    |  ##      ##      |   |  ##      #####   |
    |  ##      # ##    |   |  ##         ##   |
    |  ##      #  ##   |   |  ##         ##   |
    |  ##      #####   |   |  ##         ##   |
    |  ##         ##   |   |  #############   |
    |  ##         ##   |   |                  |
    |  ##         ##   |   
    |  ##         ##   |   
    |  ##         ##   |   
    |  ##         ##   |   
    |  ##         ##   |   
    |  #############   |   
    |                  |   
    |                  |   

K_DRIVE (codes D4 D5)
    16x16 (25 lines)        16x8 (50 lines)
    |                  |   |                  |
    |                  |   |  ############    |
    |                  |   | ##          ##   |
    |                  |   | ##       ## ##   |
    |                  |   | ##          ##   |
    |  #############   |   |  ############    |
    | ###############  |   |                  |
    | ##           ##  |   |                  |
    | ##           ##  |   
    | ##        ## ##  |   
    | ##           ##  |   
    | ###############  |   
    |  #############   |   
    |                  |   
    |                  |   
    |                  |   

```

## Tests

`make test DE=/home/user/dosdev-editor`: **595 passed, 0 failed** (538 before). SCREEN.C and SYNTAX.C are the same as DE's at 5f6fe6a. The cross build (`make`) succeeds with no warnings: build/DS.EXE, 754,330 bytes. A crash build also compiles cleanly: `make CFLAGS="-Wall -O2 -g -DDS_TEST_CRASH" OUT=<dir>`.

The new sections in test/DSTEST.C are below. They failed first (48 failures before the code), then passed.

- **Icons:**
  - start-up gives 2 x K_COUNT codes of height 16, all different, the left halves in C0h-DFh, each right half's last column blank;
  - exit sends "S" then "D" (shapes, then screen) through the stand-in's pipe;
  - the folder and program icons show in their rows, and a name with C6h shows as ".F.TXT".
- **The scan (11 states):** columns; previews of a file holding the code, of a project and of a folder; a root with drives and a folder preview; the delete question; rename; a menu; F2; the manual; a topic.

  In every one, an icon code appears only at the icon columns (2/3, 18/19, the preview's 49/50), as its own half-pair, or with the other half covered by a menu. In all, 30 or more whole icons were seen. Also: a file's text shows "x.y", the question reads "Delete .F.TXT?", and the drives on the left have the drive icon.
- **No shapes:** DS works; the folder row starts with \x10 and a space, a file's with spaces; the name is shown as it is.
- **Around a program and a crash:**
  - the program runs with shapes not live, and DS calls `plat_shapes` once more after it, so the icons are back;
  - the crash test forks a child that presses Alt+F12. The child dies of SIGILL, and the pipe holds "SD";
  - the system menu lists "Crash now".
- **50 lines:**
  - 50 rows; the list goes from 20 to 45 rows (a difference of 25); the icons are given again at height 8; the status and key rows sit at 48 and 49;
  - View shows 50 lines "On" and Hidden files "Off"; choosing it again gives 25 lines and height 16;
  - a screen that can't: a message, and 25 lines stay.
- **Scroll bar halves:** a block at the top; after 8 PgDn in 5,000 entries, DCh over DFh (an odd half position); a single block at the end.
- **Settings:**
  - no DS.INI: the defaults, and no file written;
  - Icons off writes `icons = no`, keeps `# my settings` first, `colour = red` and `[later]`, adds the other keys, and leaves no `DS$INI.TMP`;
  - the next start makes no `plat_shapes` call (plain marks); turning Icons back on writes yes;
  - `hidden = yes` shows `.hidden` and counts it (4 folders, 8 files), in the folder preview too; View > Hidden files turns it off and saves;
  - `lines = 50` starts at 50 lines with height 8; toggling saves 25;
  - values DS doesn't know mean the defaults;
  - a folder that can't be written: the settings change and no message is shown.
- **How it looks:**
  - kind colours: folder and its icon, project, program or batch file, other files; distinct in every theme;
  - the lit button has \x10 and \x11 and a different background from the other;
  - the manual leaves the status and key rows alone, its bottom edge on row 21;
  - Go's drive rows have no "F2".

Existing tests changed:
- test_big's thumb checks now expect DBh and a blank track.
- test_menus' "a View item does nothing" check is gone; the new sections cover what View does.
- `reset()` sets `t_shapes_ok = 0`, so the older tests see plain characters, as before.

Mutation checks: each of these, taken out, makes a test fail:
- `plat_shapes_done` in the crash handler;
- `plat_shapes_done` before a run;
- `ds_screen` after a run;
- `text_safe` in the rename label (this one was found by the scan test).

## What needs a real DOS run (controller)

- Icons in each theme at 25 and 50 lines: are the halves joined (no gap in the middle), and do the shapes read well? I could only draw them as text.
- Plane-2 reads under DOSBox-X and CWSDPMI. If the read gave something wrong, the "originals" put back would be wrong, so check the DOS prompt's box characters after exit (for example `C6h` ╞ and `B5h` ╡).
- Exit, running a program (with and without 50 lines), and the DOS prompt from the system menu: the prompt's characters, lines and colours must come back. DS must be back at 50 lines afterwards if it was at 50.
- The crash: build with `-DDS_TEST_CRASH`, then press Alt+F12, or F10, Left, Enter, Up, Enter (Crash now is the system menu's last item). Expect DJGPP's "Exiting due to signal SIGILL" report on a normal DOS screen with normal characters.
- The mouse at 50 lines: a click on rows 25-49 must land on the right row, and the wheel must work.
- DS.INI written on DOSDev's E: (into the overlay), and read on the next start.

## Concerns

- **DS.INI is written over without a question.** It is DS's own settings file, so asking each time would be odd. The new file is complete before the old one is removed. If the rename then fails, there is no DS.INI and the next start uses the defaults.
- **Fonts DOS had after a mode set.** When DS changed the lines, putting DOS's lines back is a mode set, which loads the BIOS's font. A font loaded by a tool that does not hook the mode set would not come back. At 25 lines with no change of lines, only the 16 icon characters are touched, and they are restored exactly.
- **Lines at start.** With no DS.INI (lines = 25), a DOS that is at 50 lines in mode 3 is switched to 25 while DS runs, as the brief's defaults say. It is put back at exit.
- **Characters drawn as dots.** While the icons are shown, the box characters DS uses as icon codes appear as '.' in previews of files that contain them (CP437 line art in a text file).
