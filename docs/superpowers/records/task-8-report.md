# Task 8 report: the package and the release

Status: DONE_WITH_CONCERNS (concerns are small; see the end)
Commit: 4b3658b (on 8629ee7), branch claude/charming-turing-ul7ctz, not pushed.

## What was built

- `Makefile`: `make package` makes `build/ds-0.1.ddev` and `build/DS.ZIP`, then runs `test/package.sh`.
  - VERSION is read from `src/DS.H` (DS_VERSION), the date from `DS.LSM` (Entered-date).
  - `build/pkg/DS.EXE` is a stripped copy (`STRIP = i586-pc-msdosdjgpp-strip`). If strip fails, it is the unstripped DS.EXE and make prints "strip (...) did not run: the packages hold DS.EXE with its debugging information." I tried this with STRIP=false and with a missing strip.
  - .ddev: the PACKAGES.md section 7 recipe. It holds `ds/module.ini`, then `ds/package.sha256` (sha256sum of every file but itself, module.ini included, as in the recipe and in `dosdev package`), then the rest in LC_ALL=C sorted order: `drive-e/BIN/DS.EXE`, `docs/DS/{DS.TXT,LICENSE}`, `docs/sources/DS/` (src/, test/, Makefile, BUILD.BAT, DS.LSM, DS.TXT, project.ini, README.md, SHARED.md, LICENSE). Folders are 755 and files 644 (*.sh 755). It is made with `tar --format=ustar --owner=0 --group=0 --numeric-owner --mtime='<DS.LSM date> 00:00:00 UTC'` and `gzip -n -9`. Two packages made from the same DS.EXE and source are the same byte for byte (checked). Two cross builds of DS.EXE were also the same.
  - module.ini has the brief's values word for word. I added a `[package]` section with `contents = full`, `author = DOSDev` and `license = GPL version 2 or later`, as `dosdev package` writes it, so that `dosdev inspect` shows the licence. This is an addition to the brief; delete those 4 lines in the Makefile if you don't want it.
  - DS.ZIP: DE's layout and its zip chain (7zz, zip -X, python3 -m zipfile): APPINFO/DS.LSM, BIN/DS.EXE, DOC/DS/{DS.TXT,LICENSE}, SOURCE/DS/ (the same source set; `src` and `test` keep lower case so `make` works after unzipping on Linux; DE uses `SRC`).
  - `make test` runs `test/package.sh` when the .ddev and DS.ZIP are in OUT. If a package is stale, it fails, with the hint "make package makes it again".
- `test/package.sh` (new, 89 checks). It checks:
  - the first and second members;
  - that every name is inside ds/, with no `..`, only files and folders, and no name twice;
  - `sha256sum -c`, and that the sums list exactly the other files;
  - each module.ini line;
  - the expected files, and that DS.TXT, LICENSE and every src file in the package match the repository; no build/.git in the source; BUILD.BAT still CRLF;
  - `strings DS.EXE`: it holds DS.TXT's first line and "DOSDev Shell 0.1", and starts with MZ;
  - DS.ZIP's entries and its 4 top folders (unzip, 7zz or python3 to list them);
  - DS.LSM's version against DS.H's;
  - every command in DS.H's enum. Each one except C_NONE, C_DRIVE and C_CRASH (test build only) must have a label in UI.C's tables (C_PROJECTS: "Your projects", from build()), and the label must be a whole phrase in DS.TXT's topic "The menus".
- I saw it fail for the right reasons: no package (exit 2), a tampered file (checksum and DS.TXT checks fail), a renamed "Mark all" in DS.TXT ("the manual names C_MARKALL's item" fails), and a stale package after a DS.TXT edit.
- With a PATH of only POSIX tools, tar, gzip, sha256sum, python3 and the cross compiler (no zip, unzip or 7zz), `make package` worked and the tests passed.
- `DS.LSM` (new): in DE.LSM's form, version 0.1, 2026-11-28, GPL version 2 or later.
- `DS.TXT`:
  - New: under "Starting DS", how to add the package and type DS in the Workbench (E:\BIN is on its PATH).
  - New topic at the end, "What 0.1 does not do", with the brief's nine limits.
  - Every key and menu item, file work and its questions, the C:/E: overlay against D:, icons and plain characters, and DS.INI were already there. I checked them against the code, and they still hold.
