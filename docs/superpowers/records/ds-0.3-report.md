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

DS's own source (`src/*.C`, `src/*.H` without MANUAL.H): 7,548 lines
before, 5,539 after.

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

Old checks whose assertions changed, and why:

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
DOS's 80 x 25. Screenshots: `scratchpad/ds3/final/` (59 files,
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
