# Task 3 report: what a file is, and the preview

Status: DONE_WITH_CONCERNS (small ones, listed at the end)
Base 4e8d7f5, on claude/charming-turing-ul7ctz. Not pushed.

## What was built
- `src/KIND.C` (new). It provides the brief's interface word for word: `K_*`, `E_*`, `kind_of`, `kind_name`, `kind_enter` and `kind_enter_text`.
  - **Source.** `.C .H .CPP .HPP .ASM .INC .S .PAS .PP .BAS .MAK` and `Makefile`.
  - **Text.** `.TXT .INI .CFG .LOG .LSM .MD .DIZ .NFO .CONF .ME`, and the names `README`, `LICENSE` and `COPYING`.
  - **Program, batch and the rest.** `.EXE` and `.COM` are programs and `.BAT` is a batch file. Anything else is `File`.
  - Case is ignored everywhere. A name like `.C` (a dot first) has no extension.
  - **Folders and drives.** A folder is `K_PROJECT` when `<folder>\project.ini` can be opened. An entry `X:` in the drives list (the list's dir is "") is `K_DRIVE`, named "Drive".
  - **Language names.** "C source", "C header", "C++ source", "C++ header", "Assembly source", "Pascal source", "BASIC source" and "Makefile".
  - **What Enter does.** Folders, projects and drives: E_ENTER. Source and text: E_EDIT. Programs: E_RUN. Batch: E_ASK. Other: E_SHOW, whose text is "".
  - **The icon hook for Task 7.** `void kind_icon(int r, int c, int kind, int a)` draws the two-cell icon: `\x10 ` for a folder, project or drive, and two spaces otherwise. The middle list, the left list and the folder preview all draw icons through it, each with the kind from `kind_of`, so Task 7 only has to change its body to call `icon_put`.
- `src/FS.C`:
  - **`fs_load(path, buf, max, lines)`** uses plain stdio. It reads in 4 KB pieces, stops once the buffer holds `lines` line ends, and never reads past `max`. It returns the bytes read, or -1.
  - **`fs_exists(path)`** reports whether a file can be opened.
  - **Test build.** Under `DS_TEST` both functions open files through `t_fopen` in HOSTPLAT.C, which maps a DS path to the host's file and counts opens. `fs_load` counts its reads (`t_file_reads`) and bytes (`t_file_bytes`). DOS.C is unchanged.
- `src/PANEL.C`:
  - **Kinds.** `List` gains `kind`, one byte per entry, 0xFF until known. `list_kind()` calls `kind_of` the first time a row is drawn or asked for, so a folder's project.ini is looked for once per list read, and only for rows on screen.
  - **New call.** `panel_sel_kind()` gives the selection's kind.
  - **Status row.** `panel_status()` now shows `<kind> · <n> bytes · <Enter text>`. A folder has no size, and when the Enter text is "" the separator is left out too (`File · 3,145,728 bytes`). The singular is `1 byte`.
  - **`commas()`** moved to MAIN.C (declared in DS.H), so PREVIEW.C can use it.
- `src/PREVIEW.C` (it replaces the stub). There is a one-column margin on each side, so on 80 columns the text runs from column 49 and is 29 wide.
  - **Source, text and batch files.** It shows the first lines, cut to the column. Tabs go to the next multiple of 4, so a tab at the start of a line is 4 spaces. CR before LF is dropped, Ctrl+Z (DOS's end of text) ends the text, and a zero byte past the first 512 bytes is drawn as a space.
  - **Colouring.** Lines are coloured with SYNTAX.C's `syn_line`, a line at a time. The language comes from `lang_of(path)`, and the state (such as being inside a comment) is carried from line to line in PREVIEW.C, just as DE's EDITOR.C does with `b->hs[l]`. SYNTAX.C is unchanged, and shared.sh says "same".
  - **Binary files.** A file with a zero byte in its first 512 bytes is shown as facts plus "This file isn't text."
  - **Folders.** Each entry is shown with its icon (kinds from `kind_of`, found only for rows drawn). The preview shows `(empty)` or `(can't be read)` where those apply. If the entries don't fit, the last row says `and 4,981 more`.
  - **Projects.** `DOSDev project` in A_KEYWORD, then the `Name`, `Output` and `Template` lines, each only if set. The values come from the `[project]` section of project.ini: `key = value` lines, `#` and `;` comment lines, and other sections ignored. At most 8 KB of project.ini is read. A blank row follows, then the entries.
  - **Other files.** The kind, `N bytes`, the date and time as `YYYY-MM-DD HH:MM`, and the attributes in words (`read-only, hidden, system`, only those set). It adds "It can't be read." if a source or text file couldn't be opened.
  - **When files are read.** The preview keeps what it read: the path, size, time, attributes and the number of lines read for. It reads again only when one of those changes. That happens when the selection changes, or when a reread finds the file changed, or when the column gets taller and the last read stopped early. A file is read only until there are enough lines for the column (on 80x25 that is 4 KB for most files), and never past 64 KB.
- `test/HOSTPLAT.C`: `t_fopen` and the counters `t_file_opens`, `t_file_reads` and `t_file_bytes`. `test/run.sh` and `Makefile` build KIND.C. BUILD.BAT already uses `src\*.C`. README's "so far" paragraph and SHARED.md's HOSTPLAT.C row are updated.

## The plat_pending choice
In `preview_draw`, if the selection is not the one kept and `plat_pending()` says a key is waiting, nothing is read and the column is left blank (PANEL.C has already cleared it). The next draw with no key waiting reads it. `ds_step` already skips drawing while keys wait, so in the main loop this mostly matters when a dialog draws DS beneath it while keys are queued. Either way, keys that are waiting never wait on a preview read. When keys come slowly enough to draw between them (normal key repeat), each newly selected file is read once, only until its first lines are there, and at most 64 KB.

## Tests (test first)
- With stubs in place, the suite ran 128 passed and 72 failed: every new check failed, and so did the updated Task 2 status checks. After the implementation: **200 passed, 0 failed** (`make test DE=/home/user/dosdev-editor`). shared.sh reports SCREEN.C and SYNTAX.C the same as DE's.
- Cross build: `make` with no warnings. build/DS.EXE is 440,057 bytes.
- **The test tree grows:**
  - D/PROJ/MAIN.C now holds real C (a three-line comment, then `int main(void)` with a tab-indented `return 0;`), padded with line ends to exactly 9,214 bytes, so every Task 2 size check still holds.
  - New D/TEXTS: HUGE.TXT (1 MB, all one line), README, RO.DAT (read-only), TAB.TXT, and ZERO.TXT (10 bytes with a zero byte).
  - New D/WIRE: a project with project.ini (a comment, `[project]`, `  build_on=dos` indented with no spaces, and an `[other]` section with a decoy `name`), MAIN.C and SRC/.
- **Updated Task 2 checks.** The status row now shows `Folder · Enter goes in`, `Text · 24,576 bytes · Enter opens it in DE` and `File · 3,145,728 bytes ` with no Enter text.
- **New checks:**
  - *What a file is* (37 checks). There is one name of every kind and language in both upper and lower case: MAIN.C/main.c, UTIL.H/util.h, VIEW.CPP, view.hpp, BOOT.ASM, macros.inc, start.s, GAME.PAS, unit.pp, DEMO.BAS, Makefile/MAKEFILE, rules.mak, NOTES.TXT/notes.txt, DS.INI, file_id.diz, READ.ME, README/readme, LICENSE, Copying, DS.EXE, tool.com, BUILD.BAT, run.bat, and DATA.BIN, notes.doc, README.OLD and C as `File`. Folders: LIBS, and a folder named src.c (still a folder). WIRE is a project and `C:` is a drive. The kind, the name and the Enter text are checked for each, and `kind_enter` for every kind.
  - *Status row.* `C source · 9,214 bytes · Enter opens it in DE` for MAIN.C; `DOSDev project · Enter goes in` for WIRE, with a folder icon; `1 byte`.
  - *Source/text preview.*
    - The title is the name, and the first line is `/* MAIN.C: where it starts.` at column 49, in A_COMMENT.
    - The second line is cut to the column and is still A_COMMENT, which shows the state is carried.
    - `int` is A_TYPE and `return` is A_KEYWORD.
    - A tab gives 4 spaces, at the start of TAB.TXT's line and inside MAIN.C.
    - Plain text is A_TEXT.
    - A long line stops before the frame.
    - A file named README is previewed.
  - *Reads.*
    - HUGE.TXT (1 MB, one line) shows its start, with exactly one read of exactly 65,536 bytes.
    - MAIN.C drawn again under two F2 dialogs is still one read, of 4,096 bytes (pieces, stopping at enough lines).
    - Starting in BIG opens 5 files: the selected file, plus project.ini looked for once in each of the 4 folders on the left.
    - 30 Downs: 30 reads (F0000 was still kept from the start before) and 34 opens in all. The kind checks are not repeated on each draw.
    - With all keys queued (`t_batch`), the same 30 Downs read nothing.
    - With a key waiting, a new selection is left blank and unread; once no key waits it is read once, and drawing again reads nothing more.
  - *Facts.*
    - DATA.BIN shows `File`, `3,145,728 bytes` and its date and time, has no attribute line, and is never read.
    - RO.DAT shows `read-only`.
    - ZERO.TXT shows `Text` and `10 bytes`, not `abc`, and "isn't text".
    - GFX.C (zero bytes) shows `C source` and "isn't text".
  - *Folders.* A folder's entries are listed with icons (`\x10 ANOTHER_LONG_NAME`, `  UTIL.C`); `(empty)`; `(can't be read)`; BIG shows 19 names and then `and 4,981 more`. WIRE shows `DOSDev project` in A_KEYWORD, then Name, Output and Template (not the `[other]` name), then `\x10 SRC`, `  MAIN.C` and `  project.ini`.
- **Mutation checks.** Each of these was made by hand, failed tests as shown, and was then put back:
  - The 64 KB cap raised: 1 check fails.
  - The kept preview never used: 4 fail.
  - The syntax state not carried: 1 fails.
  - plat_pending ignored: 1 fails.
  - Tabs as 1 column: 3 fail.

## Differences from the brief, and why
- **Batch files are previewed as text** (their lines, coloured as batch), not as facts. The brief's "Source or text" list doesn't name batch files, but a .BAT is a short text file, and its lines are what someone choosing between Run and Edit wants to see. It still shows "isn't text" facts if it holds a zero byte. If the strict reading is wanted, this is one line in `load()`.
- **`.CPP` and `.HPP`** are named "C++ source" and "C++ header". The brief's list of names has only C ones, and calling C++ "C source" would not be true. Their kind is still K_SOURCE.
- **New names in DS.H.** `kind_icon` is added (the one place Task 7 hooks), and so are `K_DRIVE`'s name "Drive", `panel_sel_kind`, `fs_load`, `fs_exists` and `commas`. The tab rule is "to the next multiple of 4", which gives exactly 4 spaces for a tab at the start of a line (the brief's test).
- **Folder entries in the preview** are hidden-filtered as in the lists. Task 7's hidden setting will need to pass its value to the `fs_read` in `load()` too.

## Needs a real DOS run (controller)
- Look and speed: the preview of a C file in each theme; holding Down through a folder of many source files (D:\ of a real DOSDev), and through folders with large subfolders (each folder preview reads that whole folder once, with `fs_read`).
- On DOS, `fopen` of `X:\FOLDER\project.ini` is case-insensitive (`PROJECT.INI` too); the host tests use a lowercase name.
- An empty A: with a folder selected in the drives list, or a file on a drive that is no longer ready: the critical-error handler should make `fopen` fail quietly ("It can't be read." or "(can't be read)").

## Concerns
- **The status row says what Enter will do before Enter does it.** For example, "Enter opens it in DE" on files, while Enter on a file still does nothing until Task 4. The key row still says `Enter Open` (from Task 2).
- **Large folder previews.** A folder preview reads the whole folder (all 5,000 entries for BIG) once per selection change. Across folders this is one `plat_dir` per newly selected folder. That is fine on a hard disk, but could be felt on a floppy.
- **Earlier tests that count reads.** Selecting a folder now reads it for the preview, so `t_dir_reads` counts that too. Task 2's BIG read count still holds because BIG starts on a file. A later test that counts folder reads while a folder is selected needs to allow for it.
