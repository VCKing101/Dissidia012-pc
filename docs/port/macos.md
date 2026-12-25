# The Mac app

> **Supported but untested:** nobody has played the game on a Mac yet. Nobody here has a Mac: what is below was
> written on Windows and is built by GitHub's hosted Macs, for every release ([releasing.md](releasing.md)). The first run to pass was on 22 December 2026 (macOS 15, Xcode 16.4): the app is
> packed, makes and loads code with the expected hash, passes the RecompLauncher check and opens its setup screen.
> If you try it, say how it went in an [issue](https://github.com/VCKing101/Dissidia012-pc/issues) or on
> [Discord](https://discord.gg/9GrbdQwPbS).

Apple Silicon (M1 and newer), macOS 13 and newer. Intel Macs are left out.

## How it is laid out

- `Dissidia012.app` holds the installer build: no game code. `psp_recomp` is beside the program in
  `Contents/MacOS`, `sdk/` in `Contents/Resources`, SDL3, FFmpeg, the Vulkan loader and MoltenVK in
  `Contents/Frameworks`.
- An app is signed, so nothing is written into it. `data/`, `game-code/`, its cache and the logs go to
  `~/Library/Application Support/Dissidia012-PC` (`portable::folder()`, [d012_portable.cpp](../../port/host/d012_portable.cpp)).
  A program outside an app, such as a build's `bin/`, keeps the folder it is in.
- The first start makes the game's code with the compiler of Apple's Command Line Tools (or Xcode). The port may not
  ship Apple's SDK. Without the tools the first start says how to install them.
- Under RecompLauncher all of that goes to the launcher's data folder instead (next section).
- Updates: the menu says there is one and opens the download page. Nothing replaces the app itself.

## RecompLauncher

From the launcher's own guide (`docs/DEVELOPERS.md` in elripalda/RecompLauncher, newer than the copy in
RecompLauncher-SDK) and its source, read 22 December 2026:

- One file per system: the `.zip`, the same one players download by hand, with `Dissidia012.app` and
  `recomplauncher.json` beside it. An update replaces the whole app.
- The Mac zip has a `recomplauncher.json` of its own. `tools/port/macos_app/launcher_manifest.py` writes it from the
  one at the root, which the Windows and Linux downloads keep as it is: the app is added to the programs, the disc is
  a named input (`inputs`) and the paths are in `{data}`. The save folder keeps its place in the list, so a cloud save
  from Windows or Linux is put back where the Mac reads it.
- Started by the launcher, `portable::folder()` is `RECOMPLAUNCHER_DATA` (`recompdata` in the game's folder), so the
  launcher's settings page, backups and uninstall reach everything. Started by hand it stays Application Support.
- The game's own update check at start is off there.
- `tools/port/macos_launcher_check.sh` unpacks the zip as the launcher does and starts the app with the launcher's
  environment. It is not the launcher: the guide itself says `{data}` has not been tried on a Mac.
- The launcher installs a game only on the systems its store entry lists. Ours has Windows, Linux and Android, so the
  store has to add `macos`; it can name a release of its own for Macs (`macos_tag`).

## Floating point

Online play and replays compare results bit for bit, so a Mac must round as every other system does. Two flags matter,
for the program and for the game's code:

- `-ffp-contract=off`, as on Android: 64-bit ARM would fuse `a * b + c`.
- `-fmath-errno`: without it clang for a Mac turns a `sinf` and a `cosf` of one value into one call to macOS's own
  `__sincosf_stret`, past the port's `d012_math.cpp`. Seen in the assembly llvm-mingw's clang writes for
  `arm64-apple-macos13`. GCC and clang for Android make the same kind of call (`sincosf`); the check below
  gives another hash when it happens.

`D012Native --compile-game --check-compiler` compiles a small library with the tools and flags the game's code gets,
loads it and compares a hash of its results with the one an x86-64 Windows PC gives. It needs no disc.

## Building

On a Mac: `tools/port/macos_build.sh`. On GitHub: `.github/workflows/macos.yml`, on a push to the branch
`macos`. The app, the
FFmpeg source its licence asks for, a log and a picture of the window stay on the run's page for 30 days, where anyone
signed in to GitHub can download them. No game file, key or secret is used, and nothing is released.

The release is one file, the `.zip`. There is no `.dmg`, so nobody has to choose, and the launcher takes the `.zip` as
it is.

What a green run shows: the port and PortableKit build with Apple's clang, the tests that need no game pass, the packed
app starts, and it can make and load code with the right floating point. The zip unpacked as Finder does it keeps its
signature, and the app works from a read-only volume, as macOS may run an app left in Downloads from a read-only copy.

PortableKit's timing test (`portablekit_present_queue_tests`) is only shown, not required: on GitHub's shared Macs its
waits ended up to 36 ms late, where it allows 20 ms. Whether frames come evenly on a real Mac is still to be seen.

What it does not show: that the game runs, looks or sounds right, how fast it is, controllers, online play against
other systems, or how long a compile takes. Those need someone with a Mac and their own disc.

## Disc mods

Choosing a disc mod starts the game once more, hidden, to find the mod's code (`d012_mod_scout.cpp`). On a Mac the
program's own path comes from PortableKit's `executable_path()`, as there is no `/proc`. That needs a game, so no
run on GitHub shows it.

## Not done

- No icon and no notarization: the first start needs System Settings > Privacy & Security > Open Anyway.
- The Battle BGM Maker builds but is not packed.
- No crash report on a Mac (`d012_crash_report.cpp` has Windows and Linux only).
