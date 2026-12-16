#!/bin/sh
# Checks of the repository's files, not of the code:
#   - tk/ holds TK's files unchanged: their checksums are the ones in
#     tk/TK.SHA, which lists every file in tk/;
#   - with a TK folder given, they are TK's files at the commit SHARED.md
#     names;
#   - FILES.RSP lists every source file, by its exact name, and nothing
#     DS no longer has;
#   - BUILD.BAT and FILES.RSP have CR LF line ends, and BUILD.BAT's lines
#     fit in DOS's 126 characters;
#   - the files DOS sees have 8.3 names in capitals;
#   - every line of code TOUR.md quotes is in DS's or TK's files.
#   sh test/files.sh [/path/to/dosdev-toolkit]      (or: make test [TK=...])
T="$(cd "$(dirname "$0")" && pwd)"; R="$(cd "$T/.." && pwd)"; TK="$1"
W="$(mktemp -d)"; trap 'rm -rf "$W"' EXIT
bad=0; n=0
ok()   { n=$((n + 1)); }
fail() { echo "  FAIL  $1"; bad=1; }
check() { # what command...
    what="$1"; shift
    if "$@"; then ok; else fail "$what"; fi
}
cd "$R" || exit 2

# ---- tk/ ---------------------------------------------------------------------------
if (cd tk && sha256sum -c --quiet TK.SHA) > "$W/sums" 2>&1; then ok; else fail "tk/ matches tk/TK.SHA: $(cat "$W/sums")"; fi
(cd tk && find . -type f ! -name TK.SHA | sed 's|^\./||' | LC_ALL=C sort) > "$W/have"
sed 's/^[0-9a-f]*  //' tk/TK.SHA | LC_ALL=C sort > "$W/listed"
check "tk/TK.SHA lists every file in tk/, and only those" cmp -s "$W/have" "$W/listed"
commit="$(sed -n 's/^Commit: `\([0-9a-f]*\).*`$/\1/p' SHARED.md)"
check "SHARED.md names TK's commit (a line \"Commit: \`...\`\")" [ -n "$commit" ]
# Without TK's folder, tk/ is checked against tk/TK.SHA only, both in this
# repository: that finds a file changed by mistake, not one changed with
# its line in TK.SHA. With it (TK=), each file is compared with TK's own.
if [ -z "$TK" ]; then
    tknote="tk/ checked against tk/TK.SHA only, not against TK itself (make test TK=/path/to/dosdev-toolkit does that)"
elif git -C "$TK" rev-parse --git-dir >/dev/null 2>&1; then
    check "TK's commit $commit is in $TK (git fetch there?)" git -C "$TK" cat-file -e "$commit^{commit}"
    while read -r f; do
        git -C "$TK" show "$commit:$f" > "$W/theirs" 2>/dev/null || : > "$W/theirs"
        check "tk/$f is TK's $f at $commit" cmp -s "$W/theirs" "tk/$f"
    done < "$W/listed"
else                                   # a copy of TK with no history: its files as they are
    while read -r f; do
        cp "$TK/$f" "$W/theirs" 2>/dev/null || : > "$W/theirs"
        check "tk/$f is $TK's $f (no git there, so not checked against $commit)" cmp -s "$W/theirs" "tk/$f"
    done < "$W/listed"
fi

# ---- FILES.RSP --------------------------------------------------------------------
tr -d '\r' < FILES.RSP > "$W/rsp"
while read -r f; do
    check "FILES.RSP's $f is a file, with that exact name" [ -f "$f" ]
done < "$W/rsp"
for f in src/*.C tk/TK*.C dl/*.C; do
    check "FILES.RSP lists $f" grep -qxF "$f" "$W/rsp"
done

# ---- line ends ------------------------------------------------------------------------
for f in BUILD.BAT FILES.RSP; do
    lines="$(wc -l < "$f")"
    crlf="$(grep -c "$(printf '\r')\$" "$f")"
    check "$f has CR LF at the end of every line ($crlf of $lines)" [ "$lines" -gt 0 -a "$lines" = "$crlf" ]
done
long="$(tr -d '\r' < BUILD.BAT | awk 'length($0) >= 126')"
check "BUILD.BAT has no line of 126 characters or more (not: $long)" [ -z "$long" ]
check "BUILD.BAT gives GCC the list in FILES.RSP" grep -q '@FILES.RSP' BUILD.BAT

# ---- names ------------------------------------------------------------------------------
# DS's files, TK's and the tests' C files are seen by DOS: 8.3, capitals.
for f in $(find . src tk tk/host dl test -maxdepth 1 -type f \( -name '*.[CcHh]' -o -name '*.[Bb][Aa][Tt]' \
           -o -name '*.[Tt][Xx][Tt]' -o -name '*.[Rr][Ss][Pp]' -o -name '*.[Ll][Ss][Mm]' -o -name '*.SHA' \) | sort -u); do
    b="$(basename "$f")"
    check "$f has an 8.3 name in capitals" sh -c "echo '$b' | grep -qE '^[A-Z0-9_\$-]{1,8}\.[A-Z0-9]{1,3}\$'"
done

# ---- the tour's code ----------------------------------------------------------------
# Every line of code in TOUR.md (in ```c blocks, but "...") is a line of
# DS's files or TK's, as it is: the tour can't drift from the code.
cat src/*.C src/*.H tk/*.C tk/*.H tk/host/* test/DSTEST.C > "$W/code"
awk '/^```c$/ { on = 1; next } /^```$/ { on = 0 } on && $0 !~ /^ *\.\.\.$/' TOUR.md > "$W/tour"
check "TOUR.md has code to check" [ -s "$W/tour" ]
while IFS= read -r line; do
    check "TOUR.md's line is in DS's or TK's files: $line" grep -qxF -- "$line" "$W/code"
done < "$W/tour"

if [ "$bad" = 0 ]; then
    echo "files.sh: $n checks passed"
fi
[ -z "${tknote:-}" ] || echo "files.sh: note: $tknote"
exit $bad
