#!/usr/bin/env bash
# Builds RB4 (the game's executable) on Linux: the fork at its release commit, this project's
# patches (patches/*.patch), then the RB4Native target with clang; then the launcher
# ("Rock Band 4 Launcher", launcher/). The Linux side of build_all.ps1's steps 2 to 4;
# package_linux.sh makes the package.
#
# Needs: git, cmake, ninja, clang/clang++, and the development packages of X11, Wayland, ALSA,
# PulseAudio and udev (Ubuntu: libx11-dev libxrandr-dev libxcursor-dev libxi-dev libxext-dev
# libwayland-dev libxkbcommon-dev libasound2-dev libpulse-dev libudev-dev). For the DLC tab's song
# converters also wget, the .NET 8 SDK (dotnet-sdk-8.0) and Pango; see build_convert_tools_linux.sh.
# Output: build-linux/RB4 and build-linux/"Rock Band 4 Launcher", with fonts/, logos/, native_shaders/,
# forgetool/ and onyx/ beside them. Log: build-linux.log.
#
# build_linux_portable.sh runs it in a container of an older distribution, with these set:
#   RB4_BUILD_DIR, RB4_LAUNCHER_BUILD_DIR, RB4_BUILD_LOG  other folders and log than the above
#   RB4_PORTABLE=1  the C++ runtime linked in, so that only the C library's version matters
#   RB4_CCACHE_DIR  ccache's folder: what RB4 compiles is kept there, and what has not changed is not compiled again,
#                   even in a new checkout. Not the launcher: its fonts and art are embedded (#embed), which this
#                   ccache does not see change.
#
# No part of Rock Band 4 is built into anything here.

set -euo pipefail
root="$(cd "$(dirname "$0")" && pwd)"
src="$root/src"
build="${RB4_BUILD_DIR:-$root/build-linux}"
launcher_build="${RB4_LAUNCHER_BUILD_DIR:-$root/launcher/launcher_build_linux}"
log="${RB4_BUILD_LOG:-$root/build-linux.log}"
linker_flags=""
[ "${RB4_PORTABLE:-0}" = 1 ] && linker_flags="-static-libstdc++ -static-libgcc"
: > "$log"

say() { echo "$*" | tee -a "$log"; }
run() { "$@" >> "$log" 2>&1 || { say "FAILED: $* (see $log)"; exit 1; }; }

for tool in git cmake ninja clang clang++; do
    command -v "$tool" > /dev/null || { say "$tool was not found"; exit 1; }
done

export GIT_AUTHOR_NAME=RB4Recomp GIT_AUTHOR_EMAIL=rb4@local GIT_COMMITTER_NAME=RB4Recomp GIT_COMMITTER_EMAIL=rb4@local
if [ ! -d "$src/.git" ]; then
    say "Downloading the source (first build only)..."
    run git clone --branch rb4dx https://github.com/mothership-q/shadPS4-rb4.git "$src"
