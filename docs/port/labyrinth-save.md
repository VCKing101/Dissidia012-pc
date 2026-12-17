# Saving a Labyrinth run

> 6 December 2026. `port/host/d012_labyrinth.cpp`, `d012_labyrinth_rules.cpp` (+ `d012_tests`), calls from
> `d012_versus_menu.cpp` and `d012_hle.cpp`. Windows, clang build, USA disc, the 100% test save as slot 10.

On a PSP a player could leave a Labyrinth run in sleep mode. The game itself cannot stop a run and go on with it
later: every way out ends the run (medals tallied, the save's things given back), and a tent only stores prizes.
The port adds a way:

- The question the Labyrinth asks when the player chooses EXIT (the tent question, and the cottage one) has a fourth
  row, **Save run and exit.** The run is written to `LABYRINTH.RUN` in the save's own folder
  (`ms0/PSP/SAVEDATA/ULUS10566GameData09/` for slot 10), the game leaves as for "Exit without pitching a tent"
  with its results confirmed at once (the screen fades to white, "Now Saving...", the autosave), and the start menu
  comes back in Battle Mode instead of the Labyrinth's Character Select.
- The next time Labyrinth is chosen in Battle Mode, a screen in the game's look asks **Continue saved run**
  (its panel: the floor, the party, the assists, the medals), **Discard run and start new**, or **Cancel** (back to
  Battle Mode). Continuing deletes the file: a run is saved once and continued once. A file that belongs to another
  save, or that cannot be read, offers only Discard and Cancel.

`D012_NO_LABYRINTH_SAVE=1`: no fourth row and no entry screen.

## What a run is

Found by watching memory around a battle, a trip to Customize and an exit (whole-RAM dumps, `D012_LABYRINTH_DUMP_DIR`
below). The Labyrinth is "Colosseum" inside the game: menu overlay `0x089ED0D8..0x08A1B1F0`, object at
`*(menu 0x08A0B6A0)`, its work block (0x33C90 bytes, in its `CLSUM::BUF` heap) at object `+0x14C`.

- **The board block**, work `+0x2724`, 0x9AC bytes: the board, hand, party and run state. Before a battle the game
  copies it to a buffer of its own (pointer at main `0x09B6DA50`, allocated by menu `0x08A04E84` through main
  `0x08862758`), and after it builds the board from the buffer again (menu `0x089FAB54`, every entry mode but 0).
  Known fields: the medals the board shows `+0x10` (u16; menu `0x089F3498` draws it and many other places read it),
  floor record `+0x0A` (u16), points `+0x80`, every medal won in the run `+0x84`, treasures opened `+0x88` (menu
  `0x089F1E98` adds one per treasure, whatever it cost), party `+0x760` and assists `+0x788` (five s32 character IDs
  each). The first builds took the medals for `+0x84` less `+0x88`, which matched while every treasure cost one
  medal; a player's run on 13F had 216 that way and 135 on the board (v0.10.2).
- **The party members' records**: each character's record in the save (0x778 bytes, main `0x088CB164(save root
  +0xF58, character)`) keeps what the run does to the character: the HP lost `+0xC` (u32: menu `0x089FA8AC` stores
  maximum less current after a battle, `0x089FA83C` gives the HP back from it), the EX gauge `+6` (u16, up to
  10000), and the gear worn in the run in the five sets of 0xC6 bytes from `+0x10`: equipment (4 x s16 at set
  `+0x9A`), accessories (10 x s16 at `+0xA2`), assist (`+0xB8` character, `+0xB9` costume), summonstone (`+0xBA`)
  and five byte pairs at `+0xBB`. The end of a run clears `+6` and `+0xC` for every character (main `0x088F3B18`)
  and gives each member's own gear back over the run's (main `0x088F37BC`, then main `0x088F3B80` takes off what the
  inventory no longer holds).
- **The mode block**, main `0x09B6DA40`: `+0` the entry mode (set by menu `0x089EF05C(object, mode, first
  character)`: 0 a new run from Character Select, 1 and 2 back from a battle won or lost, 3 back from Customize),
  `+4` the run's first character, `+8` the board state to come back to, `+0xC` the floor's loaded resource (0 here
  leaves the board waiting for ever after the next battle), `+0x10` the board buffer. Main `0x09B6DA54` beside it is
  the game's `rand()` state, which a battle resets: not part of a run.
- **The save's Labyrinth section**, save root `+0x1E208` (0x1BD0 bytes; save root at `*(main 0x089D712C)`): five
  party records of 0xD8 bytes (character ID first), then three prize stores of 0x5BC bytes (683 item counts...),
  counters and four 3200-bit sets. As a run starts (main `0x088F40AC`) the game puts the save's gil, equipment,
  accessories and summonstones away in the first store and sets the inventory's counts to zero (main `0x088F2E68`),
  and each character who joins has the equipment of all five sets moved into a party record (main `0x088F3550`,
  through `0x088F3704`). During a run the inventory's counts are what the run found. Every end of a run puts them
  back (main `0x088F40F0`, from the exits at menu `0x089F9D88`, `0x08A04BE8`, `0x08A06AD8`, and from loading a save,
  main `0x088ABCDC`).

The inventory block (save image `+0xE7D8`, 0x160C bytes) is 683 equipment entries then 630 accessory entries of
`{s16 id, s8 count, u8 flags}`, 64 summonstone slots `{id, uses, recharge, flags}` at `+0x1484`, and the gil at
`+0x15E8`. A run start zeroes exactly the counts, the summonstones' uses and flags, and the gil.

## Saving

"Save run and exit" sets the run to be saved and hands the game row 1 (below). The exit runs as the game's own;
in main `0x088F40F0` from the Labyrinth the port first takes the run (the board block, the mode block's `+4`, `+8`
and `+0xC`, the party records' characters, each member's HP lost, EX gauge and run gear from the character's
record, the inventory block, and a summary: floor name and number from the floor's record at work `+0x34`, `+6`
and `+8`, party, assists, medals, points), lets the game put the save's things
back, and writes the file with an FNV-1a check of the Labyrinth section as the exit left it. The exit's tally
gives a PP per medal (4 for 4 medals, seen) and adds them to the save's PP ever won (save image `+0xFDF0`, which
rises with every PP a battle gives too); both are put back to what they were when the row was chosen, so a run's
medals are turned into PP once, when it really ends, however often it is saved and continued. The Labyrinth's end then starts
the start menu (menu `0x089E0BDC`) where it would start Character Select (menu `0x08A86A2C` from
`0x089EEFC0`), so a new run cannot start past the entry screen while a run is saved.

