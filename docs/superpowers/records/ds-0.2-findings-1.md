# DS 0.2 review, round 1: fix all (test first)

IMPORTANT
1. Keys typed ahead are lost, and the focus outlives its selection (src/PANEL.C ~519-528, check_focus ~62). The focus is only checked against the selection in panel_draw, and nothing is drawn while keys are waiting, so after a key that changes the selection while the preview has the focus (Enter into a folder, F2, Edit > Mark, a press in the left column) the keys already waiting still go to preview_key and are swallowed. Reproduction: batch keys `ma<Tab><Enter><Down>` end with mid.cur == 0 and panel_focus == 1; one at a time they give E01.TXT and focus 0. Fix: one place that drops the focus whenever mid's selection or folder is no longer the one the focus was taken on, checked at the top of panel_key's focus block and in panel_mouse (not only at draw time). Add the batch test.
2. The focused column is not unmistakable: A_ACTIVE (A_TYPE) is light cyan against white on thin single-line frames, the same to the eye in Borland blue and close in Paper, and the list's bright selection bar stays lit while the preview has the keys. Fix: (a) draw the focused column's frame with double lines (border(..., dbl = 1); the double-line characters are not icon codes); keep the colour as a second cue; (b) while the preview has the focus, draw the file list's current row without the bright A_SELECT bar: its marker only, or a dimmer role (the inactive-panel cue, which also works in monochrome); (c) by default the file list is the focused column, so it has the double frame when the preview does not. Update the tests (list_active / preview_active, test/DSTEST.C ~1900) and the wording "has a colour of its own" in DS.TXT ("The screen", "Scrolling the preview"), CHANGELOG and TESTING.md to say a double frame.

MINOR (do these too)
3. Tests for the two clamps that have none (src/PREVIEW.C ~432 and ~509): scroll a long file to End, shorten the file, Ctrl+R, the last line is on the last row; and 50 lines -> 25 -> 50 at the end.
4. A test for a double press in the preview: nothing runs, the selection is unchanged.
5. give_focus (src/PANEL.C ~53) must clear the find text.
6. The key row: put Tab where it is not the first item dropped on 80 columns (before F10 Menu), or use a shorter label.
7. Rebuild the package from the final source commit and refresh dist/ (ds-0.2.ddev, DS.ZIP, SHA256SUMS, ABOUT.md with the commit).
Do NOT edit TOUR.md: another agent updates it after you.
