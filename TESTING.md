# Testing DS 0.2.1 by hand

These are the checks to do on a real desktop, with a real screen and a
mouse, in DOSDev. The automatic tests can't judge how DS looks or how the
mouse feels, so these steps ask you to.

Each step says what to do, then what you should see. When what you see is
different, write down the step's number and what happened, and go on.

How keys are written here:

- **Alt+X** means: hold down Alt, press X, let go of both. Ctrl+C is the
  same with Ctrl.
- **Enter**, **Esc**, **Space**, **Backspace**, **Del**, **F1** to **F10**,
  **PgUp**, **PgDn**, **Home**, **End** and the arrow keys (**Up**,
  **Down**, **Left**, **Right**) and **Tab** are the keys with those
  names.
- Type a name means type its letters, then press Enter.

You need the file `ds-0.2.1.ddev`. Save it somewhere you can find it, such
as your Downloads folder.

Keep a note open beside DOSDev as you go. Write down anything that felt
awkward, anything you had to look up in the manual, and anything that
looks wrong.

## What is new in 0.2

If you have tested DS 0.1 before, these steps check what 0.2 adds: the
preview on the right can be scrolled. Do part A (add the package) and
step 4 (start DS) first, then these. When you write one down, call it
"0.2 step 3", and so on, so it isn't taken for a step further down.

1. Go into one of your projects and select a source file longer than the
   right column, such as its biggest `.C` file. Press **Tab**.
   You should see the right column's frame turn to double lines, in
   another colour, and the middle one's to single lines. The selected
   entry in the middle keeps its small arrow but loses its bright bar.
   The bottom row shows **Tab List** instead of **Tab Preview**. Is it
   plain at a glance which column the keys go to?
2. Press **Down** a few times, then **PgDn**, **End**, **PgUp** and
   **Home**.
   You should see the preview scroll, not the list: the lit entry stays.
   At **End**, the file's last line is on the last row. Comments that
   start above the top row are still in the comment colour. Press
   **Tab** (or **Left**, or **Esc**) to go back to the list.
