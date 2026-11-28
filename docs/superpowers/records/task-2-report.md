# Task 2 report: the file system layer and the three columns

Status: DONE_WITH_CONCERNS (small concerns, listed at the end)
Commit: 4e8d7f5 on claude/charming-turing-ul7ctz (base 54dc08f). Not pushed.

## What was built
- `src/DS.H`: a new section, "folders and drives". It holds the brief's `FA_*` enum, `Entry`, and `fs_read`, `fs_drives`, `fs_ready`, `fs_parent`, `fs_join` and `fs_is_root`, word for word. It also declares four platform calls that FS.C and PANEL.C use, so that only DOS.C knows about DOS:
  - `plat_dir(dir, each, ctx)`: calls `each` once for every entry except `.` and `..`. `each` returns 1 to stop early. The result is 0, or -1 if the folder can't be read.
  - `plat_drives(letters)`, `plat_cwd(out)` and `plat_drive_dir(letter, out)`.
  
  Also new: `ui_list`, the panel section (`List`, `mid`, `left`, the `panel_*` calls, plus `panel_status()`, which draws the status row), and `void preview_draw(int r, int c, int h, int w);`.
- `src/FS.C` (new, plain C): `fs_read` collects entries through `plat_dir` and leaves out `FA_HIDDEN` entries unless asked for them. It sorts with qsort: folders first, then by name without regard to case, with `strcmp` breaking ties so the order is always the same. If the folder can't be read it returns -1, sets `*out = NULL` and `*n = 0`, and frees what it had collected. `fs_ready` stops at the first entry. A root is `X:\`, and no other path ends in `\`.
- `src/PANEL.C` (new):
  - **Columns.** On 80 columns the widths are 16, 31 and 33, and on wider screens the extra goes to the right column. Each column is framed from row 1 down to the row above the status row. Titles are cut from the left with `...`. The middle title is the folder's path. The left title is the folder above, or `Drives` at a root. The right title is the selected name.
  - **Middle rows.** Column 0 holds the marker `\x10` on the cursor row. Columns 1-2 are the icon cell (`\x10 ` for a folder, two spaces otherwise, as Task 7 defines the plain icons). The name gets 12 columns. Then comes the size, right-aligned in 5 (`212`, `24 K`, `3 M`, `2 G`; folders show none), and the date, right-aligned in 6 (`today`, `Jan  2`, `2025`).
  - **Left column.** It has the same marker and icon cell and an 11-column name. The folder you are in is drawn in `A_SELECT` with the marker. At a root the left column lists the drives (`C:`, `D:`, ...).
  - **Colours.** The middle highlight bar is `A_LISTSEL`. A marked entry is `A_SELECT`.
  - **Scroll bars.** Drawn in DE's style (arrows, track, thumb by the top row) on the frame's right edge, when there are more entries than rows.
  - **Empty folders and the status row.** An empty folder shows `(empty)`. The status row's left side shows `Find: ma` while a find is active. Otherwise it shows the selected folder's name, or `NAME · 9,214 bytes` for a file. The `·` is CP437 0xFA, and Task 3 puts the kind in front. The right side shows `N folders, M files`, with the singular for 1.
  - **Keys.** Up, Down, PgUp and PgDn (a page is one screen of rows), Home and End. Right or Enter on a folder goes in; on a file they return 0 and do nothing, which leaves them free for Task 4. Left or Backspace goes up and selects the folder you came from. At a root they do nothing.
  - **Find.** Typing a printable character other than Space adds to the find text, if some name starts with the result. If none does, the character is not added. The find text is forgotten after 1 second without a key (`plat_ms`) or on any other key. While a find text is active, Backspace removes its last character, and removing the last one ends the find. Space ends the find too (the ruling).
  - **Drives.** F2 lists the drives (`C:`, `D:  Your projects`, `E:`) with the current one lit. Enter goes to that drive's current folder, or to its root if that can't be read. Otherwise a message says so.
  - **Messages.** A folder that can't be read shows `<path> can't be read. The drive may not be ready, or the folder may be gone.` and the lists stay unchanged. `panel_go` itself shows no message, so Task 5's Go-to can choose.
  - **panel_reread.** It reads the folder again and keeps the selection by name. If the folder is gone, it goes up to the nearest folder that can be read.
  - **Marks.** The `mark` arrays are allocated, all zero, each time a list is read.
- `src/PREVIEW.C` (new): `preview_draw` is an empty stub with a comment saying that Task 3 replaces it. PANEL.C clears the right column's inside before calling it.
- `src/UI.C`:
  - The deferred `ui_status` fix: the left width is `rc - 2` when there is a right text, and the left text is drawn only when that width is above 0. A right text of 78 characters or more now leaves the left text out instead of letting it overwrite the right one.
  - New `ui_list(title, items, n, sel, r, c)`: a short list in a dialog box. Up, Down, Home, End, PgUp and PgDn move; Enter chooses the lit item; Esc returns -1. Typing an item's first letter chooses that item at once (C for C:). The list scrolls if it is taller than the desktop.
- `src/MAIN.C`:
  - `ds_paint` draws the bar, the desktop, `panel_draw`, `panel_status`, and the key row `F1 Help|Enter Open|F2 Drives|Alt-X Exit`, as in the sketch. F10 Menu is left out until Task 5 makes it work.
  - `ds_key` sends every key except Alt+X to `panel_key`.
  - DS starts in `plat_cwd()`. If that can't be read, it tries that drive's root, then each drive's root in turn.
- `src/DOS.C`:
  - **Critical-error handler.** A 16-byte real-mode interrupt 24h handler is put in DOS memory (`__dpmi_allocate_dos_memory`, `dosmemput`). It answers Fail when DOS allows Fail, and otherwise Ignore. `plat_init` installs it and `plat_done` puts the old vector back. DOS also restores the vector from the PSP when the program ends.
  - **plat_dir.** It uses DJGPP's `findfirst`/`findnext` (long names where DOS offers them; one call gives name, size, date and attributes, so there is no per-entry `stat`). The pattern is `dir\*.*`, and the DOS attributes are mapped to DS's `FA_*`. A search stopped early closes its long-name handle (AX=71A1h, checked by `lfn_magic`). A root where findfirst finds nothing counts as empty if INT 21h AH=36h says the drive can be read, and fails otherwise.
  - **The FA_ names.** `<dir.h>`'s `FA_*` macros clash with DS.H's enum, so they are `#undef`ed before DS.H is included, and DOS's values are named `DOS_*`.
  - **plat_drives.** `setdisk`/`getdisk` for A: and C: to Z:, which does not touch the disk. B: is listed only when the BIOS equipment word (0x410) says there are two floppy drives, because otherwise DOS uses B: as a second name for A: and asks for a disk swap.
  - **plat_cwd and plat_drive_dir.** `_fixpath(".")` and `_fixpath("X:.")`, with `_CRT0_FLAG_PRESERVE_FILENAME_CASE` set just for that call, so that 8.3 names keep the capitals findfirst gives them. The result is turned into DS's form (`C:\DIR`).
