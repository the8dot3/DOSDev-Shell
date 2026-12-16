# DS, the DOSDev Shell, built from Linux with a DJGPP cross compiler.
#   make          build/DS.EXE
#   make test     the host tests (DS's own code, on Linux)
#   make test DE=/path/to/dosdev-editor TK=/path/to/dosdev-toolkit
#                 ... and checks that SYNTAX.C is still DE's (test/shared.sh)
#                 and that tk/ holds TK's files at the commit SHARED.md
#                 names (test/files.sh, which make test always runs)
#   make dos-test DS.EXE in real DOS (DOSBox-X): menus, sizes, a dialog,
#                 both exits and their codes (test/dos/dostest.sh says what
#                 it needs; skipped, saying why, without it)
#   make release  the versions checked, the tests, the packages, and
#                 dist/ made from them; prints the git commands to commit
#                 and tag (tools/release.sh)
#   make tk-refresh TK=/path/to/dosdev-toolkit
#                 copies TK's files into tk/ again, from that folder as it
#                 is, with new checksums, and puts TK's commit in SHARED.md
#   make package  build/ds-VERSION.ddev (VERSION is DS.H's), the package for DOSDev (Modules > Add
#                 a package), and build/DS.ZIP, the same in FreeDOS's layout
#   make clean    removes the output folder
# The compiler is found on PATH; name another with CC=. The output folder
# is OUT (build by default): make OUT=/tmp/ds-out. The source files are
# the ones FILES.RSP lists (DS's in src/, TK's in tk/, DL's in dl/), as BUILD.BAT reads
# them in DOS.
# GCC takes .C for C++, so -x c says the sources are C.
.RECIPEPREFIX = >
CC     = i586-pc-msdosdjgpp-gcc
STRIP  = i586-pc-msdosdjgpp-strip
CFLAGS = -Wall -O2 -g
OUT    = build
DE     =
TK     =
SRC   := $(shell tr -d '\r' < FILES.RSP)
HDR    = src/DS.H src/DE.H tk/TK.H dl/DL.H dl/DLTK.H
# The version is DS.H's; the packages' files carry DS.LSM's date.
VERSION := $(shell sed -n 's/^.define DS_VERSION "\(.*\)"/\1/p' src/DS.H)
DATE    := $(shell tr -d '\r' < DS.LSM | awk '$$1 == "Entered-date:" { print $$2; exit }')
# What goes in the packages as DS's source: enough to build it and test it.
PKGSRC  = src tk dl test FILES.RSP Makefile BUILD.BAT DS.LSM DS.TXT project.ini README.md SHARED.md LICENSE
PKGDEPS = $(SRC) $(HDR) src/MANUAL.H $(wildcard tk/* tk/host/* dl/* test/*) \
          FILES.RSP Makefile BUILD.BAT DS.LSM DS.TXT project.ini README.md SHARED.md LICENSE
DDEV    = $(OUT)/ds-$(VERSION).ddev

all: $(OUT)/DS.EXE

$(OUT)/DS.EXE: $(SRC) $(HDR) $(OUT)/MANUAL.H FILES.RSP
> mkdir -p $(OUT)
> cmp -s $(OUT)/MANUAL.H src/MANUAL.H || cp $(OUT)/MANUAL.H src/MANUAL.H
> $(CC) $(CFLAGS) -Itk -Idl -o $@ -x c $(SRC)

# The manual inside DS (F1) is DS.TXT, as C strings, as DE does it.
# src/MANUAL.H is kept in the repository, so BUILD.BAT, in DOS, has it
# too. It is made in OUT and copied over src/MANUAL.H only when its
# content differs, so building from a source folder that can't be
# written (or whose files have any times at all) never touches it.
$(OUT)/MANUAL.H: DS.TXT
> mkdir -p $(OUT)
> awk 'BEGIN { print "/* Made from DS.TXT by make: change DS.TXT, not this. */"; print "static const char *const MANUAL[] = {" } { gsub(/\r/, ""); gsub(/\\/, "\\\\"); gsub(/"/, "\\\""); print "    \"" $$0 "\"," } END { print "    0"; print "};" }' DS.TXT > $@

# The tests check that src/MANUAL.H is DS.TXT as it is now. When the
# package is there, they check it too (test/package.sh).
test: $(OUT)/MANUAL.H
> cmp -s $(OUT)/MANUAL.H src/MANUAL.H || cp $(OUT)/MANUAL.H src/MANUAL.H
> sh test/run.sh
> sh test/files.sh $(TK)
> if [ -n "$(DE)" ]; then sh test/shared.sh "$(DE)"; fi
> if [ -f $(DDEV) ] && [ -f $(OUT)/DS.ZIP ]; then sh test/package.sh $(OUT); fi

# The packages hold DS.EXE without its debugging information; the build's
# own keeps it, for GDB. If strip can't run (it doesn't on every Linux),
# the packages get DS.EXE as it is, which works the same, and make says so.
package: $(DDEV) $(OUT)/DS.ZIP
> sh test/package.sh $(OUT)
> @echo "$(DDEV) is ready: add it with Modules > Add a package."

$(OUT)/pkg/DS.EXE: $(OUT)/DS.EXE
> mkdir -p $(OUT)/pkg
> cp $(OUT)/DS.EXE $@.tmp
> if $(STRIP) $@.tmp 2>/dev/null; then :; else cp $(OUT)/DS.EXE $@.tmp; echo "strip ($(STRIP)) did not run: the packages hold DS.EXE with its debugging information."; fi
> mv $@.tmp $@

