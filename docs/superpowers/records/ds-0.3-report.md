# DS 0.3: report

DS 0.3 is DS 0.2.1 rebuilt on TK 0.3, the DOSDev Toolkit, on branch
`claude/charming-turing-ul7ctz`. Design: `docs/DESIGN-0.3.md`. TK's
files are in `tk/` at TK's `7ec509a` (`SHARED.md`, `tk/TK.SHA`,
`make tk-refresh TK=...`, checked by `test/files.sh`).

## What moved to TK

| DS 0.2.1 | Now |
| --- | --- |
| `src/SCREEN.C` (cells, drawing, themes) | `tk/TKSCREEN.C` |
| `src/DOS.C` (screen, keys, mouse, colours, shapes, lines, folders, critical errors, running programs, file attributes, free space, long names, true names, drive folders, PATH) | `tk/TKDOS.C` (the file calls are TK 0.3's `tk_set_attr`, `tk_free`, `tk_long_names`, `tk_true_name`, `tk_drive_dir`, `tk_which`) |
| `src/UI.C` (menus, dialogs, status and key rows, progress line, drives list, manual viewer) | `tk/TKMENU.C`, `tk/TKDIALOG.C`, `tk/TKMAIN.C`; Go and View are built as they open (`TK_Menu.build`); `ui_progress` is `tk_progress` |
| `MAIN.C`'s loop, restore, crash handler, out of memory, `mouse_press`, helpers | `tk/TKMAIN.C` (`tk_run`, `tk_handle`) |
| `CONFIG.C`'s line keeping | `tk/TKINI.C` (`TK_Ini`) |
| `ICONS.C`'s `text_safe`, `icon_safe`, the shapes given again | `tk_text`, `tk_safe`, `tk_shapes` |
| `test/HOSTPLAT.C`, `test/stubs/` | `tk/host/TKHOST.C`, `tk/host/TKTEST.H` (TKDOS.C is tested in TK's repository) |

Stays DS: panels, file work (`OPS.C`, `WORK.C`), preview, kinds, icons'
pictures, open rules, `DS.INI`'s keys, `FS.C` as DS's own calls over
TK's, Del in `ds_key`. `SYNTAX.C` is still DE's at `c328330`
(`test/shared.sh` says "same").

## Line counts, before (DS 0.2.1, `d88b04e`) and after

| File | Before | After |
| --- | ---: | ---: |
| `src/UI.C` | 810 | removed |
| `src/DOS.C` | 987 | removed |
| `src/SCREEN.C` | 241 | removed |
| `test/HOSTPLAT.C` | 406 | removed |
| `test/stubs/` (9 files) | 73 | removed |
| `src/DS.H` | 507 | 321 |
| `src/MAIN.C` | 416 | 355 |
| `src/FS.C` | 357 | 261 |
| `src/CONFIG.C` | 188 | 130 |
| `src/ICONS.C` | 338 | 323 |
| `src/OPEN.C` | 233 | 231 |
| `src/PANEL.C` | 764 | 765 |
| `src/WORK.C` | 462 | 464 |
| `src/KIND.C`, `src/PREVIEW.C`, `src/OPS.C`, `src/SYNTAX.C` | 151, 526, 1026, 1001 | the same |
| `test/DSTEST.C` | 4453 | 4663 |
| `src/MANUAL.H` (from DS.TXT) | 421 | 438 |

DS's own source (`src/*.C`, `src/*.H` without MANUAL.H): 8,008 lines
before, 5,555 after.

## Behaviour a user can notice

- View > Screen size... (TK's list, from 80 x 25 to 132 x 60) replaces
  View > 50 lines. Saved as `screen = CxR` or `default` in DS.INI; an
  old `lines = 50` reads as 80 x 50. Rule: DS.INI's size, else
  `DOSDEV_SCREEN`, else DOS's. The list's first entry ("DOSDev's
  setting (...)" or "No size of its own (DOS's)") forgets DS's own.
- The columns share any width as 16 : 31 : 33 of 80 (the same as before
  at 80 columns); at 132, names get 32 characters and the preview 51.
- TK draws the mouse pointer (a cell with its colours swapped), at
  every size.
- Icons only in the VGA's own modes (80 x 25, 43, 50); in the VESA modes
  DS shows its plain characters and View > Icons says why.
- "Press a key to go back." and "Type EXIT to come back." (TK's), no
  longer "... to DS.".
- After a program that leaves another size, TK sets DS's size again
  (DS 0.2.1 drew on the program's size where it could not set lines).
- DOS gets its own size back when DS ends (a test of 0.2.1 expected the
  50 lines to stay).
- Key order is TK's (item F/Ctrl/Alt keys before DS's keys); no DS key
  does anything different, checked by `test_key_order`.

## Tests

`make test`: 775 checks pass (719 before), plus `files.sh` 73 (83 with
`TK=`) and `shared.sh` "same". Both GNU Make 4.3 and 4.2.1 ran `all`,
`test`, `package`, `tk-refresh` and `clean`; the cross build has no
warnings. `make package` with either make gives the same
`ds-0.3.ddev`, byte for byte (DS.ZIP differs by its times, as before).

New checks (56): layout at 80x25, 80x60, 132x43 and 132x60 (frames,
widths, name and preview room, list rows, menus, the pointer at the
last cell, icons waiting at a VESA size), the size rule (own, DOSDev's,
DOS's, 12 ill-formed `DOSDEV_SCREEN` values, the first list entry in
and outside DOSDev, a size the display refuses), and TK's key order in
the columns, the preview with the focus, a dialog, the drives list and
an open menu.

Old checks whose assertions changed, and why (ten kinds; the review
counted them, the first version of this report said nine):

1. "Alt+V opens View, with its four items": " 50 lines " became
   " Screen size... " (the item was replaced).
2. Every-menu-item table: `<Alt-V>5` became `<Alt-V>s` (its hot letter).
3. About DS: "DOSDev Shell 0.2.1" became "0.3".
4. "a program that leaves 50 rows": DS drew on 50 rows; now TK puts back
   DS's 25 and DS draws on those (TK always restores the size).
5. "View > 50 lines: the screen has 50": the host screen after Alt+X
   (`t_rows`) was 50; now 25, as TK gives DOS its own size back. The
   checks of DS's last screen read it at DS's size.
6. "View shows 50 lines as On, Hidden files as Off" split into "Hidden
   files as Off" and "the size list marks the size the screen has"
   (there is no On/Off for a size).
7. "a screen that can't: DS says so and stays at 25" became "the list
   offers only DOS's own size", and a new check for a size the display
   refuses (TK's message).
8. DS.INI: "lines = 25" written became "screen = default"; going back
   to 25 writes "screen = 80x25".
9. Seven checks of `icons_on` after DS ended now read `t_icons_shown`
   (whether the last screen DS drew had the icons): TK lets the shapes
   go at `tk_done`, where DS 0.2.1's variable stayed set.
10. "no temporary file left" also looks for TK's `TK$INI.TMP`.

The scripts that drove 50 lines (`<Alt-V>5`) drive the size list instead
(`TO50`, `TO25`); `ui_ask`/`ui_progress` calls became `tk_ask` /
`tk_progress` with the same answers checked. The crash test now reads
its pipe to the end (it failed once, under make 4.2.1, and not in 10
runs after; the read was a race on a byte-at-a-time writer).

## What was seen in DOS

DOSBox-X (S3), DS.EXE from `make package`, keys and mouse by XTest. At
80x25, 80x50, 132x43 and 132x60 (sizes from DS.INI): both panels,
icons at 80x25 and 80x50 and plain characters at 132x43 and 132x60, the
long name whole at 132 columns, the preview scrolled by PgDn and by the
wheel, a folder of 60 files filling the list, View opened by a mouse
click and Screen size... chosen by a click, the drives list (F2), the
F-key row, the pointer at the last row and column, a copy onto an
existing file ("Already there", Replace), a move of a read-only file
onto an existing one (the read-only question first, then "Already
there", then moved), Delete asked, then the read-only question, then
deleted, and Alt+X then `dir` showing DOS's screen at its own size in
the folder DS showed. Started with `SET DOSDEV_SCREEN=132x43` and no
DS.INI: DS opened at 132x43, the size list's first entry read "DOSDev's
setting (132 x 43)" with 132 x 43 marked, and `dir` after Alt+X showed
DOS's 80 x 25. Screenshots: `scratchpad/ds3/final/` (67 files,
`SIZE-NN-what.png`).

Seen and not traced: after runs that pressed Ctrl+C and Ctrl+X through
XTest, DOS echoed `^C` after the typed `dir` (the command still ran);
in the run with no Ctrl keys it did not. It may be the stand-in
keyboard (XTest's Ctrl) rather than DS; DS 0.2.1 was not run the same
way to compare.

## Not verified

- DS in real DOSDev (the Workbench), and a real VGA without VESA modes.
- Running DE, a program and a build from DS in DOS at 132 columns
  (DE was not on the PATH in the runs).
- The 80x43 and 80x60 sizes in DOS (80x60 only on the host).
- The progress line's Esc during a long copy in DOS.
- DOSDev 0.19 itself setting `DOSDEV_SCREEN` (only `SET` by hand).

## Review and fixes

One fix round after the review, test-first, with TK's fixes (TK
`369fada`, docs `895ee83`; DS's `tk/` holds TK at `895ee83`, the same
files as `369fada`). Each finding was checked first with the reviewer's
tests (`ds3review/t/R1.C`, `R2.C`).

1. **Regression, fixed (TK and DS).** After "ONE.TXT is already there"
   was answered, the box stayed up while the next files were moved (R2:
   seen at `ops_test_before_removal`). TK now draws DS again before the
   job goes on after any box (`tk_boxed`). And every question in the
   middle of the file work (already there, read-only original, special
   file, delete) first lets go of keys typed before it was on the screen
   (`ask` in `WORK.C`, calling `tk_keys_drop`). Tests: R2 as
   `test_review_work` (the box gone, "Moving" on the status row), and a
   key typed before "already there" doesn't answer it (the file kept,
   the question waiting).
2. **Long paths in reports, fixed.** `move_report` and `report` now say a
   file by its name, the folder shown as "here", and the path once, last
   ("Here is C:\OPSC.", and "ONE.TXT is in ..." when the file it stopped
   at is elsewhere); TK's messages hold up to 16 lines on 25 rows, wider
   and taller on bigger screens. Test: a 140-character folder at 80x25,
   every fact and "ONE.TXT, TWO.TXT" visible. Six older checks changed
   wording with it: "Stopped at D:\OPS\A\ONE.TXT" became "Stopped at
   ONE.TXT" with "ONE.TXT is in D:\OPS\A."; "is in C:\OPSC." /
   "are in" became "is here." / "are here." with "Here is C:\OPSC."; "The
   copy of ONE.TXT in C:\OPSC" became "The copy of ONE.TXT here";
   "removed is in C:\OPSC." became "removed is here.".
3. **Keys and built menus, fixed (TK).** View's Ctrl+R item is in an
   items table for its key; TK never builds a menu for a key, so Go's 52
   DOS calls a key press are gone. The five Ctrl+R checks failed until
   then, and pass unchanged.
4. Fixed in TK (first entry of the size list failing says so).
5. **Fixed.** DS.INI's size refused: DOSDev's next, then DOS's (test with
   `t_size_fail`); `DOSDEV_SCREEN` takes `X` (TK).
6. Fixed in TK (DOSMOCK tests).
7. **Docs fixed**: the count above, CHANGELOG (the columns do take F2,
   which is no item's key), TOUR (the status row shows the whole path),
   MIGRATE (TK).
8. **`^C` after DS ends: old, and DOSBox-X's.** The same XTest script
   (Ctrl+C, Ctrl+X, Alt+X, `dir`) against DS 0.2.1 (built from
   `49be391`), DS 0.3 before and after the fix, and HELLO before and
   after: all echo `dir^C`; DS 0.3 with no Ctrl key does not. TK now
   empties the BIOS keyboard buffer and clears the BIOS's Ctrl+Break bit
   at the end; the echo stays, so the note is DOSBox-X's own (its shell's
   Ctrl+C handling), not the BIOS's. `dir` still runs. Screenshots:
   `review-ctrlc-*.png`.
9. **New: `DS /CHECK FILE`** writes "DS 0.3 ok" (TK's `tk_check`), no key
   read; host test, and in DOSBox-X `DS /CHECK OUT.TXT` then `TYPE
   OUT.TXT` showed "DS 0.3 ok". DS.TXT and README say so.

Tests now: 782 checks (775 before the review), files.sh 83 with `TK=`,
shared.sh "same"; both makes ran `all`, `test`, `package`, `tk-refresh`
and `clean`; the cross build has no warnings; `ds-0.3.ddev` is the same
from either make (SHA-256 `6545a2e3f28873e328470b5595438603cd0b7de0096ee719dc7c0ebacdef27f1`).

In DOSBox-X at 80x25 and 132x43, with a destination folder 140
characters long: 12 files of 1 MB copied onto one already there (the
question, then Replace; 0.1 s later the box was gone and the status row
said "Copying C:\work\src\F01.TXT"), a move asked "already there" for
each name (Skip, then Esc: "Stopped, as you asked", the counts and "12
originals are where they were." all in the box), Delete of 12 files
asked and deleted with no box left, then Alt+X and `dir`. Screenshots:
`scratchpad/ds3/final/review-*.png` (37 more, the `^C` ones included).

Not verified after the review: the long-path report on a real failure
in DOS (a full disk); real DOS for the `^C` echo.