- `test/stubs/`: `dpmi.h` is extended (`__dpmi_raddr`, DOS memory, real-mode vectors). `dir.h`, `crt0.h` and `sys/movedata.h` are new. `run.sh` still type-checks DOS.C against these with `-Wall -Wextra`.
- `test/HOSTPLAT.C`:
  - A drive is a folder: with `fs_test_root` set, `C:\X` is `<root>/C/X`, and the drives are the single-letter folders under the root.
  - `plat_cwd` maps the process's own folder back to a DS path, so the tests set the start folder with `chdir`. `plat_drive_dir` gives that folder for its own drive and the root for the others.
  - A name starting with a dot gets `FA_HIDDEN`, which is the host's version of DOS's hidden attribute.
  - Test hooks: `t_dir_fail` (a folder `plat_dir` refuses to read, standing in for an unreadable folder or a drive that isn't ready; the tests run as root, so chmod can't be used) and `t_dir_reads` (counts `plat_dir` calls).
  - Two script-only keys that DS never sees: `T_SNAP` (`<Snap>`) keeps the screen showing at that moment, and `T_WAIT` moves the clock on (`wait_ms(1100)` in DSTEST).
- `Makefile` and `test/run.sh` build FS.C, PANEL.C and PREVIEW.C. BUILD.BAT already compiles `src\*.C`. `SHARED.md` rows are updated for DOS.C, UI.C, HOSTPLAT.C and `test/stubs/` (now "changed", with the reason). README's "so far" paragraph is updated.

