#!/bin/sh
# DS's tests on Linux: DS's own code, driven by scripted keys, under the
# address and undefined-behaviour sanitizers. DOS.C is only type-checked,
# against stand-ins for DJGPP's headers (stubs/).
#   sh test/run.sh      (or: make test)
set -e
T="$(cd "$(dirname "$0")" && pwd)"; D="$T/../src"; W="$(mktemp -d)"
gcc -x c -std=gnu99 -Wall -Wextra -fsyntax-only -I"$T/stubs" -I"$D" "$D/DOS.C"
gcc -x c -std=gnu99 -g -O1 -Wall -Wextra -fsanitize=address,undefined -DDS_NO_MAIN -DDS_TEST -DDS_TEST_CRASH -I"$D" -o "$W/dstest" \
    "$D/SYNTAX.C" "$D/SCREEN.C" "$D/UI.C" "$D/FS.C" "$D/PANEL.C" "$D/WORK.C" "$D/KIND.C" "$D/PREVIEW.C" "$D/OPEN.C" "$D/OPS.C" "$D/ICONS.C" "$D/CONFIG.C" "$D/MAIN.C" "$T/HOSTPLAT.C" "$T/DSTEST.C"
"$W/dstest" "$W/files" "$T/../DS.TXT"
rm -rf "$W"
