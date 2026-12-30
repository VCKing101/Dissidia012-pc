# Disc mods: a modded disc on the port's own code

Prototype of 19-21 November 2026. A disc mod is a patch to the game's disc, such as [Emendatus](#emendatus), which
the community distributes as an xdelta patch for PPSSPP. The port takes the patch as it is: it applies it once to the
player's own disc image, keeps only what it changes, and plays that on its own compiled code. The game's code is not
recompiled: only the parts the mod changes are compiled, as the mod is chosen (11 below). No
second disc image is made, and the mod is switched on and off with a restart.

Conventions as in the other port notes: "V:" verified (by a run, a trace or a capture), "I:" inference.

## For the player

**Very early access: expect bugs.** Disc mods were added because players asked to play Emendatus in this port.
Known so far with Emendatus: a battle against Chaos stops the game as it loads.

The code a mod changes is compiled for your machine as you choose the mod, once for each version of it: one to two
minutes on a PC. You do not need to install or run anything else. A mod chosen before this was added is compiled at
the next start instead. Cancelling is fine: the mod still plays, but some of its code runs slower, and the next start
compiles it. The compiled code is kept in `disc-mods/<mod>.code` in the data folder.
On Android the code is compiled at the start after it is first played.

For full Emendatus support, use [LiinkPK's Dissidia 012 recomp](https://github.com/LiinkPK/Dissidia012-PC), the
project Emendatus officially supports.

You can choose a mod as you set the game up: the Windows setup has a **Disc mod (optional)** page, and the zip and the
Linux setup ask **Play with a disc mod?** after the disc. The mod is then ready the first time you play. If it cannot
be set up, the game is still ready without it.

To add, change or turn off a mod later: menu (Esc, or L3 + R3), Settings, the **Disc mods** page (L1 and R1 move between pages; it is between Cheats
and System):

- **Choose the mod…** opens a file browser over the game. Choose the mod's patch (`.xdelta`), as its makers hand it
  out: the port applies it to the game's disc it was set up with, in a few seconds, and keeps only the sectors it
  changes in `disc-mods/<name>.pkdisc` in the data folder (25 to 43 MB for Emendatus). A disc image already patched
  (`.iso`) works too: it is compared with the game's disc and kept the same way, so the image is no longer needed.
  Then it compiles the mod's code, and **Restart and play the mod** starts it.
- **Play the modded disc** turns it on or off from the next start; **Restart the game now** restarts at once.
- **Playing** and **Mod** say which disc this start plays and which mod is chosen.
- If a mod that is on cannot be played, the page says why in red, and the game plays its own disc. Either the mod's
  prepared file is gone (the game's folder was moved, for example), or the game's disc image was moved or replaced
  since the mod was chosen. Put the file back and start the game again, or choose the mod again with **Choose the
  mod…**.

A patch must be for the player's disc: Emendatus's is for the USA disc. Choosing a newer version of the mod's patch
prepares it again.

A modded disc keeps its saves and downloadable content apart from the game's own, in `ms0-patched` beside `ms0`
(the data folder's, or the game folder's in a copy built from source), in every copy: the setup's, a portable folder
(the Steam Deck's) and one built from source. A mod's starter saves go in `ms0-patched/PSP/SAVEDATA`, and DLC costumes
and music in `ms0-patched/PSP/GAME/ULUS10566`.

**R2 with Emendatus (12.25.26 on).** Hold R2 in a fight to use a second set of attacks, Adjacents. Set them in
Customization, Abilities: R2 changes between Normal and Adjacents. R2 is RT on a gamepad and 3 on the keyboard. While
a mod plays, R2 needs a button of its own: if yours is also on a move, such as Dash, the move keeps it and R2's row on
the Controls page says **Needs a button** (or **Needs a key**). Player 2, replays and online battles have Adjacents
too. A replay with Adjacents saved before this was added plays differently from the fight.

While a mod plays, Aerith is unlocked as an assist without her DLC key, as the mod's menus already show her.

A battle replay made with a mod plays only with that mod on; otherwise the game says which mod it was made with. A
replay made without one plays only with the mod off.

Online, a copy playing a mod meets and fights only players of the same mod, of the same version: on the game's
server, in a hosted session, and in battles. Play online's count says "with this mod".

## How it works

### The patch

PortableKit's `host/disc_patch.hpp` (patch 0117) reads VCDIFF (RFC 3284) as xdelta3 writes it, with xdelta3's
Adler-32 of each window and its LZMA secondary compression (one xz stream per kind of section for the whole file,
each section whole LZMA2 chunks after a sync flush; the LZMA decoder is written from the public format
descriptions, as the project has no LZMA library). It applies the patch window by window to the release's image and
compares each 2 KiB sector with the release's at the same place; only the differing ones are kept, all-zero ones as
a mark. The layer file names the image it was prepared from (path and size). A disc image already patched is read
and compared the same way (`disc_patch::prepare_image`), and gives the same layer. A patch or image that changes
nothing is refused; the Disc mods page also refuses an image made from another region's disc, which would differ in
nearly every sector.

`IsoImage` opens a layer file as the patched image: listed sectors from the layer, every other one from the
release's image. Everything that reads the disc goes through `IsoImage`, so the game, the patched-edition code and
the port's own readers (the Japanese voices' index, say) see the patched disc and know nothing of the layer.

A window whose checksum does not match is applied anyway and counted: Emendatus's first window (the disc's directory
and the executable) was made from a slightly different disc ([below](#emendatus)).

### The code

The game's recompiled code was generated from the release's executable and overlays. A mod changes a little of
them, so the port keeps that code and lets PortableKit's interpreter run only what the mod changed (PortableKit patch
0117, `host/patched_edition.hpp`):

1. The disc's `EBOOT.BIN` (a plain ELF: an encrypted one cannot have been patched) is loaded over the release's.
2. Every generated unit (16 KiB of code) holding a word that differs from the release is taken out of dispatch. It
   runs a compiled variant of the mod's code for that unit when there is one (11), else the interpreter from guest
   memory, and calls into it reach either through dispatch. A whole unit, because calls inside one are direct jumps
   the runtime never sees. The port's own replacements of game functions in such a unit stay. A unit whose words are
   the release's again runs the release's code again.
3. An overlay no corpus matches is compared with the release's overlays (read from the release's disc), and runs on
   the closest one's corpus the same way.
4. Code the game writes later is looked for where it invalidates its instruction cache, and only there:
   `sceKernelIcacheInvalidateRange` compares that range, `sceKernelIcacheInvalidateAll` everything. A patch takes
   effect only once the cache is invalidated, on a PSP and in PPSSPP alike, so this finds every hook a mod writes,
   and the data the game writes is never taken for code. Emendatus invalidates exactly over each hook it writes, and
   over the whole executable or overlay after patching it (`D012_TRACE_CACHE=1` logs each ranged flush and its
   caller). Until 28 November every cache flush, data-cache writebacks too, compared everything: the floats and
   pointers the game writes into the zero-filled parts of an overlay sent 21 more units of the battle overlay to the
   interpreter. `D012_PATCHED_COMPARE_DCACHE=1` compares data-cache writebacks again.
5. The disc's `PARAM.SFO` asking for the larger memory (`MEMSIZE`) gives the game 64 MiB.
6. The interpreter is on for a modded start (PortableKit patch 0122). A release build and a packaged copy turn it
   off (`PSPRECOMP_NO_INTERPRETER`, `d012_portable.cpp`): without it the first call into a changed unit stopped the
   game ("No recompiled function registered at 0x08933398" with Emendatus).
7. The memory stick is `<memory stick>-patched` beside the one in use, however that was named (patch 0122): a
   packaged copy names its own `<data>/ms0` through `D012_MEMORY_STICK_DIR`, and before 0122 a modded start there
   used the game's own saves. The port's DLC check and the added abilities' side files ask PortableKit for the
   folder it serves as `ms0:` (`portablekit::memory_stick_path()`), so they follow it.
8. A patched overlay is compared the same way (patch 0122, `recompare_patched_overlays`; ranged since 0127): whole
   when it is installed (just loaded, so every word that differs is the patch's), then over each invalidated range.
   Its units go back to the release corpus's code before the slot's registrations are parked, so an overlay swapped
   out and in again comes back whole. Emendatus writes hooks into its battle and menu overlays once they run (calls
   into code of its own at `0x0BFExxxx`), which ran as the release's code until 0122.
9. A port's replacement that runs the game's own function as part of its work (`call_original`,
   `d012_decomp_harness.cpp`) runs the guest's code in a modded start, not the release's recompiled function: the
   first instruction interpreted (the address is the replacement's own), the rest through dispatch, so a unit the mod
   changed runs interpreted and the rest recompiled. Emendatus hooks the character record accessor, main `0x088CB164`
   (the added abilities' replacement), as it runs: its call to the id-to-slot lookup goes to `0x0BFEA140` and its
   return to `0x0BFEA060`, which hand the fighters it adds (Aerith, Chaos) records of their own. Before, the release's
   accessor ran, gave them the game's shared blank record, and Aerith was level 1 with nothing to equip (issue 23).
10. Aerith is unlocked as an assist while a mod plays (`d012_dlc.cpp`). The game's one DLC character needs her key,
    `dlc/aerith.bin` (`2f9c99ab.edat` on the memory stick): main `0x0885C01C` checks it against `dlc/aerith.txt` and
    sets a byte that main `0x0885C304` returns. Without it the battle setup (main `0x088F9BB0`) takes her off a
    fighter's assist. Emendatus lists her as an assist without the key and leaves the check, and the mod's memory
    stick (7) starts with no DLC, so a fighter given her as assist had none in battle: no assist on the VS screen,
    and L + Circle and L + Square did nothing. While a mod plays, `0x0885C304` answers 1, as the game does with
    the key; `D012_NO_MOD_AERITH=1` keeps the game's answer. Its seven callers are in other generated units, so all
    of them see it. V (27 November, Windows, clang developer build, Emendatus 11.18.26, Lightning with Aerith as
    assist, no key on either memory stick): before, no assist on the VS screen and none in battle; after, the VS
    screen shows her and both of her assists come in; with `D012_NO_MOD_AERITH=1`, as before. With the key copied
    to `ms0-patched` she worked before the change too. The release disc starts as before; `d012_tests` pass. Not
    run: Linux, the Steam Deck, Android, online.
11. A mod's code is compiled on the player's machine (PortableKit patch 0127; `host/d012_mod_code.cpp`,
    `run_mod` in `host/d012_compile_game.cpp`). Each unit a patch changes and no variant covers runs interpreted,
    and its patch (the words that differ from the release, in address order) is added to `learned.txt` in the mod's
    code folder, `disc-mods/<mod>.code/` (`portablekit::patched::code_directory_for`): a first line
    `# edition <identity>`, then `<key> <region>|<first> <address>=<word> ...`, where the key is FNV-1a 64 of the
    region, the unit's first address and the words (`patched::patch_key`), and the region is `main` or
    `overlay <hash of the release overlay corpus it runs on>`. At the next start of an installed copy (the profile's
    `prepare_game`, after the game's own code is checked; Windows, Linux and Android), a `learned.txt` whose key
    differs from `compiled.txt` is compiled on the compile screens: the release's executable or overlay (read from
    the release's disc, checked by SHA-256) with that one patch applied, `psp_recomp --prefix var_<region>_<n>
    --only <first>` for that unit alone (0.8 s an image, against 18 s for all of them; two patches of one unit go
    into separate images), clang at the game compile's flags with `d012_math.cpp`, and a table PortableKit reads
    (`portablekit_variants`, `host/corpus_library.hpp`) linked into `variants.<dll|so>`. Objects are kept in
    `cache/` by everything they are made from, so a mod that learns more compiles only the new units. PortableKit
    loads the library when the disc starts, checks its ABI and that it was made for this edition, and registers a
    variant over a unit, around the port's own replacements, only while that unit's patch is exactly the one it was
    compiled for (`Runtime::register_unit_variant`). `learned.txt` of another edition (a newer version prepared under
    the same name) is dropped at start with its library. `D012Native --compile-mod <folder>` runs the compile by
    hand; `D012_NO_MOD_CODE_COMPILE=1` skips it at start.
    V (28 November, Windows, installer build with the game's code compiled by `--compile-game` (324 parts, 3 min
    10 s), Emendatus 11.18.26, a Quick Battle of Lightning with Aerith as assist against a CPU Lightning, 118 s with
    three assist calls): the game's code took 7.65 ms a frame (median) with 0122's comparisons; 4.80 ms in the
    mod's first session with the ranged comparisons, 73 patches learned; the next start compiled them in 45 s (73
    parts, 20 at a time) and the same battle took 3.00 ms (2.7 ms on the release disc), every changed unit on a
    compiled variant, the interpreter running 3.6 million instructions in the whole session against 1.65 billion.
    The release disc starts as before (no comparison, no compile); `d012_tests` and PortableKit's framework tests
    pass.
    V (28 November, Linux: the installer build made in the Steam Runtime sniper SDK from WSL, the game's code by
    `--compile-game` (2 min 38 s), Emendatus prepared from its `.xdelta` in WSL, same identity as on Windows; a
    window through WSLg with Vulkan on llvmpipe, so the times are noisy): a start with no window learned 51 patches
    at the title; the next start compiled them on the compile screens (29 s) and loaded `variants.so`, and the same
    Quick Battle learned 22 more (4.1 ms a frame); the start after compiled those (26 s, the 51 from the cache) and
    the battle ran every changed unit on a variant, none interpreted, at 3.4 ms. Not run: the Steam Deck, Android,
    online with one copy compiled and the other not.
    A unit is moved between its codes by its own address range only (PortableKit patch 0128,
    `Runtime::retire_unit_code`, `restore_retired_unit(first, last)`, `has_retired_code`). The lookups went from one
    address to a neighbour up to 256 bytes away, to get past a port's replacement, and near a unit's edge that was the
    next unit. In Emendatus the memory-copy unit (`0x08934040`), which the mod hooks for Aerith's L+R field, was
    taken as already retired from its neighbour's code, and when the battle ended and the hook came out, giving it
    back put the neighbour, the overlay loader's unit (`0x08930040`), on the release's code. The mod's loader hook
    (`0x08933B0C`, which writes its battle hooks after each load of the battle overlay) never ran again, so the L+R
    field did nothing in any battle loaded after one that used it (Return to Battle Setup, or a Rematch).
    V (28 November, Windows, the same installer build, Quick Battle of Aerith against an idle player 2 Lightning):
    before the fix every battle load after a battle that used the field lost the hooks (6 of 6), and the build
    before 0127 kept them (1 of 1); after it, four battles in one session (the first, one after Return to Battle
    Setup, a Rematch, one more after Battle Setup) each had the field, the loader hook ran with the battle
    overlay's number at each load, and the two hooked units went to their variants and back by their own 4096
    addresses. PortableKit's framework tests pass, with the case in `test_unit_variants`.
12. The changed code is found before anyone plays (22 December, PortableKit patch 0166; `host/d012_mod_code.cpp`), so
    that a mod is compiled from its patch and its first session is not interpreted. The Disc mods page does it as the
    mod is prepared (`mod_code::compile`), and a start does it for a mod prepared earlier (`mod_code::prepare`). Not
    on Android, where a mod is still learned as it is played.
    - **A hidden start** (`host/d012_mod_scout.cpp`): the same program runs as a child, with no window or sound, a
      memory stick and a code folder of its own (`<mod>.code/scout/`), as fast as it can. It loads the mod as a real
      start does, through the title and the title demo's battle, and so writes the mod's changes to the executable
      and to the menu and battle overlays into `learned.txt`. It ends once nothing new was learned for 3,600 vblanks
      (and after 7,200, since the demo's battle loads at about 4,190), at 18,000 at the latest: 4 to 7 s here. It is
      stopped after 120 s of its own and 180 s of its parent's.
    - **The hooks written later** (`host/d012_mod_scan.cpp`): code a mod writes only in a battle, such as
      Emendatus's hook for Aerith's L+R field, is not reached by a hidden start. The mod's own code is read for
      stores of a jump or call into the executable's code, and each unit such hooks are in is listed with every
      combination of them (up to 5 in a unit).
    - **The mod's variables**: words in the executable's code that the mod's code only loads and stores are data it
      keeps there (two in Emendatus 12.5.26, `0x088BD918` and `0x088BD91C`). They go to `variables.txt` and are never
      compared; else each new value would be another patch of that unit.
    - **The mod's own code** (`patched::module_region`): code a mod loads where the release has none, 64 KiB at
      `0x0BFE0000` in Emendatus 12.5.26. It is known by its base and an FNV-1a 64 of its bytes, kept as
      `module_<base>_<key>.bin`, and compiled whole. It was interpreted in every session until now.
    - **Code past the end of an overlay** (23 December, PortableKit patch 0167): Emendatus's menu overlay is 3.7 KB
      longer than the release's (`0x08B59258` to `0x08B5A144`), and that part ran interpreted. It is a module too, with
      its bytes from the mod's disc. It is only there while the menu is: the battle overlay covers the same addresses.
      So it is compared and dropped with the overlay in the slot (`patched::install_overlay_tail`).
    - **What 12.25.26 needed** (25 December, PortableKit patch 0168). It rewrites one word of its own module as it
      starts (`0x0BFE1440`), and hooks the two words at `0x088CBDFC` and `0x088CBE00` but flushes only the first's
      cache line. A module with no compiled code yet was kept but not compared, so the hidden start took the rewrite
      for a module of its own; it is compared now. The second word, the first's delay slot, was seen only at the next
      whole flush, and until then the compiled code stored to the stack there as the release does; the cache line
      after a flush is compared now too.
    - `found.txt` says which version of the finder looked at which edition, so it is done once for each version of a
      mod. When it fails twice, or is turned off, the mod is learned as it is played (11), and the interpreter runs
      whatever has no compiled variant, as before.

    V (22 December, Windows, installer build): Emendatus 12.5.26: 72 changes from the hidden start and 8 for later
    hooks, 83 parts compiled in 1 min 6 s to 1 min 49 s; 11.18.26: the same counts, 81 parts, 1 min 24 s;
    StandaloneAerithAddon: 34 changes, 35 parts, 30 s. In a start of each with no window, through the title demo's
    battle, nothing new was learned and no unit went to the interpreter. V: every change noted in earlier play is
    among those found: 77 for 12.5.26, 73 for 11.18.26 and 33 for the add-on. (One older list of 11.18.26 also has
    pointers and numbers the game itself writes, from a build that compared those too.) V: a battle of Aerith against
    Lightning with 12.5.26 in a window, with the L+R field: nothing learned, no unit to the interpreter. About 2.6
    million instructions were interpreted in that whole session, 1.5 million of them the mod's own code setting itself
    up as the game starts, before it is known.
    V: the Disc mods page from the `.xdelta` to **Restart and play the mod** and the restart into the mod; Cancel
    during the compile; closing the game during it (it ends within 5 s, with no process left behind); a start with a
    mod prepared earlier. With the hidden start killed, the game starts and the mod is learned as it is played. The
    release disc starts as before. `d012_tests` and PortableKit's framework tests pass (the ad hoc ones not run).
    V (22 December, Linux, the installer build in WSL, no window): Emendatus 12.5.26 prepared from its `.xdelta`, the
    hidden start 9 s, the same `learned.txt` as on Windows line for line, 83 parts in 1 min 4 s; that start and the
    next learned nothing more, with no unit on the interpreter.
    Not run: the Steam Deck, Android, online, Story Mode and the Labyrinth with the code found this way.

13. A mod can be chosen in the setup (23 December, `host/d012_disc_mod.cpp`).
    - **The setup's own screens** (the Windows zip, and Linux, where the installed copy's first start shows them): the
      profile's `prepare_game` asks once the disc is set up and before the game's code is compiled (`ask_at_setup`),
      so that the long part needs nobody. Finding a mod's code runs the game, so the mod waits in `settings.ini`
      (`disc_mod.setup_file`) until that code is there; then `prepare_from_setup` prepares it and turns it on, and
      `mod_code::prepare` (12) compiles its code. A setup stopped before that goes on with the mod at the next start.
      It is not asked when a mod is already chosen. Cancel leaves the mod out; a mod that cannot be prepared is left
      out with a message that offers Play and Quit.
    - **The Windows setup** (`tools/port/installer/dissidia012.iss`): an optional page after the ISO's, or
      `/DISCMOD="<file>"`. After `--compile-game` it runs `D012Native --prepare-disc-mod <file>`, which does all of it
      and prints the same progress lines. An empty page changes nothing, and an update from the game's menu skips it.
      A mod that cannot be set up gives a message, and the setup ends as usual.
    - Not in the Linux setup's text questions (no window), RecompLauncher's setup step or on Android: there, the Disc
      mods page.

    V (Windows): on the zip's screens, Emendatus 12.5.26 chosen in the first setup, then **Play** into the modded
    game with its own code compiled; **Continue without a mod**; a file that is no mod, refused with the reason; Cancel while the patch
    is applied, and a patch cut short, each then playing the game's own disc. A silent run of the Windows setup with
    `/DISCMOD`: 84 parts in 1 min 2 s after the game's own code, and the installed copy's first start learned nothing
    and had no unit on the interpreter. The new page seen in the wizard. A patch in a folder with accented and Japanese
    letters is found.
    V (Linux, WSL, no window): a mod waiting from the setup was prepared, compiled and turned on at the start; nothing
    learned, no unit on the interpreter.
    Not run: the Steam Deck; the question itself on a Linux screen; a modded `.iso` chosen in the setup.

**The mod's code and the port's replacements** (23 December). Emendatus changes 53 functions of the executable, 30 of
the battle overlay and 34 of the menu overlay; the port replaces 147. Three are on both lists: the character record
(`0x088CB164`, where the port calls the mod's version, issue 23) and the Manikin look's two (`0x088D5AC8`,
`0x088D5E0C`), which only call the mod's version while a disc mod plays. The mod's own code for the music and the pad in
the menus (`0x08B59E38`, `0x08B59EB0`) goes on to the port's versions.
A mod with 64 MiB may keep its data and its stack above `0x0A000000`, which two of the port's checks took for a bad
address: the guard on a save made during a local versus or Training battle (`d012_versus.cpp`), and the Options row that
opens the browser for the Japanese disc (`d012_voices_menu.cpp`). Both take addresses up to `0x0C000000` while a disc
mod plays, and are as they were without one. V: with 12.5.26, the row opens the browser; after a Training battle the
save's changed bytes are put back. Not run: a save made while the battle is still on.

Port side (`port/host/d012_disc_mod.cpp`): the Disc mods page's rows (on the System page until patch 0139), `settings.ini`'s `disc_mod.image` and
`disc_mod.enabled`, and the profile's `patched_disc`. Also changed: `PACKAGE.BIN` is served up to its size on the
disc, not only up to what its index names (`d012_voices.cpp`), since a mod keeps files of its own past the index;
the decompiled-code harness lets a guest call run interpreted code (`d012_decomp_harness.cpp`), and recognises a
patched overlay as the one its corpus belongs to.

Whether a mod plays is what PortableKit opened (`portablekit::patched::active()`), which the port's memory
reserve and Bartz's original moves follow (`d012_hle.cpp`, `d012_original_moves_feature.cpp`): a chosen mod that
cannot be opened leaves the game's own disc, with them.

Test switches: `D012_PATCHED_DISC=<image or .pkdisc>` plays that disc whatever the settings say;
`D012_NO_PATCHED_DISC=1` plays the game's own; `D012_TRACE_PATCHED=1` logs each unit as it moves between the
release's code, a compiled variant and the interpreter, `=2` also every changed word, with the nearest function a port
registered at or below it (a port's replacement of a
function the patch changes runs instead of the patch's code: check it against the function's size); diagnoses:
`D012_PATCHED_INTERPRET_ALL=1` (or `main`, `overlays`, `modules`) runs all of that code under the interpreter, as an emulator
would, `D012_PATCHED_INTERPRET_RANGE=lo-hi` narrows the executable's part, `D012_PATCHED_COMPARE_VBLANK=1` compares
the code at every vblank too (code written with no cache flush), `D012_PATCHED_COMPARE_DCACHE=1` on data-cache
writebacks too, `D012_TRACE_CACHE=1` logs each ranged cache call and its caller; `D012_NO_MOD_CODE_COMPILE=1` leaves a
mod's learned code uncompiled at start, and `D012Native --compile-mod <disc-mods/<mod>.code>` compiles it by hand; `D012_NO_MOD_CODE_FIND=1` skips the
hidden start and the reading of the mod (12), `D012_NO_PATCHED_MODULES=1` leaves the mod's own code interpreted,
`D012_PATCHED_CODE_DIR=<folder>` keeps the mod's code in another folder for one run, and `D012_MOD_SCOUT` is what a
hidden start is told by its parent; `D012_TEST_DISC_PATCH=<patch or image>` prepares a mod into `disc-mods` as the game starts and logs the result.

### Online

A mod's disc has an identity: the SHA-256 of the patched image's size and of each sector the layer lists (its number
and its 2048 bytes), in order (`disc_patch::Layer::identity()`, PortableKit patch 0118). Every copy of the same
version of a mod over the same release has the same identity, whether it was prepared from the patch or from a
patched image and whatever the file is called; any other change gives another. A disc image played as it is
(`D012_PATCHED_DISC=<image>`, a test) is known only by its size, executable and `PARAM.SFO`, so it matches no
prepared mod.

Online play keeps copies apart by it twice:

- **Who meets.** The version tag a copy logs in with ([online matchmaking](online-matchmaking.md)) gets `-m` and the
  identity's first 12 digits (PortableKit's `adhoc_version_tag()`). The game's server and a hosted session already
  keep players with different tags apart (lobbies, groups, scans, chat), and Play online's count is of the players
  with the same tag, so nothing changed on the server. A copy of the game's own disc sends its tag as before.
- **Who fights.** The battle check's "mods that change the game" is `disc <identity>`
  ([Communication Mode](communication-mode.md)): a battle between copies that differ does not start, and the notice
  names that item. Watchers compare the same list. A copy of the game's own disc sends it empty, as older copies do.

Play online's count and the chooser's Play Online say "with this mod". A start logs the tag
(`[disc mod] online with the tag ...`) and the battle check (`[comm battle] battles only with copies playing this
mod's disc`).

An ad hoc server that does not know of tags (an older one, or another project's) puts modded and other copies in the
same lobbies. Their battles still do not start, but Friend Cards and quests may pass between them.

## Emendatus

Patch `Emendatus11.18.26.xdelta` (VCDIFF with xdelta3's LZMA secondary compression) applied to the USA disc:

| | Changed | Units interpreted |
| --- | --- | --- |
| Executable | 203 words, plus 16 sites the mod writes while running | 7 of 119 at start, 23 more as it runs |
| Menu overlay | 190 words, plus 3.7 KB of new code | 12 of 96 |
| Battle overlay | 768 words | 15 of 98 |
| `PACKAGE.BIN` | 50 files (fighters, text); a 23 MB archive of its own and an 8.5 KB code blob past the index | |
| `PARAM.SFO` | `MEMSIZE` 1 (64 MiB) | |
| The whole image | 29,613 of 856,704 sectors (16,856 of them emptied): 25 MB kept | |

The mod loads code from `PACKAGE.BIN` while running, patches the game's save calls to keep items numbered 678 and up
in a second save (`ExtGameData00/EMSX.BIN`, "EXTRA DATA (Emendatus)"), and puts code above the classic 32 MiB. The
patch was made against a disc named `EditedBaseSourceUSEME.iso`: 209 of its 210 windows match the clean USA disc;
the first (the disc's directory and the executable) fails its checksum, though the executable it gives decodes
correctly.

`Emendatus12.5.26.xdelta` (December 2026) prepares the same way: 210 windows, the first again failing its checksum,
43,152 sectors changed (21,374 emptied), a 43 MB layer. Its stack, and the pad buffer the game reads into, is above
the classic 32 MiB (`0x0BFBF9E0`): port code that takes a guest address as the first 32 MiB only skips it, as
Training's pause did until 14 December ([training-mode.md](training-mode.md), step 22).

A modded ISO made with the mod's patch and pointed at as the port's own disc image does not work: the release's
executable and recompiled overlays then run beside the mod's data and code (I: what the Discord report of broken
story scenes and saves was), and since the Japanese voices change (v0.5.3) the mod's code past the index read as
zeros and the game stopped at the first menu.

`Emendatus12.25.26.xdelta` (25 December 2026): 43,176 sectors changed, a 46 MB layer, identity `8bbd156903da...`. Its
executable and menu overlay are 12.5.26's; 82 words of the battle overlay and its own module differ. V (Windows,
installer build, with 0168): 95 changes from the hidden start and 8 for later hooks, 106 parts compiled in about 2
minutes; 8 demo battles with no window, then in a window with the starter save Training as Aerith (her L+R field,
Planet Protector, the pause's tabs, the reset, Exit) and a Quick Battle of Cloud against Lightning: nothing learned,
no unit to the interpreter. 12.5.26 gives the same list as before. The battle against Chaos stops at the same place.

### R2 (Adjacents)

12.25.26 reads PPSSPP's Dev-kit R2, bit 0x800 of the pad's button word, which no PSP sends and the game never reads.
Built 25 December 2026 (PortableKit patch 0169, `port/host/d012_mod_adjacents.cpp`):

- **The button.** While a disc mod plays, the R2 control also sends 0x800 to the game, for player 1 and player 2
  (`GameProfile::patched_game_extras`). The game's own disc never gets it. R2 no longer shares a button or key with a
  move then ([gamepad-buttons.md](gamepad-buttons.md#l2-and-r2-beside-the-moves)); `settings.ini` keeps the sharing for
  the game's own disc. The row reads "R2 (Adjacent attacks, BGM)" for a mod with Emendatus in its name and "R2 (disc
  mod, BGM)" for another. Training's input display shows it.
- **Which attacks.** With the bit held in the fighter's raw pad, the mod takes the attack from a copy in the side's
  battle set-up (main `0x09AFB8A0 + side * 0x1060`, `+0xF40`: "ADJ1", the character, the set, 0x5A bytes of ability
  keys at `+0xF48`), else from the player's save, but the save only for a pad the game reads itself. It makes the copy
  only for the game's own online exchange. V: so player 2 on one PC, and both fighters of a replay, got the ordinary
  attacks, and a replay of a fight with Adjacents went another way.
- **The copy.** The port makes the same copy for both sides of every battle that is neither online nor a replay, as the
  game stores the set-ups in its replay (main `0x088C990C`), so the replay's file has it. It does so only when the
  mod's two routines, the one that makes the copy and the one that reads it, are in memory unchanged (a checksum each).
  A later version that changes them loses Adjacents for player 2 and in replays until the port is updated; player 1's
  still work. The log says `[disc mod] Adjacents for player 2 and replays` when it is on.
- **Replays** keep R2 in the port's input track (format 4, [replay-input-track.md](replay-input-track.md)). **Online**
  the link carries the whole button word, so nothing was added.

V (Windows, installer build, 12.25.26, Lightning with Ruinga in her Adjacents): R2 changes the Abilities page; R2 + ○
is Ruinga and ○ alone Launch for player 1, for player 2 in Player vs Player (1-on-1), and for both online; a Quick
Battle's replay went as the fight had, to the same Bravery on both sides. Online: two copies on one PC over the loopback server with
`D012_NET_SIM=40,10,1`, both using R2, in step to the end with rollback (frame 1,930) and with lockstep (frame 1,290).
The BGM switch on the loading screen still works with the mod on. With RT saved on both R2 and Dash, the mod's game gets
Dash alone and R2's row says "Needs a button"; the file keeps both, and the game's own disc shares them as before.

Not checked: Party battles, Player vs Player (Party) and Group Battle with Adjacents, a real controller, Linux, the
Steam Deck and Android. The mod's own R2 picture on the Abilities screen stays "R2" with any controller.

## Verified (19-21 November 2026)

Windows, clang build, the USA disc, `Emendatus11.18.26.xdelta`:

- V: the patch (11 MB) prepares in 3.2 to 3.9 s into a 26 MB layer: 210 windows, the first one's checksum differing,
  29,613 sectors changed. The layer over the clean disc is byte for byte the image an independent VCDIFF decoder
  (Python's `lzma` for the sections) made from the same patch: every listed sector matches it, and every other sector
  of the clean disc does too.
- V: the game plays from the layer as from the patched image (same units interpreted, same guest time).
- V: the menu: the patch dropped on the browser, the progress panel, the ready note, Esc closing it, the switch,
  Restart into the mod. The owner played the mod on 21 November, from a patched image and then from the patch.
- V: again on main of 21 November (version 0.8.0, PortableKit patches to 0116): the release starts as before, the
  patch prepares into the same layer (3.1 s, its sectors byte for byte the earlier layer's), and Restart starts the
  modded disc at 30 frames a second, the starter save loaded from `ms0-patched`; `d012_tests` pass.

- V: the modded disc boots to the title; the menu and battle overlays install on the release's corpora; the
  units above are taken; the title demo's battle runs at 1.2 ms of guest time a frame (1.1 ms on the release disc,
  same run length, headless).
- V: with the mod's starter save: the save loads, Story Mode opens, and the prologue's first scene plays.
- V: the System page's rows: choosing the image (dropped on the browser), the switch, and Restart, which restarts
  into the modded disc. Without `D012_MEMORY_STICK_DIR` the memory stick is `ms0-patched`.
- V: with the switch off the release starts as before (460,475 functions, every overlay on its own corpus, no unit
  taken); `d012_tests` all pass; Japanese voices still pair (6,545 files) on the release disc.

- V: in the owner's session the game saved under the mod, and the mod's own save was written beside it, in the same
  second (`ULUS10566GameData00` and `ULUS10566ExtGameData00/EMSX.BIN` in `ms0-patched`).

Online, 21 November:

- V: the patch and the patched image prepare into layers of the same 29,613 sectors and the same identity,
  `58fe9ae52cb0…` (3.1 s from the patch, 1.9 s from an image on an SSD); a separate Python computation gives the same
  identity from either layer, and from the patched image compared with the clean disc directly.
- V: the System page with an image: the image dropped on the browser, "Comparing emendatus.iso with your copy of the
  game's disc", the ready note, Esc back to the game.
- V: a modded start logs its identity, the tag `<port's tag>-m58fe9ae52cb0` and the battle check; the release starts
  as before, with neither.
- V: PortableKit's `portablekit_disc_patch_tests` (a made-up mod from a patch and from an image, read back, its
  identity; the tag of a modded copy) and its other framework tests pass (MSVC; the ad hoc ones not run);
  `d012_tests` pass.
- V: three copies on this PC (main of 21 November) on PortableKit's ad hoc server on 127.0.0.1 alone
  (`--adhoc-server 27412 --loopback`; each copy with `D012_ADHOC_LOOPBACK=1` and the battle link on
  `D012_NET_BATTLE=127.0.0.1:27430`, so every socket stayed on the loopback address and Windows asked nothing): two
  playing Emendatus with copies of its starter save, one the release with the port's versus test save. The server
  logged the release copy's tag as `<port's tag>` and the modded copies' as `<port's tag>-m58fe9ae52cb0`. In the
  Online Lobby's lobby 1, the two modded copies listed each other's Friend Card as Online; the release copy, in the
  same lobby on the same server, listed only its own and heard no hello.
- V: the two modded copies, challenge to fighter select to an online 1-on-1 (Crystal World): the battle link joined
  them as players 0 and 1 of one battle, 2 frames of input delay, the must-match list (the disc's identity
  included) agreed. Random input on both for about 2,700 frames: in step at every check, the same Brave, HP and
  clock on both screens.

22 November, after the first try on the Steam Deck (main 6a4a11be, a portable Linux folder) stopped at once with
"No recompiled function registered at 0x08933398": the merged tests had used developer builds, where the interpreter
is on, and a memory stick nobody named. Both fixed in patch 0122.

- V: on Windows (clang developer build) with `PSPRECOMP_NO_INTERPRETER=1` and the memory stick named, as a packaged
  copy has them: before, the same stop at `0x08933398`; after, the modded disc (through `D012_PATCHED_DISC` and
  through `settings.ini`) runs the title demo's loop for 90 s, the memory stick `ms0-patched`, the DLC looked for
  there, Bartz's original moves left out and no memory reserved; the release as before (moves built, heaps grown,
  `ms0`); `d012_tests` pass.
- V: the Linux package in WSL, laid out as the Deck's folder (interpreter off, memory stick named): the patch
  prepared there (25 MB), then a modded start through `settings.ini` runs 150 s through the demo loop (the modded
  menu and battle overlays installed 15 times each), on `ms0-patched`; with the switch off the release as before.

On the Steam Deck, 22 November (the test install, with the fixes above): Emendatus starts, plays a Quick Battle and
saves in `ms0-patched` (`GameData00` and `ExtGameData00/EMSX.BIN`). Two problems the owner reported:

- **A battle against Chaos stops the game as it loads** (a Chaos only Emendatus makes selectable): `strcpy` (main
  `0x089359A4`) reads a name at `0x00000020`, called from battle `0x08AF2CBC`, which fills an object and copies a name
  given by its caller. Reproduced on Windows (Quick Battle, Lightning against Chaos, the pack's starter save):
  - not the port's replacements: none has a word the patch changes inside it but `0x088CB164` (the added abilities'
    record accessor, whose hooks were skipped until 9 above), and the stop comes with `D012_NO_MOD_ABILITIES=1` too,
    which leaves the accessor to the mod;
  - not code the comparison misses: with the overlays compared again (8 above) and at every vblank, every hook
    Emendatus writes is found before the stop, and it stops all the same;
  - not the recompiled code: with all of the executable and the overlays interpreted, one run reached the battle's
    versus screen and another stopped at the same place. It depends on timing, not on how the code runs.
  Left as the mod's (or the mod's reliance on an emulator's timing) unless a run in PPSSPP shows otherwise.
- **Battles stuttered on the Deck.** The units the patch changes ran interpreted: in a Quick Battle on this PC the
  game's own code took 7.4 ms a frame against 2.7 ms on the release disc (median of about 225 s each, same route).
  Since 28 November the mod's code is compiled at the start after it is learned (11 above): 3.0 ms on the same kind
  of battle. The first session with a mod still runs it interpreted.

Issue 23, 24 November (two players: Aerith "has no attacks or abilities to equip"): reproduced on Windows with the
pack's starter save, where Customization showed Aerith at level 1 with 0/330 CP and every slot empty while Lightning
was level 100. With 9 above: level 100, 100/450 CP, her attacks in the slots (Cure, Tempest Combo); the mod's lookup
and return hook run on every call (`PSPRECOMP_INTERPRETER_WATCH=0x0BFEA140,0x0BFEA060`); a Quick Battle as Aerith
against Lightning plays to its end; `d012_tests` pass. Not run: the release disc with this change (its path is the
code as before), Linux, the Deck, a battle against Chaos. The "1 of the patch's 210 parts did not come out as it
expected" notice in the players' screenshots is the patch's first 8 MiB, which match no USA disc we have; the
executable in them comes out right, and it is not the cause.

Not verified: a whole story chapter, loading the mod's second save back,
Android (the picker is desktop only), the European disc, another mod or a patch made by another tool than xdelta3.
Online across the internet or between two computers, through the game's public server, or with a Deck or phone. A
battle refused for different mods: copies of different mods never meet in a lobby to reach one. A layer names the
image it was prepared from by path: moving that image means preparing the mod again.

30 December 2026, a player's report (the mod could not be switched on again: the restart closed the game, and the next
start had no mod). Two causes found by reading the code; which of them the player had is not known:

- V: on Windows, a restart from a folder with a space in its name started the new run with its own path in pieces, and
  it ended (PortableKit patch 0171). Reproduced and checked with a small Windows program under Wine, not with the game.
- V: a mod whose prepared file or disc image is gone was left out with at most a line in the log, and the page offered
  the restart again, or named the mod as playing. It says why now. Checked with `d012_disc_mod.cpp` built against
  stand-ins for the menu's rows, on Linux; not seen in the game's menu.
