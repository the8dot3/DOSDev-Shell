#!/bin/sh
# DS keeps some of DE's files (the DOSDev Editor's) identical to DE's at
# commit c328330 (DE 0.7). This compares them with DE's and fails when one
# differs, unless SHARED.md lists that file as changed (and says why).
#   sh test/shared.sh /path/to/dosdev-editor
#   (or: make test DE=/path/to/dosdev-editor)
# When the DE folder is a git repository, the files are taken from that
# commit; otherwise the files in the folder are used as they are.
set -e
T="$(cd "$(dirname "$0")" && pwd)"; R="$T/.."; DE="$1"; BASE=c328330
if [ -z "$DE" ] || [ ! -d "$DE/src" ]; then
    echo "shared.sh: give the DE folder, the one with src/ in it" >&2
    exit 2
fi
W="$(mktemp -d)"; trap 'rm -rf "$W"' EXIT
bad=0
for f in src/SCREEN.C src/SYNTAX.C; do
    if git -C "$DE" cat-file -e "$BASE:$f" 2>/dev/null; then
        git -C "$DE" show "$BASE:$f" > "$W/de"; from="DE at $BASE"
    else
        cp "$DE/$f" "$W/de"; from="$DE"
    fi
    if cmp -s "$W/de" "$R/$f"; then
        echo "  same     $f (as $from)"
    elif awk -F'|' -v f="\`$f\`" '{ gsub(/ /, "", $2); gsub(/ /, "", $4) } $2 == f && $4 == "changed" { found = 1 } END { exit !found }' "$R/SHARED.md"; then
        echo "  changed  $f (SHARED.md says why)"
    else
        echo "  FAIL     $f differs from $from, and SHARED.md doesn't list it as changed"
        bad=1
    fi
done
exit $bad
