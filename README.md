# DOSDev-Shell

DS is a text-mode file navigator for DOS. It shows folders and files on a
full screen with menus, in the style of the Borland IDEs. It is part of
DOSDev, a DOS development environment for Linux, and it also works on its
own in any DOS system with a 386 or newer and a DPMI server (CWSDPMI).

This is DS 0.6.1. The manual is `DS.TXT`. It is also inside DS: press F1.

## What it does

DS starts in the current folder and shows it in three columns: the folder
above on the left, the folder's entries in the middle, and a preview of the
selected entry on the right. The preview shows the first lines of a source
or text file (source in its syntax colours), the entries of a folder, what
a DOSDev project's `project.ini` says, or the size, date and attributes of
any other file. When there is more than fits, Tab moves to the preview to
scroll it (at most a file's first 64 KB), and Tab goes back. The status row says what the selected entry is, its size,
and what Enter will do with it.

- Moving: the arrow keys, PgUp, PgDn, Home and End. Right or Enter goes
  into a folder; Left or Backspace goes up. Typing a name's first letters
  finds it. F2 picks a drive.
- Opening: Enter on a source or text file opens it in DE, the DOSDev
  Editor. A program (`.EXE`, `.COM`) runs, and its output stays on the
  screen until a key. A batch file asks whether to run it or edit it. A
  picture (`.BMP`, `.PCX`), an archive or any other file opens in DX, the
  DOSDev file inspector, when DX is there. F4 opens any file in DE;
  File > Open with offers DE or DX.
- Building: F9 builds the DOSDev project you are in, with the `build`
  command from `project.ini` when its `build_on` is `dos`, else with the
  project's `BUILD.BAT`.
- File work: Space marks entries. Ctrl+C or Ctrl+X picks up the marked
  ones (or the selected one) to copy or move, and Ctrl+V puts them down in
  the folder shown. F6 renames, F7 makes a folder, F8 or Del deletes.
  A delete asks first, and so does putting a file down where one of that
  name is; in each question, the button lit first is the one that does
  nothing. A copy is written under a temporary name and renamed only
  when it is whole.
- Menus: F10, or Alt with a menu's letter, opens them. File > Exit
  (Alt+X) ends DS and leaves DOS in the folder DS showed. Started from
  DOSDev's menu, File has Exit to DOSDev (Alt+X: DOSDev's menu is back)
  and Exit to DOS.
- The mouse selects and opens entries, scrolls the column it is over
  with a wheel where the mouse driver has one (CuteMouse), and works the
  menus, the key row and the scroll bars. DS draws the pointer itself, so
  it shows at every screen size.
- Screen sizes: View > Screen size lists the sizes the display has, from
  80 x 25 to 132 x 60; the columns share any width, so names and the
  preview get more room. Without a size of its own, DS takes DOSDev's
  default size (`DOSDEV_SCREEN`), else DOS's.
- Icons: in front of each name is an icon of its kind, drawn by giving a
  few characters new shapes, so the screen stays in text mode. View sets
  the screen size and turns the icons and hidden files on or off; DS
  keeps these in `DS.INI`, beside `DS.EXE`.

## What 0.6.1 does not do

- It doesn't look inside ZIP files.
- It doesn't search across folders: typing finds a name in the folder
  shown.
- It has nothing for network drives.
- It shows one folder at a time; there is no two-panel view.
- DOS runs one program at a time: while a program runs, DS waits.
- In DOSDev, the Workbench starts at the DOS prompt, not in DS.
- A build's errors are shown on the DOS screen, with the rest of its
  output, and are not collected into a list.
- The icons need a VGA display in its own text modes (80 columns, 25, 43
  or 50 lines). Elsewhere, and in the VESA text modes, DS shows plain
  characters.
- The DOS prompt (in the first menu) needs enough free memory for
  `COMMAND.COM`, as DS stays in memory while it runs.

## Building

