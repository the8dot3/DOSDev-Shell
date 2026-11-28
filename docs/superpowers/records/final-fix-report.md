# DS 0.1 final fix wave: report

Branch claude/charming-turing-ul7ctz, from 494a989. Not pushed.

Status: DONE_WITH_CONCERNS. All 18 items are fixed. Three of them were done differently from the brief, and the reasons are below (2b, 14, 16). The concerns are listed at the end.

## Results

- `make test DE=/home/user/dosdev-editor`: **624 passed, 0 failed**. At HEAD it was 595. SCREEN.C and SYNTAX.C are still the same as DE's.
- `make` (cross, `i586-pc-msdosdjgpp-gcc -Wall -O2 -g`): no warnings, no errors.
- `make package`: **90 package checks passed**. At HEAD it was 89; `WORK.C` adds one, because package.sh checks every file in src/. Strip ran.

## Commits (in order)

| Commit | Group | Items |
| --- | --- | --- |
| f80fc06 | A | 1, 2 |
| 1b585f7 | B | 3, 4, 5, 6, 7 |
| b9039fc | C | 8, 9 |
| 440992f | D | 10 |
| 77908d8 | D | 11 |
| 80d8a43 | D | 12 |
| aa0619e | D | 13 |
| d933700 | D | 14 |
| 14c1574 | D | 15 |
| e1b010e | D | 16 |
| 3547749 | D | 17 |
| deae5ad | D | 18 |

## Each item

1. **Fixed.** Copy and move are refused before anything is touched in two cases:
   - Two of the paths have the same base name, without regard to case. The reason given is "Two of these have the same name, so one would replace the other."
   - One path is a folder holding another of the paths. The reason given is "One of these is inside another of them."

   The brief's loop over every pair would cost 12.5 million comparisons for 5,000 marked files on a 386. Worse, `inside()` makes two platform calls per pair. So the code does this instead:
   - The names are sorted (qsort, compared by their capitals) and each is compared with its neighbour (`same_name_twice`).
   - The check for one inside another is skipped when all the paths are in one folder. That is always the case from DS's own screens, and paths in one folder with different names can't be inside one another. Only otherwise are the pairs compared (`one_inside_another`).

   Delete is not refused for either case, as the brief says. The comment at the top of OPS.C names both new checks.
   - Tests (`test_ops_same_name`): copy and move, on one drive and across drives, with nothing made and nothing removed; ONE.TXT and one.txt; T with T\U for copy and move; a delete of two files with one name deletes both.
   - Existing test changed: "a rename that turns into a copy (its name taken by another of them)" used two sources with one name, which is now refused. It now reaches the same path by making DOS refuse the rename (`fs_test_rename_fail_at`) and checks the same thing: the original is asked about first, and is kept after Skip.
2. **Fixed.**
   - (a) Every `M_PRESSED(mouse.event)` in UI.C (menus, the bar, boxes, `ui_list`, `ui_input`, the manual) is now `mouse.event == M_PRESS`. A comment at the top of UI.C says why.
   - (b) **Differs from the brief.** "Open only if the row was already selected" alone still opens a row in one case. The user selects a row, presses Del, and double-presses the Delete button where the box is over that same row. After the delete the cursor stays at the same index, so the row under the button is selected again. A test reproduces this.

     So `mouse_press` now also counts every press (`mouse_presses`, declared in DS.H). `panel_mouse` keeps the count at its own last single press (`own_press`). A double press opens a row only if that row is the selected one **and** the press before it was the panel's own.

   Tests:
   - `test_work_double`: a double press on Replace replaces one file, and the second question still waits. A double press on Delete opens nothing under the box, both with another row under it and with the selected row under it.
   - `test_mouse`: a double press on Go in the bar leaves the menu open. A double press on D: in the F2 list goes to D: and only selects the row under the pointer.
   - Existing test: "a double press on a file opens it" had passed because its first press counted as a double with a press left over from the previous script (same cell, under 400 ms of the test clock). It now waits 1000 ms first, as `test_double` does. Its expectation is unchanged.