The results of that exit (board state 11, menu `0x08A04AF8`; the states' handlers are a table at menu
`0x08A0B6A4`) wait for the player. Confirming them (menu `0x08A04DD8..0x08A04E64`) fades the music out (main
`0x0889F264` on the sound object at main `0x089D6C30`, over main `0x088D4C5C`'s 15 frames), sets the board's flags
(work `+0x3280`) bit 1 and clears bit 4, and starts a white screen fade (main `0x08873D34`, colour by main
`0x08873DB0`) whose end (menu `0x089FE5D8`) sets bit 4 again. With both bits the handler ends the run (where the
port saves it), starts the autosave (flag `0x2000`) and, once it is done, leaves (states 14 and 15). For a run
being saved the port does the confirming itself on the results' first frame, from the handler's call to their
update (menu `0x089F9C08`): the screen goes white at once and the game saves.

The results count up with a ticking sound (menu sound 21 through main `0x088D4BF4`; the handle is kept with the
count, work `+0x3250 + 0xC`, and `+0x3264 + 0xC` for the second). A count stops its sound when it reaches its end
(menu `0x089F26E0`, main `0x088D4C40`). The game takes the confirm only once the counts are done (work `+0x3238`
bit `0x200`); a press before that ends them at once (menu `0x089F9A78`, from `0x08A04DD0`). The port's confirm
calls that first. Without it (v0.10.0 to v0.10.2) the ticking went on in the start menu after "Save run and
exit", one more each time a run was saved in the same session.

File (`d012_labyrinth_rules.cpp`): `D012LABY`, version 2, the save's game name and folder (save root `+0x21C` and
`+0x22C`, the game's request for `DISSIDIA.BIN`), the section check, the mode block's words, the party records'
characters, the summary, the board block, the inventory block, the members (count, then each one's character, EX
gauge, HP lost and 5 x 0x29 bytes of set gear), FNV-1a of all of it. About 9 KB. Version 1 (v0.10.0 to v0.10.2)
had no members and is still read: such a run continues with full HP and without its gear, as it did then.

## Continuing

Battle Mode's Labyrinth row leaves for destination 5, whose launcher (menu `0x089E0E68`) starts Character Select
with menu `0x08A86A2C(object, 1)`. With a file in the save's folder the port shows PortableKit's choice screen
there (`choose_over_game`, drawn by the native dialogs), the game paused, and checks the file against the save's
Labyrinth section first. On Continue it does what the game does as a run starts, on the save as it is now, so levels,
equipment and items gained meanwhile stay:

1. the run area must be empty (it is after any end of a run);
2. main `0x088F2E68`: the save's things put away;
3. main `0x088F3550` for each of the run's party records: each member's equipment put away again;
4. each member's HP lost, EX gauge and run gear written back into the character's record, over what the join has
   just cleared (the bytes the join puts away, nothing else of the set);
5. the inventory's counts, summonstones' uses and flags, and gil from the run (`merge_inventory`);
6. a board buffer from the game's allocator with the board block, the mode block's words;
7. menu `0x089EF05C(object, 3, first character)` in place of Character Select: the Labyrinth starts as back from
   Customize and builds the board from the buffer, as after a battle (the HP from the records' `+0xC`).

Discard deletes the file and starts Character Select. Cancel starts nothing there and starts the start menu at the
game's next vblank wait (`sceDisplayWaitVblankStart[CB]`, wrapped in `d012_hle.cpp`): the launcher runs inside the
start menu's own task as it ends, and starting the menu from there left a white screen.

## The fourth row

The Labyrinth's questions are one dialog (menu `0x08A05F60`) built from a table of kinds (menu `0x08A0B574`, 0x24
bytes each: type, body text, three row texts, the default row, the parts and texts layouts at `+0x10` and `+0x14`,
the rows' sounds at `+0x18`). Kind 0 is the tent question, kind 2 the cottage one. Arrays by ID in the work block:
layouts `+0x88`, parts `+0x488`, texts `+0xA8C`. The frame is part 308 (row slots 2, 1, 0), each row a plate
(310 to 312, layout 71, animation 1 lit, 2 not) with a glow shown when chosen (313 to 315), its text (114 to 116)
and a copy shown when chosen (117 to 119); the hand is 309. The cursor is work `+0x3468`, its row `+0x346C`.

- **Made** at the dialog's cursor set-up (main `0x088D46E4` from menu `0x08A06238`), which gets a last row of 3: two
  more parts from layout 71 (IDs 316 and 317), attached with main `0x088D3CF0` and moved one row below slot 0 (the
  step from slot 1 to slot 0 carried on, as the versus rows are below Battle Mode's), and two texts made from the
  string, kept below the EBOOT at `0x08803800` with their layouts at `0x08803880`.
- **Drawn**: a layout's parts are a list drawn from its tail (`+0`) to its head (`+4`), and a clone joins at the tail,
  under the frame. The row's parts are moved to just after the head (the hand), the glow before the plate.
- **Lit**: the game's highlight (menu `0x089FB174`) and its hand and texts (menu `0x089FB324`, each frame) know three
  rows. With the fourth chosen the port puts the three out as the game does and lights the fourth; its texts are
  placed each frame by their own layout (main `0x088D44EC`), and the chosen row's again (main `0x088D4584`). The
  layout lists the copy before the label, as the game's does (117 before 114): the copy is drawn first, so lit it
  is the dark shadow under the white label, down and to the right.
- **Chosen**: the dialog plays the row's sound (main `0x088D4BF4` from menu `0x08A0649C`) and then reads the row back
  to answer 4 + row. On the fourth the row becomes 1, "Exit without pitching a tent", and the run is set to be saved.
- **Released** with the dialog's parts (main `0x088D3C24` with menu `0x08A09506`).

Local versus overrides main `0x088D46E4`, `0x088D3C24` and `0x088D4BF4` too (`d012_versus_menu.cpp`); its overrides
call `labyrinth::dialog_last_row`, `dialog_parts_released` and `dialog_sound`. With local versus off the Labyrinth
registers those three itself.

## Switches

- `D012_NO_LABYRINTH_SAVE=1`: the feature off.
- `D012_TRACE_LABYRINTH=1`: the entry mode, the board's state and every change to the board block, logged.
- `D012_LABYRINTH_DUMP_DIR=<dir>`: also the whole of guest RAM and a summary at each entry and board exit, and when
  `<dir>/dump.req` appears (its first line names the dump); `<dir>/poke.req` lines `OFFSET VALUE` (hex) write board
  block words, and `@ADDRESS VALUE [WIDTH]` guest memory (WIDTH 1, 2 or 4 bytes).
- With the trace on, the end of a run and the port's confirm log how many count sounds are still playing.
- `D012_TEST_LABYRINTH_SAVE_ON_EXIT=1`: every "Exit without pitching a tent" saves, for tests without the row.

## Checked

`d012_tests`: the file round trip, refused damaged, cut and other files, the inventory merge, the entry screen's
lines. In the game (scripted runs with screenshots, RAM compared before and after):

- the row drawn, lit and chosen (its text lit as the game's rows, compared pixel by pixel); the run saved with no
  press after choosing it (white fade, "Now Saving...", Battle Mode); with local versus on and off;
- a run with medals won and spent (Defeat with Select): saved on the second floor with 4, the entry screen and
  the board showed 4 after Continue, and saving again gave no PP and no PP ever won;
- Continue right after saving and after a restart: the board block, inventory and character records as before
  the save (one byte of the Labyrinth section differs: the store's date), PP unchanged;
- a party member who joined before the save has his equipment put away again on Continue (the same 11 bytes as
  the game's join);
- a battle, a game over and a normal exit after Continue: the save back to normal afterwards;
- Discard (file deleted, Character Select) and Cancel (Battle Mode, file kept).

## Not checked

- A real gamepad, Linux, the Steam Deck, Android, the European disc.
- The cottage question (same dialog type; not seen), deeper floors, bosses, a pitched tent while a run is saved.
- The game's check for CP-raising accessories is not run again on Continue.
- Whether the results show for a frame or two before the white fade covers them (the first capture, 0.6 s after
  choosing, was already white).
- The port reports English as the console's language, so the game's text is always English and the row's English
  label matches it; no other language was tried.
