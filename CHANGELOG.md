# Changelog

## 0.6.1

The Learner reads better (DL 0.3.1).

- A long line of code in a lesson is carried on after a space, four
  columns further in, and no longer cut in the middle of a name.
- A lesson's opening step ends with a list of its steps, each with its
  kind (Idea, Build, Check, Try).
- A name in a sentence is shown in the page's own colours instead of
  as a block, and words in *italics* stand out.

## 0.6.0

On TK 0.4.3 and DL 0.3.0. The Learner comes to DS.

- Alt+L (Help > The Learner) opens the Learner over DS: the lesson of
  the project DS is in, or of the project selected, a step at a time;
  or its list, with the folder's README and notes and, in DOSDev, every
  tutorial, guide and manual. The same keys as in DE, and the same
  places: a lesson left at step 4 in DE opens at step 4 here.
- DL, the DOSDev Learner, is in `dl/` (DL.C, DLTK.C and their headers),
  unchanged from its own repository, as TK is in `tk/`.

## 0.5.0

On TK 0.4.3.

- File > Open with offers DOSDev Paint (DP) for a sprite file, HERO.SPR,
  when DP is there, beside DE and DX. Coming back from the program it
  started, DS is still on the file it was on.

## 0.4.3

On TK 0.4.3.

- The wheel is smooth: a quick turn of several steps draws the screen
  once, not once a step (TK's fix). The lists were sluggish under it.

## 0.4.2

On TK 0.4.2. Fixes from a second round of walk-throughs.

- In DOSDev, Ctrl+R has DOSBox-X look at the drive again (RESCAN) before
  DS reads the folder, and so does coming back from DE, DX or a program:
  a file put into the folder from Linux is seen. (DOSBox-X keeps its own
  list of each folder; tried in DOSBox-X.)
- F3 on a text file starts `DX /TEXT NAME`: its text, not its bytes.
  Esc on a picture opened with Enter (`DX /SHOW`) comes back to DS
  (DX 0.3.2).
- The devices refused are DOS's own: CON, NUL, PRN, AUX, CLOCK$, COM1 to
  COM4, LPT1 to LPT3 (COM9 is a name like any other).
- The copy box looks at the name (a path, a device) before asking
  whether it is the original: a path to the original asks again.

## 0.4.1

On TK 0.4.1. Fixes from two walk-throughs of DOSDev 0.21.0.

- A copy put down in the folder it came from asks its name, offering a
  free DOS name (MAIN2.C), not "Copy of MAIN.C", whose space broke a
  project's build. Esc puts nothing down and keeps it carried. The name
  is checked as Rename's is (8.3 on a drive without long names); a
  folder's copy never gets the name of something there (it would be
  merged into it); the original under another of its names (its short
  alias) is refused.
- Rename, New folder and the copy box refuse a device's name (CON, NUL,
  PRN, AUX, COM1-9, LPT1-9).
