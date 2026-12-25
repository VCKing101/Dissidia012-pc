#!/usr/bin/env bash
# Builds, tests and packs the Mac app (Apple Silicon), on a Mac:
#
#   tools/port/macos_build.sh [--jobs N] [--version VERSION]
#
# It is the installer build (port/CMakeLists.txt, D012_INSTALLER_BUILD): no game
# file is read and none may be on the machine. .github/workflows/macos.yml runs
# it on GitHub's Macs; docs/port/macos.md says what that does and does not show.
#
# Needs Apple's Command Line Tools or Xcode, and from Homebrew: cmake ninja
# glslang vulkan-headers vulkan-loader. Everything it makes goes to
# build/macos/: PortableKit (the pinned commit with port/portablekit-patches), the
# build, and release/dist/ with the .zip, the one file for players and for
# RecompLauncher (no disk image, so nobody has to choose).
set -euo pipefail

repo="$(cd "$(dirname "$0")/../.." && pwd)"
work="${D012_MACOS_WORK:-$repo/build/macos}"
jobs="$(sysctl -n hw.ncpu)"
version="$(tr -d ' \r\n' < "$repo/tools/port/release-version.txt")"
while [[ $# -gt 0 ]]; do
    case "$1" in
        --jobs) jobs="${2:?--jobs needs a value}"; shift 2 ;;
        --version) version="${2:?--version needs a value}"; shift 2 ;;
        *) echo "unknown option $1" >&2; exit 2 ;;
    esac
done
[[ "$(uname -sm)" == "Darwin arm64" ]] || { echo "error: this needs an Apple Silicon Mac" >&2; exit 1; }

# PortableKit's commit that port/portablekit-patches start from.
kit_commit=33800c4060c53f3233e08f8ab2cc4590a0872063
kit="$work/PortableKit"
build="$work/build"
export PORTABLEKIT_RELEASE_WORK="$work/release"
deps="$PORTABLEKIT_RELEASE_WORK/deps"
sources="$PORTABLEKIT_RELEASE_WORK/sources"
deps_build="$PORTABLEKIT_RELEASE_WORK/deps-build"
mkdir -p "$work" "$deps" "$sources" "$deps_build"

step() { printf '\n=== %s\n' "$*"; }

step "PortableKit with the port's patches"
patches="$(cat "$repo"/port/portablekit-patches/0*.patch | shasum -a 256 | cut -d' ' -f1)"
if [[ "$(cat "$work/.kit.stamp" 2>/dev/null)" != "$kit_commit $patches" ]]; then
    rm -rf "$kit"
    git init -q "$kit"
    git -C "$kit" fetch -q --depth 1 https://github.com/TeamGDB/PortableKit.git "$kit_commit"
    git -C "$kit" checkout -q FETCH_HEAD
    git -C "$kit" -c core.autocrlf=false -c user.name=build -c user.email=build@localhost \
        am -q --keep-cr --whitespace=nowarn "$repo"/port/portablekit-patches/0*.patch
    echo "$kit_commit $patches" > "$work/.kit.stamp"
fi
git -C "$kit" log -1 --format='%s'
# shellcheck source=/dev/null
source "$kit/packaging/sources.sh"
target="$MACOS_DEPLOYMENT_TARGET"

# The release script's own SDL3, built here first so the program is made
# against the version it ships with. Same steps and stamp, so the script keeps it.
sdl_stamp="$SDL3_VERSION $SDL3_SHA256 $target"
if [[ "$(cat "$deps/.sdl3.stamp" 2>/dev/null)" != "$sdl_stamp" ]]; then
    step "SDL3 $SDL3_VERSION"
    archive="$sources/SDL3-$SDL3_VERSION.tar.gz"
    curl -fsSL -o "$archive" "$SDL3_URL"
    echo "$SDL3_SHA256  $archive" | shasum -a 256 -c -
    rm -rf "$deps_build/SDL3-$SDL3_VERSION" "$deps_build/sdl3-build"
    tar -xzf "$archive" -C "$deps_build"
    cmake -S "$deps_build/SDL3-$SDL3_VERSION" -B "$deps_build/sdl3-build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_INSTALL_PREFIX="$deps" -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_OSX_ARCHITECTURES=arm64 \
        -DCMAKE_OSX_DEPLOYMENT_TARGET="$target" -DCMAKE_INSTALL_NAME_DIR=@rpath \
        -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF
    cmake --build "$deps_build/sdl3-build" -j "$jobs"
    cmake --install "$deps_build/sdl3-build"
    echo "$sdl_stamp" > "$deps/.sdl3.stamp"
fi

step "Building the port"
# No path of this machine in the program: the release script refuses one.
map="-ffile-prefix-map=$work=. -ffile-prefix-map=$repo=."
# FFmpeg is built during this step and keeps its options as text in its
# libraries, so the same map reaches it through clang's own variable instead
# (Apple's clang puts the full path of bytestream.h in libavcodec).
CCC_OVERRIDE_OPTIONS="# +-ffile-prefix-map=$work=. +-Qunused-arguments" \
cmake -S "$repo/port" -B "$build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DPORTABLEKIT_RELEASE=ON \
    -DD012_INSTALLER_BUILD=ON \
    -DPORTABLEKIT_FFMPEG=bundled \
    -DCMAKE_OSX_ARCHITECTURES=arm64 \
    -DCMAKE_OSX_DEPLOYMENT_TARGET="$target" \
    -DCMAKE_PREFIX_PATH="$deps;$(brew --prefix)" \
    -DCMAKE_C_FLAGS="$map" -DCMAKE_CXX_FLAGS="$map" \
    -DD012_PORTABLEKIT_DIR="$kit"
