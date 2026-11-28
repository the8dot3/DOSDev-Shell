# Task 6 report: file work

Status: DONE_WITH_CONCERNS (the concerns are at the end; none is a known way to lose a file)

## What I built

- **src/OPS.C** is new. It is the engine and has no screen code. It covers:
  - `ops_count`, `ops_run` (copy, move, delete), `ops_rename`, `ops_mkdir`, `ops_valid_name`;
  - `ops_short_name`, an 8.3 check for drives without long names;
  - `ops_why`, the reason when a rename or a new folder fails;
  - the test hook `ops_test_fail_after_bytes` (DS_TEST only).

  The comment at the top lists the safety rules, and each rule lives in one place.
- **src/FS.C** now has `fs_attr`, `fs_set_attr`, `fs_free`, `fs_same_drive` and `fs_long_names`. It also has the C calls the engine uses on a DS path: `fs_open`, `fs_rename`, `fs_remove`, `fs_mkdir`, `fs_rmdir`, `fs_set_time` and `fs_stat`.
  - In the tests these go to the host's file through `t_host`. On DOS the path is passed as it is.
  - `fs_rename` refuses (EEXIST) when the new name is taken. DJGPP's `rename()`, like POSIX, would silently remove the file that has the new name.
- **The platform** has four new calls: `plat_stat`, `plat_set_attr`, `plat_free` and `plat_long_names`.
  - DOS.C uses findfirst on the name, `_chmod` (keeping the archive bit), `statfs` on the drive's root, and `_use_lfn`.
  - HOSTPLAT.C uses `lstat`, so a link gets the new `FA_LINK` bit, plus `chmod`, `t_free` (-1 means unknown) and `t_lfn`.
  - HOSTPLAT's `plat_dir` now marks links too.
  - test/stubs/io.h declares `_chmod` and `_use_lfn` for the syntax check of DOS.C.
- **src/UI.C**:
  - `ui_ask_def`: a question whose lit button is given, so Enter alone takes it. `ui_ask` calls it with 0.
  - `ui_progress`: the status row reads "Copying D:\...", with "Esc stops" on the right. DS beneath is drawn again only after a box was shown. Keys pressed meanwhile are discarded, except Esc, which asks "Stop here?" (Stop is lit).
  - The deferred Task 5 finding is fixed: the manual's topic key hint now writes `\x1b \x1a`, and no control bytes are left in the source.
- **src/PANEL.C**:
  - marks: Space, and Mark all, which unmarks everything if everything was already marked;
  - what is carried: whole paths, plus whether it is a copy or a move;
  - the status row: "Carrying N to copy" or "to move" on the right, and "N marked" in front of the counts;
  - `panel_reread` keeps marks on the names that are still there;
  - the file work section: paste, delete, rename and new folder, each with its questions and its report.
- **src/MAIN.C** fills in the nine empty `do_command` cases. The key row gains "F8 Delete", "F6 Rename" and "F7 New folder", after Alt+X. On 80 columns, F8 shows when F9 is hidden; the menus always show all three.
- **DS.TXT** has a new topic, "Working with files". It also gains:
  - File and Edit items in "The menus";
  - F6, F7, F8/Del, Space, Ctrl+C, Ctrl+X and Ctrl+V in the keys table;
  - the carried note on the status line.

  The "some items do nothing" sentence now names only View's three items. "Ctrl+C doesn't stop DS" became "Ctrl+Break doesn't stop DS, and Ctrl+C is Copy." src/MANUAL.H is regenerated. README.md is updated the same way.

## Tests

`make test DE=/home/user/dosdev-editor`: **480 passed, 0 failed** (357 before this task). SCREEN.C and SYNTAX.C are unchanged from DE's. The cross build (`make`) succeeds with no warnings: build/DS.EXE, 678,535 bytes.

I wrote the engine and its tests before the UI. Mutation checks showed the tests catch what they claim to. With each of these guards removed, at least one test fails:
- the skip guard on deleting a move's originals;
- the question about a name already there;
- the free-room check;
- the copy check before an original is removed;
- the path-length guard;
- the link checks, removed together;
- the Delete and conflict defaults.

New test sections:
- **File work: copying**
  - same content, the time kept, no DS$TMP left;
  - `ops_count` on a tree;
  - a tree of 3 levels;
  - Copy of / Copy (2) of / a folder's Copy of / ONE~1.TXT, ONE~2.TXT, LONGNA~1.TXT;
  - two files to another drive.
- **What keeps files safe**
  - inside itself, refused for copy and move: nothing is created or started;
  - into itself;
  - a missing destination, a file given as the destination, a vanished source;
  - too little room (`t_free`): refused before writing or asking, and it passes with exactly enough;
  - a failed write (`ops_test_fail_after_bytes`): no temp file, the file it would replace and the original intact, `failed` and `why` set;
  - a move across drives whose copy fails deletes nothing;
  - a file never replaces a folder, nor a folder a file;
  - a path too long for DS: refused before deleting or copying, with a read-only "decoy" kept;
  - a drive that is a link to another (F: is D:): a move onto itself keeps the file.
