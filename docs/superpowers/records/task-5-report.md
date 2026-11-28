# Task 5 report: menus, the mouse and the manual

Status: DONE_WITH_CONCERNS. The concerns are things only a real DOS run can settle, plus two small choices the brief left open (see the end).

Commit: e6271e2 (on af862d1).

## What I built

- `src/DS.H`
  - The `C_` enum: `C_NONE` first, then the brief's list. `C_DRIVE` is last; `C_DRIVE + 0` is A:, `C_DRIVE + 2` is C:.
  - `do_command`, `ui_menu_key`, `ui_key_at`, `ui_input`, `ui_manual`, `panel_up`, `panel_drive`, `panel_visit`, `panel_mouse`, `open_run`, `open_shell`, `in_dosdev`, `mouse_press`.
  - `Mouse` gains `wheel`. New events `M_WHEEL` and `M_DOUBLE`, `M_PRESSED(ev)`, and `PR_SHELL`.
- `src/MAIN.C`
  - `do_command` has one case for each command. The Task 6 commands (NEWDIR, RENAME, DELETE, MARK, MARKALL, COPY, CUT, PASTE, DROP) and the Task 7 ones (LINES50, ICONS, HIDDEN) are empty cases under labelled comments.
  - A `shortcuts` table holds the keys shown in the menus: Enter, F4, F9, F7, F6, F8 (and Del), Alt+X, Space, Ctrl+C/X/V, Ctrl+R and F1. It is checked after the columns have had the key.
  - Key row: `F1 Help|Enter Open|F2 Drives|F4 Edit|[F9 Build]|F10 Menu|Alt+X Exit`. A press on an item acts as its key.
  - `mouse_press` turns a second press on the same cell within 400 ms (`plat_ms`) into `M_DOUBLE`. A third press is a single one again. Both platforms call it, so this rule exists in one place only.
  - `in_dosdev()` is true when DOSDEV_THEME or DOSDEV_PALETTE is set and not empty.
  - Under `DS_TEST` there is a test hook, `t_command_hook`.
- `src/UI.C`, menus: forked from DE's `menu_run`, `menu_at`, `menu_for_key` and `build`, with DS's tables.
  - F10 lights the bar alone (`bar_run`), with File lit. Left and Right move along it. Enter, Down, Up or a menu's letter opens the lit menu, and Esc or F10 leaves.
  - Alt+F, Alt+E, Alt+G, Alt+V and Alt+H open their menu at once. A press on a menu's name in the bar opens it. Press on an item and let go to choose it, as in DE.
  - The Go menu adds the drives when it opens, each with F2 beside it. A drive letter is underlined unless it is U, G or Y, which Go's own items use. "Your projects" appears only `in_dosdev()`.
- `src/UI.C`, the rest:
  - `ui_input` is DE's `input_box`, but answers 0 or -1 like `ui_message`.
  - The manual viewer `ui_manual(topic)` is DE's `help_manual`. The contents page is titled with the manual's first line. It can open at a named topic, and the wheel scrolls it.
  - `ui_list` (the F2 drives list) and `box_run` now take presses, and treat a double press as a press.
