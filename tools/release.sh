#!/bin/sh
# DS, the DOSDev Shell - make release: the version checked everywhere it
# is written (DS.H, DS.LSM, README.md, CHANGELOG.md, TESTING.md, DS.TXT:
# test/package.sh checks them), the tests run, the packages made, and
# dist/ made from them: ds-VERSION.ddev, DS.ZIP, SHA256SUMS and ABOUT.md
# (the packages of an older version are taken out of dist/ with git rm).
# Then it prints the git commands to commit and tag it. It commits, tags
# and pushes nothing.
#   sh tools/release.sh [OUT]          (or: make release)
set -e
R="$(cd "$(dirname "$0")/.." && pwd)"; cd "$R"
OUT="${1:-build}"
v="$(sed -n 's/^#define DS_VERSION "\(.*\)"/\1/p' src/DS.H)"
echo "release: DS $v"
make -s test
make -s package OUT="$OUT"            # test/package.sh: the versions, the packages
c="$(git rev-parse --short HEAD)"
dirty="$(git status --porcelain -- src tk test Makefile BUILD.BAT FILES.RSP DS.TXT DS.LSM)"
[ -z "$dirty" ] || echo "release: note: the source has changes not committed; ABOUT.md names $c all the same"
mkdir -p dist
for f in dist/ds-*.ddev; do
    [ -f "$f" ] && [ "$f" != "dist/ds-$v.ddev" ] && git rm -q "$f" && echo "release: git rm $f"
done
cp "$OUT/ds-$v.ddev" "$OUT/DS.ZIP" dist/
(cd dist && sha256sum "ds-$v.ddev" DS.ZIP > SHA256SUMS)
cat > dist/ABOUT.md <<EOF
# DS $v, built

These are the built files of DS $v, made by \`make release\` from this
repository: the source as of commit $c, the commit before this one.

- \`ds-$v.ddev\`: the package for DOSDev. In DOSDev: Modules > Add a
  package, pick this file, then type \`DS\` in the Workbench.
- \`DS.ZIP\`: the same program laid out as a FreeDOS package, for use
  outside DOSDev.
- \`SHA256SUMS\`: the checksums of both, to check a download:
  \`sha256sum -c SHA256SUMS\`.

To build them yourself, see the README at the top of the repository.
EOF
echo "release: dist/ made:"
cat dist/SHA256SUMS
echo
echo "To commit and tag it (nothing is pushed or tagged here):"
echo "  git add dist && git commit -m \"DS $v, built: dist/ from $c\""
echo "  git tag -a v$v -m \"DS $v\""
echo "  git push && git push --tags"