- **A name already there**
  - ANS_SKIP, ANS_YES, ANS_ALL (asked once) and ANS_STOP each do what they say;
  - a read-only target is asked about again;
  - progress returning stop works between files.
- **Moving**
  - same drive: the inode is kept for a file and for a folder;
  - into its own folder does nothing;
  - across drives: copies, then deletes, with no temp left;
  - one skipped: nothing deleted;
  - stopped: the originals all stay;
  - copy removed or cut short before deletion: the original is kept;
  - a read-only file moves.
- **Deleting**
  - a file, a tree;
  - read-only with SKIP (kept, still read-only) and with YES;
  - a skip inside a folder keeps the folders above it;
  - STOP;
  - links inside the tree (to a folder and to a file) are removed as links, and their targets are untouched.
- **Names**
  - each forbidden character, empty, `.` and `..`, and `ops_short_name`;
  - rename: taken, invalid, a change of capitals only, onto another file differing in capitals, a folder;
  - without long names;
  - mkdir;
  - `fs_same_drive`, `fs_attr`, `fs_set_attr`.
- **The progress line**: it shows the path; other keys are discarded; Esc then Enter stops; Go on continues.
- **Marking and carrying**
  - Space marks (A_SELECT), moves down, and unmarks a marked entry;
  - Mark all and its toggle;
  - marks go when leaving the folder and stay on Ctrl+R;
  - Ctrl+C and Ctrl+X statuses;
  - what is carried survives changing folder and drive;
  - Drop;
  - Ctrl+V with nothing carried;
  - F8 shows on the key row.
- **Putting down**
  - Ctrl+C, another folder, Ctrl+V copies; the progress line is gone; the copy stays carried;
  - the conflict question's wording and buttons; Enter alone = Stop replaces nothing; R replaces;
  - Ctrl+X to another drive moves, and nothing is carried after;
  - Copy of in its own folder;
  - a vanished source gives "What you picked up isn't there any more.";
  - a failure message: "Stopped at D:\OPS\A\ONE.TXT: The drive is full. 0 done, 1 not.";
  - a folder put inside itself;
  - Esc during a paste, then Enter, stops before the next file.
- **Delete, rename, new folder**
  - "Delete ONE.TXT?" with Delete and Cancel: Enter alone deletes nothing, and Esc deletes nothing;
  - F8, Right, Enter deletes; the next entry is selected;
  - Del then D deletes only that entry;
  - a folder's question shows the engine's counts: "Delete the folder T (3 files and 2 folders inside)?";
  - several marked: "Delete 1 file and 1 folder (3 files and 2 folders inside)?";
  - a read-only file asks again, and Enter (Stop) keeps it;
  - F6 renames and keeps the selection; a taken name gives a message and keeps both; Esc renames nothing;
  - F7 with "A*B" gives a message; F7 makes a folder and selects it.
- **Changed**: test_menus' "an item whose work comes later does nothing" now uses the three View items only.
- DSTEST's stdout is line-buffered, so the last section shows when a script runs out of keys.

## Every way this code could destroy data, and what stops it

Each line names the risk, the guard (file:line) and the test that proves it.

1. **A rename writes over another file.** DJGPP's and POSIX's `rename()` remove a file already holding the new name.
   - Guard: `fs_rename` refuses when the new name exists, src/FS.C:197.
   - Test: ops_rename "...but not onto another file with those capitals". The engine's own check is skipped on that path, so only the FS.C guard keeps "other" intact.
2. **A copy replaces a file without asking.**
   - Guard: the exists question, src/OPS.C:244, and its answers at 245-250. With no question callback the answer is Stop (OPS.C:131).
   - Tests: "ANS_SKIP: each is asked about, and kept", "ANS_STOP stops", and the mutation check.
3. **A replace loses the old file when the new one can't take its name.**
   - Guard: the old file is renamed aside first (OPS.C:270). If the new file can't take the name, the old one is put back (OPS.C:284). If even that fails, the message names both DS$TMP files (OPS.C:292).
   - Not testable on the host without a fault hook in rename; see Concerns.
4. **A failed write leaves half a file, or damages the original or the file being replaced.**
   - Guard: data goes only to a fresh DS$TMP.nnn (OPS.C:261 and 263). The temp file is removed on any error, including a size mismatch (OPS.C:217-221). The old file is touched only after the copy is whole.
   - Test: "a write that fails ... no temporary file is left, the file it would replace and the original are as they were", and "...a new file isn't left half written".
