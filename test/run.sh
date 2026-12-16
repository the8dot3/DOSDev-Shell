#!/bin/sh
# DS's tests on Linux: DS's own code and TK's (tk/), driven by scripted
# keys on TK's stand-in screen (tk/host/TKHOST.C, in place of TKDOS.C),
# under the address and undefined-behaviour sanitizers. TKDOS.C itself is
# tested in TK's own repository (its tests/DOSMOCK.C).
#   sh test/run.sh      (or: make test)
set -e
T="$(cd "$(dirname "$0")" && pwd)"; D="$T/../src"; K="$T/../tk"; L="$T/../dl"; W="$(mktemp -d)"
trap 'rm -rf "$W"' EXIT
export ASAN_OPTIONS=allocator_may_return_null=1
gcc -x c -std=gnu99 -g -O1 -Wall -Wextra -Wno-missing-field-initializers -fsanitize=address,undefined \
    -DDS_NO_MAIN -DDS_TEST -DDS_TEST_CRASH -I"$D" -I"$K" -I"$L" -o "$W/dstest" \
    "$D/SYNTAX.C" "$D/FS.C" "$D/PANEL.C" "$D/WORK.C" "$D/KIND.C" "$D/PREVIEW.C" "$D/OPEN.C" "$D/OPS.C" \
    "$D/ICONS.C" "$D/CONFIG.C" "$D/MAIN.C" \
    "$L/DL.C" "$L/DLTK.C" \
    "$K/TKSCREEN.C" "$K/TKMAIN.C" "$K/TKMENU.C" "$K/TKDIALOG.C" "$K/TKFILES.C" "$K/TKINI.C" \
    "$K/host/TKHOST.C" "$T/DSTEST.C"
"$W/dstest" "$W/files" "$T/../DS.TXT"
