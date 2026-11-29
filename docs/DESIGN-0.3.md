# DS 0.3: design

Written 2026-11-29. DS 0.3 is DS 0.2.1 rebuilt on the DOSDev Toolkit
(TK 0.3), so DS stops carrying its own copy of the screen, menu, dialog,
mouse and DOS code, and gains what TK has since: screen sizes up to
132 x 60, TK's own mouse pointer, DOSDev's default size.

## What moves to TK, what stays

- **To TK (deleted from DS):** `src/SCREEN.C`, `src/DOS.C`, `src/UI.C`
  (menus, dialogs, the status and key rows, the manual viewer, the
  progress line), the restore and crash handling and the loop in
  `src/MAIN.C`, `test/HOSTPLAT.C` and `test/stubs/`. TK's files are
  copied into `tk/` with checksums, as DX does (`make tk-refresh
  TK=...`, `SHARED.md` names the commit; `test/files.sh` checks them).
- **Stays DS:** the panels, the file work (`OPS.C`, `WORK.C`), the
  preview, kinds, icons (their pictures; TK shows them), the open rules,
  `DS.INI`, and `FS.C`, now a thin layer of DS's own `fs_` calls over
  TK's. `SYNTAX.C` stays byte-identical to DE's at `c328330`.
- **Names:** DS's code is renamed to TK's names (MIGRATE.md's table) rather
  than mapped with macros, so DS reads as a TK program. `DS.H` keeps only
  DS's own declarations, and the names `SYNTAX.C` needs.

## Behaviour

Unchanged for the user, but for:

- View > **Screen size...** (TK's list) replaces View > 50 lines; saved in
  `DS.INI` as `screen = 132x50` (or `default`). The rule: DS's saved size
  wins; else DOSDev's `DOSDEV_SCREEN`; else DOS's own. An old `lines = 50`
  is read as 80 x 50 when there is no `screen` line.
- The mouse pointer is drawn by TK, so it shows at every size.
- TK's key order: an item's F key or Ctrl or Alt key comes before the
  panels (DS's panels take none of those, so nothing changes in use).
- TK's dialog limits (a long title widens the box, cut text ends "...").
- At sizes wider than 80 columns, the three columns share the width in
  the same proportions (16 : 31 : 33 of 80); at 80 they are as before.

## Tests

DS's 719 checks are ported to TK's stand-in (`tk/host/TKHOST.C`): the
harness's own helpers become thin calls of TK's (`t_keys`, `t_row`,
...). Where a check asserted a cell TK draws differently by design, the
report lists it with the reason. New: layout at 80x25, 80x60, 132x43 and
132x60, the size rule, and the key order in every state.