5. **A move across drives deletes an original whose copy was skipped or failed, or whose move was stopped.**
   - Guard: the originals are deleted only when `st == GO && res->skipped == 0`, after the whole copy (OPS.C:590).
   - Tests: "with one skipped ... deletes nothing at all" (it fails without the guard), "a move across drives whose copy fails deletes nothing", "stopped half way: the originals all stay".
6. **A move deletes an original whose copy isn't there, or isn't whole.**
   - Guard: each file is checked at the destination for existence, being a file and having the same size before its original is removed (OPS.C:458).
   - Tests: "a move whose copy is gone before the originals are deleted keeps the original" and "...one whose copy is no longer whole". Both fail without the guard.
7. **The original and its "copy" are one file under two names**, such as a drive that is a SUBST or mount of another drive's folder.
   - Guard: the original is renamed to a temporary name first. If the copy's name then vanishes, the two were one file, and it is put back (OPS.C:463-467).
   - Test: "a move onto itself through another drive's name keeps the file" (F: is a link to D:).
8. **A folder is put inside itself**, so a copy recurses into what it writes, or a move loses the tree.
   - Guard: refused before anything is touched (OPS.C:530), and again for each folder copied (OPS.C:314).
   - Test: "a folder can't be copied into a folder inside it ... nothing is created", "...nor moved", "...nor into itself", and the UI test "a folder put down inside itself".
9. **A file replaces a folder, or a folder a file.**
   - Guard: OPS.C:242 and 319-320.
   - Test: "a file doesn't replace a folder, even when replacing is allowed", "...nor a folder a file".
10. **Copying runs out of room part way.** The originals are still safe through 4, but this guard avoids starting.
    - Guard: OPS.C:542, checked before anything is written or asked.
    - Test: "too little room on the drive: refused before anything is written".
11. **A delete follows a link out of the tree.**
    - Guard: `is_dir` is false for a link (OPS.C:105), and a link is removed as a link before anything else (OPS.C:373).
    - Test: "a delete removes a link in the tree as a link: what it leads to is untouched". It covers a link to a folder and a link to a file, and fails with both guards removed.
12. **A delete removes a read-only, hidden or system file without a second question.**
    - Guard: the special question in `delete_item`. Read-only is cleared only after a yes, and is put back if the remove fails.
    - Tests: "a read-only file is asked about; ANS_SKIP keeps it", "...still read-only", and the UI test "a read-only file asks again; Enter alone (Stop) keeps it".
13. **A delete removes a folder holding a file the user chose to keep.**
    - Guard: OPS.C:403. A folder with a skip inside is not removed, and neither are the folders above it. `rmdir` also refuses a folder that isn't empty.
    - Test: "a read-only file skipped in a folder: it stays, with the folders it is in".
14. **A path cut short at DS_PATH names another file**, which is then deleted or written. fs_join truncates.
    - Guard: OPS.C never uses a truncated path. `join` fails instead (OPS.C:91), and every tree is walked once before anything is touched (OPS.C:518). PANEL.C's `entry_path` (PANEL.C:669) does the same for the entries a delete, copy or rename starts from.
    - Test: "a tree with a path too long for DS: refused before anything is deleted", where a read-only decoy (the cut-short name) survives. It fails without the guard.
15. **Enter alone deletes or replaces.**
    - Guard: Cancel is lit in the Delete question (PANEL.C:879), and Stop in the conflict and special questions (PANEL.C:756 and 768).
    - Tests: "...Enter alone is Cancel: nothing is deleted", "...Enter alone takes Stop: nothing is replaced", "a read-only file asks again; Enter alone (Stop) keeps it". The mutation check made each fail.
16. **Esc deletes.** Esc answers -1, which is treated as Cancel or Stop.
    - Tests: "...Esc deletes nothing", and the folder question test followed by Esc.
17. **Stopping cuts a file in half.**
    - Guard: Esc is read only in `progress`, which runs before each file, never during a write (UI.C:472 and OPS.C copy_file).
    - Tests: "stopped between files: the one done is whole, the next isn't started", and the UI Esc test.
18. **A rename of only the capitals reaches another file** on the host, or is refused on DOS.
    - Guard: it goes through a temporary name, and back if the final rename fails (OPS.C:655-667).
    - Test: "a change of capitals only works, by way of a temporary name", and the "other" test in 1.
19. **A paste uses stale carried paths.**
    - Guard: paths that are gone are removed from the list first. If none are left, the message is shown and nothing is done. Sources are also checked at the start of `ops_run`.
    - Tests: "putting down what is gone says ..." and "a source that is gone: -1, naming it".
20. **A move puts things into the folder they came from**, which could turn into a remove.
    - Guard: such a move does nothing.
    - Test: "a move into its own folder does nothing".

## Where this differs from the brief, and why

