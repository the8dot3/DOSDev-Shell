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
SRC    = $(addprefix src/,MAIN.C UI.C FS.C PANEL.C KIND.C PREVIEW.C OPEN.C SYNTAX.C SCREEN.C DOS.C)

all: $(OUT)/DS.EXE

$(OUT)/DS.EXE: $(SRC) src/DS.H src/DE.H
> mkdir -p $(OUT)
> $(CC) $(CFLAGS) -o $@ -x c $(SRC)

test:
> sh test/run.sh
> if [ -n "$(DE)" ]; then sh test/shared.sh "$(DE)"; fi

clean:
> rm -rf $(OUT)

.PHONY: all test clean