3. Make a text file bigger than 64 KB: open the first menu (the mark at
   the left end of the bar), choose **DOS prompt**, type
   `DIR /S C:\ > D:\BIG.TXT`, then `EXIT`.
   In `D:\`, select `BIG.TXT` and check on the status line that it is
   more than 65,536 bytes (if not, do it again with `>>` in place of
   `>`). Press **Tab**, then **End**.
   You should see, on the last rows, "(the first 64 KB; F4 opens it all
   in DE)". Press **Tab**, then **F8** to delete `BIG.TXT`.
4. Select a folder with more entries than fit, such as `E:\BIN`, or your
   biggest project. Press **Tab**, then **PgDn** and **End**.
   You should see its list of entries scroll, with "and ... more" on the
   last row until the end. For a project, its Name and the other facts
   at the top scroll away with the list.
5. Select the long source file of step 1 again. Turn the mouse wheel
   over the right column, then over the middle column, then over the
   left column.
   You should see the preview scroll three lines a step, then the list
   scroll, then nothing at all.
6. Click inside the right column, then press **Down**.
   You should see the right column's frame turn double and the preview
   scroll a line. Click on the arrows at the ends of its scroll bar, and on its
   track: it moves a screen, or to that part of the file. Click on an
   entry in the middle column: the list has the focus again.
7. Select a program (`.EXE`) and press **Tab**.
   You should see nothing change: a program's facts don't scroll, and
   the bottom row has no **Tab**.
8. Press **Alt+F** to open the File menu. Double-click **F1 Help** on the
   bottom row.
   You should see the menu close, and nothing else: the manual does not
   open. A single click on **F1 Help** then opens it; press **Esc**.
9. (New in 0.2.1.) Select a `.CPP` file. If you have none, make two:
   open the first menu, choose **DOS prompt**, type
   `ECHO class Shape { };> D:\SHAPE.CPP`, then
   `ECHO class Shape { };> D:\SHAPE.C`, then `EXIT`. In `D:\`, select
   `SHAPE.CPP`, then `SHAPE.C`.
   You should see C++ colours in the preview of the `.CPP` file, as DE
   shows them: `class` in the keyword colour. In the `.C` file, `class`
   is plain text. Delete the two files with **F8** if you made them.

## A. Add the package

1. Start DOSDev. In its menu, open **Modules**, then choose **Add a
   package**. Pick `ds-0.2.1.ddev` where you saved it.
   You should see a message: "Added DS, the DOSDev Shell."
2. In **Modules**, look under **DOS tools**.
   You should see **DS, the DOSDev Shell**, marked "added", with version
   0.2.1.

## B. Start DS

3. Open **DOS Toolkit**, then **All in one**, and start the **Workbench**
   (select it and press Enter).
   You should see a DOS window with a prompt ending in `D:\>`.
4. Type `DS`.
   You should see DS fill the window: a menu bar at the top, three
   columns, a status line and a row of keys at the bottom. The middle
   column is `D:\`, with your projects in it. The left column lists the
   drives, because `D:\` is the top of a drive.
5. Press **Down** a few times, then **Up**, **PgDn**, **PgUp**, **End**
   and **Home**.
   You should see the lit line move. The right column shows what the lit
   entry holds.
6. On one of your projects, press **Enter** (or **Right**).
   You should see DS go into it. The left column now shows `D:\`, with
   the project lit. The right column shows what is selected.
7. Press **Backspace** (or **Left**).
   You should see DS go back up to `D:\`, with the project you were in
   lit.
8. Type the first two letters of a project's name, quickly.
   You should see the lit line jump to it, and "Find:" with your letters
   on the status line.
9. In `D:\`, select one of your projects (the folder itself, without
   going into it).
   You should see, on the right, what its `project.ini` says: its Name,
   Output and Template. Then go into it and select a `.C` file: on the right,
   you should see the first lines of the source in colour.
10. Press **F2**.
    You should see a short list of the drives. Press **Esc** to close it.
11. Press **F1**.
    You should see the manual, with its list of topics. Press **Enter**
    on a topic, **Left** and **Right** to go to the one before or after,
    and **Esc** to go back, then **Esc** again to close it.

## C. The menus

12. Press **F10**.
    You should see the menu bar lit. Press **Right** a few times, then
    **Enter** or **Down** to open a menu. **Esc** closes it.
13. Press **Alt+F**, **Alt+E**, **Alt+G**, **Alt+V** and **Alt+H**, one at
    a time, pressing **Esc** after each.
    You should see the File, Edit, Go, View and Help menus open. Each
    item shows its key at the right.
14. Open the first menu, the mark at the left end of the bar: press
    **F10**, then **Left**, then **Enter**. Choose **About DS**.
    You should see DS's version, 0.2.1, and its licence. Press **Enter**.

## D. How it looks in each theme

DS takes DOSDev's colours when it starts. To see each theme you leave
DS, change the theme in DOSDev, and start DS again.

15. In DS, press **Alt+X**. At the prompt, type `EXIT` to close the
    Workbench.
16. In DOSDev's menu, open **Settings**, then **Appearance**, and choose
    the theme **Borland blue**. Start the Workbench again (step 3) and
    type `DS`.
    You should see DS in blue, with every name easy to read.
17. Do step 15 and step 16 again for **Midnight**, **Paper** and
    **Solar**.
    In each, check: can you read every name, the status line, the key
    row, a menu (**Alt+F**) and a question (**F8** on any file, then
    **Esc**, which deletes nothing)? Is the lit line easy to find? In the
    question, is it clear which button is lit?
    Take a screenshot of any theme where something is hard to read.
18. Set the theme back to the one you like.

## E. Icons, and 25 and 50 lines

19. Look at the icons in front of the names: folders, projects, source
    files, text files, programs, batch files, other files, and the
    drives in the left column at `D:\`.
    You should see a small picture in front of each name, in the name's
    colour. Write down any icon that is hard to make out, or that looks
    broken (a gap in the middle, half of it missing).
20. Press **Alt+V**, then choose **50 lines**.
    You should see the screen change to 50 smaller lines, with more
    entries in each column. The icons should still look whole.
21. Press **Alt+V** and choose **Icons**.
    You should see the icons go, with a small arrow in front of folders
    and projects, and nothing in front of files. Choose **Icons** again
    to bring them back.
22. Press **Alt+X** to leave DS, then type `DS` again.
    You should see DS start with 50 lines again: it keeps the setting.
    After leaving, the DOS prompt should look normal, with its usual
    characters (no icon pieces in the text).
23. Choose **Alt+V**, **50 lines** again to go back to 25 lines.

## F. The mouse

If the mouse does nothing in DS, click once inside the DOSBox-X window
and try again. Write down what you had to do.

24. Click on an entry in the middle column.
    You should see it lit. Double-click a folder: DS goes into it.
25. Turn the mouse wheel over the middle column.
    You should see the list scroll, three lines a step. If your wheel
    does nothing, write that down.
26. Go into a project, so that the left column shows `D:\`. Click on an
    entry in the left column.
    You should see DS go up one folder: the middle column is now `D:\`,
    with the entry you clicked lit in it. DS does not go into the entry
    you clicked.
27. Click on **View** in the menu bar. Press the mouse button on **Read
    the folder again** and let go.
    You should see the menu open, then close when you let go, and the
    folder read again.
28. Click on a key on the bottom row, such as **F1**.
    You should see the manual open. Press **Esc**.
29. Turn on 50 lines (**Alt+V**, **50 lines**). Click on entries near the
    top, the middle and the bottom of the middle column, and on a menu.
    You should see the entry exactly under the pointer lit each time,
    not the one above or below. Turn 50 lines off again.

## G. Be careful: file work, on copies only

Everything in this part is done in a new folder, on copies. **D:** is
your real projects folder: a delete there is real, and nothing brings
the file back. Never try these steps on a project you want to keep.

30. Go to `D:\` (press **Backspace** until the middle column is `D:\`).
    Press **F7** and type `DSTEST`.
    You should see a new folder, `DSTEST`, lit.
31. Select one of your C projects (not `DSTEST`) and press **Ctrl+C**.
    Use one made in DOSDev with the template "C, 32-bit (DJGPP)", or any
    C, graphics, PDCurses or SDL3 template: these have a `BUILD.BAT`, which
    step 35 needs. If you have none, make one first with New project in
    DOSDev.
    You should see "Carrying 1 to copy" on the right of the status line.
    Nothing has happened to the project.
32. Select `DSTEST`, press **Enter** to go into it, and press **Ctrl+V**.
    You should see the copy appear in `DSTEST`, with the project's name.
    The original in `D:\` is as it was.
33. Press **Alt+E** and choose **Drop what is being carried**.
    You should see "Carrying" go from the status line.
34. In `DSTEST`, select the copy and press **F6**. Type `COPY1`.
    You should see the copy renamed to `COPY1`.
35. Go into `COPY1` and press **F9**.
    You should see the DOS screen, with the build's output, then "Press a
    key to go back to DS." DS runs the project's `BUILD.BAT`. Press a key:
    you are back in DS, and the folder shows what the build made,
    `MAIN.EXE`.
36. Select the program the build made and press **Enter**.
    You should see it run, then "Press a key to go back to DS." Press a
    key.
    Note: Ctrl+Break does not stop a program that DS started. If you try
    it, write down what happened.
37. Turn on 50 lines (**Alt+V**, **50 lines**) and run the program again
    (**Enter**).
    You should see the program on DOS's usual 25 lines, then, after a
    key, DS back at 50 lines, looking as it did. Turn 50 lines off again.
38. Select the source (`MAIN.C`, or the project's main file) and press
    **Enter**.
    You should see it open in DE, the DOSDev Editor. Press **Alt+X** in
    DE to leave it (if DE asks to save, choose not to).
    You should see DS again, where you were.
39. Still in `COPY1`, select a source or text file (`MAIN.C` will do)
    and press **F6**. Type `My notes.txt`.
    You should see it renamed to `My notes.txt`. If DS says a name is up
    to 8 characters on this drive, write that down and go on to step 40.
    Press **F4**.
    You should see `My notes.txt` open in DE. Press **Alt+X** in DE to
    leave it.
    You should see DS again, with `My notes.txt` lit.
40. In `COPY1`, select a file and press **Ctrl+X**. Go into another
    folder inside `COPY1` (or make one with **F7**), and press **Ctrl+V**.
    You should see the file moved: it is in the new folder, and gone from
    where it was.
41. Press **Backspace** to go up to `COPY1`. Select the folder you put the
    file in and press **Ctrl+X**. Press **Backspace** to go up to
    `DSTEST`, and press **Ctrl+V**.
    You should see the folder in `DSTEST`, and no longer in `COPY1`. Go
    into it: the file you moved in step 40 should be there, with the same
    size as before. Press **Backspace** to go back up to `DSTEST`.
42. Select `COPY1` and press **F8**.
    You should see the question "Delete the folder COPY1 (... inside)?",
    with **Cancel** lit. Press **Enter**.
    You should see nothing deleted: `COPY1` is still there.
43. Select `COPY1` again, press **F8**, and this time press **D** (for
    Delete).
    You should see `COPY1` gone.
44. Press **Backspace** to go to `D:\`. Check that the project you copied
    in step 31 is still there and whole.

## H. Leave DS

45. Go into `DSTEST` and press **Alt+X**.
    You should see the DOS prompt in that folder: `D:\DSTEST>`.
46. Type `DS`, go to `D:\`, select `DSTEST` and press **F8**, then **D**,
    to delete the test folder. Press **Alt+X**, and type `EXIT` to close
    the Workbench.

## I. Set the package aside and add it again

47. In DOSDev, open **Modules**, then **DOS tools**, and select **DS, the
    DOSDev Shell**. Press **Del** and choose **Remove**.
    You should see DS gone from the list.
48. Start the Workbench and type `DS`.
    You should see DOS say it doesn't know the command. Type `EXIT`.
49. Add the package again, as in step 1, and start DS in the Workbench
    (steps 3 and 4).
    You should see DS start as before.

## What to send back

- The step numbers where you saw something different, and what you saw.
- What felt awkward or slow, and anything you expected DS to do that it
  didn't.
- Anything you needed the manual (F1) for, and whether it answered you.
- A screenshot of anything that looks wrong: a theme that is hard to
  read, an icon that looks broken, a line out of place.