- `README.md`: rewritten from "being built" to the release. It has what DS does, what 0.1 does not do, building (make, in DOSDev's Terminal or any DJGPP cross compiler; BUILD.BAT), tests, the package (both files, tools needed, strip fallback, reproducibility, `dosdev inspect build/ds-0.1.ddev`), layout, where the code came from (DE's files under the same licence; SHARED.md), and the licence (GPL version 2 or later; LICENSE is the GPL v2 text, identical to DE's, checked by md5).
- `CHANGELOG.md` (new): one entry, 0.1, in DE's voice, grouped by The screen, Moving around, Opening and running, File work, Menus/mouse/manual, and The package, with a line on what is not in 0.1. It has no build history and no test claims.
- `TESTING.md` (new): 47 numbered steps, each with what to do and "You should see". It opens with how keys are written.
  - A: add the package.
  - B: start DS in the Workbench (DOS Toolkit > All in one), moving, Backspace, find, preview, F2, F1.
  - C: menus.
  - D: the four themes (Settings > Appearance, then the Workbench and DS again), with readability checks and a screenshot ask.
  - E: icons, 50 lines, Icons off, DS.INI kept, DOS characters normal after exit.
  - F: mouse, wheel, left column, menu press-and-release, key row, clicks at 50 lines.
  - G: "Be careful" on throwaway copies: F7 D:\DSTEST, Ctrl+C, go there, Ctrl+V, Drop, F6 rename, F9 on the copy, run the program, run at 50 lines and come back, DE and back, Ctrl+X move, Cancel on a delete, then delete the copy.
  - H: Alt+X leaves at D:\DSTEST>, then clean up.
  - I: Remove (Del in Modules) and add again.
  - What to send back: awkward things, manual use, screenshots.
- `BUILD.BAT`: DE's line saying where src\MANUAL.H comes from (CRLF kept).
- `SHARED.md`: the Makefile row covers `package` (DE's DS.ZIP recipe; the .ddev is DS's own). New rows: DS.LSM (from DE.LSM, changed) and LICENSE (identical).

## Results

- `make test DE=/home/user/dosdev-editor`: 595 passed, 0 failed; SCREEN.C and SYNTAX.C the same as DE's at 5f6fe6a; package.sh 89 checks passed.
- `make`: cross build with no warnings. `make package`: passes.
- I ran `dosdev inspect` and `dosdev check` from the built DOSDev 0.17.1 payload, with a scratch HOME. Both are read-only, and nothing was added.
  - inspect lists module ds, version 0.1, kind DOS tools, 43 files, author, license, "gives DOS tools on E:, docs", "checksums yes".
  - check on the unpacked folder: "ok nothing to fix".
- build/ds-0.1.ddev sha256 4d8b2fe5a1aedd2148c94ce0d1ecdaccd8c71b36d03e178ea450f60460fd0761 (not committed).

## Needs a real DOS run (controller, step 6)

- `dosdev add`, `dosdev modules`, DS from D:\ in the Workbench, `dosdev remove ds`, and adding it again.
- These TESTING.md details come from DOSDev's docs and source, and nobody has seen them on screen:
  - the "Added DS, the DOSDev Shell." message;
  - DS under Modules > DOS tools, marked "added";
  - Del > Remove on a module;
  - the Workbench prompt at `D:\>`;
  - DOSBox-X's answer to an unknown command (step 46 says only "DOS says it doesn't know the command").

## Concerns

- TESTING step F says "click once inside the DOSBox-X window" if the mouse does nothing. DOSDev sets autolock=false. I don't know how DOSBox-X gives the mouse to DOS then, so the step asks the owner to write down what they had to do.
- Whether DOSDev's DOSBox-X reports a wheel to CuteMouse's extension is unknown. TESTING asks the owner to note it if the wheel does nothing.
- `[package]` in module.ini is beyond the brief (see above).
- The .ddev source includes test/ and README/SHARED.md. CHANGELOG.md and TESTING.md are left out, so every name in the package stays within DOS's 8.3 form. DE's DOSDev module ships its whole tree.
- I left the deferred minors from Task 7 alone (the DOS 28/43 line rounding, among others), as they were for the final wave.

## Fix round 1 (task-8-findings-1.md)

1. IMPORTANT, overlay: I rewrote DS.TXT's "Deleting in DOSDev" with the facts you checked.
   - A delete of a module's file on C: or E: doesn't touch the module.
   - DOSBox-X records it as a hidden marker file, `.DBOVERLAY_DEL_` and the file's name, in the same folder under ~/DOSDev/overlay/E (or C). The paragraph gives the VIM.BAT example.
   - To bring one file back, delete the marker file on Linux.
   - `dosdev reset all --overlay` is the bigger hammer. It clears everything DOS wrote to C: and E:, DS.INI included, and sets your settings files aside as .bak.
   - D: is real.
   - src/MANUAL.H is regenerated. No other file had the reset wording (I searched README, CHANGELOG and TESTING).
2. TESTING step 9: the project summary comes from selecting the project folder in D:\. Then go in and select a .C file.
3. DS.TXT "The mouse" and TESTING step 26 now say plainly that a click in the left column goes up one folder, with the clicked entry selected in the middle column, and does not go into it.
4. DS.TXT "What Enter does": a program, a batch file or DE runs in the folder you are in, and a build runs in its project's folder (see "Building a project").
5. README: "GNU tar".
6. Makefile: before zip and before python3, a partial DS.ZIP is removed (`rm -f ../DS.ZIP`). I checked it again with only python3 and a failing strip: the tests passed.
7. test/package.sh:
   - The topic check now looks for the title line "The menus" followed by its dashes.
   - Each label must now equal one whole item of the topic's lists. An item is either a table line (`  About DS   ...`) or a part of a "... has A (..), B, C and D." sentence, with brackets left out and items split at ", " and " and ". The match is exact (`grep -x`).
   - Negative checks: removing Run, Up or Mark from the lists fails each by name. Renaming the topic fails the topic check.
8. TESTING step 31 now asks for a project made with "C, 32-bit (DJGPP)", or any C, graphics, PDCurses or SDL3 template, since these have BUILD.BAT, and says to make one with New project if there is none. Step 35 says DS runs the project's BUILD.BAT, which makes MAIN.EXE.

Results:
- `make test DE=/home/user/dosdev-editor`: 595 passed, 0 failed; SCREEN.C and SYNTAX.C the same as DE's.
- `make package`: package.sh 89 checks passed.
- The cross build has 0 warnings.
