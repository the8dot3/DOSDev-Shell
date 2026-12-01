# Testing DS 0.4.2 by hand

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

You need the file `ds-0.4.2.ddev`. Save it somewhere you can find it, such
as your Downloads folder.

Keep a note open beside DOSDev as you go. Write down anything that felt
awkward, anything you had to look up in the manual, and anything that
looks wrong.

## What is new in 0.4.2

Do part A (add the package) first. Call these "0.4.2 step 1", and so on.

1. Start DS in a project. On your computer (outside DOSDev), copy a file
   into the project's folder. In DS press **Ctrl+R**.
   You should see the new file in the list.
2. Select a `.C` file and press **F3**.
   You should see its text in DX (the key row says "F4 Bytes"). Leave
   DX (Alt+X).
3. Select a `.BMP` and press **Enter**: the picture. Press **Esc**.
   You should be back in DS.
4. Press **F7** and type `old`, then **Enter**.
   You should see a folder `OLD`. Press **F6** on a file and type
   `backup.c`: it is now `BACKUP.C`.

## What was new in 0.4.1

Do part A (add the package) first. Call these "0.4.1 step 1", and so on.

1. In a project, select `MAIN.C`, press **Ctrl+C**, then **Ctrl+V**.
   You should see a box asking the copy's name, with `MAIN2.C` in it.
   Press **Enter**: `MAIN2.C` is there. Do it again and press **Esc**:
   nothing is copied, and the status line still says "Carrying 1 to
   copy". Press **Esc** again.
2. Press **F7**, type `SRC` and **Enter**. Outside DOSDev, in the
   project's folder on your computer, there is a folder `SRC` and no
   file `.DBLOCALFILE_ATR_SRC`.
3. Select a project's `.gitignore` (View > Hidden files on, if it isn't
   shown).
   You should see its lines in the preview and "Text" on the status
   line. **Enter** opens it in DE.
4. Select a `.BMP` and press **Enter**.
   You should see the picture in DX at once. Leave DX (Alt+X).
5. Select `MAIN.EXE` and press **F3**.
   You should see its bytes in DX. The key row shows "F3 View".
6. Start DS from DOSDev's menu and choose File > Exit to DOS.
   You should see "This is a DOS prompt: type EXIT to go back to
   DOSDev." above the prompt.

## What was new in 0.4

Do part A (add the package) first. Call these "0.4 step 1", and so on.

1. In DOSDev's menu, in Projects, start DS with F9. In DS, open the
   File menu.
   You should see Exit to DOSDev (Alt+X) and Exit to DOS at its end.
   Press **Alt+X**: the DOS window closes, and DOSDev's menu is back.
2. Start DS with F9 again, and choose File > Exit to DOS.
   You should be at the DOS prompt, in the folder DS showed. Type `EXIT`.
3. In the Workbench, type `DS` and open the File menu.
   You should see the one Exit (Alt+X), as before.
4. Go to a folder with a picture (`.BMP` or `.PCX`; F12 then P in DOSDev
   makes a screenshot) and select it.
   You should see "Enter shows it in DX" on the status line. Press
   **Enter**: DX shows the file; F9 in DX shows the picture. Open DX's
   File menu: you should see the one Exit (Alt+X), even though DOSDev's
   menu started DS. Leave DX (Alt+X): you are back in DS.
5. Select a program (`.EXE`) and choose File > Open with, then
   Inspector (DX) (or press **I**).
   You should see the program's bytes in DX. Leave it.
6. Select a file, press **Ctrl+C**, go to another folder and press
   **Ctrl+V**.
   You should see "Carrying 1 to copy" go from the status line once the
   copy is made. Press **Ctrl+C** again, then **Esc**: it goes too.
7. Select a C++ header (a `.H` file with `class` in it, in a C++
   project).
   You should see "C++ header" on the status line, as DE says "C++".
8. Mark three files with **Space**, press **Ctrl+C**, then **Esc**.
   You should see "3 dropped: nothing carried" on the status line.
9. Copy a file (**Ctrl+C**) into a folder that already has one of that
   name, and answer **Skip**.
   You should still see "Carrying 1 to copy": nothing was put down.

## What was new in 0.3

DS 0.3 is built on TK, the DOSDev Toolkit, and can use every screen size
the display has. Nothing else should look or work differently. Do part A
(add the package) and step 4 (start DS) first, then these. When you
write one down, call it "0.3 step 3", and so on.

