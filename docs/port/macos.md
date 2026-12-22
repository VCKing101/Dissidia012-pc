# The Mac app: a trial

> Started 22 December 2026, on the branch `macos`. Nobody here has a Mac: what is below was written on Windows, and
> only GitHub's hosted Macs have a chance to build it. The app has not been played on a Mac.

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
- Updates: the menu says there is one and opens the download page. Nothing replaces the app itself.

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

On a Mac: `tools/port/macos_build.sh`. On GitHub: `.github/workflows/macos.yml`, on a push to `macos`. The app, the
FFmpeg source its licence asks for, a log and a picture of the window stay on the run's page for a week, where anyone
signed in to GitHub can download them. No game file, key or secret is used, and nothing is released.

What a green run shows: the port and PortableKit build with Apple's clang, the tests that need no game pass, the packed
app starts, and it can make and load code with the right floating point.

What it does not show: that the game runs, looks or sounds right, how fast it is, controllers, online play against
other systems, or how long a compile takes. Those need someone with a Mac and their own disc.

## Not done

- No icon and no notarization: the first start needs System Settings > Privacy & Security > Open Anyway.
- The Battle BGM Maker builds but is not packed.
- No crash report on a Mac (`d012_crash_report.cpp` has Windows and Linux only).
