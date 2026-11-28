# Task 4 report: opening things

Status: DONE_WITH_CONCERNS (concerns are things only a real DOS run can settle; see the end).

## What I built

- `src/OPEN.C` (new): `open_enter`, `open_edit` (F4), `open_build` (F9), `open_leave` (Alt+X), and `open_project`.
  - Enter, by `kind_enter`: E_EDIT runs `DE <name>` with no pause; E_RUN runs `<name>` with `PR_PAUSE`; E_ASK asks `ui_ask("Batch file", "<name> is a batch file. Run it, or open it in DE?", "~R~un|~E~dit|Cancel")`, Run = name with pause, Edit = DE, Cancel/Esc = nothing; E_SHOW shows a message: `DATA.BIN: File, 3 bytes. Enter doesn't open this kind of file. F4 opens it in DE.` E_ENTER never gets here (the columns take Enter on a folder first).
  - F4: `DE <name>` for any file. On a folder, the message `<name> is a folder. F4 opens files in DE.`
  - Before DE runs: `plat_which("DE")`. If it is 0: `DE isn't on the PATH, so there is nothing to open this with.` and nothing is run.
  - Names with a space go in double quotes. A command longer than 126 characters (`CMD_MAX`) is not run. The message `The command to open <name> would be too long. DOS takes commands of at most 126 characters.` is shown instead (`run <name>` / `build this project` for the others).
  - Every run: `plat_chdir(folder)`, then `plat_run`, then `scr_init()` (the size is read again), then `panel_reread()` (the selection is kept by name). If the chdir fails, a message and no run. If `plat_run` returns -1, `<cmd> couldn't be run.`
  - F9: the project is the selected K_PROJECT folder, else the nearest folder at or above `mid.dir` that holds `project.ini`. If there is none: `This isn't inside a DOSDev project.` It runs `build` when `build_on` is `dos` and `build` is set. Otherwise it runs `BUILD.BAT` if the project has one. Otherwise a message says it has neither. The run is in the project's folder, with `PR_PAUSE`. `project.ini` is read as DE reads it (CONTRACT.md): `key = value` in any section; lines starting with `#`, `;` or `[` are skipped. Keys match without regard to case.
  - Alt+X: `plat_chdir(mid.dir)`, then DS ends.
- `src/DOS.C`: `plat_run`, `plat_chdir`, `plat_which`, and `wait_key` from DE.
  - `plat_run` = `leave_screen()` (crit_remove, give_screen) → `system()` → `keep_user_screen()` (so DOS shows the program's last screen when DS ends, as DE does) → if `PR_PAUSE`: `\r\nPress a key to go back to DS.`, then a key, after the keys typed for the program are dropped → `come_back()` (DS's BIOS mode back if the program changed it, then take_screen: size re-read, colours, mouse, every cell redrawn; then crit_install).
  - Task 7 adds shapes and 50 lines to `leave_screen` and `come_back`. `mode` is now kept from `plat_init`.
  - `plat_chdir`: setdisk, then a check with getdisk, then chdir.
  - `plat_which`: looks for NAME.COM, .EXE and .BAT in each PATH folder (with `access`). It does not look in the current folder.
- `src/UI.C`: `ui_ask` (splits the buttons on `|`, at most 8). Fixed `box_run`'s button row (the Task 1 finding): the width now counts the 2-column gaps between buttons. The row is now truly centred: the old `+ 1` put a lone OK one column right of centre.
- `src/MAIN.C`: `ds_key` gives keys to `panel_key` first, then Enter, F4 and F9 to OPEN.C. Alt+X calls `open_leave`. Key row: `F1 Help|Enter Open|F2 Drives|F4 Edit|Alt-X Exit`, with `F9 Build` before Alt-X when `open_project` finds a project (inside one, or one selected).
- `src/PANEL.C`: `panel_gen`, which goes up on every `panel_go`. `open_project` uses it to look for `project.ini` above the folder once per folder read, not on every draw of the key row.
- `test/HOSTPLAT.C`: `plat_run` records cmd, flags and the last `plat_chdir` folder in `t_runs`, calls `t_run_hook`, and returns `t_run_status`. `plat_chdir` records the folder and also chdirs the host process. `plat_which` searches `t_path` (DS paths).
- Makefile and test/run.sh compile OPEN.C. BUILD.BAT uses `src\*.C`, so it needed no change. README and SHARED.md updated.

## Tests

`make test DE=/home/user/dosdev-editor`: 233 passed, 0 failed (200 before). SCREEN.C and SYNTAX.C are the same as DE's. The cross build (`make`, DJGPP gcc 12.2) builds DS.EXE with no warnings.