1. Press **Alt+V**, then choose **Screen size...**.
   You should see a list: first "No size of its own (DOS's)" or
   "DOSDev's setting (...)", then the sizes, 80 x 25 to 132 x 60, with
   a small arrow in front of the size the screen has now.
2. Choose **132 x 60**.
   You should see the window change to 132 columns and 60 rows. The
   three columns fill the width: long names show more of themselves, and
   the preview on the right is wider. The status line and the key row are
   on the last two rows. The icons are replaced by small arrows (the
   VESA text modes have no icons); that is expected.
3. At 132 x 60, move the mouse to the bottom right corner of the window.
   You should see the pointer (a cell with its colours swapped) reach the
   last row and the last column. Click on entries near the top, the
   middle and the bottom of the middle column: the entry under the
   pointer is lit each time. Turn the wheel over the middle column and
   over the preview.
4. Open each menu with the mouse (click on its name), and choose
   **Help > The manual** with a click.
   You should see each menu under its name, whole, and the manual at the
   full size of the screen. Press **Esc**.
5. Select a long source file, press **Tab**, then **PgDn** and **End**.
   You should see the preview scroll as at 80 x 25, with more lines and
   more of each line.
6. Do steps 2 to 5 again at **80 x 60** and **132 x 43**. At **80 x 43**
   and **80 x 50** (the VGA's own sizes), the icons should be there, in
   their smaller form.
7. Press **Alt+X**, then type `DS` again.
   You should see DS start at the size you chose last: it keeps it in
   `DS.INI`. Leave DS and type `DIR`: DOS's screen should be as it was
   before DS, at its own size, with no icon pieces in the text.
8. If your DOSDev has a default screen size for DOS sessions (DOSDev
   0.19 and later): set one, start the Workbench, and start DS. Choose
   **Alt+V**, **Screen size...**, and the first entry, "DOSDev's
   setting".
   You should see DS change to DOSDev's size, and start at it the next
   time too, until you choose another size in DS.
9. Press **F10**.
   You should see **File** lit first, as before, not the mark at the left
   end of the bar.

## A. Add the package

1. Start DOSDev. In its menu, open **Modules**, then choose **Add a
   package**. Pick `ds-0.4.2.ddev` where you saved it.
   You should see a message: "Added DS, the DOSDev Shell."
2. In **Modules**, look under **DOS tools**.
   You should see **DS, the DOSDev Shell**, marked "added", with version
   0.4.2.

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
    You should see DS's version, 0.4.2, and its licence. Press **Enter**.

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

## E. Icons, and the screen's size

19. Look at the icons in front of the names: folders, projects, source
    files, text files, programs, batch files, other files, and the
    drives in the left column at `D:\`.
    You should see a small picture in front of each name, in the name's
    colour. Write down any icon that is hard to make out, or that looks
    broken (a gap in the middle, half of it missing).
20. Press **Alt+V**, then choose **Screen size...**, and **80 x 50**.
    You should see the screen change to 50 smaller lines, with more
    entries in each column. The icons should still look whole.
21. Press **Alt+V** and choose **Icons**.
    You should see the icons go, with a small arrow in front of folders
    and projects, and nothing in front of files. Choose **Icons** again
    to bring them back.
22. Press **Alt+X** to leave DS, then type `DS` again.
    You should see DS start with 50 lines again: it keeps the size.
    After leaving, the DOS prompt should look normal, with its usual
    characters (no icon pieces in the text).
23. Choose **Alt+V**, **Screen size...**, and the first entry, to go
    back to the size DS has when it has none of its own.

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
29. Change to 80 x 50 (**Alt+V**, **Screen size...**). Click on entries
    near the top, the middle and the bottom of the middle column, and on
    a menu.
    You should see the entry exactly under the pointer lit each time,
    not the one above or below. Change back to the first entry.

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
    key to go back." DS runs the project's `BUILD.BAT`. Press a key:
    you are back in DS, and the folder shows what the build made,
    `MAIN.EXE`.
36. Select the program the build made and press **Enter**.
    You should see it run, then "Press a key to go back." Press a
    key.
    Note: Ctrl+Break does not stop a program that DS started. If you try
    it, write down what happened.
37. Change to 80 x 50 (**Alt+V**, **Screen size...**) and run the program
    again (**Enter**).
    You should see the program on DOS's usual 25 lines, then, after a
    key, DS back at 50 lines, looking as it did. Do the same at 132 x 43.
    Then choose the first entry of **Screen size...** again.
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