- **`OpsAsk.progress` returns int** (1 means stop), not void. Without it, Esc between files could not stop the run. The other two callbacks are as given.
- **"Ctrl+V copies and the status row is cleared."** Your dispatch says that after a copy what is carried is kept, so it can be put down again. I followed the dispatch:
  - after a paste the progress line is gone;
  - the right side still says "Carrying 1 to copy";
  - after a move it is cleared.

  The test checks both.
- **Delete question wording.**
  - One folder: "Delete the folder T (3 files and 2 folders inside)?".
  - Several: "Delete 1 file and 1 folder (3 files and 2 folders inside)?".
  - Folders inside are named when there are any; an empty folder says "(empty)"; a zero count ("0 files and") is left out.
- **Replace keeps the old file under a temporary name** until the new one has its name, then removes it. This is safer than "remove the old file, then rename". If the rename fails, the old file is put back. Only if that also fails does the message name both DS$TMP files.
- **A folder already at the destination takes what is put into it.** There is no question for the folder itself; each file inside that is already there is asked about. A file never replaces a folder, nor a folder a file (refused with a plain sentence).
- **A move on one drive is a rename only when nothing has that name at the destination and DOS accepts the rename.** Otherwise it copies, then deletes, under the same rules as across drives (point 5).
- **A move across drives does not ask about a read-only, hidden or system original.** The user asked to move it, and its copy is checked first; its read-only bit is cleared just before it is removed. The copy does not carry R/H/S (as DOS COPY). Only its time is kept.
- **The free-room check counts every byte copied, even into files being replaced.** It errs on the side of refusing.
- **A link to a folder is not followed when copying** (counted as skipped). This is host-only; DOS has no links.
- **`ops_valid_name` also refuses** control characters, a leading or trailing space, a trailing dot, and names over 250 characters. DOS would drop a trailing dot, and the name shown would then differ.
- **Small extras:**
  - Mark all toggles;
  - a "Stopped, as you asked. N done, M not." message after a user stop;
  - "Nothing is being carried ..." on Ctrl+V with nothing carried;
  - "N marked" on the status row;
  - Ctrl+R keeps marks.

## What needs a real DOS run

- Copy, move, delete, rename and new folder on a real FAT drive, with LFN (DOSBox-X) and without. In particular:
  - `plat_stat` through findfirst on an exact name;
  - `_chmod` reading and setting attributes;
  - `statfs` free space on C:, D: and E: of DOSDev, especially a host-folder mount;
  - `_use_lfn` per drive.
- **Whether DJGPP's `rename()` moves a folder to another parent on one drive.** If not, DS falls back to copy and delete, which is safe but slower.
- **Whether DOS renames a read-only file.** A move's original is renamed to a temporary name before it is removed. If DOS refuses, the move reports "It couldn't be removed after it was copied; both are kept."
- **The progress line and Esc during a long copy**, including that typed-ahead keys are discarded.
- **On DOSDev's C: or E:, that a delete lands in the overlay** and `dosdev reset --overlay` brings it back. DS.TXT says so, as the dispatch gave it; I could not check it.

## Concerns

- The replace path where the new file can't take its name (point 3) has no test. The host has no hook to make the second rename fail.
- Aliasing (point 7) is caught for a move's originals. A copy or move of a folder into a folder that is the same folder under another drive letter is not detected as "inside itself": it only compares paths as text. Copying is still safe (temp files and questions). A move would then hit the same-file check of point 7 and keep the files.
- On DOS, every file of a tree is walked once before the work starts: the length check and the room count. Very large trees will take a moment before the progress line appears.

## Fix round 1

I fixed every finding in task-6-findings-1.md, and applied the controller's ruling. For each behaviour I wrote the test first and saw it fail for the right reason before writing the fix.

### Changes, finding by finding

1. **A move that kept its originals ended silently.**
   - `OpsResult` has a new field, `kept`. It counts the things a move copied, or skipped because the name was taken, while their originals stayed where they were. It is set at the end of `ops_run` for any outcome.
   - If a move ends with `kept` above 0, `panel_paste` keeps what is carried and gives one of these messages:
     - nothing moved: "Nothing was moved, because N was skipped. The copies are in DEST, and the originals are where they were.";
     - some moved: "K of N were not moved, because ... Their copies are in DEST, and their originals are where they were.";
     - stopped: "Stopped, as you asked. N copied; no original was removed.";
     - failed: the usual "Stopped at ..." line, followed by "K of the originals are still where they were."
   - DS.TXT now says this, and says that what was picked up stays carried.
   - `ui_progress` now returns after one "Stop here?" question. Before, it went on reading every key already pressed, so a "Go on" could be followed at once by a stop that nobody chose.