- `src/PANEL.C`
  - `pick_drive` follows the ruling: "D:  Your projects" only `in_dosdev()`, otherwise plain "D:".
  - `panel_drive` contains what `pick_drive` used to do after the list.
  - `panel_visit` takes a typed path. A name alone, `..` and `.`, a path starting with `\`, a small drive letter, `/` and spaces around the path are all fine. A folder it can't read gives the existing "can't be read" message.
  - `panel_mouse`, in the middle column:
    - a press selects; a double press returns 2, so MAIN.C opens the entry as Enter does;
    - the wheel scrolls 3 rows and keeps the selection in view;
    - the scroll bar's arrows move a page (PgUp/PgDn), and a press or drag on the track jumps to that place in proportion.
  - In the left column, a single press goes up to that folder with the pressed entry selected. At a root, it goes to the pressed drive. The right column ignores the mouse.
- `src/OPEN.C`
  - `open_run` (File > Run) runs a program or batch file with the pause and asks no question. On any other file it says `X isn't a program or a batch file, so it can't be run.`
  - `open_shell` runs COMSPEC, or COMMAND.COM if COMSPEC isn't set, in the shown folder with `PR_SHELL`.
- `src/DOS.C`
  - Wheel: after the mouse reset, it calls INT 33h AX=0011h. It uses the wheel only if AX=574Dh and CX bit 0 is set. Steps then come from BH of function 3, added to a counter and handed out one step per event.
  - Presses go through `mouse_press`.
  - With `PR_SHELL`, `plat_run` writes `\r\nType EXIT to come back to DS.\r\n` after leaving DS's screen.
  - The mouse pointer is still the driver's own.
- `DS.TXT` (new) is the manual, for someone new to DOS tools. Its topics: Starting DS, The screen, Moving around, What Enter does, Building a project, The menus, The mouse, The keys.
  - It describes the menu items that work now. One sentence says some items in File, Edit and View are not finished and do nothing yet; the Task 6/7 items themselves are not described.
  - The keys table lists only keys that work now.
- `src/MANUAL.H` (new, committed) is made from DS.TXT by DE's Makefile rule, the same awk with the name changed. `make test` brings it up to date too.
- `test/run.sh` passes DS.TXT's path to the tests. README.md and SHARED.md are updated.

## Tests

`make test DE=/home/user/dosdev-editor`: **357 passed, 0 failed** (233 before). SCREEN.C and SYNTAX.C are still the same as DE's. The cross build (`make`, DJGPP gcc) builds DS.EXE with no warnings. The host build has no warnings either.

Before implementing, I ran the new tests against do-nothing stand-ins. They failed where they should: no menus opened, and D: was still named "Your projects" outside DOSDev.

The new tests:
- **test_menus**
  - Alt+V shows the four View items and Ctrl+R. File shows Alt+X, Enter, F9, F7, F6 and F8 at the right of their items.
  - F10 lights File and opens no menu.
  - F10, Right, Right, Enter, Enter is Go > Up, and DS goes up.
  - F10, Enter, Up, Enter is File > Exit: DS ends, and DOS is left in the shown folder.
  - Right in an open menu opens the next one.
  - Go lists Up, the drives and Go to a folder by name, and Your projects only with DOSDEV_THEME set.
  - Help and the system menu have their items.
  - A Task 6/7 item does nothing and shows nothing.
- **test_commands** is a table of 43 key paths (menu letters, arrows, F10 paths and the shortcut keys) mapped to the expected `C_` values, checked through the hook. Alt+G y gives C_PROJECTS in DOSDev and has no item outside it.
- **test_command_work**
  - Go > C: and Your projects go to their drives.
  - Go to a folder by name:
    - typing D:\PROJ goes there;
    - the box shows the current folder, which typing replaces;
    - D:\NOPE gives a message and DS stays;
    - LIBS, `..`, `\TEXTS` and ` d:/TEXTS/ ` all work;
    - Esc goes nowhere.
  - About DS names DS, its version and its licence.
  - DOS prompt runs COMMAND.COM, or COMSPEC when set, with PR_SHELL, in the shown folder.
  - File > Run on a batch file, a program and a C file each does what it should.
  - Open, Edit, Build project and Exit work from the menus.
  - Ctrl+R picks up a new file and keeps the selection.
- **test_input**: the first character replaces what was shown; after a key that moves, typing edits; Esc returns -1; the length limit holds; the layout and the cursor are right.
- **test_double** checks `mouse_press`: a double press, the third press being single again, the 400 ms limit, and another cell.
- **test_mouse**
  - A press on GFX.C's row selects it.
  - A double press on a folder goes in; two presses far apart only select it; a double press on MAIN.C runs `DE MAIN.C`.
  - A press below the entries does nothing.
  - The wheel down scrolls BIG by 3, then back up; it stops at the top and works only over the middle column.
  - On the scroll bar: the down arrow is PgDn, the up arrow PgUp; the track's ends and a drag jump in proportion.
  - In the left column a press goes up with the entry selected, and at a root goes to the pressed drive. The right column does nothing.
  - The bar's Go, with a press and release on Up, goes up.
  - The key row's F1 opens the manual, and its Alt+X ends DS.
  - A press on E: in the F2 list goes there.
- **test_manual**
  - src/MANUAL.H matches DS.TXT line for line.
  - DS.TXT is ASCII, at most 78 columns.
  - F1 shows the manual's first line, and Esc returns to the columns.
  - Enter opens the first topic.
  - Help > The keys opens "The keys".
  - The keys table has a line for every key the key row shows (F1, Enter, F2, F4, F9, F10, Alt+X).
- **Updated test_drives**: plain "D:" outside DOSDev; "D:  Your projects" with DOSDEV_THEME set, and with DOSDEV_PALETTE set. `main()` unsets both variables first.

## Where this differs from the brief, or from earlier tasks

- The key row's "Alt-X Exit" is now "Alt+X Exit", so the key row, the menus (Alt+X, which the dispatch gave exactly) and DS.TXT all write keys the same way. The Task 1 test changed with it. I also added "F10 Menu" to the key row, so a new user can see how to reach the menus; it fits on 80 columns with F9 shown.
- F10 lights File, not the system menu, so the controller's path to Exit is F10, Enter, Up, Enter. The system menu is one Left away.
- "F10 then Right and Enter reach Go > Up": from File that takes Right twice, then Enter to open Go and Enter to take Up. The test does exactly that.
- The scroll bar's arrows move a page, and the track jumps or drags in proportion. That is my reading of "pages or jumps".
- Drive items in Go show F2 as their key, from "drives F2" in the dispatch.
- The left column acts on a single press only. A double press there is ignored, so that a habitual double click does not go up twice.
- DS.TXT has one sentence saying some File, Edit and View items do nothing yet. It is true now; Tasks 6 and 7 should remove it when they describe their items. If you want it gone, delete the paragraph before "The mouse".
- `ui_input` returns 0 or -1, like DS's other dialogs, where DE's returns 1 or 0.

## What needs a real DOS run

- File > Exit through F10, Enter, Up, Enter: the prompt is in the shown folder and drive.
- Coming back from DE (Enter on a .C): the screen and colours are right, with no pause.
- The DOS prompt (≡ > DOS prompt): "Type EXIT to come back to DS." appears above the prompt, the prompt is in the shown folder, and after EXIT DS is drawn again.
- The mouse under DOSBox-X's driver: a press selects, a double click within 400 ms opens, the bar and key row are clickable, and the pointer stays visible.
- CuteMouse's wheel: function 11h's answer, and the sign of BH (positive is down, as I read the docs). DOSBox-X's built-in mouse driver probably reports no wheel; in that case the wheel simply does nothing, which is the intended fallback.
- Still open from Task 4: whether DJGPP's `system()` accepts a quoted program name, and what it returns for a missing command.

## Concerns

- I checked the wheel code only against the stubs (type-check) and from my memory of CuteMouse's documentation. The function number, the 574Dh signature, CX bit 0 and BH as a signed count should be checked with a real CuteMouse.
- Mouse cells are worked out as x/8 and y/8, as in DE. In 50-line mode (Task 7) some drivers scale y differently, so Task 7 should check this.
- An Alt chord while a menu is open is ignored unless it names a menu. Alt+X does not leave DS from inside an open menu (DE behaves the same way).