- A new folder no longer leaves DOSBox-X's `.DBLOCALFILE_ATR_NAME` file
  beside it on the host (TK 0.4.1 makes folders by DOS's own call).
- A file of a kind DS doesn't know by its name, whose first bytes are
  text (`.gitignore`, `NOTES`), is shown and opened as text, in DE; the
  list still draws it by its name, as its neighbours.
- A picture goes to DX as `DX /SHOW NAME`: DX shows the picture first.
  A DX older than 0.3.1 ends with 1 on that; DS then runs `DX NAME`.
- F3 (File > View in DX) shows the selected file in DX, whatever it is;
  the key row says "F3 View" when DX is there.
- After Exit to DOS, the prompt says how to go back to DOSDev (TK 0.4.1).

## 0.4

On TK 0.4. Small changes from a day of real use.

- Two ways out: started from DOSDev's menu, File has Exit to DOSDev
  (Alt+X; exit code 100, and DOSDev closes the DOS session, so its menu
  is back) and Exit to DOS (code 0, the DOS prompt). Started any other
  way, the one Exit (Alt+X), as before.
- Enter on a picture (`.BMP`, `.PCX`), an archive or any other file DS
  doesn't open itself shows it in DX, the DOSDev file inspector, when
  `E:\BIN\DX.EXE` or DX on the PATH is there; the status row says
  "Enter shows it in DX". Without DX, Enter says what the file is, as
  before. Text and source files still open in DE.
- File > Open with: the selected file in DE or in DX, whatever Enter
  would do with it ("Editor (DE)", "Inspector (DX)": E or I chooses).
- When DE or DX ends with an error (DX can't open the file), DS says so.
  A program DS starts shows its one Exit, also when DOSDev's menu started
  DS (TK's `tk_exec`). A name that begins with `@` or `-` goes to DE and
  DX as `.\NAME`.
- "Carrying 1 to copy" goes once a copy is put down whole, and Esc stops
  carrying (as Edit > Drop does; for three or more, the status line says
  how many were dropped). A copy that stopped part way, or where you
  skipped anything, is still carried.
- The preview's colours are DE's current ones (`SYNTAX.C` from DE 0.10):
  functions, operators, constants and escapes have roles of their own
  there; DS shows them in the colours of text, symbols, numbers and
  strings. A `.H` whose first 4 KB show C++ is a "C++ header" on the
  status row and in the preview's facts, as in DE.
- In a question, Home and End light the first and the last button; in
  the drives list and the size list, PgUp and PgDn move a page and the
  wheel scrolls (TK 0.4).
- `make dos-test` runs DS in real DOS (DOSBox-X) and checks both exits;
  `make release` checks the version and makes `dist/`.
- The tour's code is checked against the source (`test/files.sh`).

## 0.3

DS is built on TK 0.3, the DOSDev Toolkit, and has its screen sizes.

- View > Screen size, in place of View > 50 lines: the sizes the display
  has, from 80 x 25 to 132 x 60 (the VESA text modes where the card has
  them, as DOSBox-X's does). DS keeps its size in `DS.INI`
  (`screen = 132x50`). Without one, DS takes DOSDev's default size
  (`DOSDEV_SCREEN`, set by DOSDev 0.19), else DOS's; the first entry in
  the list goes back to that. An old `lines = 50` is read as 80 x 50.
- The three columns share any width as they do on 80 columns (16, 31 and
  33 eightieths), so at 132 columns a name has 32 characters and the
  preview 51; every size uses all its rows.
- The mouse pointer is drawn by DS (TK), so it shows in every size; the
  mouse driver's own is hidden.
- The screen, keys, mouse, menus, dialogs, manual viewer, `DS.INI`'s
  reading and every call to DOS are TK's: `src/UI.C`, `src/SCREEN.C`
  and `src/DOS.C` are gone, and `tk/` holds TK's files, checked by
  checksum (`make tk-refresh TK=...` copies them in again).
- A menu item's F key, Ctrl key or Alt key is looked for before DS's
  columns get the key (TK's order). The only such key the columns take
  is F2 (the drives), which is no item's key, so no key does anything
  else than before.
- A question in the middle of the file work lets go of keys typed
  before it was on the screen, and once answered it leaves the screen
  before the work goes on (DS 0.2.1 did the second; 0.3 before its review
  did not).
- The file work's reports say the facts first, a file by its name and
  the folder shown as "here", and the long path once, last, so a long
  folder never pushes the facts out of the box. A message can hold up to
  16 lines on 25 rows, more on a taller screen, and is wider on a wider
  one.
- `DS /CHECK FILE` starts and stops DS with no key and writes "DS 0.3 ok"
  in FILE (TK's `tk_check`), for DOSDev's build.
- When DS.INI's size can't be set, DS tries DOSDev's, then keeps DOS's.
- The messages around a program say "Press a key to go back." and "Type
  EXIT to come back." (TK's), without "to DS".
- After a program that left another screen size, DS's own size comes
  back (TK sets it), where DS 0.2.1 drew on the program's size if the
  display could not set lines.
- The icons are shown in the VGA's own text modes (80 columns, 25, 43 or
  50 lines); in the VESA modes DS shows its plain characters, and the
  icons come back at a size that allows them.
- The build in DOS gives GCC the list in `FILES.RSP`.

## 0.2.1

The preview colours C++ as DE 0.7 does.

- DS has DE 0.7's syntax colours (SYNTAX.C) and SCREEN.C. C++ is a
  language of its own: a `.CPP` file's keywords, such as `class` and
  `template`, are coloured, and a `.C` file's are C's only. Raw strings
  (`R"x( ... )x"`) are strings on every line, also when the preview is
  scrolled into one.
- A `.H` file is coloured as C++ when its first 4 KB show C++, as in DE
  (a line that starts with `class`, `namespace`, `template <` or
  `#include <name>` with no dot in the name).
- `.CXX`, `.CC`, `.HH` and `.HXX` are C++ files, as in DE: "C++ source"
  and "C++ header", which open in DE.

## 0.2

The preview scrolls.

- Tab moves from the file list to the preview on the right, and back.
  The column you are working in has a double frame, in a colour of its
  own; while the preview has the keys, the list's selected entry keeps
  its marker but not its bright bar.
  While the preview has the focus, Up, Down, PgUp, PgDn, Home and End
  scroll it; Tab, Left or Esc go back to the list; Enter and F4 open the
  selected file, as from the list.
- A source or text file scrolls by lines, still in its syntax colours. A
  folder's preview scrolls its list of entries; a project's facts scroll
  away with its list. The facts of a program or any other file don't
  scroll, and Tab does nothing on them.
- The preview still reads at most a file's first 64 KB. A new selection
  is read only as far as the column needs, so moving through a folder is
  as quick as before; the rest of the 64 KB is read the first time you
  scroll. At the end of a longer file, the last line says "(the first 64
  KB; F4 opens it all in DE)".
- The mouse: the wheel scrolls the column it is over (the preview too;
  over the left column, nothing). A click in the preview moves to it. The
  preview has a scroll bar like the middle column's.
- The bottom row shows Tab when the preview can scroll, where there is
  room.

Fixes

- The bottom row takes a single click only: with a menu open, a double
  click on one of its keys closed the menu and then ran the key.
- A name whose extension holds a space, such as "a. c", read memory
  before DS's list of extensions, and "x.C H" was taken for C source.
  Such an extension is now no kind DS knows.
- A setting written twice in DS.INI: DS read the last line but changed
  only the first, so the next start brought the old value back. Every
  line of it now gets the new value.
- When a replace failed so badly that the old file was left under a
  DS$TMP name, that file had lost its read-only attribute. It keeps it.
- The manual now says which characters show as a dot while the icons are
  on, and what a program gets when DOS had a number of lines other than
  25 or 50.

## 0.1

The first version. DS, the DOSDev Shell, is a text-mode file navigator for
DOS, in the style of the Borland IDEs. It needs a 386 or newer and CWSDPMI.

The screen

- Three columns: the folder above on the left, the folder you are in in
  the middle, and a preview of the selected entry on the right. Long names
  are shown where DOS has them.
- The preview shows the first lines of a source or text file (source in
  its syntax colours, as in DE), what a folder holds, what a DOSDev
  project's `project.ini` says, or a file's size, date and attributes.
- The status line says what is selected, its size, and what Enter will do
  with it. The bottom line shows the main keys.
- An icon in front of each name shows its kind: folder, project, source,
  text, program, batch file, other file or drive. The icons are characters
  given new shapes, so the screen stays in text mode. Without a VGA, or
  with View > Icons off, plain characters are shown.
- View > 50 lines, on a VGA.
- The colours follow DOSDev's theme (`DOSDEV_PALETTE`). Outside DOSDev,
  DS uses Borland blue.
- The character shapes, the number of lines and the colours DOS had are put
  back when DS ends, before it runs a program, and if it crashes.

Moving around

- The arrow keys, PgUp, PgDn, Home and End. Right or Enter goes into a
  folder; Left or Backspace goes up.
- Typing a name's first letters finds it.
- F2 lists the drives. Go > Go to a folder by name takes a path.
- File > Exit (Alt+X) ends DS and leaves DOS in the folder DS showed.

Opening and running

- Enter opens a source or text file in DE, the DOSDev Editor, and DS comes
  back when DE ends. F4 opens any file in DE.
- Enter runs a program (`.EXE`, `.COM`). Its output stays on the screen
  until a key. A batch file asks whether to run it or open it in DE.
- F9 builds the DOSDev project you are in: the `build` command from
  `project.ini` when its `build_on` is `dos`, else the project's
  `BUILD.BAT`.
- A DOS prompt, from the first menu. EXIT comes back to DS.
- After a program runs, DS reads the folder again.

File work

- Space marks entries. Ctrl+C and Ctrl+X pick up the marked ones, or the
  selected one, to copy or move; Ctrl+V puts them down in the folder shown.
- F6 renames, F7 makes a folder, F8 or Del deletes, after a question.
- Wherever a file would be deleted or written over, the button lit first
  is the one that does nothing.
- A copy is written under a temporary name and given its real name only
  when it is whole. A move to another drive deletes no original until all
  of it is copied.
- When something fails, DS stops and says which file and why, and how many
  were done.

Menus, the mouse and the manual

- Menus: the system menu (About DS, DOS prompt), File, Edit, Go, View and
  Help. F10, or Alt with a menu's letter, opens them. Each item shows its
  key.
- The mouse selects, opens (a double click), scrolls with a wheel where
  the mouse driver has one (CuteMouse), and works the menus and the key
  row.
- F1 shows the manual, `DS.TXT`, which is built into DS.
- `DS.INI`, beside `DS.EXE`, keeps the 50 lines, icons and hidden files
  settings.
- Ctrl+C is Copy, and Ctrl+Break does not end DS.

The package

- `make package` makes `ds-0.1.ddev`, to add to DOSDev with Modules > Add
  a package, and `DS.ZIP`, in FreeDOS's layout. In DOSDev, `DS.EXE` is on
  `E:\BIN`, and the manual and source are in Folders > Docs & sources.

Not in 0.1: looking inside ZIP files, searching across folders, network
drives, a two-panel view, and a list of a build's errors. The manual's
topic "What 0.1 does not do" has the full list.