2. **Three put-backs ignored a failed rename.**
   - New helper `put_back` in OPS.C. When the rename back fails, `why` now reads "It couldn't be named again; it is now DS$TMP.nnn, in the same folder."
   - It is used in `remove_moved` for both the same-file case and the case where the remove fails.
   - `ops_rename`'s capitals-only path does the same through `ops_why`.
   - New DS_TEST hooks in FS.C:
     - `fs_test_rename_fail_at` / `fs_test_rename_fails`: the Nth `fs_rename` from now fails, and so many after it;
     - `fs_test_remove_fail_at`;
     - `fs_test_rmdir_fail_at`.
   - These hooks test all three put-backs, and the replace path that had no test.

**Ruling (special questions on a move, attributes on a copy):**
- `remove_moved` now asks the `special` question before it removes a read-only, hidden or system original. This covers files, and folders before their contents. A skip keeps that original, keeps the folders above it, and counts as kept.
- A copy now gets its original's read-only, hidden and system bits (`copy_file`, after the copy takes its name).

**Minor:**

3. **Two spellings of one folder.**
   - New `fs_true_name` (FS.C), which calls the new `plat_true_name`:
     - DOS: `_truename_sfn`, which follows SUBST and JOIN and gives short names;
     - host: `realpath`.
   - OPS.C's `inside` and the new `same_place` compare paths as written and also by their true names. They are used in the checks before starting, in `copy_dir` (on the folder being written into, which always exists), and in the "its own folder" check.
   - Because of this, a move into its own folder through another drive letter is now seen as one folder and does nothing.
   - `t_true_name_off` (HOSTPLAT) imitates a drive whose true name DOS can't give. It keeps the last-resort same-file check covered.
4. **Read-only folder bit.**
   - In `remove_moved` and `delete_item`, a folder's read-only bit is now cleared before its contents are removed, not just before `rmdir`. A folder that is kept, or whose `rmdir` fails, gets the bit back.
   - Before, the test passed for the wrong reason: on the host a 0555 folder's files can't be removed at all.
5. **"Delete ?" for an entry already gone.** `panel_delete` now says "NAME isn't there any more.", reads the folder again, and asks nothing.
6. **Part of what was carried is gone.** `panel_paste` says "N of what you picked up isn't (aren't) there any more. The rest is put down now." before it starts.
7. **DS.H comment.** `panel_gen`'s comment is back on its own line; a Task 6 edit had attached it to `panel_carrying`.
8. **Leftover DS$TMP files.** DS.TXT now explains them: from a copy interrupted by a crash or power cut, or one DS couldn't name (DS said so, with the name). They are safe to look at and to delete. src/MANUAL.H is regenerated.
9. **Room in the same-drive fallback.** A same-drive move that has to copy, because the name is taken or the rename failed, now checks free room first.

### Tests added

There are 26 new checks, in two new sections, `test_ops_failing` and `test_work_kept`, plus additions to `test_ops_move` and `test_ops_safety`.

- **The special question on a move's original**
  - ANS_YES removes it;
  - ANS_SKIP keeps it, still read-only, with kept 1;
  - ANS_STOP stops.
- **`kept`**: 2 after a skip, 1 after a stop, 0 when everything moved.
- **Room**: a same-drive move that must copy checks the room first.
- **The replace path**
  - when the new copy can't take its name, the old file is put back;
  - when the old one can't go back either, the message names DS$TMP.000 and DS$TMP.001, which hold the new and old content.
- **A move's original that can't be removed**
  - it is put back under its name;
  - if that rename fails too, the message names DS$TMP.000, which holds the file;
  - the same for the same-file case, with true names off.
- **Capitals-only rename**: a failure goes back to the old name; if it can't, the message names DS$TMP.000.
- **Folder read-only bit**: a moved folder whose `rmdir` fails is read-only again.
- **Attributes**: a copy of a read-only file is read-only.
- **Inside itself**
  - through a link (copy and move): refused, and nothing is made;
  - through `..`: refused;
  - `fs_true_name` agrees for two spellings of one folder.
- **A drive that is another's folder (F: is D:)**: a move into its own folder through that drive does nothing; with true names off, the same-file check keeps the file.
- **UI**
  - a move with a skip: the "Nothing was moved" message, the originals stay, and "Carrying 2 to move";
  - a move stopped half way: "1 copied; no original was removed.", and it is still carried;
  - a paste with one of two gone: "1 of what you picked up isn't there any more.", and the rest is copied;
  - a delete of an entry already gone: "TWO.TXT isn't there any more.", no "Delete ?", and the folder is read again;
  - the manual describes a leftover DS$TMP file.

I also removed each new guard in turn: the folder bit restore, the put_back message, the true-name comparison, the fallback room check, the attribute copy, and keeping what is carried. With each one gone, at least one test failed.

### Commands and results

