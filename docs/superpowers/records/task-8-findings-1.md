# Task 8 review, round 1: fix all (docs must be exactly true)

1. IMPORTANT: DS.TXT "Deleting in DOSDev" (and any matching line in TESTING.md, README.md, CHANGELOG.md): "`dosdev reset --overlay` brings a module's file back" is wrong; that wording came from the controller's brief and is hereby corrected. Facts, checked by the controller in a real DOSDev 0.17.1:
   - Deleting a module's file on E: (or C:) from DOS does not touch the module. DOSBox-X records the delete in your overlay as a marker file: deleting E:\BIN\VIM.BAT made ~/DOSDev/overlay/E/BIN/.DBOVERLAY_DEL_VIM.BAT, and the module's VIM.BAT was still there on Linux.
   - To bring one file back: delete that marker file on Linux (the name is .DBOVERLAY_DEL_ followed by the file's name, in the same folder under ~/DOSDev/overlay/E or ~/DOSDev/overlay/C). It is a hidden file (its name starts with a dot).
   - `dosdev reset all --overlay` (the command needs a name or `all`) clears everything DOS has written to C: and E:, which brings every deleted module file back but also removes what programs saved there, DS.INI included, and sets your settings files aside as .bak. Say this plainly as the bigger hammer.
   - D: is your real projects folder: a delete there is real.
   Rewrite the paragraph with these facts, in the manual's plain voice. Regenerate src/MANUAL.H.
2. TESTING step 9: the project summary is shown when the project FOLDER is selected in its parent, not when project.ini is selected. Fix the step.
3. TESTING step 26 and DS.TXT "The mouse": a click on a left-column entry goes up one folder and selects the clicked entry in the middle column; it does not go into the clicked folder. Reword so a new reader cannot misread it.
4. DS.TXT "What Enter does": "Each program runs in the folder you are in" is not true of F9, which runs in the project's folder. Make the sentence true.
5. README: say "GNU tar" (the Makefile uses GNU tar options).
6. Makefile ZIP recipe: remove a partial DS.ZIP before each fallback tool (7zz, then zip, then python3).
7. test/package.sh: the "The menus" topic check must look for the topic title; and the menu-label check must match each label as a whole menu item (as the manual lists it), so a missing short label (Up, Run, Mark, Copy, Edit) fails.
8. TESTING step 35 (F9 on a copied project makes MAIN.EXE): true only when the project has BUILD.BAT or build_on = dos; say which project to use (a DOSDev C or graphics project, which has BUILD.BAT) so the step works as written.