# Every error of a run, not only the first.
cmake --build "$build" -j "$jobs" -- -k 0

step "The port's tests"
ctest --test-dir "$build" --output-on-failure --timeout 300

step "Packing the app"
# RecompLauncher reads this one beside the app; the other systems' downloads
# keep the file at the repository's root.
python3 "$repo/tools/port/macos_app/launcher_manifest.py" "$repo/recomplauncher.json" "$work/recomplauncher.json"
packed=1
PORTABLEKIT_CHECK_SDK="$(xcrun --sdk macosx --show-sdk-path)" \
    bash "$kit/scripts/release_macos.sh" --game "$repo" --packaging "$repo/tools/port/macos_app" \
    --version "$version" --jobs "$jobs" --zip --no-dmg \
    --notices "$repo/port/fonts/GoudyBookletter1911-OFL.txt" \
    --notices "$repo/port/fonts/Cinzel-OFL.txt" --notices "$repo/port/fonts/Barlow-OFL.txt" \
    --extra "$work/recomplauncher.json" \
    "$build" || packed=0
if [[ $packed -eq 0 && -d "$PORTABLEKIT_RELEASE_WORK/stage/Dissidia012.app" ]]; then
    # What the script's check for this machine's paths found, and where it is
    # in the file; the app itself is made by then, so the checks below still run.
    step "Not packed: this machine's paths in the app"
    find "$PORTABLEKIT_RELEASE_WORK/stage/Dissidia012.app" -type f | while IFS= read -r file; do
        found="$(LC_ALL=C strings -a -t x "$file" | grep -F -e "$HOME" -e "/$(id -un)/" -e "$repo" | head -20 || true)"
        [[ -n "$found" ]] || continue
        printf '%s\n%s\n' "$file" "$found"
        otool -l "$file" | grep -E '^ *(sectname|segname|offset|size|fileoff|filesize|symoff|stroff|strsize) ' | paste - - - - | head -40
        nm -ap "$file" | grep -F "$HOME" | head -10 || true
    done
fi

step "The packed app makes and loads code"
app="$PORTABLEKIT_RELEASE_WORK/stage/Dissidia012.app/Contents/MacOS"
# Starts the program with the libraries in the app, and compiles with this
# Mac's own tools as the first start does, without a disc.
"$app/Dissidia012" --compile-game --check-compiler
# The recompiler starts (it answers with its usage; 126 and up is a program
# that could not run).
code=0
"$app/psp_recomp" --help > /dev/null 2>&1 || code=$?
[[ $code -lt 126 ]] || { echo "error: psp_recomp does not start ($code)" >&2; exit 1; }
[[ $packed -eq 1 ]] || { echo "error: the app was not packed (see above)" >&2; exit 1; }

step "The zip, unpacked by hand and started from a read-only place"
# Finder's double-click unpacks as ditto does. macOS runs a downloaded app that
# is still in Downloads from a read-only copy (App Translocation); a read-only
# volume stands in for that here, as only a real download gets the real one.
dist="$PORTABLEKIT_RELEASE_WORK/dist"
[[ -z "$(find "$dist" -name '*.dmg')" ]] || { echo "error: a disk image in $dist" >&2; exit 1; }
rm -rf "$work/by-hand"
mkdir -p "$work/by-hand/unpacked" "$work/by-hand/home" "$work/by-hand/volume"
ditto -x -k "$dist"/*.zip "$work/by-hand/unpacked"
codesign --verify --deep --strict "$work/by-hand/unpacked"/*/Dissidia012.app
hdiutil create -quiet -volname "Read only" -srcfolder "$work/by-hand/unpacked" -format UDRO "$work/by-hand/read-only.dmg"
hdiutil attach -quiet -readonly -nobrowse -mountpoint "$work/by-hand/volume" "$work/by-hand/read-only.dmg"
code=0
HOME="$work/by-hand/home" "$work/by-hand/volume"/*/Dissidia012.app/Contents/MacOS/Dissidia012 \
    --compile-game --check-compiler || code=$?
hdiutil detach -quiet "$work/by-hand/volume" || hdiutil detach -quiet -force "$work/by-hand/volume"
[[ $code -eq 0 ]] || { echo "error: the app does not work from a read-only place ($code)" >&2; exit 1; }
[[ -d "$work/by-hand/home/Library/Application Support/Dissidia012-PC/compiler-check" ]] ||
    { echo "error: the code was not made in Application Support" >&2; exit 1; }

step "The zip, installed and started as RecompLauncher does it"
"$repo/tools/port/macos_launcher_check.sh" "$PORTABLEKIT_RELEASE_WORK"/dist/*.zip "$work/launcher-check"
echo "done: $PORTABLEKIT_RELEASE_WORK/dist"