3. **Fixed.** The preview keeps `panel_gen` from when it was read, and `kept()` requires it to match.
   - Test: a file is added in EMPTY with the folder's date set back, then the folder is read again; the preview shows the new file.
   - Existing test: "holding Down across 30 files" counted on F0000.TXT staying in the preview from the previous DS start, which is the stale cache this item removes. The counts go from 30 to 31 and from 4+2+30 to 4+2+31, and the comment says why. Each file is still read once.
4. **Fixed.** At the start, `plat_lines(cfg_lines)` is called whenever the screen has 25 or 50 lines. The host platform now models DOS.C's `want_lines`: `plat_lines` sets it, `plat_init` clears it, and `plat_run` restores it after the program.
   - Test: a program that leaves 50 lines finds DS back at its own 25.
   - Existing test: "a program that leaves 50 rows: DS reads the size again" now runs with `t_lines_ok = 0` (a display whose lines DS can't set), so it still tests that DS reads the size again.
5. **Fixed.** When nothing at all can be read, not even the root, `panel_reread` calls `cant_read(mid.dir)` and keeps the old list. `cant_read` moved above `panel_reread`. Test: E:\ made unreadable, then read again.
6. **Fixed.** `fs_order` (FS.C, declared in DS.H) is the lists' order without the tie-break on case, and `entry_cmp` uses it. `panel_reread` copies the marked entries and merges them with the new list in one pass. One small change: a name that is now of another kind (a file where a folder was) loses its mark, because the merge compares folder-ness too.
   - Test: 5,000 marked, one removed and one added, then read again: 4,999 marked and the new one not.
   - Time of the re-read on the host, with sanitizers: 0.218 s before, 0.017 s after. The test checks behaviour only, so it passes on the old code too. The item was about speed.
7. **Fixed.** `sh_live = 1` is set before the write loop, with a comment. DOS.C is only type-checked here, so there is no host test.
8. **Fixed.** TESTING.md:
   - Step 9 now says Name, Output and Template.
   - New step 39 renames a file to `My notes.txt` and opens it with F4. It says what to do on a drive with 8.3 names.
   - New step 41 moves a folder with Ctrl+X and Ctrl+V into another folder on D: and checks that the file inside it is there.
   - Step 36 has a note: "Ctrl+Break does not stop a program that DS started. If you try it, write down what happened."
   - The later steps are renumbered (now 49 in all), and their references to other steps are checked.
9. **Fixed.** The plan's line 225 now points to DS.TXT's "Deleting in DOSDev". DS.TXT did not change, so MANUAL.H did not need to be made again.
10. **Fixed.**
    - New src/WORK.C (464 lines) holds marking, carrying, the questions, `report`, `move_report`, paste, delete, rename and new folder, moved unchanged, with a header comment. PANEL.C is now 667 lines.
    - Shared with WORK.C: `panel_select` (was `select_name`), `panel_move` (was `move_to`) and `panel_marked` (was `marked_count`). `panel_status` stays in PANEL.C and reads the carried count through `panel_carrying`. DS.H has a new section for WORK.C.
    - Build files: the Makefile SRC and test/run.sh build WORK.C. BUILD.BAT builds `src\*.C`, so it needed no change. The package takes all of src/; test/package.sh checks each file in src/ and lists no sources by name.
    - Docs: README had no table of files, only folders, so it now has one, file by file. The plan's table names WORK.C. SHARED.md lists only files that came from DE, and WORK.C is new, so SHARED.md has nothing to change for this item.
11. **Fixed.**
    - `ini_value(path, section, key, out, n)` is in FS.C, with `INI_MAX` in DS.H as the one size limit. It replaces PREVIEW.C's `read_ini`, OPEN.C's `read_build` and both copies of `trim()`.
    - The preview reads [project]. F9 reads from any section, and a comment says this is DE's contract; DE's PROJECT.C `ini_read` was checked and skips no section.
    - CONFIG.C uses `INI_MAX` but keeps its own line reader, because it keeps every line to write back. A comment says so.
    - The preview now reads project.ini three times (once per key), only when the selection changes to a project. No test counts those reads.
12. **Fixed.** `kind_icon` is gone. PANEL.C and PREVIEW.C call `icon_put`. The KIND.C header and the DS.H comment for icon_put now say what it draws, plain characters included.
13. **Fixed.** `restore_screen()` in MAIN.C is used at the end of DS, on out of memory, and in the crash handler.
14. **Fixed. The wording changes for files with more than one attribute.**
    - `attr_words(attr, system_word, out, n)` (KIND.C) joins the words as "a", "a and b" or "a, b and c".
    - The questions now say "read-only, hidden and a system file" where they said "read-only and hidden and a system file".
    - The preview now says "read-only and hidden" and "read-only, hidden and system" where it joined with commas only. One attribute reads as before.
    - `ask_special` now builds on `special_text`.
    - No existing test pinned these wordings. New checks test `attr_words` directly: all three, two, and none.
15. **Fixed.**
    - `ops_run_states` is now `check_first`, `work_each`, `remove_originals` and `count_states`, plus a short `ops_run_states` that calls them in order. The `goto done` became early returns in `check_first`.
    - The code was moved, not rewritten. Every check is in the same order. The condition before the removal (`op == OP_MOVE && st == GO && res->skipped == 0`) stays in `ops_run_states`, where it can be seen.
    - Spot checks, each guard removed by itself: the skip guard before removal made 6 tests fail, the "inside itself" refusal 4, and the "read to its end / path too long" check 2. With the file restored, all pass.
16. **Partly done, on purpose.** Each was checked against the code:
    - `plat_shift` is removed from DS.H, DOS.C, HOSTPLAT.C and the tests' `t_shift`. SHARED.md says so.
    - `panel_carrying` stays, because it is no longer dead: after item 10 it is how PANEL.C's status row reads what WORK.C carries.
    - `OpsResult.part` and `.tmp` stay. The tests read them (`res.part == 1`, `res.tmp == 1`), and DS.H says the counts add up to the number of things given, which needs them. Removing them would change test expectations, which this wave must not do.
17. **Fixed.** Home and End are written plainly (first item and last, passing over lines between items), and Up and Down are their own case. New tests cover Home, End and the wrap at both ends; they pass on the old code too.
18. **Fixed.** "of them" when the count is more than one. The report now chooses between two whole sentences, as `addf` takes one number. Test: a move where neither original nor copy can be found for two files.

## Tests added (29 checks)

- test_ops_same_name: 10
- test_work_double: 6, of which 2 only check that the buttons were found
- test_mouse: 2
- test_preview_folders: 1
- test_after_run: 1
- test_reread: 1
- test_work_marks: 2
- attr_words: 3
- test_menus: 2
- test_work_kept: 1

## Needs a real DOS run

- Item 2: double-clicks with a real mouse and DOS's 55 ms clock: Replace twice, Delete twice, a double click on a menu name, and a normal double click on a file or folder (it must still open).
- Item 4: TESTING step 37, and a program that leaves 50 lines when DS.INI says 25: DS should come back at 25.
- Item 3: on real FAT, add a file in a folder from the DOS prompt (File > DOS prompt, then EXIT); the preview should show it.
- Item 7: the shape write cannot be checked on the host.
- Item 11: a real project's preview and F9.
- Item 8's new steps 36 (the Ctrl+Break note), 39 and 41.
- Item 14: how the new wording looks in the preview of a file with several attributes.

## Concerns

- Item 2's press counter goes beyond the brief. Without it, the brief's rule alone still opens a row in a case a test reproduces.
- Item 14 changes two wordings that users see (multi-attribute files only).
- Items 1 and 3 each needed one existing test adjusted, as described above. Each adjusted test's intent is kept, and no refactor in group D changed any expectation.
- The new refusals in item 1 can't be reached from DS's own screens, because what is carried always comes from one folder. So DS.TXT doesn't mention them.