fi
cd "$src"
# As build_all.ps1 does: the patches go into an index of their own, all with one command, and src/ is then switched to the
# result, so only files that differ from the last build are written and compile again.
git am --abort > /dev/null 2>&1 || true
patches=("$root"/patches/*.patch)
say "Applying ${#patches[@]} patches..."
index="$(git rev-parse --absolute-git-dir)/rb4-index"
rm -f "$index"
run env GIT_INDEX_FILE="$index" git read-tree 39e61201
if ! GIT_INDEX_FILE="$index" git apply --cached --whitespace=nowarn "${patches[@]}" >> "$log" 2>&1; then
    # One by one, to say which.
    for patch in "${patches[@]}"; do
        GIT_INDEX_FILE="$index" git apply --cached --whitespace=nowarn "$patch" >> "$log" 2>&1 ||
            { say "$(basename "$patch") did not apply (see $log)"; exit 1; }
    done
fi
tree="$(GIT_INDEX_FILE="$index" git write-tree)"
commit="$(git commit-tree "$tree" -p 39e61201 -m 'Rock Band 4 PC')"
rm -f "$index"
run git checkout -q -f -B rb4-work "$commit"
run git clean -fdq
say "Updating the submodules..."
run git submodule update --init --recursive --depth 1

# This project's change of the game's SDL, as build_all.ps1 has it: most of it is for Windows, but SDL also learns there
# to ask RedOctane's (Stage Tour) PS4 and PS5 instruments what they are.
sdl="$src/externals/sdl3"
sdl_patch="$root/sdl3-directinput-scan.patch"
sdl_applied="$(git rev-parse --absolute-git-dir)/rb4-sdl3.patch"  # the one that is in SDL now
if ! cmp -s "$sdl_patch" "$sdl_applied" || ! git -C "$sdl" apply --reverse --check --ignore-whitespace "$sdl_patch" 2> /dev/null; then
    run git -C "$sdl" checkout -q -- .
    run git -C "$sdl" apply --ignore-whitespace "$sdl_patch"
    cp "$sdl_patch" "$sdl_applied"
fi

# libusb's udev backend (USB hotplug) needs libudev's headers; without them it is left out.
udev=ON
pkg-config --exists libudev 2> /dev/null || { udev=OFF; say "no libudev headers: USB hotplug left out"; }

cache_flags=()
if [ -n "${RB4_CCACHE_DIR:-}" ]; then
    export CCACHE_DIR="$RB4_CCACHE_DIR" CCACHE_MAXSIZE=1G CCACHE_COMPILERCHECK=content
    # ccache cannot reuse what is compiled with a precompiled header (SDL's and glslang's): without them.
    cache_flags=(-DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache
        -DCMAKE_DISABLE_PRECOMPILE_HEADERS=ON)
    run ccache -z
fi

say "Compiling RB4 (20-60 minutes the first time, less after)..."
run cmake -S "$src" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DENABLE_DISCORD_RPC=OFF \
    -DLIBUSB_ENABLE_UDEV=$udev -DCMAKE_EXE_LINKER_FLAGS="$linker_flags" "${cache_flags[@]}"
run cmake --build "$build" --parallel --target RB4Native
[ -x "$build/RB4" ] || { say "RB4 was not produced (see $log)"; exit 1; }
say "RB4 built: $build/RB4"
[ -z "${RB4_CCACHE_DIR:-}" ] || ccache -s | tee -a "$log"

say "Compiling the launcher..."
run cmake -S "$root/launcher" -B "$launcher_build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_EXE_LINKER_FLAGS="$linker_flags"
run cmake --build "$launcher_build" --parallel --target rb4_launcher
launcher="$launcher_build/Rock Band 4 Launcher"
[ -x "$launcher" ] || { say "the launcher was not produced (see $log)"; exit 1; }
cp -f "$launcher" "$build/"
# Its button glyphs and fonts are inside it; RB4's quit prompt reads the fonts (SIL OFL) from
# fonts/ beside it, since Linux has no gxnova.dll to read them from.
mkdir -p "$build/fonts"
fonts="$root/launcher/recomp_launcher/fonts"
cp -f "$fonts"/Oswald-SemiBold.ttf "$fonts"/SourceSans3-Regular.ttf "$fonts"/SourceSans3-SemiBold.ttf \
    "$fonts"/OFL-*.txt "$build/fonts/"
# And the logos it puts on the title screen and in the main menu (options.cpp's LauncherResource).
mkdir -p "$build/logos"
cp -f "$root"/launcher/res/logo_*.png "$build/logos/"
# The native renderer's shader headers (NativeRenderer/shaders/include): RB4 compiles the game's
# material shaders against them, as build_all.ps1 ships them.
mkdir -p "$build/native_shaders/include"
cp -rf "$root/../NativeRenderer/shaders/include/." "$build/native_shaders/include/"
say "launcher built: $build/Rock Band 4 Launcher"

# The DLC tab's song converters. Without them the rest works, and the tab says what is missing.
if command -v dotnet > /dev/null; then
    say "Preparing the song converters (ForgeTool, Onyx)..."
    if "$root/build_convert_tools_linux.sh" "$build" >> "$log" 2>&1; then
        say "song converters: $build/forgetool, $build/onyx"
    else
        say "WARNING: the song converters could not be prepared (see $log): custom songs will not convert"
    fi
else
    say "WARNING: no .NET SDK (dotnet): built without the song converters, custom songs will not convert"
fi
