#!/bin/sh
# Checks the package that "make package" made: OUT/ds-VERSION.ddev, for
# DOSDev (Modules > Add a package), and OUT/DS.ZIP, in the FreeDOS layout.
#   sh test/package.sh [OUT]      (OUT is build by default)
# make package runs it, and make test does too when the .ddev is there.
# It needs tar, gzip, sha256sum, and one of unzip, 7zz or python3.
set -e
T="$(cd "$(dirname "$0")" && pwd)"; R="$T/.."; OUT="${1:-$R/build}"
VERSION="$(sed -n 's/^#define DS_VERSION "\(.*\)"/\1/p' "$R/src/DS.H")"
PKG="$OUT/ds-$VERSION.ddev"; ZIP="$OUT/DS.ZIP"
W="$(mktemp -d)"; trap 'rm -rf "$W"' EXIT
bad=0; n=0
ok()   { n=$((n + 1)); }
fail() { echo "  FAIL     $1"; bad=1; }
check() { # what command...
    what="$1"; shift
    if "$@"; then ok; else fail "$what"; fi
}

[ -f "$PKG" ] || { echo "package.sh: there's no $PKG (make package makes it)" >&2; exit 2; }
[ -f "$ZIP" ] || { echo "package.sh: there's no $ZIP (make package makes it)" >&2; exit 2; }

# The version is the same everywhere it is written.
lsm="$(tr -d '\r' < "$R/DS.LSM" | awk '$1 == "Version:" { print $2; exit }')"
check "DS.LSM's version ($lsm) is DS.H's ($VERSION)" [ "$lsm" = "$VERSION" ]
readme="$(sed -n 's/^This is DS \([0-9.]*\)\..*/\1/p' "$R/README.md")"
check "README.md's version ($readme) is DS.H's ($VERSION)" [ "$readme" = "$VERSION" ]
news="$(sed -n 's/^## \([0-9.]*\)$/\1/p' "$R/CHANGELOG.md" | head -n 1)"
check "CHANGELOG.md's first entry ($news) is DS.H's version ($VERSION)" [ "$news" = "$VERSION" ]
testing="$(sed -n '1s/^# Testing DS \([0-9.]*\) by hand$/\1/p' "$R/TESTING.md")"
check "TESTING.md is for DS.H's version ($testing)" [ "$testing" = "$VERSION" ]
manual="$(tr -d '\r' < "$R/DS.TXT" | sed -n 's/^Version \([0-9.]*\)\. .*/\1/p' | head -n 1)"
check "DS.TXT's version ($manual) is DS.H's ($VERSION)" [ "$manual" = "$VERSION" ]

# The .ddev: module.ini first, the checksums second, all inside ds/.
tar -tzf "$PKG" > "$W/list"
check "the first member is ds/module.ini (it is $(sed -n 1p "$W/list"))" [ "$(sed -n 1p "$W/list")" = ds/module.ini ]
check "the second member is ds/package.sha256 (it is $(sed -n 2p "$W/list"))" [ "$(sed -n 2p "$W/list")" = ds/package.sha256 ]
out="$(awk '$0 !~ /^ds\// || $0 ~ /(^|\/)\.\.(\/|$)/' "$W/list")"
check "every name is inside ds/ (not: $out)" [ -z "$out" ]
out="$(tar -tvzf "$PKG" | awk '{ c = substr($1, 1, 1) } c != "-" && c != "d"')"
check "only files and folders, no links or devices (not: $out)" [ -z "$out" ]
out="$(sort "$W/list" | uniq -d)"
check "no name is in it twice (not: $out)" [ -z "$out" ]

mkdir "$W/x"; tar -xzf "$PKG" -C "$W/x"; P="$W/x/ds"
if (cd "$P" && sha256sum -c --quiet package.sha256) > "$W/sums" 2>&1; then ok; else fail "the checksums match: $(cat "$W/sums")"; fi
(cd "$P" && find . -type f ! -name package.sha256 | sed 's|^\./||' | LC_ALL=C sort) > "$W/files"
sed 's/^[0-9a-f]*  //' "$P/package.sha256" | LC_ALL=C sort > "$W/listed"
check "package.sha256 lists every other file, and only those" cmp -s "$W/files" "$W/listed"