# The .ddev, as DOSDev's docs/PACKAGES.md (section 7) makes one by hand:
# a gzip tar of one folder, ds/, with module.ini first and package.sha256
# (the SHA-256 of every other file) second. DS.EXE goes on E:\BIN, the
# manual and the licence in Docs, the source in Docs > sources. The names
# are sorted, and owners, modes and times are fixed, so two builds of the
# same files can be compared (dosdev inspect).
$(DDEV): $(OUT)/pkg/DS.EXE $(PKGDEPS)
> rm -rf $(OUT)/ddev $@
> mkdir -p $(OUT)/ddev/ds/drive-e/BIN $(OUT)/ddev/ds/docs/DS $(OUT)/ddev/ds/docs/sources/DS
> printf '%s\n' '[module]' 'format = 1' 'id = ds' 'name = DS, the DOSDev Shell' 'category = dos-tools' \
    'description = DS, a file navigator for DOS: folders in three columns with a preview, opens files in DE, runs programs, copies and moves. E:\BIN\DS.EXE; type DS in the Workbench.' \
    'version = $(VERSION)' 'origin = yours' 'order = 45' '' \
    '[package]' 'contents = full' 'author = DOSDev' 'license = GPL version 2 or later' > $(OUT)/ddev/ds/module.ini
> cp $(OUT)/pkg/DS.EXE $(OUT)/ddev/ds/drive-e/BIN/DS.EXE
> cp DS.TXT LICENSE $(OUT)/ddev/ds/docs/DS/
> tar -cf - $(PKGSRC) | (cd $(OUT)/ddev/ds/docs/sources/DS && tar -xf -)
> cd $(OUT)/ddev && find ds -type d -exec chmod 755 {} + && find ds -type f -exec chmod 644 {} + && find ds -name '*.sh' -exec chmod 755 {} +
> cd $(OUT)/ddev/ds && find . -type f ! -name package.sha256 | sed 's|^\./||' | LC_ALL=C sort | xargs sha256sum > package.sha256
> cd $(OUT)/ddev && { echo ds/module.ini; echo ds/package.sha256; find ds ! -path ds ! -path ds/module.ini ! -path ds/package.sha256 | LC_ALL=C sort; } > files.list
> cd $(OUT)/ddev && tar --no-recursion --format=ustar --owner=0 --group=0 --numeric-owner --mtime='$(DATE) 00:00:00 UTC' -cf - -T files.list | gzip -n -9 > ds.part
> mv $(OUT)/ddev/ds.part $@
> rm -rf $(OUT)/ddev

# DS.ZIP, laid out as FreeDOS packages are (and as DE.ZIP is): APPINFO\DS.LSM
# describes it, BIN\DS.EXE, the manual and licence in DOC\DS, the source in
# SOURCE\DS. It needs a zip tool: 7zz, zip or python3.
$(OUT)/DS.ZIP: $(OUT)/pkg/DS.EXE $(PKGDEPS)
> rm -rf $(OUT)/zip $@
> mkdir -p $(OUT)/zip/APPINFO $(OUT)/zip/BIN $(OUT)/zip/DOC/DS $(OUT)/zip/SOURCE/DS
> cp DS.LSM $(OUT)/zip/APPINFO/
> cp $(OUT)/pkg/DS.EXE $(OUT)/zip/BIN/
> cp DS.TXT LICENSE $(OUT)/zip/DOC/DS/
> tar -cf - $(PKGSRC) | (cd $(OUT)/zip/SOURCE/DS && tar -xf -)
# A tool that fails may leave part of a zip, so each one after it starts
# from nothing.
> cd $(OUT)/zip && { 7zz a -tzip -bso0 -bsp0 ../DS.ZIP APPINFO BIN DOC SOURCE >/dev/null 2>&1 \
    || { rm -f ../DS.ZIP; zip -qrX ../DS.ZIP APPINFO BIN DOC SOURCE 2>/dev/null; } \
    || { rm -f ../DS.ZIP; python3 -m zipfile -c ../DS.ZIP APPINFO BIN DOC SOURCE; }; }
> rm -rf $(OUT)/zip

# TK's files, copied in again: TK.H, the TK*.C files and host/. The old
# ones go first, so a file TK no longer has does not stay behind.
tk-refresh:
> @if [ -z "$(TK)" ] || [ ! -f "$(TK)/TK.H" ]; then echo "Say where TK is: make tk-refresh TK=/path/to/dosdev-toolkit"; exit 2; fi
> rm -f tk/TK.H tk/TK*.C tk/host/TKHOST.C tk/host/TKTEST.H
> mkdir -p tk/host
> cp "$(TK)/TK.H" "$(TK)"/TK*.C tk/
> cp "$(TK)/host/TKHOST.C" "$(TK)/host/TKTEST.H" tk/host/
> cd tk && sha256sum TK.H TK*.C host/TKHOST.C host/TKTEST.H > TK.SHA
> c="$$(git -C "$(TK)" rev-parse HEAD 2>/dev/null || echo unknown)"; \
  if [ -n "$$(git -C "$(TK)" status --porcelain 2>/dev/null)" ]; then c="$$c, with changes not committed"; fi; \
  sed "s|^Commit: .*|Commit: \`$$c\`|" SHARED.md > SHARED.tmp && mv SHARED.tmp SHARED.md
> @grep '^Commit: ' SHARED.md
> sh test/files.sh

clean:
> rm -rf $(OUT)
# src/MANUAL.H stays: BUILD.BAT needs it, and the build makes it again when DS.TXT changes.

dos-test: $(OUT)/DS.EXE
> sh test/dos/dostest.sh $(OUT)/DS.EXE

release:
> sh tools/release.sh $(OUT)

.PHONY: all test package dos-test release tk-refresh clean
