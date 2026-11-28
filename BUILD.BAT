@ECHO OFF
REM DS, the DOSDev Shell: built in DOS, with DJGPP (in the Workbench).
REM Makes BUILD\DS.EXE, where the Linux build puts it.
REM src\MANUAL.H comes with the source; the Linux build makes it from DS.TXT.
REM (src\*.C: a DOS command line holds 127 characters, not every name.)
IF NOT EXIST BUILD\NUL MKDIR BUILD
gcc -Wall -O2 -o BUILD\DS.EXE -x c src\*.C