- `make test DE=/home/user/dosdev-editor`: **506 passed, 0 failed**. SCREEN.C and SYNTAX.C are the same as DE's at 5f6fe6a.
- `make` (DJGPP cross build): no warnings; build/DS.EXE is 689,934 bytes.
- `gcc -fsyntax-only` of DOS.C against test/stubs (io.h now also declares `_truename_sfn`): clean.

### Still needs a real DOS run

- `_truename_sfn` on DOSDev's drives, including a host-folder mount: whether two spellings of a folder give one name.
- A move of a read-only original across drives: the question, then the removal after the bit is cleared.

## Fix round 2

The rule is that what DS says after a move must be exactly true. Every
message now comes from exact counts made by the engine, and from the
state of each thing the user picked up. Each fix had its test written
first and seen to fail.

1. **"The copies are in DEST" was said when the file there was the
   user's own** (the "already there" question was answered Skip).
   - `OpsResult` no longer has `kept`. A move now counts each of the
     things it was given by what became of it. The counts are
     `moved`, `copied` (whole, original kept), `part`, `notcopied`
     (skipped), `unreached`, `here` and `rmpart` (copied whole,
     original only partly removed); they add up to n.
   - The new `ops_run_states` also returns each item's `OS_` state.
     `ops_run` is unchanged for its callers.
   - The new `move_report` (PANEL.C) builds the message from these.
     Each line is written only when its count is above 0, so a copy
     is never mentioned when none was made. The lines are:
     - "Nothing was moved." or "N was/were moved.";
     - "N were copied whole, and are in DEST.";
     - "N were copied only in part, into DEST.";
     - "N were not copied, because you skipped them.";
     - "N were not reached.";
     - "N original was only partly removed; its copy is whole, in DEST.";
     - "These originals are where they were:", followed by their names
       on a line of their own (or "N originals are where they were."
       when there are more than four).
   - What was picked up stays carried unless everything was moved.
2. **"No original was removed" was false after a stop or skip during
   the removal phase.** The fix is at the root: the read-only, hidden
   and system originals of a move are now asked about before anything
   is copied or removed.
   - `ask_originals` runs after the room check, for each item that
     will have to be copied (another drive, or its name taken).
   - A same-drive rename that fails falls back to copying. Its
     originals are asked about then, before that item is touched.
   - The removal phase asks nothing.
   - Skip puts the original on a list. `copy_item` then skips it, so
     no original at all is removed. Stop returns with nothing touched.
   - OpsAsk gained an `original` callback. PANEL.C uses it to ask
     "NAME is read-only. Move it anyway? Skip leaves it where it is.",
     with the buttons Move, Skip, Move all and Stop, and Stop lit.
   - A failure part way through removal is reported with the exact
     counts and the names of the originals that are still where they
     were.
   - DS.TXT (and MANUAL.H) now say only this.
3. **Separate "all" answers.** "Move all" for originals uses
   `original_all`, which is separate from `special_all` (replacing a
   read-only file there).
4. **The stop message counted renamed files as copied.** It now uses
   the per-item counts. On one drive the message reads "1 was moved.
   1 was not reached." and says nothing about copies.
5. **"It is still there" after a replace.** When the replaced file
   can't be removed afterwards, the message now names the temporary
   file it is under: "The file it replaced couldn't be removed; it is
   now DS$TMP.001."

### Tests added and changed

Each test sets up the files, runs the operation, and checks both the
text and the files on disk that it describes.

- **Engine (`test_ops_move`)**
  - A read-only original is asked about before progress is ever called.
  - ANS_YES moves both, and nothing more is asked.
  - ANS_SKIP: that original is not copied and no original is removed,
    counted as copied 1, notcopied 1, moved 0.
  - ANS_STOP: nothing is touched (C:\OPSC stays empty), counted as
    unreached 2.
  - "Move all" does not cover replacing a read-only file there. This
    fails if the two flags are shared.
  - A skip on a name already there: notcopied 1, copied 1, and the
    user's file is untouched.
  - Stopped across drives: copied 1, unreached 1.
  - Stopped on one drive: moved 1, unreached 1.
  - All moved: moved 2 and nothing else.
  - A removal failing on the second original: moved 1, copied 1.
  - A removal failing inside a folder: rmpart 1, copied 2.
- **Engine (`test_ops_failing`)**: a replaced file that can't be
  removed; the message names DS$TMP.001, which holds the old content.
- **UI (`test_work_kept`, rewritten)**
  - A skip on "already there" across drives:
    - the exact lines are shown, and "copies are in" never appears;
    - the user's ONE.TXT at the destination is untouched, both
      originals are in place, and the items are still carried.
  - A stop at the up-front read-only question: "Nothing was moved.",
    "2 were not reached.", no "copied"; on disk nothing is touched and
    no temp file exists.
  - The question's wording: Move.
  - Stopped half way across drives: the exact counts, and on disk.
  - Stopped half way on one drive: "1 was moved.", "1 was not
    reached.", TWO.TXT named, no "copied"; on disk.
  - A removal that fails half way (hook): "Stopped at D:\OPS\A\T\...",
    "Nothing was moved.", "2 were copied whole, and are in C:\OPSC.",
    "1 original was only partly removed; its copy is whole, in
    C:\OPSC.", ONE.TXT and TWO.TXT named; on disk.