## Tests and results
- Test first: with empty stand-ins for the new functions, the suite built and ran 43 passed, 77 failed. The failures included both new `ui_status` checks, which shows the bug was real. After implementing: **122 passed, 0 failed** (`make test DE=/home/user/dosdev-editor`), and shared.sh reports SCREEN.C and SYNTAX.C the same as DE's.
- Cross build: `make` with i586-pc-msdosdjgpp-gcc, `-Wall -O2 -g`: no warnings, build/DS.EXE is 400,289 bytes.
- Mutation checks: each of these changes made tests fail, and the code was then put back.
  - Sorting with case: 4 checks fail.
  - The find text never forgotten: 2 fail.
  - The old `ui_status`: 2 fail.
  - The thumb stuck at the top: 1 fails.
- The test tree is built by the test under `<workdir>/root`:
  - C/ holds AUTOEXEC.BAT.
  - D/PROJ/ holds a long-named folder two levels deep, EMPTY, LIBS, LOCKED, and files of known sizes and dates: MAIN.C (9,214 bytes, today), GFX.C (212 bytes, this year), README.TXT (24 K), DATA.BIN (3 MB, sparse), OLD.TXT (last year), `My notes.txt`, `lower.c` and `.hidden`.
  - D/BIG/ holds 5,000 files.
  - E/ is empty.
