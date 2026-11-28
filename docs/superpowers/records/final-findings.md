# DS 0.1 final whole-branch review: the one fix wave. Fix every item. Test first where behaviour changes.

## Must fix (behaviour)
1. CRITICAL. Two sources with the same base name in one copy or move: one file is lost and both are reported moved. OPS.C ~662-672, in ops_run_states's checks that run before anything is touched. For op != OP_DELETE, refuse when any two paths have the same base name (without regard to case): why = "Two of these have the same name, so one would replace the other." Also refuse when one source path is inside another. Engine tests for copy and for move, on one drive and across drives: nothing created, nothing removed. (The reviewer's throwaway reproduction is test_review_dup at the end of /tmp/claude-0/-home-user/db314bde-0947-54b3-8dbb-de6ffb551c7d/scratchpad/final-ds/tree/test/DSTEST.C.)
2. IMPORTANT. A double press goes on into the next dialog, or into the list under it. A double press on Replace answers two "already there" questions; a double press on Delete deletes, and its second press then opens the row under the pointer (could run a program). Cause: mouse_press (MAIN.C ~85) knows nothing of dialogs, and every modal accepts M_PRESSED, which includes M_DOUBLE (UI.C ~206, 220, 435, 547, 593, 597, 740, 787). Fix: (a) dialogs, lists-in-dialogs and menus act only on M_PRESS and ignore M_DOUBLE; (b) in panel_mouse (PANEL.C ~296-297) a double press opens a row only if that row was already the selected one before this press. Tests for both scenarios (reproductions: test_review_double, test_review_double2 in the same scratch file).

## Should fix (small behaviour)
3. PREVIEW.C ~67-72 kept(): the preview cache ignores re-reads (on real FAT a folder's date does not change when its contents do). Store panel_gen when loading and require it in kept(). Test: a folder preview updates after a file is added inside it and the list is re-read with times unchanged.
4. MAIN.C ~362: call plat_lines(cfg_lines) at start whenever the screen has 25 or 50 lines, so want_lines is set and a program that leaves 50 lines does not leave DS at 50 while View says 25. Test.
5. PANEL.C ~189-197 panel_reread: when nothing at all can be read (even the root), say so with the same "can't be read" message used elsewhere, instead of silently keeping the old list. Test.
6. PANEL.C ~180-182: restore marks after a re-read with one merge pass over the two sorted lists, not index_of per mark. Test with 5,000 marked (counts and a few names).
7. DOS.C plat_shapes: set sh_live = 1 before the write loop, once the originals are saved.

## Docs
8. TESTING.md step 9: the project preview shows Name, Output and Template (not "how it builds"). Add steps: open a file whose name has a space in DE (F4) and come back; Ctrl+X a folder and Ctrl+V it into another folder on the same drive, then check everything arrived; a note that Ctrl+Break does not stop a program DS started.
9. docs/superpowers/plans/2026-11-28-ds-0.1.md ~line 225: the sentence about `dosdev reset --overlay` is wrong; replace it with a pointer to DS.TXT's "Deleting in DOSDev".

## Readability (the owner is learning C from this code and will ask why things are as they are). Pure refactors: behaviour must not change, and the existing tests must pass unchanged except for names.
10. PANEL.C does two jobs. Move the file-work part (questions, report, move_report, paste, delete, rename, new folder; roughly lines 610-1092) to a new src/WORK.C with a short header comment saying what it is. Update the Makefile, BUILD.BAT, test/run.sh, the package's source list (and test/package.sh if it lists sources), README's file table and SHARED.md.
11. One INI reader. Replace PREVIEW.C read_ini, OPEN.C read_build and the two trim() copies (and reuse it in CONFIG.C where it fits) with one helper, e.g. `int ini_value(const char *path, const char *section, const char *key, char *out, int n);` (section NULL = any section), one size limit constant, and a comment saying why the build settings are read from any section (DE's contract) while the preview reads [project].
12. Remove kind_icon() (a one-line pass-through, KIND.C ~117) and call icon_put directly; fix the comments in KIND.C's header and DS.H ~355-358 that describe it.
13. One restore_screen() for the `plat_shapes_done(); theme_done(); plat_done();` sequence used in MAIN.C ~20, ~340, ~371.
14. One function that puts a file's attributes in words (PANEL.C special_text ~777, ask_special ~798, PREVIEW.C draw_facts ~226), with one joiner.
15. Split ops_run_states (OPS.C ~625-832, about 210 lines) into four functions that read top to bottom: the checks before anything is touched, the work on each item, the removal of a move's originals, the count of states. No behaviour change. Keep the comment at the top of OPS.C true.
16. Remove dead code: panel_carrying, plat_shift (if truly unused in DS and its tests), and OpsResult.part / .tmp if nothing reads them.
17. UI.C ~195-196: a comment explaining the menu's Home/End trick (sets the opposite end and steps once), or write it plainly.
18. move_report: "DS can't find a copy of it" with a plural count -> "of them".
