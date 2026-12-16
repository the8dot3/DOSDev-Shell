# What DS shares with TK, DL and DE

Since DS 0.3, DS is built on TK, the DOSDev Toolkit: the screen, keys,
mouse, colours, menus, dialogs, the manual viewer, the settings file and
every call to DOS are TK's. What stays in `src/` is DS's own: the
columns, the file work, the preview, the kinds, the icons and what Enter
does. `SYNTAX.C`, the preview's colouring, is still DE's.

## TK

TK's files are copied into `tk/` unchanged, from one commit of TK's
repository (DOSDev-Toolkit):

Commit: `bf2436f818d333dfd3b362213b65603e977cd8f3`

| File in DS | TK's file | Changed? |
| --- | --- | --- |
| `tk/TK.H` | `TK.H` | No. Byte for byte the same. |
| `tk/TKSCREEN.C`, `tk/TKMAIN.C`, `tk/TKMENU.C`, `tk/TKDIALOG.C`, `tk/TKFILES.C`, `tk/TKINI.C`, `tk/TKDOS.C` | the same names | No. Byte for byte the same. |
| `tk/host/TKHOST.C`, `tk/host/TKTEST.H` | `host/TKHOST.C`, `host/TKTEST.H` | No. Byte for byte the same. DS's tests run on them. |

`tk/TK.SHA` holds the SHA-256 of each of these files. `make test` checks
them (`test/files.sh`), and checks that `tk/TK.SHA` lists every file in
`tk/`. That finds a file changed by mistake, not one changed together
with its line in `TK.SHA`. With TK's folder given, it also checks that
each file is TK's at the commit above, and fails if that commit is not
there; this is what proves `tk/` is TK's:

```
make test TK=/path/to/dosdev-toolkit
```

A fix to TK belongs in TK's repository, never in `tk/`. When TK has
changed, one command copies its files in again, writes new checksums and
puts TK's commit on the line above:

```
make tk-refresh TK=/path/to/dosdev-toolkit
```

It copies the files as they are in that folder. If the folder has changes
that are not committed, the line above says so.

TK began as DS 0.2.1's own `SCREEN.C`, `DOS.C`, `UI.C` and the shared
parts of `MAIN.C` and `CONFIG.C`; TK 0.3 added what DS still had of its
own (file attributes, free space, true names, each drive's current
folder, the PATH, the progress line, menus made as they open, the text at
an item's right). DS 0.3 removed those files. `docs/superpowers/records/ds-0.3-report.md`
lists what went where.

## DL

DL, the DOSDev Learner (Alt+L), is copied into `dl/` unchanged, from
one commit of its repository (DOSDev-Learner):

DL's commit: `f3e24ce2563207f6fa5361b35b815eea1c4a5037`

| File in DS | DL's file | Changed? |
| --- | --- | --- |
| `dl/DL.H`, `dl/DL.C` | `DL.H`, `DL.C` | No. Byte for byte the same. |
| `dl/DLTK.H`, `dl/DLTK.C` | `tk/DLTK.H`, `tk/DLTK.C` | No. Byte for byte the same. |
| `dl/DLLICENS.TXT` | `LICENSE` | The same words, under a name DOS can hold. |

`DL.C` reads documents and holds the Learner's behaviour; `DLTK.C`
draws it as a window with TK's calls. A fix to DL belongs in DL's
repository, never in `dl/`: copy the four files in again afterwards and
put the new commit on the line above.

## DE

`src/SYNTAX.C` is kept identical to DE's, the DOSDev Editor's, at commit
`8f557f6` (DE 0.10). `test/shared.sh` compares it with DE's at that commit
(`make test DE=/path/to/dosdev-editor`) and fails if it differs, unless
the table below says `changed` for it and why.

| File | Came from (DE's file) | Identical or changed | What changed and why |
| --- | --- | --- | --- |
| `src/SYNTAX.C` | `src/SYNTAX.C` at `8f557f6` (DE 0.10) | identical | DE 0.7 made C++ a language of its own (`L_CPP`), with raw strings over lines; a `.H` is C++ when its first 4 KB show it (`lang_of_text`). Since then DE colours functions, operators, constants and escapes with roles of their own, and more of the library's types (DS 0.4 took it). |
| `src/DE.H` | (new) | new | One line, `#include "DS.H"`, so that `SYNTAX.C` compiles unchanged. |
| `src/DS.H` | `src/DE.H` | changed | DS's own declarations, on TK's. For `SYNTAX.C` it keeps what that file's first comment asks of its host: DE's colour role names (`A_TEXT` and the rest, as TK's `TK_A_` roles; DE's `A_FUNCTION`, `A_OPERATOR`, `A_CONSTANT` and `A_ESCAPE`, which TK has no roles for, as text, symbol, number and string), `xrealloc` and `base_name` (TK's `tk_alloc` and `tk_base_name`), the `L_` languages and the prototypes DE.H has for them. |
| `DS.TXT`, `src/MANUAL.H` | `DE.TXT`, `src/MANUAL.H` | changed | DS's own manual. `MANUAL.H` is made from it by DE's Makefile rule, unchanged but for the name, and kept in the repository for `BUILD.BAT`. TK's manual viewer shows it. |
| `test/DSTEST.C` | `test/DETEST.C` | changed | The harness is DE's idea, rewritten: keys come from a script string, and the screen is read by row and by search. Since DS 0.3 it runs on TK's stand-in (`tk/host/`). |
| `Makefile`, `BUILD.BAT`, `project.ini` | the same names | changed | DS's files and names. The source files are listed in `FILES.RSP`, which `BUILD.BAT` gives GCC. The Makefile makes `src/MANUAL.H` from `DS.TXT` with DE's rule. Its `package` target makes `DS.ZIP` as DE's makes `DE.ZIP`, and `ds-VERSION.ddev`, which DE's Makefile doesn't. |
| `DS.LSM` | `DE.LSM` | changed | DS's title, version, date, description and keywords, in DE's form. |
| `LICENSE` | `LICENSE` | identical | The GNU General Public License, version 2. |
| `.gitattributes` | `.gitattributes` | changed | `BUILD.BAT` and `FILES.RSP` are kept with CRLF line ends in the repository too, not only in a checkout. |

Until DS 0.2.1, `SCREEN.C` was DE's too, and `DOS.C`, `UI.C`,
`test/HOSTPLAT.C` and `test/stubs/` were forks of DE's files. They are
gone: TK has them now.
