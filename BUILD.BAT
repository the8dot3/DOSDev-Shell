@ECHO OFF
REM DS, the DOSDev Shell: built in DOS, with DJGPP (in the Workbench).
REM Makes BUILD\DS.EXE, where the Linux build puts it.
REM src\MANUAL.H comes with the source; the Linux build makes it from DS.TXT.
REM The source files are listed in FILES.RSP (DS's in src, TK's in tk, DL's in dl), which
REM GCC reads (@FILES.RSP): a DOS command line holds 126 characters.
IF NOT EXIST BUILD\NUL MKDIR BUILD
gcc -Wall -O2 -Itk -Idl -o BUILD\DS.EXE -x c @FILES.RSP
