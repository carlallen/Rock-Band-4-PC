#!/usr/bin/env bash
# Packages what build_linux_portable.sh built, as it is shared:
#   package_linux.sh <version>                ../Releases/RB4PC-<version>-linux-x86_64.tar.gz
#   package_linux.sh --set-version <version>  writes the version to launcher/res/version.h, before the build
# The release workflow (.github/workflows/linux-release.yml) runs both, the version being the tag's.
#
# A tar.gz, not a zip: it keeps the programs executable, and Windows launchers only take a release's zip as an update.
# Linux launchers update from it, by its name's end (launcher/launcher/game.h, kLinuxArchive).
# No part of Rock Band 4 is in it.

set -euo pipefail
root="$(cd "$(dirname "$0")" && pwd)"

set_version=0
[ "${1:-}" = --set-version ] && { set_version=1; shift; }
version="${1:-}"
[[ "$version" =~ ^([0-9]+)\.([0-9]+)\.([0-9]+)(-[0-9A-Za-z.-]+)?$ ]] \
    || { echo "usage: $(basename "$0") [--set-version] <version, as 1.0.6 or 1.0.6-beta.1>" >&2; exit 2; }

if [ "$set_version" = 1 ]; then
    numbers="${BASH_REMATCH[1]}, ${BASH_REMATCH[2]}, ${BASH_REMATCH[3]}, 0"
    header="$root/launcher/res/version.h"
    sed -i -E -e "s/^(#define RECOMP_VERSION ).*[0-9]/\1$numbers/" \
        -e "s/^(#define RECOMP_VERSION_STR ).*\"/\1\"$version\"/" "$header"
    grep -qF "\"$version\"" "$header" && grep -qF "RECOMP_VERSION $numbers" "$header" \
        || { echo "the version was not written to $header" >&2; exit 1; }
    exit 0
fi

built="$root/build-linux-portable"
src="$root/src"
launcher="$root/launcher/recomp_launcher"
name="RB4PC-$version-linux-x86_64"
releases="$root/../Releases"
out="$releases/$name"

rm -rf "$out" "$out.tar.gz"
mkdir -p "$out/licenses"
install -m 755 "$built/RB4" "$built/Rock Band 4 Launcher" "$out/"
cp -r "$built/fonts" "$built/native_shaders" "$out/"
cp "$root/README_package_linux.txt" "$out/README.txt"
cp "$src/LICENSE" "$out/LICENSE.txt"
cp "$src"/LICENSES/* "$launcher"/fonts/OFL-*.txt "$out/licenses/"
cp "$launcher/LICENSE" "$out/licenses/RecompLauncher-MIT.txt"
cp "$launcher/THIRD_PARTY_NOTICES.md" "$out/licenses/RecompLauncher-THIRD_PARTY_NOTICES.md"

tar -C "$releases" --owner=0 --group=0 -czf "$out.tar.gz" "$name"
echo "$name.tar.gz: $(du -h "$out.tar.gz" | cut -f1), in $(cd "$releases" && pwd)"
