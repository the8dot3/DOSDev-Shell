# DS 0.1: what every task must respect (read with your task brief)

Project: DS, the DOSDev Shell, a text-mode file navigator for DOS that looks graphical. Repository /home/user/dosdev-shell, branch claude/charming-turing-ul7ctz. It starts from the non-editor parts of DE (the DOSDev Editor), whose source is read-only reference at /home/user/dosdev-editor (commit 5f6fe6a): src/DE.H, DOS.C, SCREEN.C, DIALOG.C, HELP.C, SYNTAX.C, Makefile, test/ (HOSTPLAT.C, DETEST.C, run.sh, stubs/). Never modify /home/user/dosdev-editor or /home/user/DOSDev.

## Global constraints (from the plan)
- Version: DS 0.1. Command DS, program DS.EXE. Licence GPL version 2 or later.
- Compiler flags as DE: -Wall -O2 -g; sources are C99 in files named .C, compiled with -x c. Needs a 386 and CWSDPMI, as DE.
- DOS side: 8.3 names for DOS-visible files, CRLF in .BAT files, command lines under 127 characters.
- SCREEN.C and SYNTAX.C stay byte-identical to DE's at 5f6fe6a unless SHARED.md records a reason; test/shared.sh compares them. DOS.C, the dialog/menu/help code and the host platform are forks and may change freely.
- Nothing is deleted or written over without a question first. A copy is written under a temporary name and renamed when complete. A failed operation leaves the original untouched and says which file and why.
- Character shapes, the screen mode and the 16 colours are restored on exit, before starting any program, and on a crash.
- No network, no new dependencies. Works with no mouse, with no DOSDev (DOSDEV_PALETTE unset: Borland blue), and on a display that cannot redefine character shapes.
- Wording everywhere (screens, DS.TXT, README, comments): plain and professional, short sentences, readable by someone new to programming, no marketing words; every claim true of the code. No emoji.
- Commit after the task on branch claude/charming-turing-ul7ctz; do not push; never touch main.

## Rulings made before the start (they override the brief where they differ)
- Ctrl+C is the Copy key and Ctrl+Break must not end DS: the DOS side ignores SIGINT and turns break checking off, as DE's DOS.C does. Crash handlers are for SIGSEGV, SIGFPE, SIGABRT and SIGILL only.
- Space always marks; the find text never contains a space. While a find text is active, Backspace removes its last character; otherwise Backspace goes up a folder.
- Drives are picked with F2 (a short list), not Alt+letter: Alt+F/E/G/V/H open menus.
- The controller (not you) runs every step marked "controller, real" (DOSBox-X on a virtual screen, a real DOSDev). You do the test-first steps and the cross build.

## Tools in this session
- Host tests: gcc with -fsanitize=address,undefined (as DE's test/run.sh).
- DJGPP cross compiler: add to PATH  /tmp/claude-0/-home-user-DOSDev/db314bde-0947-54b3-8dbb-de6ffb551c7d/scratchpad/real/payload/modules/djgpp-cross/linux/bin  (i586-pc-msdosdjgpp-gcc works; its ar does not run on this host, so don't make libraries; strip may or may not run: tolerate failure as DE's Makefile does).
- No network installs. No DOSBox-X for you; say what still needs a real DOS run in your report.

## How to work
- Test first: write or extend the test, run it and see it fail for the right reason, then implement, then see it pass. Run the whole suite (make test DE=/home/user/dosdev-editor) and the cross build (make) before reporting; report honest numbers.
- Do not dispatch subagents. Do not review your own work with another agent.
- Keep files focused as the plan's file table says. Follow DE's code style (look at its files).
- Write your full report to the report file named in your dispatch: what you built, tests added and their results, anything that differs from the brief and why, what needs a real DOS run, concerns. Reply with only: status (DONE / DONE_WITH_CONCERNS / NEEDS_CONTEXT / BLOCKED), commit ids, one line of test results, concerns.