DS is written in C99 for DJGPP, on TK, the DOSDev Toolkit, whose files
are in `tk/` (`SHARED.md` names TK's commit). The Learner (Alt+L) is
DL, the DOSDev Learner, whose files are in `dl/` the same way.

On Linux, with a DJGPP cross compiler (`i586-pc-msdosdjgpp-gcc`) on `PATH`,
such as the one in DOSDev's Terminal (Tools > Terminal):

    make            builds build/DS.EXE
    make test       runs the host tests
    make package    builds build/ds-0.6.1.ddev and build/DS.ZIP
    make dos-test   runs DS.EXE in real DOS, in DOSBox-X: menus, sizes,
                    a dialog, both exits (test/dos/dostest.sh; it
                    needs DOSBOX_X and CWSDPMI set, its first lines say
                    what else; without them it says nothing was tested)
    make release    checks the version, tests, makes dist/, prints the
                    git commands to commit and tag (tools/release.sh)
    make tk-refresh TK=/path/to/dosdev-toolkit
                    copies TK's files into tk/ again
    make clean      removes the output folder

`DS /CHECK FILE` starts and stops DS without a keyboard and writes
"DS 0.6.1 ok" in FILE: a check that a built DS.EXE starts.

`make CC=...` names another compiler. `make OUT=...` names another output
folder (`build` by default).

In DOS, with DJGPP, run `BUILD.BAT`. It builds `BUILD\DS.EXE` from the
files `FILES.RSP` lists (`src\` and `tk\`).

The manual inside DS is `DS.TXT`. `make` turns it into `src/MANUAL.H`,
which is kept in the repository so that `BUILD.BAT` has it too. Change
`DS.TXT`, not `MANUAL.H`; `make` or `make test` brings `MANUAL.H` up to
date.

## Tests

`make test` compiles DS's own code and TK's for Linux, under the address
and undefined-behaviour sanitizers, with TK's stand-in for DOS
(`tk/host/`), and drives it with scripted keys, at screen sizes from 80 x
25 to 132 x 60. `TKDOS.C`, which talks to the DOS machine, is tested in
TK's own repository. `make test` also checks `tk/` against its checksum
file, `tk/TK.SHA` (`test/files.sh`). That finds a file in `tk/` changed by
mistake; it can't find one changed together with its line in `TK.SHA`,
since both are in this repository, and it says so. The tests need only gcc and a shell, and use
no network.

`make test DE=/path/to/dosdev-editor TK=/path/to/dosdev-toolkit` also
checks that `src/SYNTAX.C` is still DE's, and that each file in `tk/` is
TK's own at the commit `SHARED.md` names (it fails when that commit is
not in the TK folder given). Only this proves `tk/` is TK's.

When `build/ds-0.6.1.ddev` is there, `make test` checks the package too
(`test/package.sh`). `TESTING.md` is the list of checks to do by hand, on a
real screen, in DOSDev.

## The package

`make package` makes two files in `build`:

- `ds-0.6.1.ddev`, the package for DOSDev. Add it with Modules > Add a
  package. It puts `DS.EXE` in `E:\BIN`, which is on the Workbench's PATH,
  so `DS` starts it there. The manual, the licence and the source go to
  Folders > Docs & sources in DOSDev's menu (`~/DOSDev/docs`). It is
  made as DOSDev's `docs/PACKAGES.md` (section 7) describes, so `dosdev`
  is not needed to make it.
- `DS.ZIP`, the same program, manual and source in the layout of FreeDOS
  packages: `APPINFO\DS.LSM`, `BIN\DS.EXE`, `DOC\DS\` and `SOURCE\DS\`.

It needs only a shell, GNU tar, gzip, sha256sum and a zip tool (7zz,
zip or python3). The packaged `DS.EXE` has its debugging information
taken out with the cross compiler's strip. If strip doesn't run, `make`
says so and packages `DS.EXE` as it is, which works the same.

The names in the `.ddev` are sorted, and its owners, modes and times are
fixed, so two packages made from the same `DS.EXE` and source are the
same, byte for byte. To see what is in one before adding it:

    dosdev inspect build/ds-0.6.1.ddev

## Layout

    src/          DS's source
    tk/           TK's files, unchanged (TK.SHA has their checksums)
    test/         the host tests, and the package's and the files' tests
    FILES.RSP     the source files, for the build in DOS and the Makefile
    DS.TXT        the manual (F1 in DS)
    DS.LSM        the package description
    BUILD.BAT     the build in DOS
    project.ini   the DOSDev project
    dl/           DL, the DOSDev Learner: the Learner (Alt+L)
    SHARED.md     the files that came from TK, DL and DE
    CHANGELOG.md  what each version has
    TESTING.md    the checks to do by hand, in DOSDev

The source, file by file:

| File | What it does |
| --- | --- |
| `src/DS.H` | The declarations every file shares |
| `src/DE.H` | One line, `#include "DS.H"`, so DE's `SYNTAX.C` compiles unchanged |
| `src/SYNTAX.C` | DE's syntax colours, kept identical |
| `src/MAIN.C` | Starting, the menus and the key row (TK's tables), the commands, the screen size rule |
| `src/FS.C` | DS's folder order, reading a file for the preview, and the file work's calls, on TK's |
| `src/PANEL.C` | The three columns: reading, drawing, moving, typing to find, the mouse, which column has the focus |
| `src/WORK.C` | File work's questions and reports: marking, carrying, putting down, delete, rename, new folder |
| `src/OPS.C` | File work itself: copy, move, delete, rename, new folder (no screen code) |
| `src/KIND.C` | What a file is, from its name, and what Enter does with it |
| `src/PREVIEW.C` | The right column's preview, and its scrolling |
| `src/OPEN.C` | Opening things: DE, running a program, building the project |
| `src/ICONS.C` | The icons' pictures, and the characters that show them (TK's `tk_shapes`) |
| `src/CONFIG.C` | `DS.INI`: the screen's size, icons, hidden files (TK's `TK_Ini`) |
| `tk/` | TK: the screen, keys, mouse, menus, dialogs, the manual viewer, `.ini` files, and the only file that knows DOS, `TKDOS.C` |
| `src/MANUAL.H` | `DS.TXT` as C strings, made by `make` |

## Where the code came from

DS started from the parts of DE, the DOSDev Editor, that are not the
editor: the screen, the keys and the mouse, the dialogs, the menus, the
manual viewer, and the syntax colours. In DS 0.2.1 those parts were
taken out to make TK, the DOSDev Toolkit, and DS 0.3 is built on TK.
`src/SYNTAX.C` is still DE's, kept the same. `SHARED.md` says what came
from where.

## Licence

GPL version 2 or later. See `LICENSE`, the text of the GNU General Public
License, version 2.
