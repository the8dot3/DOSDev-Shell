# DS, the DOSDev Shell, built from Linux with a DJGPP cross compiler.
#   make          build/DS.EXE
#   make test     the host tests (DS's own code, on Linux)
#   make test DE=/path/to/dosdev-editor
#                 ... and checks that the files DS keeps identical to DE's
#                 still are (test/shared.sh, SHARED.md)
#   make clean    removes the output folder
# The compiler is found on PATH; name another with CC=. The output folder
# is OUT (build by default): make OUT=/tmp/ds-out.
# GCC takes .C for C++, so -x c says the sources are C.
.RECIPEPREFIX = >
CC     = i586-pc-msdosdjgpp-gcc
CFLAGS = -Wall -O2 -g
OUT    = build
DE     =
SRC    = $(addprefix src/,MAIN.C UI.C FS.C PANEL.C KIND.C PREVIEW.C OPEN.C OPS.C ICONS.C CONFIG.C SYNTAX.C SCREEN.C DOS.C)

all: $(OUT)/DS.EXE

$(OUT)/DS.EXE: $(SRC) src/DS.H src/DE.H $(OUT)/MANUAL.H
> mkdir -p $(OUT)
> cmp -s $(OUT)/MANUAL.H src/MANUAL.H || cp $(OUT)/MANUAL.H src/MANUAL.H
> $(CC) $(CFLAGS) -o $@ -x c $(SRC)

# The manual inside DS (F1) is DS.TXT, as C strings, as DE does it.
# src/MANUAL.H is kept in the repository, so BUILD.BAT, in DOS, has it
# too. It is made in OUT and copied over src/MANUAL.H only when its
# content differs, so building from a source folder that can't be
# written (or whose files have any times at all) never touches it.
$(OUT)/MANUAL.H: DS.TXT
> mkdir -p $(OUT)
> awk 'BEGIN { print "/* Made from DS.TXT by make: change DS.TXT, not this. */"; print "static const char *const MANUAL[] = {" } { gsub(/\r/, ""); gsub(/\\/, "\\\\"); gsub(/"/, "\\\""); print "    \"" $$0 "\"," } END { print "    0"; print "};" }' DS.TXT > $@

# The tests check that src/MANUAL.H is DS.TXT as it is now.
test: $(OUT)/MANUAL.H
> cmp -s $(OUT)/MANUAL.H src/MANUAL.H || cp $(OUT)/MANUAL.H src/MANUAL.H
> sh test/run.sh
> if [ -n "$(DE)" ]; then sh test/shared.sh "$(DE)"; fi

clean:
> rm -rf $(OUT)
# src/MANUAL.H stays: BUILD.BAT needs it, and the build makes it again when DS.TXT changes.

.PHONY: all test clean
