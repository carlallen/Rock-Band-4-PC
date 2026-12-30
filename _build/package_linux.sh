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
[[ "$version" =~ ^([0-9]+)\.([0-9]+)\.([0-9]+)(\.([0-9]+))?(-[0-9A-Za-z.-]+)?$ ]] \
    || { echo "usage: $(basename "$0") [--set-version] <version, as 1.0.6, 1.0.6.1 or 1.0.6-beta.1>" >&2; exit 2; }

if [ "$set_version" = 1 ]; then
    numbers="${BASH_REMATCH[1]}, ${BASH_REMATCH[2]}, ${BASH_REMATCH[3]}, ${BASH_REMATCH[5]:-0}"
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
cp -r "$built/fonts" "$built/logos" "$built/native_shaders" "$out/"
# The song converters (build_convert_tools_linux.sh); no package without them.
for tool in forgetool/ForgeTool onyx/usr/bin/onyx; do
    [ -x "$built/$tool" ] || { echo "$built/$tool is missing: see the build's log" >&2; exit 1; }
done
cp -r "$built/forgetool" "$built/onyx" "$out/"
# Online play, without what running it here left in it (Valve's library above all: it is not ours to share).
for file in online.sh node/node somp/build/somp_server steam/build/steam_host steam/build/steam_join; do
    [ -x "$built/online/$file" ] || { echo "$built/online/$file is missing: see the build's log" >&2; exit 1; }
done
cp -r "$built/online" "$out/"
rm -f "$out/online/steam/build/libsteam_api.so"*
cp "$root/README_package_linux.txt" "$out/README.txt"
cp "$src/LICENSE" "$out/LICENSE.txt"
cp "$src"/LICENSES/* "$launcher"/fonts/OFL-*.txt "$out/licenses/"
cp "$launcher/LICENSE" "$out/licenses/RecompLauncher-MIT.txt"
cp "$launcher/THIRD_PARTY_NOTICES.md" "$out/licenses/RecompLauncher-THIRD_PARTY_NOTICES.md"

# The launcher's updater takes only files and folders (updater.cpp).
other=$(find "$out" ! -type f ! -type d)
[ -z "$other" ] || { echo "neither files nor folders, which the updater refuses: $other" >&2; exit 1; }
tar -C "$releases" --owner=0 --group=0 -czf "$out.tar.gz" "$name"
echo "$name.tar.gz: $(du -h "$out.tar.gz" | cut -f1), in $(cd "$releases" && pwd)"
