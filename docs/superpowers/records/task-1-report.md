# Task 1 report: a program that starts, draws its frame and leaves

Status: DONE_WITH_CONCERNS (small concerns only, listed at the end)
Commit: 54dc08f on claude/charming-turing-ul7ctz (base 7849653). Not pushed.

## What was built
- `src/DS.H`: DS_NAME, DS_VERSION "0.1", DS_PATH 260; DE's key codes, `Mouse`, A_ roles, NTHEMES/attr/theme/theme_name/theme_id, theme_set/theme_done, SR/SC/scr, scr_init, put/text/hot/hotlen/hotkey/fill/box/border/shadow/show, CH_ characters, all word for word from DE.H. It also has the ten platform calls (init, done, rows, cols, show, key, pending, shift, ms, palette), xrealloc/xstrdup/eq_nocase plus base_name, and SYNTAX.C's declarations (L_ enum, lang_name, lang_of, syn_line, lang_comment, lang_lists, lang_nocase, is_word_char). DS's own additions: `CH_SYSTEM` (0xF0); layout macros `ROW_BAR`, `ROW_STATUS` (SR-2), `ROW_KEYS` (SR-1), `DESK_TOP`, `DESK_ROWS`; the UI calls; and in MAIN.C `running`, `ds_main`, `ds_paint`, `ds_key`, `ds_step`. Each part is in its own titled section so later tasks can add theirs.
- `src/DE.H`: one line, `#include "DS.H"`.
- `src/SCREEN.C`, `src/SYNTAX.C`: taken from `git show 5f6fe6a:` in DE, byte-identical. To stay identical, SYNTAX.C needs only `base_name` and its own syntax declarations. Neither needs anything from the editor, so nothing unreasonable was pulled in.
- `src/DOS.C`: forked from DE's. Kept: screen, keys, mouse, palette (DAC), Ctrl+C handling (`__djgpp_set_ctrl_c(0)` and `SIGINT` ignored, as the ruling says). Taken out until DS needs them: plat_exec, plat_user_screen, plat_repeat, plat_fullpath, plat_mtime and the video-mode variable. Task 4 must bring them back from DE's DOS.C.
- `src/UI.C`: `ui_bar()` draws row 0: the system mark 0xF0 at column 1, then ` File  Edit  Go  View  Help` with the hot letters in A_MENUHOT. The bar is drawn only. DE's bar has no clock, so the clock is left to Task 5, and the right side is empty. `ui_status(left, right)` puts left at column 1 and right ending one column from the edge, and the left text is cut so it never covers the right. `ui_keys(spec)` draws ` KEY what ` items; the key, up to the first space, is in A_STATUSKEY. An item that does not fit is left out whole. `ui_message(title, text)` returns 0 for Enter, -1 for Esc. It runs a static `box_run(title, text, buttons, nb)`, forked from DE's msg_box without the `place` argument, so Task 6's questions can use it. `frame`, `button` and `wrap` are static.
- `src/MAIN.C`: the helpers (from DE's BUFFER.C and EDITOR.C). Out of memory calls theme_done and plat_done, says so, and exits with status 3. `ds_paint` draws the bar, the desktop (spaces in A_TEXT), an empty status row and the key row `F1 Help|F10 Menu|Alt-X Exit`. `ds_step` draws only when no key is waiting, as DE does. `ds_key` handles Alt+X only. `ds_main` runs plat_init (if it fails: a message and status 1), scr_init, theme_set(0), the loop, theme_done, plat_done, and returns 0. `main()` is compiled only without `-DDS_NO_MAIN`.
- `test/HOSTPLAT.C`: the stand-in platform. It keeps the last shown screen (`t_screen`) and a copy of the screen when the script ran out (`t_snap`). It counts plat_init, plat_done, shows and palette calls (`t_pal_calls`, `t_pal_restores`, and the last set in `t_pal`). `t_init_fail` makes plat_init fail. After the script ends it returns Esc, and stops the run after 2000 of those.
- `test/DSTEST.C`: the harness first, then one section per task (`/* ---- Task 1: ... */`), and main() calls each test function. The helpers:
  - `keys("...")`: a script. Plain characters are typed; `\n` is Enter; `<Enter>`, `<F5>`, `<Alt-X>`, `<Ctrl-Shift-F>`, `<Space>`, `<Bksp>` and the like are keys by name; `<<` is a literal '<'. An unknown name stops the run.
  - `key(k)` queues one key and `mouse_ev(ev, row, col)` one mouse event.
  - `start(script)` runs `ds_main` on the queued keys and returns the exit status. `reset()` clears the keys, the counts and the screen.
  - For reading the screen: `row_text(r)`, `screen_has(r, s)`, `screen_find(s)` (the first row holding s, or -1), `col_of(r, s)`, `char_at`, `attr_at`, `snap_has(s)`.
  - `CHECK(cond, "what")`, in the order the brief gives (DE's is the other way round).
- `test/run.sh`: type-checks DOS.C against the stubs, then builds and runs the tests with ASan and UBSan and `-Wall -Wextra`. `test/shared.sh DE`: compares SCREEN.C and SYNTAX.C with `git show 5f6fe6a:` from the DE folder, or with the files in the folder if it is not a git repository. It fails unless the SHARED.md row for the file has `changed` in its third column. `test/stubs/`: copied from DE unchanged.
- `Makefile` (`make` builds build/DS.EXE; `make test` runs run.sh; with `DE=` it also runs shared.sh), `BUILD.BAT` (CRLF), `project.ini`, `SHARED.md` (a table: file, came from, identical or changed, what and why), `README.md`, `.gitignore` (`build/`), `.gitattributes`.

## Tests and results
- Test first: run.sh failed at first because `src/DOS.C` did not exist (nothing built). After the code was written: **39 passed, 0 failed** (`make test DE=/home/user/dosdev-editor`). shared.sh reports SCREEN.C and SYNTAX.C the same as DE at 5f6fe6a.
- Checks added (4 sections):
  - Start: Alt+X gives exit status 0; plat_init and plat_done are each called once; SR and SC are 25 and 80; the frame is shown. Row 0 has the bar text and the 0xF0 mark, and the hot letter has its own colour. The last row has `F1 Help` and `Alt-X Exit` in the right colours, and row 23 is the status row. Rows 1 to 22 are blank in A_TEXT. Other keys do nothing. A failed plat_init gives status 1 with no drawing and no palette change.
  - Palette: unset, no calls. Midnight's 96 digits: two calls, set once to exactly those bytes and restored once. Borland blue's own value: no calls. Too short, too long, or a non-hex digit: never set.
  - Status and key rows: positions and colours; items that do not fit are left out whole; a long left text never covers the right one.
  - Message box: Enter gives 0 and Esc gives -1. The title is on the frame, OK is below, and DS is drawn beneath. Other keys and a press outside the box leave it open. A long text wraps at spaces and is shown whole.
- Checking the tests: with theme_done removed and the key row changed to "F2 Help", 5 checks failed. With the code put back, all 39 pass. shared.sh was checked on a copy: it fails on a changed SYNTAX.C, passes once SHARED.md says `changed`, and exits 2 with no DE folder.
- Cross build: `make` with i586-pc-msdosdjgpp-gcc 12.2.0, `-Wall -O2 -g`: no warnings. It makes build/DS.EXE (305,323 bytes). DJGPP also leaves a `DS.exe` copy in build/, which is ignored.

## Differences from the brief and why
- `.gitattributes` is `*.BAT -text`, not DE's `*.BAT text eol=crlf`. DE's rule stores BUILD.BAT with LF in the repository and gives CRLF only in a checkout (`git ls-files --eol` in DE: `i/lf w/crlf`). The dispatch asks for CRLF in both, so the file is committed with CRLF and git leaves it alone (`i/crlf w/crlf`). If DE's rule is wanted exactly, change that one line and run `git add --renormalize BUILD.BAT`.
- `ui_bar()` is in UI.C, although the brief lists only the message box and the status and key rows for UI.C. The plan gives UI.C the menu bar, and Task 5 forks DE's menu code into it.
- DS.H also declares `base_name` (SYNTAX.C needs it) and the syntax functions. Their bodies live in MAIN.C and SYNTAX.C.
- There is no `package` target and no MANUAL.H rule. Those come in later tasks (DS.TXT and DS.LSM).
- DE's `de_fail_alloc` test hook was not carried over, because nothing needs it yet.

## Needs a real DOS run (controller)
- build/DS.EXE in DOSBox-X: it starts, the frame looks right (0xF0 shows as the ≡ mark), and Alt+X goes back to the DOS prompt with the screen and cursor as they were. With DOSDEV_PALETTE set, the colours change and are restored on exit. Ctrl+C and Ctrl+Break do not end DS.
- BUILD.BAT in DOS with DJGPP. It compiles `src\*.C`; DE.H is a header, so it is not compiled.

## Concerns
- When plat_init fails, DSTEST's run prints DS's "needs a text screen" message to stderr. That is expected output, not a failure.
- DOS.C still includes <stdio.h>, which it does not need now. Task 4's plat_run will need it again, so it was left in.
- Crash handlers, the mode restore and character shapes are not in DOS.C yet (Task 7). Until then, a crash leaves DS's palette on the screen, as DE does today.
