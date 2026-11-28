# Task 6 review, round 1: fix all of these (test first for each behaviour)

IMPORTANT
1. A move with a skip (or a user stop) ends silently. OPS.C ~590-599, PANEL.C ~832-835 and report() ~780-797. When a move copied but kept the originals (something was skipped, or it was stopped), ops_run must say so (a flag in OpsResult, e.g. `int kept;` = originals were not removed). panel_paste must then keep what is carried and tell the user plainly, e.g. "Nothing was moved, because 1 was skipped. The copies are in D:\X, and the originals are where they were." For a stop: say how many were copied and that no original was removed. Fix DS.TXT so it is true. Add UI tests for both.
2. Three put-back renames ignore failure: OPS.C ~466 and ~472 (remove_moved) and ~664 (ops_rename, capitals-only). If the rename back fails, the user's file is left as DS$TMP.nnn and the message does not name it. Check the result and put the temporary name in `why`, as copy_file does at ~290-293. Add a DS_TEST hook that makes the Nth fs_rename fail, and use it to test these three paths and the untested replace path at ~290-293.

RULING (controller): a move deletes the originals, so the "special" question applies to them exactly as for a delete: before a move removes a read-only, hidden or system original it asks (ANS_YES / ANS_SKIP / ANS_STOP / ANS_ALL), and a skip there keeps that original and counts as kept. A copy carries the source's read-only, hidden and system attributes over to the new file. Test both.

MINOR (fix these too)
3. OPS.C ~78-87 inside(): compares paths as text, so a destination typed through a short alias (D:\MYPROJ~1\SUB for "D:\My Projects") passes and copy_dir recurses into its own output. Canonicalise both sides before comparing (a platform call, e.g. plat_true_name using DJGPP's _truename on DOS and realpath on the host), and add a host test using a symbolic link or "." / ".." forms that reach the same folder.
4. remove_moved ~452-454: if rmdir fails after the read-only bit was cleared, put the bit back.
5. PANEL.C ~841-857: when fs_stat fails for a chosen entry the question can read "Delete ?". Say instead that it is no longer there, and re-read.
6. panel_paste ~818-823: when some carried paths are gone and others remain, say how many were no longer there.
7. DS.H ~333/346: panel_gen's comment is attached to the wrong declaration.
8. DS.TXT: say what a leftover DS$TMP.nnn file is (a copy that was interrupted, by a crash or power cut) and that it is safe to look at and delete; regenerate src/MANUAL.H.
9. The free-room check is skipped for a same-drive move that falls back to copy and delete: check room in that fallback too.