# module.ini says what the brief says, word for word.
cat > "$W/want" <<'EOF'
format = 1
id = ds
name = DS, the DOSDev Shell
category = dos-tools
description = DS, a file navigator for DOS: folders in three columns with a preview, opens files in DE, runs programs, copies and moves. E:\BIN\DS.EXE; type DS in the Workbench.
origin = yours
order = 45
EOF
echo "version = $VERSION" >> "$W/want"
check "module.ini starts with [module]" [ "$(sed -n 1p "$P/module.ini")" = "[module]" ]
while IFS= read -r line; do
    key="${line%% =*}"
    got="$(grep "^$key = " "$P/module.ini" || true)"
    check "module.ini has \"$line\" (it has \"$got\")" [ "$got" = "$line" ]
done < "$W/want"

# What it holds.
for f in drive-e/BIN/DS.EXE docs/DS/DS.TXT docs/DS/LICENSE docs/sources/DS/Makefile docs/sources/DS/BUILD.BAT \
         docs/sources/DS/DS.LSM docs/sources/DS/DS.TXT docs/sources/DS/project.ini docs/sources/DS/LICENSE \
         docs/sources/DS/src/MAIN.C docs/sources/DS/src/MANUAL.H docs/sources/DS/test/run.sh \
         docs/sources/DS/FILES.RSP docs/sources/DS/tk/TK.H docs/sources/DS/tk/TK.SHA docs/sources/DS/tk/TKDOS.C; do
    check "the package has ds/$f" [ -f "$P/$f" ]
done
check "the package's DS.TXT is DS.TXT" cmp -s "$P/docs/DS/DS.TXT" "$R/DS.TXT"
check "the package's LICENSE is LICENSE" cmp -s "$P/docs/DS/LICENSE" "$R/LICENSE"
for f in "$R"/src/*; do
    check "the package's source has $(basename "$f") as it is" cmp -s "$P/docs/sources/DS/src/$(basename "$f")" "$f"
done
out="$(cd "$P/docs/sources/DS" && find . -name build -o -name .git -o -name '.superpowers')"
check "the source has no build output or git folder (not: $out)" [ -z "$out" ]
check "BUILD.BAT keeps its CRLF line ends" grep -q "$(printf '\r')\$" "$P/docs/sources/DS/BUILD.BAT"

# The manual inside DS.EXE is DS.TXT: its first line is there.
first="$(head -n 1 "$R/DS.TXT" | tr -d '\r')"
if command -v strings >/dev/null 2>&1; then
    strings "$P/drive-e/BIN/DS.EXE" > "$W/strings"
else
    tr -c '[:print:]' '\n' < "$P/drive-e/BIN/DS.EXE" > "$W/strings"
fi
check "DS.EXE holds the manual's first line ($first)" grep -qxF "$first" "$W/strings"
check "DS.EXE holds its version (DOSDev Shell $VERSION)" grep -qF "DOSDev Shell $VERSION" "$W/strings"
check "DS.EXE is a DOS program (MZ)" [ "$(head -c 2 "$P/drive-e/BIN/DS.EXE")" = MZ ]

# DS.ZIP: the FreeDOS layout.
if command -v unzip >/dev/null 2>&1; then
    unzip -Z1 "$ZIP" > "$W/zip"
elif command -v 7zz >/dev/null 2>&1; then
    7zz l -slt "$ZIP" | sed -n 's/^Path = //p' | sed 1d > "$W/zip"
else
    python3 -c 'import sys, zipfile; print("\n".join(zipfile.ZipFile(sys.argv[1]).namelist()))' "$ZIP" > "$W/zip"
fi
for f in APPINFO/DS.LSM BIN/DS.EXE DOC/DS/DS.TXT DOC/DS/LICENSE SOURCE/DS/Makefile SOURCE/DS/BUILD.BAT \
         SOURCE/DS/DS.LSM SOURCE/DS/DS.TXT SOURCE/DS/src/MAIN.C; do
    check "DS.ZIP has $f" grep -qxF "$f" "$W/zip"
done
out="$(sed 's|/.*||' "$W/zip" | sort -u | grep -vx 'APPINFO\|BIN\|DOC\|SOURCE' || true)"
check "DS.ZIP has only APPINFO, BIN, DOC and SOURCE at its top (not: $out)" [ -z "$out" ]

# The manual names every menu item. Each command in DS.H's list is either
# an item in MAIN.C's menu tables (its label, without the ~ marks and a
# "..." at its end), or one of the few added as a menu opens (Go's). The label must be one of the items the
# manual's topic "The menus" lists, as a whole: a line of its table
# ("  About DS   ..."), or one of a list such as "File has Open (as
# Enter), Edit (F4: ...), Run ... and Exit (Alt+X)." (lines joined; what
# is in brackets is left out; items are split at ", " and " and ").
sed -n '/---- commands:/,/^};/p' "$R/src/DS.H" | sed -n '/^enum {/,/^};/p' | sed 's|/\*.*\*/||' |
    grep -o 'C_[A-Z0-9_]*' | sort -u > "$W/cmds"
