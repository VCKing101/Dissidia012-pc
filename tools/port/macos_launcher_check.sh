#!/usr/bin/env bash
# Puts the Mac zip in a folder the way RecompLauncher installs it, and starts
# the app from there with the launcher's environment, without a disc:
#
#   tools/port/macos_launcher_check.sh <the .zip> <work folder>
#
# After elripalda/RecompLauncher's src-tauri/src (install.rs, macos.rs, lib.rs
# run_prepare), read 22 December 2026. It is not the launcher: only a Mac with
# RecompLauncher and a player's disc shows that setup and Play work.
set -euo pipefail

zip="${1:?the zip}"
work="${2:?a work folder}"
fail() { echo "error: $*" >&2; exit 1; }

rm -rf "$work"
mkdir -p "$work/unpacked" "$work/home"
work="$(cd "$work" && pwd -P)"
# Links and run permissions are kept; the resource forks' folder is left out.
unzip -q "$zip" -d "$work/unpacked" -x '__MACOSX/*'
tops=("$work/unpacked"/*)
[[ ${#tops[@]} -eq 1 && -d "${tops[0]}" ]] || fail "the zip does not hold one folder"
install="$work/Recomp Library/Dissidia 012"
mkdir -p "$(dirname "$install")"
mv "${tops[0]}" "$install"

[[ -f "$install/recomplauncher.json" ]] || fail "recomplauncher.json is not beside the app"
program="$(python3 - "$install" <<'PY'
import json, os, plistlib, sys
install = sys.argv[1]
manifest = json.load(open(os.path.join(install, "recomplauncher.json"), encoding="utf-8"))
found = {step: [n for n in manifest[step]["program"] if os.path.exists(os.path.join(install, n))]
         for step in ("start", "prepare")}
assert found["start"] == found["prepare"] and len(found["start"]) == 1, found
app = os.path.join(install, found["start"][0])
with open(os.path.join(app, "Contents", "Info.plist"), "rb") as file:
    print(os.path.join(app, "Contents", "MacOS", plistlib.load(file)["CFBundleExecutable"]))
PY
)"
[[ -x "$program" ]] || fail "$program cannot be run"
app="${program%/Contents/MacOS/*}"
codesign --verify --deep --strict "$app"

data="$install/recompdata"
mkdir -p "$data" "$install/.recomplauncher-tmp"
launched() {
    (cd "$(dirname "$program")" &&
        env HOME="$work/home" TMPDIR="$install/.recomplauncher-tmp" RECOMPLAUNCHER=1 \
            RECOMPLAUNCHER_VERSION=0.95.0-beta.2 RECOMPLAUNCHER_DATA="$data" "$program" "$@")
}
launched --compile-game --check-compiler
[[ -d "$data/compiler-check" ]] || fail "the code was not made in the launcher's data folder"

# Setup with a disc that is not there must say so and fail, not hang.
code=0
launched --prepare --game "$work/no-such-disc.iso" > "$work/prepare.txt" 2>&1 || code=$?
cat "$work/prepare.txt"
[[ $code -ne 0 ]] || fail "setup without a disc reported success"
grep -q '^progress ' "$work/prepare.txt" || fail "setup prints no progress lines"

[[ ! -e "$work/home/Library/Application Support/Dissidia012-PC" ]] ||
    fail "files were written to Application Support under the launcher"
codesign --verify --deep --strict "$app" || fail "running it changed the signed app"
echo "RecompLauncher's layout: the files are in recompdata and the app is unchanged"
