# Changelog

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
