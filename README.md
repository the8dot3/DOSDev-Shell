# DOSDev-Shell

DS is a text-mode file navigator for DOS. It shows folders and files on a
full screen with menus, in the style of the Borland IDEs. It is part of
DOSDev, a DOS development environment for Linux, and it also works on its
own in any DOS system with a 386 or newer and a DPMI server (CWSDPMI).

This is DS 0.1, being built. So far DS starts in the current folder and
shows it in three columns: the folder above on the left, the folder's
entries in the middle, and a preview of the selected entry on the right.
The preview shows the first lines of a source or text file (source in
its syntax colours), the entries of a folder, what a DOSDev project's
`project.ini` says, or the size, date and attributes of any other file.
The status row says what the selected entry is, its size, and what Enter
will do with it. The arrow keys, PgUp, PgDn, Home and End move; Right or
Enter goes into a folder, Left or Backspace goes up; typing a name's
first letters finds it; F2 picks a drive.

Enter on a file opens it: a source or text file in DE, the DOSDev Editor;
a program (`.EXE`, `.COM`) runs, and its output stays on the screen until a
key; a batch file asks whether to run it or edit it. For any other file,
Enter says what it is. F4 opens any file in DE. F9 builds the DOSDev
project you are in: with the `build` command from `project.ini` when its
`build_on` is `dos`, else with the project's `BUILD.BAT`. Each runs in the
shown folder (F9: the project's), and the folder is read again after.
File > Exit (Alt+X) ends DS and leaves DOS in the folder DS showed.

F10, or Alt with a menu's letter, opens the menus: the system menu (About
DS, a DOS prompt), File, Edit, Go (up, the drives, a folder by name),
View and Help. Each item shows its key. View turns on 50 lines (on a
VGA), the icons and hidden files; DS keeps these in `DS.INI`, beside
`DS.EXE`.

In front of each name is an icon of its kind, drawn by giving a few
characters new shapes, so the screen stays in text mode. Where the
display can't change shapes, plain characters are shown instead. The
shapes, the number of lines and the colours are put back when DS ends,
before it runs a program, and if it crashes.

Space marks entries. Ctrl+C or Ctrl+X picks up the marked ones (or the
selected one) to copy or move, and Ctrl+V puts them down in the folder
shown. F6 renames, F7 makes a folder, F8 or Del deletes, always after a
question whose first answer is the one that does nothing. A copy is
written under a temporary name and renamed only when whole; a move to
another drive deletes nothing until all of it is copied.

The mouse selects and opens entries, scrolls with a wheel where the
mouse driver has one (CuteMouse), goes up from the left column, and
works the menus and the key row. F1 shows the manual, `DS.TXT`, which is
built into DS.

## Building

DS is written in C99 for DJGPP.

On Linux, with a DJGPP cross compiler (`i586-pc-msdosdjgpp-gcc`) on `PATH`:

    make            builds build/DS.EXE
    make test       runs the host tests
    make clean      removes the output folder

`make CC=...` names another compiler. `make OUT=...` names another output
folder (`build` by default).

In DOS, with DJGPP, run `BUILD.BAT`. It builds `BUILD\DS.EXE` from `src\`.

The manual inside DS is `DS.TXT`. `make` turns it into `src/MANUAL.H`,
which is kept in the repository so that `BUILD.BAT` has it too. Change
`DS.TXT`, not `MANUAL.H`; `make` or `make test` brings `MANUAL.H` up to
date.

## Tests

`make test` compiles DS's own code for Linux, under the address and
undefined-behaviour sanitizers, and drives it with scripted keys. `DOS.C`,
which talks to the DOS machine, is only type-checked, against stand-ins for
DJGPP's headers (`test/stubs`). The tests need only gcc and a shell, and use
no network.

`make test DE=/path/to/dosdev-editor` also checks that the files DS shares
with DE, the DOSDev Editor, are still the same as DE's. `SHARED.md` lists
those files and what DS changed in the others.

## Layout

    src/        the source
    test/       the host tests
    DS.TXT      the manual (F1 in DS)
    BUILD.BAT   the build in DOS
    project.ini the DOSDev project
    SHARED.md   the files that came from DE

## Licence

GPL version 2 or later. See `LICENSE`.