- **Removed**: the round 1 tests that checked the old wording.
- **Mutation checks**: removing the up-front question, or sharing the
  "all" flags, makes tests fail.

### Commands and results

- `make test DE=/home/user/dosdev-editor`: **522 passed, 0 failed**.
  SCREEN.C and SYNTAX.C are the same as DE's at 5f6fe6a.
- `make`: no warnings; build/DS.EXE is 704,701 bytes.

## Fix round 3

Following the controller's direction, a move's report is no longer
worked out from the code path it took. When the move ends, by whatever
route, `ops_run_states` checks the disk for each item it was given:

- Does the original still exist?
- Is something there under the item's name in the destination?

It combines that with what DS itself recorded while working:

- whether the item was renamed;
- whether DS wrote anything for it;
- whether DS wrote every one of its files (counted at the start, and
  not since found missing or short);
- whether anything was skipped;
- whether DS removed any part of the original, files or folders;
- whether a file was left under a temporary name.

The item's state (`OS_`) comes only from those facts, as listed in DS.H.
The message says "copied whole" only when DS wrote every file, never
found the copy missing or short, and the copy is there now. A copy that
does not meet that test is named as one that "may not be complete".

### Each item, and what I did

1. **A copy DS found missing or short was reported as "copied whole".**
   - When `remove_moved` finds the copy missing or short, it sets
     `badcopy`. The item then loses its "whole" mark.
   - On its own, such an item is reported as `OS_PART`: "The copy of
     NAME in DEST may not be complete."
   - If DS had already removed some of the original, it is `OS_RMPART`.
     That line no longer claims the copy is whole. It says "what was
     removed is in DEST", which is true because every part is checked at
     the destination before it is removed.
   - A test hook, `ops_test_before_removal`, recreates the reviewer's
     scratch case through the UI.
2. **A replace whose old file couldn't be removed was reported as "not
   reached".**
   - The new copy is now counted before that failure returns. With every
     file of the item placed, it is "copied whole".
   - The message names the old file's DS$TMP name.
3. **An original that turned read-only, hidden or system after the
   questions could be removed without asking.**
   - `remove_moved` now reads the original's attributes again from the
     disk.
   - A read-only, hidden or system original that was not approved before
     the start (it is not on the `ok` list) is kept. Its folders are kept
     too, and its read-only bit is put back.
4. **A rename that turns into a copy wasn't covered by the questions.**
   - Each item records whether its originals were asked about before the
     start (`F_ASKED`).
   - An item that turns into a copy without having been asked is asked
     about then, before it is touched. This covers DOS refusing a rename,
     and a name taken by an earlier item in the same move.
5. **The questions about originals following a link.** `ask_originals`
   already did not go through a link (`is_dir` is false for one). I
   added a test that shows this.
6. **Removed empty folders were not counted.** Folders removed now count
   as removed, so an original that lost only an empty folder is "only
   partly removed", not "where it was".
7. **A put-back failure read as "only partly removed".** `put_back`
   records the temporary path in `res.tmp_name`. A file left under that
   name is `OS_TMP` (if the disk confirms the name), and the message
   says "NAME is now DS$TMP.000, in the same folder."
8. **"1 originals".** It now says "1 original is where it was."
9. **The status row counted things already moved.** After every move,
   what no longer exists at its source is dropped from what is carried.

Also changed:

- A move refused before anything is touched now shows only the reason,
  as a copy does. This covers a folder put inside itself, no folder to
  put things in, and not enough room.
