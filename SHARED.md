# What DS shares with DE

DS starts from the parts of DE, the DOSDev Editor, that are not the editor.
This table lists each file that came from DE, where it came from (DE's
repository at commit `5f6fe6a`), and whether it is still the same.

`SCREEN.C` and `SYNTAX.C` are kept identical to DE's. `test/shared.sh`
compares them with DE's (`make test DE=/path/to/dosdev-editor`) and fails if
one differs, unless the table below says `changed` for it and why. The other
files are forks: DS changes them freely.

| File | Came from (DE at `5f6fe6a`) | Identical or changed | What changed and why |
| --- | --- | --- | --- |
| `src/SCREEN.C` | `src/SCREEN.C` | identical | |
| `src/SYNTAX.C` | `src/SYNTAX.C` | identical | |
| `src/DE.H` | (new) | new | One line, `#include "DS.H"`, so that DE's two files above compile unchanged. |
| `src/DS.H` | `src/DE.H` | changed | Keeps DE's keys, mouse, platform, screen, colour and syntax declarations, word for word, for what DS uses. The editor's types and functions are left out. DS's own names, version, layout and UI are added. |
| `src/DOS.C` | `src/DOS.C` | changed | Fork. Key repeat, file times and full paths are taken out until DS needs them. The rest (screen, keys, mouse, colours, Ctrl+C and Ctrl+Break) is DE's. Running a program is DE's `plat_exec` (without its log) in DS's form, `plat_run`: one step leaves DS's screen (DOS's screen, colours and critical-error handler back) and one comes back (DS's text mode if the program changed it, the screen's size read again); the pause after is optional. Also new: `plat_chdir` (the drive and folder) and `plat_which` (a program on the PATH). New: reading a folder (`plat_dir`, with DJGPP's `findfirst`), the drives, the current folder of each drive, and a critical-error handler (interrupt 24h) that fails a call to a drive that isn't ready instead of asking "Abort, Retry, Fail". |
| `src/UI.C` | `src/DIALOG.C` | changed | Fork. The message box (`msg_box`, `frame`, `button`, `wrap`) is DE's, drawing DS beneath. The menu bar has DS's menus and is only drawn so far. The status row and key row are new; DE draws them in `EDITOR.C`. `ui_list` (the drive list) and `ui_ask` (a question with buttons) are new. The button row's width now counts the 2 columns between buttons, so a row of several buttons stays inside its box, centred. |
| `src/MAIN.C` | `src/MAIN.C`, `src/BUFFER.C`, `src/EDITOR.C` | changed | New main loop. `xrealloc`, `xstrdup` and `eq_nocase` are DE's (from `BUFFER.C`); out of memory puts the screen back and ends. `base_name` is DE's (from `EDITOR.C`); `SYNTAX.C` needs it. |
| `test/HOSTPLAT.C` | `test/HOSTPLAT.C` | changed | Fork: only the platform calls DS has; it also counts `plat_init` and `plat_done`. Its folders and drives are folders under `fs_test_root`, and a script can hold two keys of its own (keep the screen, move the clock on). It opens files for `FS.C` (`t_fopen`, the host's file for a DS path) and counts the files opened and read. It runs nothing: `plat_run` keeps each command, its flags and the folder `plat_chdir` last went to, for the tests to read, and can call a test's function while it "runs"; `plat_which` looks along a PATH of DS paths the tests set. |
| `test/DSTEST.C` | `test/DETEST.C` | changed | The harness is DE's idea, rewritten: keys come from a script string, and the screen is read by row and by search. |
| `test/run.sh` | `test/run.sh` | changed | DS's files and names. |
| `test/stubs/` | `test/stubs/` | changed | Stand-ins for DJGPP's headers, for type-checking `DOS.C`. DE's files, with `dpmi.h` extended (real-mode addresses, DOS memory, interrupt vectors) and `dir.h`, `crt0.h` and `sys/movedata.h` added for DS's folder calls. |
| `Makefile`, `BUILD.BAT`, `project.ini` | the same names | changed | DS's files and names. `make test DE=...` also runs `test/shared.sh`. |
| `.gitattributes` | `.gitattributes` | changed | `BUILD.BAT` is kept with CRLF line ends in the repository too, not only in a checkout. |