- Checks added, by section:
  - **The file system layer.** fs_parent, fs_join and fs_is_root; fs_drives gives "CDE"; fs_ready on a folder, an empty drive, a missing folder, a missing drive and a refused folder. fs_read: the sorted order (`lower.c` among the capitals); size, time and attributes; hidden entries only when asked for; -1 with NULL for a missing or refused folder; an empty drive reads as empty; 5,000 entries come back in order.
  - **The three columns.** The start folder; the column widths; the titles; the left column's marker; the first entry selected; a long name cut to the column; the highlight bar and marker; no hidden names; the order. Every size and date form: `9 K` and `today`, `212` with month and day, `24 K`, `3 M`, a year, a folder with no size. The plain icon cell. The status row: counts and `1 file`, a folder's name, `24,576 bytes` and `3,145,728 bytes`. `F2 Drives` on the key row.
  - **Moving.** The Right/Left round trip restores the selection; the same with Enter and Backspace. At a root the drives are on the left, marked; Left and Backspace stay put at a root; Right and Enter on a file don't leave the folder. `(empty)` with zero counts and nothing selected, keys there harmless, and Left still works. A long title starts with `...` in the middle and in the left column. A folder that can't be read shows its message, and the lists are unchanged.
  - **Find.** `ma` selects MAIN.C and shows `Find: ma`; case doesn't matter; after `wait_ms(1100)`, `m` starts a new find (`Find: m`, not `mam`), and `g` likewise. Other keys forget the find text, Space too. A letter that matches nothing isn't added. Backspace edits the text, then ends it, then goes up.
  - **5,000 files.** The thumb is at the top on opening; End shows the last name on the last row with the thumb at the bottom; PgDn, PgUp and Home work. 300 key moves plus a find cause no further folder reads (exactly 2 reads: the folder and the one above).
  - **panel_reread.** It sees a new file and keeps the selection; it goes up when the folder is gone.
  - **F2.** The list shows `C:`, `D:  Your projects` and `E:`; Enter on C: shows `C:\` with the drives on the left; Esc changes nothing; Enter on a drive goes to its current folder; a drive that isn't ready shows a message and DS stays where it was.
  - **ui_status.** A right text of 78 characters: the left text gives way. A right text longer than the row is cut from column 1.
- Task 1's check "between them is the empty desktop" no longer held, because the desktop now has columns. It now checks that no menu or status colour is used between the rows and that the frames' corners are where they should be. Its vacuous "other keys do nothing" check (from the review) is now worded "after other keys, Alt+X still ends it". It no longer checks `t_kpos`, which `start()` resets.

## Differences from the brief and why
- **Four platform calls** are added to DS.H (`plat_dir`, `plat_drives`, `plat_cwd`, `plat_drive_dir`). DS.H says only DOS.C knows it runs on DOS, so FS.C stays plain C and the host tests run it. The brief's `fs_test_root` therefore lives in `test/HOSTPLAT.C` rather than in FS.C.
- **panel_status()** is one function beyond the brief's PANEL interface. The status row needs the panel's state, and Task 6's "Carrying 3 to copy" will need it too.
- **ui_list** is new in UI.C, the dialog file, for the drive list. UI.C was not in the brief's file list, but the dispatch asked for the ui_status fix there anyway.
- **The critical-error handler** is installed for the whole time DS has the screen, from plat_init to plat_done, not only around fs_read and fs_ready. That also covers the file reads in Task 3's preview and Task 6's copies. **Task 4 must call `crit_remove()` before running a program and `crit_install()` after**, so that programs see DOS's usual question. Both are static in DOS.C, ready to call.
- **Hidden entries** are those with the hidden attribute. On the host, names starting with a dot count as hidden; on DOS a dot name is only hidden if its attribute says so. DS lists with hidden off; Task 7 adds the setting.
- **The status row** shows the name and the size in bytes until Task 3 adds the kind and the Enter text. The sketch shows only the name; the brief's format includes the size.

## Needs a real DOS run (controller)
- DOSBox-X: start DS in a folder. Check the three columns, sizes, dates (DOS file times through mktime), and long names under LFN (DOSBox-X `lfn=true`) and 8.3 names in capitals without it. Check the scroll bar in a big folder (for example, D: with many files) and that scrolling is quick.
- An empty or missing floppy: F2, then A: (or `mount a` with no disk / `imgmount` of nothing) must show the "can't be read" message, never "Abort, Retry, Fail". This is the critical-error handler's real test; here it is only type-checked. After Alt+X, a `DIR A:` at the DOS prompt should give DOS's normal question again (the old vector is back).
- F2's drive list: B: hidden on a one-floppy setup; CD-ROM and mounted folders listed. Enter on a drive goes to the folder DOS has as current on it.
- That `_fixpath` with the preserve-case flag gives `D:\WIREFRAM`, not `d:\wirefram`, both with and without LFN.

## Concerns
- **The find text stays on screen.** It is forgotten after 1 second, but on DOS the screen is redrawn only on the next key, so `Find: ma` stays in the status row until one comes. The next key does behave as the brief says. Redrawing without a key would need a timed `plat_key`.
- **The critical-error handler and its fallback.** When DOS allows neither Fail nor Ignore for a call (rare: some FCB calls), the handler's Fail becomes Abort, which would end DS without restoring the screen. Task 7's crash restore does not cover that path.
- **A: without a floppy.** A: is listed whenever DOS will make it current, even on a PC with no floppy drive. Choosing it then shows the "can't be read" message.
- **Folders that vanish.** A vanished folder is tested through `panel_reread`, and through the refusal hook for going into one. Going into a folder that has really been removed uses the same `opendir` failure path.
- **The OK button** in the message box sits slightly right of centre. That is Task 1's deferred box_run finding, carried to Task 4, not changed here.