New (test_ask, test_open, test_after_run, test_build), on a tree that `make_runs()` adds:
- ui_ask: a hot letter, Right then Enter, and Esc = -1. Three wide buttons fit inside the box, with the frame on both sides of the button row, centred. This failed before the fix: the right frame was drawn over.
- Enter on MAIN.C → `DE MAIN.C`, flags 0, in `D:\RUNS`. `My notes.txt` → `DE "My notes.txt"`. No DE on the PATH → the message and no command. MAIN.EXE → `MAIN.EXE` with PR_PAUSE. BUILD.BAT → the question with Run/Edit/Cancel: R runs it with the pause, E edits it, Esc does nothing. DATA.BIN → the facts message and no run. F4 on DATA.BIN and on MAIN.EXE → DE. F4 on a folder → a message. Enter on a folder still goes in. A command of exactly 126 characters is run; one of 131 is not, and a message says so. Alt+X records a chdir to the shown folder, including after Left to `D:\`. A run returning -1 → a message.
- After a run whose hook deletes GONE.TXT: the list no longer has it, and the selection stays on MAIN.EXE. A run whose hook makes the screen 50 rows: DS draws all 50 rows (keys on row 49, status row 48, frames to row 47).
- F9 in `D:\BATP\SRC` (build_on = linux, has BUILD.BAT) → `BUILD.BAT` with PR_PAUSE in `D:\BATP`, and the key row shows F9 Build, F4 Edit and Enter Open. F9 in `D:\DOSP\SRC` (build_on = dos, build = wmake, also a BUILD.BAT) → `wmake` in `D:\DOSP`. In `D:\` with DOSP selected → `wmake` in `D:\DOSP`. In `D:\RUNS` → `This isn't inside a DOSDev project.`, and no F9 on the key row. In a project with neither → a message naming BUILD.BAT.

## Where this differs from the brief, or from earlier tasks

- Two earlier checks in test_preview_limits counted file opens: 5, and 4 + 30. They are now 4 + 2 + 1 and 4 + 2 + 30. The key row's F9 lookup opens `D:\BIG\project.ini` and `D:\project.ini` once per folder read. The comments say so.
- test_moving's "Right and Enter on a file don't leave the folder" now has an `<Esc>`. Enter on README.TXT now opens something: with no DE on the PATH in that test, it shows a message, which would otherwise take the Alt+X.
- The brief's example paths (`D:\PROJ\SRC`) are stand-ins. The tests use new folders (D:\RUNS, BATP, DOSP, NOBP), so the earlier tests' tree is unchanged.
- F9 Build is shown when a project folder is selected as well as when you are inside one, because F9 builds it then too.
- `project.ini` for the build is read from any section, as DE does (CONTRACT.md). The preview (Task 3) reads only `[project]`. A file with `build` in another section would be built by F9 but not shown in the preview, which doesn't show build anyway.

## What needs a real DOS run

- Enter on a .C with DE on the PATH: DE opens, and on exit DS is redrawn at once with no pause and the colours right (DOSDEV_PALETTE set and unset).
- Enter on an .EXE: the program's output stays on the screen with `Press a key to go back to DS.`. Typed-ahead keys are dropped. One key comes back to DS. The mouse still works after.
- A batch file run (DJGPP's `system()` should pass it to COMMAND.COM). Program names in quotes (`"My prog.exe"`): DJGPP's system() or COMMAND.COM may not accept a quoted program name, so check whether that runs at all.
- Whether `system("MAIN.EXE")` finds MAIN.EXE in the current folder (DJGPP's search should look there first, as COMMAND.COM does).
- What DJGPP's `system()` returns for a command that can't be found: -1, which gives DS's message, or an exit status, which gives no message.
- A floppy drive with no disk, from a program DS runs: DOS's own "Abort, Retry, Fail" (crit_remove), and DS's handler back after.
- A program that changes the video mode (DS puts mode 3 back) or leaves 50 lines (DS redraws on 50).
- Alt+X: DOS's prompt is in the shown folder and drive. A build with `build_on = dos` (`make` in the Workbench) runs in the project's folder.

## Concerns

- `plat_which` doesn't look in the current folder, which COMMAND.COM searches first. A DE.EXE only in the shown folder is reported as "not on the PATH". DS would still run that one first if DE were also on the PATH.
- `plat_run` keeps the program's last screen for DS's exit, as DE does. After a DE run, that is the screen DE restores (DS's give_screen output), so the DOS screen at exit should look as before.