- A new count, `gone` ("N is no longer where it was, and DS can't find a
  copy of it."), covers an original removed by something other than DS.
- DS.TXT now says DS reports what it finds on the disk, which copies may
  not be complete, and that an original which turned read-only, hidden
  or system after the questions is kept.

### Every exit of remove_moved, and why the report is then true

The report is built from the disk afterwards. What remove_moved changes
before each exit is:

- **Original not there at removal ("It isn't there any more.").**
  Nothing is touched.
  - If DS's copy is whole and there, the item is "moved". That is true:
    the original is gone and the copy is there.
  - Otherwise it is "gone": no longer where it was, and no copy found.
- **Read-only, hidden or system, but not approved.** Kept, and returns
  GO. Nothing of it is removed, so the original is untouched. With its
  copy whole and there, it is "copied whole ... original where it was".
- **Folder can't be read.** Fails, and nothing more is removed.
  - If DS removed nothing of it: "where it was".
  - Otherwise: "only partly removed; what was removed is in DEST". That
    is true because each part removed was first checked at the
    destination.
- **Folder emptied and removed.** GO, the item is "moved": the original
  is gone and its whole copy is there.
- **A failure, or something held, inside a folder.** The folder stays and
  its read-only bit is put back. It is "partly removed" or "where it
  was", from the removal count.
- **A link to a folder.** It can't reach here: the copy skipped it, and a
  skip means no removal phase.
- **Copy missing or short ("Its copy isn't there ...").** `badcopy` is set
  and the original is kept. The item is then "may not be complete"
  (`OS_PART`), or "partly removed" if DS had removed some of it, and
  never "copied whole".
- **The rename of the original aside fails.** Nothing changes, so the
  original is "where it was".
- **Same file under two names.** `put_back` runs.
  - If the put-back works, the original is "where it was".
  - If it fails, `tmp_name` is set and the disk confirms that name, so
    the item is "now DS$TMP.nnn". Inside a folder, the folder is "partly
    removed" and the "Stopped at" line names the file and its temporary
    name.
- **The remove itself fails.** The same as the previous case, through
  `put_back`.
- **The file is removed.** `removed` is counted, and the item is "moved"
  once the whole item is gone.

### Every return, goto and break in ops_run_states, and why the report is then true

1. `n <= 0`: nothing is done or said.
2. A source is missing at the start. A move gives "Stopped at X: It isn't
   there any more.", and that item is "gone". Nothing is touched; the
   others are "not reached", with their originals "where they were".
3. A tree can't be read, or holds a path too long. Nothing is touched:
   "Stopped at X: ...", "Nothing was moved.", "N were not reached.", and
   the originals are named.
4. The destination is missing, a folder would go inside itself, or there
   isn't enough room. These are refusals with nothing touched, so only
   the reason is shown.
5. A Stop (or a failure) at the questions about originals. Nothing is
   touched: "Stopped, as you asked.", "Nothing was moved.", "N were not
   reached." (this test checks C:\OPSC is still empty).
6. In the loop:
   - A path too long; a Stop at progress before a rename; a Stop at a
     later question about originals; not enough room for a same-drive
     copy. Each breaks before that item is touched. Earlier items keep
     what the disk shows: renamed ones are "moved", copied ones are
     "copied whole" (or "may not be complete"). This item and later ones
     are "not reached".
   - A copy_item failure or stop part way through an item. That item is
     "may not be complete" if DS wrote anything, "copied whole" if every
     file was placed (as in item 2), "not copied, because you skipped
     it" if it skipped, or "not reached". The removal phase does not
     run, so no original is touched.
7. The removal phase (only after everything was copied with nothing
   skipped) stops at the first failure. The state of each item comes
   from the disk and its marks, as described in the previous list.
   Items not reached in this phase keep their whole copies and untouched
   originals ("copied whole", "where they were").
8. The `done:` classification checks every item against the disk
   (original there? something there under its name?) and against its
   marks (renamed, written, whole, skipped, removed in part, left under a
   temporary name). It is the only source of the counts and the names
   in the message.

### Tests added

- **Engine**
  - A copy found gone at removal: `OS_PART`, copied 1 and part 1, the
    original present, no copy at the destination.
  - A replace in a move whose old file couldn't be removed: `OS_COPIED`.
    The new copy is at the destination, the old one is DS$TMP.001, and
    the original is present.
  - An original turned read-only after the questions: kept (`OS_COPIED`);
    the other one was moved; nothing was asked.
  - Two items with the same name from different folders, on one drive:
    the second asks about its read-only original before it is touched.
    Skip leaves it, and the first is moved.
  - The questions do not go through a link: nothing is asked about the
    read-only file it leads to.
  - A folder whose only loss before a failure was an empty folder:
    `OS_RMPART`.
  - An original left under a temporary name: `OS_TMP`, with `tmp_name`
    set, and the file holds its content.
- **UI** (each checks the text and the files on disk)
  - A replace whose old file couldn't be removed, in a move: "copied
    whole", DS$TMP.001 named, never "not reached".
  - A copy DS found gone: "The copy of ONE.TXT in C:\OPSC may not be
    complete.", and never "2 were copied whole".
  - "ONE.TXT is now DS$TMP.000, in the same folder.", without "partly
    removed".
  - "1 original is where it was." (a name too long to list) and "6
    originals are where they were."
  - After a move that moved one of two, one is carried.
  - A move refused before it starts gives only the reason.
- **Updated**: the round-2 test of a removal failing half way now
  expects "what was removed is in C:\OPSC."

### Commands and results

- `make test DE=/home/user/dosdev-editor`: **538 passed, 0 failed**.
  SCREEN.C and SYNTAX.C are the same as DE's at 5f6fe6a.
- `make`: no warnings; build/DS.EXE is 712,537 bytes.
