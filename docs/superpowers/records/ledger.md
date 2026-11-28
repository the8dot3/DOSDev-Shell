# SDD ledger — plan: docs/superpowers/plans/2026-11-28-ds-0.1.md
Spec: Claude Doc https://claude.ai/artifact/P2HKKpuzzwgNVuccRWchva (project b256d96e-b97a-41cf-972e-3055ed8e514b, node 0851fd63-97d7). Repo /home/user/dosdev-shell, branch claude/charming-turing-ul7ctz. Workspace files: constraints.md, task-N-brief.md, task-N-report.md.
User chose subagent-driven. Deliverable at the end: ds-0.1.ddev sent to the user + TESTING.md; DS repo is private; DOSDev default branch is `main` (not master).

## Pre-flight table
| Tasks | Shared | Found |
| 1/all | DS.H, MAIN.C, UI.C grow per task | ok: each task modifies, none recreates |
| 2/3 | status row kind text | ok: Task 2 shows the name until Task 3 |
| 2/5 | drives: F2 list (T2) vs Go menu (T5) | ok after plan fix (Alt+letter dropped) |
| 4/7 | plat_run restores shapes (T7 adds) | ok: T4 defines, T7 extends |
| 6/7 | Ctrl+C copy (T6) vs SIGINT handler (T7) | CONFLICT. Ruling: SIGINT ignored, break off (as DE); crash handlers SEGV/FPE/ABRT/ILL only — Ctrl+C must be a key — cost: none |
| 2/6 | Space: find text vs mark | Ruling: Space marks, never in find text; Backspace edits an active find text else goes up — cost: can't type-find past a space in a long name |
| 5 | Alt+E Edit vs drive E | fixed in plan: F2 drives |
| 1..8 self | tests vs code in each task | ok |
Ruling: controller runs all "controller, real" steps (virtual screen in dosdev-x image; cross compiler at $O/real/payload/modules/djgpp-cross/linux/bin) — implementers have no DOSBox-X.
Task 1: dispatched (BASE 7849653, implementer a7bbc927aca76ee8e, opus)
Task 1: implemented 54dc08f (39 host tests; DOS.C cut down: T4 must restore exec; no crash restore until T7); review dispatched
Task 1: complete (commits 7849653..54dc08f, review clean; seen on virtual screen). Minor (deferred): ui_status left width goes negative when right text >= 78 chars (UI.C ~ui_status) -> carry to Task 2; box_run button row width ignores the 2-col gaps for 2+ buttons -> carry to Task 4 (ui_ask); DSTEST "other keys do nothing" check is vacuous. Note: AUTOTYPE can't chord Alt+X; verify exit via menus after Task 5. Screen run helper: $S/dsrun.sh NAME "keys".
Task 2: dispatched (BASE 54dc08f, opus)
Task 2: implemented 4e8d7f5 (122 tests). Notes: crit handler on plat_init..plat_done -> Task 4 must crit_remove()/crit_install() around runs; find text stays until next key on DOS; review dispatched
Task 2: complete (commits 54dc08f..4e8d7f5, review clean; seen on virtual screen incl. long names, F2 list). Minor (deferred): "D:  Your projects" label hardcoded -> Ruling: show it (and Go > Your projects) only when DOSDEV_THEME or DOSDEV_PALETTE is set (carry to Task 5) — a false label outside DOSDev; key row says "Enter Open" before Task 4 (resolves itself); Find text lingers until next key; tidy()/fixed() duplicate path tidying; untested: >80 cols, ui_list scroll, ui_status at 77; parent re-read on each Left/Right. Look note for Task 7: every file name is bright yellow on blue — tune colours (plain files calmer than folders).
Task 3: dispatched (BASE 4e8d7f5, opus)
Task 3: implemented 2fd0633 (200 tests); kind_icon() is Task 7's hook; batch files previewed as text; .CPP named C++; review dispatched
Task 3: complete (commits 4e8d7f5..2fd0633, review approved; seen on virtual screen). Ruling: batch files are previewed as text (deviation from brief accepted) — a .BAT is text and seeing its lines helps the Run/Edit choice — cost: none. Minor (deferred): ext with a space matches on host; K_DRIVE preview facts meaningless; folder preview passes hidden=0 (Task 7 must pass the setting); pv.buf never freed (comment).
Task 4: dispatched (BASE 2fd0633, opus)
Task 4: implemented af862d1 (233 tests); leave_screen()/come_back() in DOS.C are Task 7's hooks; review dispatched
Task 4: complete (commits 2fd0633..af862d1, review approved; real DOS: DE opens from DS, batch runs with pause line). Minor (deferred): open_leave ignores plat_chdir result; setdisk before chdir can fail; Ctrl+Break can't stop a child run from DS; no key-row test for F9 on a selected project; plat_which skips current folder. Still unverified in DOS: quoted names with system(), "couldn't be run" message, coming back after DE (no pause) — check in Task 5 screen run via menus.
Task 5: dispatched (BASE af862d1, opus)
Task 5: implemented e6271e2 (357 tests); F10,Enter,Up,Enter = File>Exit; review dispatched
Task 5: complete (commits af862d1..e6271e2, review approved; real DOS: Go menu, File>Exit lands in shown folder, F1 manual). Minor (deferred): UI.C ~710 raw 0x1B/0x1A bytes in source -> carry to Task 6 (write as escapes); M_DOUBLE closes a modal opened by the first press; Go menu drive items show "F2" (misleading) -> final wave: no key on those; menu Home/End hard to read; DS.TXT "some items do nothing yet" sentence must go in Tasks 6/7. Look note: manual window overlaps status/key rows by a row.
Task 6: dispatched (BASE e6271e2, opus)
Task 6: implemented 9e2be60 (480 tests); review dispatched (opus)
Task 6: review (opus) Needs fixes: 2 important (silent kept-originals move; unreported put-back rename failure) + minors; Ruling: move asks 'special' before removing RO/hidden/system originals, copy keeps attributes — a move is a delete of the source — cost: one more question. fix round 1/5 dispatched to implementer ac7d542b0a0ee0548. Look note: default button hard to tell from the other (both green) -> Task 7/final.
Task 6: fix round 1/5 (10 addressed, 2 new important open — 'copies are in DEST' false after a skip; 'no original removed' false when stop comes in removal phase; commits 9e2be60..657becd). Round 2 dispatched.
Task 6: fix round 2/5 (5 addressed, 2 new important open — missing copy reported 'copied whole'; replaced-then-can't-remove reported 'not reached'; commits 657becd..8a94370). Round 3 dispatched with direction: report only what was just checked on disk.
Task 6: fix round 3/5 (9 addressed, 0 important open; commits 8a94370..17ded93)
Task 6: complete (commits e6271e2..17ded93, review clean after 3 rounds; real DOS: copy via menu, delete question). Minor (deferred, final wave MUST consider): two sources with the same base name in one run (engine API only; UI can't) lose one file with "2 moved" -> refuse such a run up front; folder with a file left as DS$TMP reported "where it was"; "Not renamed" case classed "not reached"; held original kept with no reason named; "a copy of it" plural; mkdir of an empty subfolder failing still counts F_WHOLE; short-alias question shows only the short name; real-DOS unverified: rename of folders across parents (DJGPP does it file by file), _truename_sfn on DOSDev drives, overlay delete claim in DS.TXT.
Task 7: dispatched (BASE 17ded93, opus)
Task 7: implemented 8629ee7 (595 tests); crash build: make CFLAGS='-Wall -O2 -g -DDS_TEST_CRASH' OUT=dir, key F10 Left Enter Up Enter; review dispatched
Task 7: complete (commits 17ded93..8629ee7, review approved; real DOS: icons join and read well at 25 lines, 50 lines works, box chars normal after exit and after forced crash (SIGILL report on a normal screen)). Minor (deferred, final wave): DOS.C:236 GC6 restore keyed on display type not mode (read GC6 and write it back); plat_shapes_done doesn't hide the mouse; sh_live set after the write loop (set before); DOS lines of 28/43 rounded to 50 (skip restore or reword DS.TXT); DS.INI truncated at 8 KB/200 lines on save; failed rename loses DS.INI (keep the old one); free() in crash path; host tests always define DS_TEST_CRASH; scan test lenient. Unverified on screen: four themes (needs DOSDEV_PALETTE; user checklist), mouse at 50 lines, running a program at 50 lines.
Task 8: dispatched (BASE 8629ee7, opus)
Task 8: implemented 4b3658b (595 + 89 package checks); review dispatched
Task 8: review Needs fixes: 1 important (overlay/reset wording wrong — controller's own brief; verified real behaviour: .DBOVERLAY_DEL_ marker, reset needs name|all) + minors; fix round 1/5 dispatched. Real DOSDev step 6 done: inspect, add, DS runs in Workbench from D:\WIRECUBE with icons, remove, add again all ok.
Task 8: fix round 1/5 dispatched re-review (sonnet) for 4b3658b..494a989; final whole-branch review dispatched (opus) on 494a989.
Task 8: fix round 1/5 (8 addressed, 0 open; commits 4b3658b..494a989)
Task 8: complete (commits 8629ee7..494a989, review clean). Minor (deferred): plan file line ~225 still has the wrong reset wording (fix in final wave).
Final review (opus): fix first — 1 critical (same-name sources), 1 important (double press runs into next dialog / opens row), minors + readability list -> final-findings.md; ONE fix wave dispatched (opus, fresh). FIX_BASE 494a989.
Final fix wave: 494a989..deae5ad (12 commits; 624 tests, 90 package checks); re-review dispatched
Final fix wave re-review (opus): all 18 addressed, nothing above Minor. Residual, left for a later version: (1) MAIN.C ~275 the key row still takes a double press, so with a menu open a double click on a key-row item closes the menu and then runs that key; (2) host only: marks can move between two names differing only in case.
Ruling: residual (1) left in 0.1 — no second fix wave; destructive keys still ask first — cost: an unexpected Open/Run after a double click on the key row with a menu open.
Ruling: the build's working notes are kept in docs/superpowers/records/ instead of being deleted — the owner wants to learn from how DS was built and to write tutorials from it.
DS 0.1 complete at deae5ad + this records commit. Package ds-0.1.ddev built from deae5ad; added to a real DOSDev 0.17.1 (inspect, add, run in Workbench, remove, add again).