check "DS.H lists the commands (C_OPEN is among them)" grep -qx C_OPEN "$W/cmds"
awk '{ while (match($0, /\{ "[^"]*", "[^"]*", [^,{}]*, C_[A-Z0-9_]+, NULL, NULL \}/)) {
         s = substr($0, RSTART, RLENGTH); $0 = substr($0, RSTART + RLENGTH)
         split(s, q, "\""); c = s; sub(/, NULL, NULL \}$/, "", c); sub(/.*, /, "", c)
         l = q[2]; gsub(/~/, "", l); sub(/\.\.\.$/, "", l); print c " " l } }' "$R/src/MAIN.C" > "$W/items"
# Added as Go opens (MAIN.C, build_go): Up, each drive, Go to a folder by
# name, and Your projects.
grep -q '"~U~p"' "$R/src/MAIN.C" && echo "C_UP Up" >> "$W/items"
# TK's two ways out (TK_EXIT_ITEMS): the manual calls them Exit.
grep -q 'TK_EXIT_ITEMS(C_EXIT)' "$R/src/MAIN.C" && echo "C_EXIT Exit" >> "$W/items"
grep -q '"~G~o to a folder by name"' "$R/src/MAIN.C" && echo "C_GOTO Go to a folder by name" >> "$W/items"
grep -q '"~Y~our projects"' "$R/src/MAIN.C" && echo "C_PROJECTS Your projects" >> "$W/items"
tr -d '\r' < "$R/DS.TXT" > "$W/ds.txt"
check "DS.TXT has the topic \"The menus\"" \
    awk 'prev == "The menus" && /^-+$/ { f = 1 } { prev = $0 } END { exit !f }' "$W/ds.txt"
awk '/^The menus$/ { on = 1; next } /^Working with files$/ { on = 0 } on' "$W/ds.txt" > "$W/menus"
awk '/^  [^ ]/ { l = substr($0, 3); i = index(l, "  "); if (i) print substr(l, 1, i - 1) }' "$W/menus" > "$W/listed"
tr '\n' ' ' < "$W/menus" | tr -s ' ' | awk '{
    t = $0; gsub(/ ?\([^)]*\)/, "", t)
    while ((i = index(t, " has ")) > 0) {
        t = substr(t, i + 5); e = index(t, ". "); if (!e) e = length(t) + 1
        part = substr(t, 1, e - 1); t = substr(t, e)
        gsub(/, and /, "|", part); gsub(/, /, "|", part); gsub(/ and /, "|", part)
        n = split(part, v, "|"); for (k = 1; k <= n; k++) print v[k] } }' >> "$W/listed"
while read -r c; do
    case "$c" in
    C_NONE|C_DRIVE) continue ;;                        # not an item; the drives are letters
    C_CRASH) continue ;;                               # only in a test build
    esac
    label="$(awk -v c="$c" '$1 == c { $1 = ""; sub(/^ /, ""); print; exit }' "$W/items")"
    if [ -z "$label" ]; then
        fail "$c has no menu item in MAIN.C"
        continue
    fi
    check "the manual lists $c's item, \"$label\", in \"The menus\"" grep -qxF "$label" "$W/listed"
done < "$W/cmds"

if [ "$bad" = 0 ]; then
    echo "package.sh: $n checks passed ($(basename "$PKG"), DS.ZIP)"
else
    echo "package.sh: if DS changed since the package was made, make package makes it again."
fi
exit $bad
