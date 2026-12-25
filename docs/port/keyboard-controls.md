# Keyboard and mouse: battle moves, menu keys, the mouse wheel, key prompts

> 13 November 2026. PortableKit patch 0103 (`host/input/bindings.*`, `host/input/button_prompts.*`, the renderer's
> keyboard and wheel, the Controls page, settings), the port's `d012_profile.cpp`, `d012_button_prompts.cpp` and
> `d012_dialogs.cpp`. Windows, clang build, USA disc.
>
> 10 December 2026: the move keys make their moves directly and press nothing in the menus (`ComboControl::own_bit`
> in PortableKit's `host/profile.*` and the renderer, the port's `d012_combo_moves.*`, `d012_decomp_pad.cpp`, the
> replay track's moves streams).
>
> 22 December 2026: a seventh move, Lightning's Paradigm Shift (patch 0164,
> [Paradigm Shift](#paradigm-shift-l-and-r)).

Players on the keyboard asked on Discord for one key per battle move that takes two buttons, the mouse wheel in the
menus, and prompts that show their keys. All three are in; clicking the game's menu items is not (see the end).
The gamepad's buttons, the moves included, are rebound in the same way since 12 December:
[Gamepad buttons](gamepad-buttons.md).

## One key for a two-button move

The Controls page's **Keyboard and mouse** section opens **Keys and mouse buttons**, a page of its own since
12 December ([Gamepad buttons](gamepad-buttons.md#pages-of-their-own)), which lists seven more rows after the PSP's
controls. Since 13 December the page also shows the keyboard and mouse as a picture with each key's control on it
([Pictures](gamepad-buttons.md#pictures)). Each key makes its move, as the two buttons together do on a pad:

| Row | Buttons | Key |
| --- | --- | --- |
| Dodge | R + × | C |
| Dash | R + △ | R |
| EX Mode | R + □ (EX Revenge when hit) | G |
| Summon | R + ○ (not checked: the test save has no summon equipped) | V |
| Brave assist | L + ○ | Z |
| HP assist | L + □ | X |
| Paradigm Shift | L + R (Lightning) | None until one is picked |

On a pad the game takes these moves only when both buttons go down within two frames of each other: with R down
three or more frames before × or △, Lightning blocks and the dodge or dash never comes, which is what made them hard
to play on two keys. A held L still makes the assists, and a held R still enters EX Mode.

**The keys press neither button.** Until 10 December each key pressed its two buttons, so in a menu C was R and ×
(confirm), V and Z were ○ (back), G and X were □ (Mognet on the main menu), and R was △ (Customization). Now a key
makes its move and nothing else: the menus do not see it, and in a fight it is the move alone, not also ×'s jump or
○'s Brave attack (with no summon equipped, R + ○ on a pad is a Brave attack; V is nothing).

How: each key presses a button bit of its own (`ComboControl::own_bit`, bits 25 to 31 of the PSP's button word,
which the PSP does not have and the game never reads). The battle asks the pad whether a move's action bit is held,
pressed, let go or repeating (the pad module's LogicalPad queries, main `0x08872740` to `0x08872854`, which the game
calls only through the pad's vtable). The port answers yes when the raw pad holds that move's own bit the same way:
the bits the pad's own action table gives R and × together and neither alone (the dodge's `{0, 0x10}`, not R's block
or ×'s jump), read from the table each time, so a change the game makes to the table is followed. The answer is made from
the pad's own state each frame, so rollback and save states need nothing more.

- **Online**, the port's link sends the whole 32-bit button word, so both copies see the own bits. A battle on the
  game's own ad hoc exchange (a watched battle with no relay) packs 16 bits; there the keys press their two buttons
  again (`d012_combo_moves.cpp` at the exchange's pad read, main `0x0890D6EC`).
- **Replays**: the game's replay records only the PSP's buttons, so the port records each fighter's moves in the
  replay track ([replay-input-track.md](replay-input-track.md), formats 2 and 3) and plays them back. A battle with a move by
  its own key is saved as a `PCREPLAY.BIN`.
- **Training's input display** shows a key's move as its two buttons. A move key held through Retry (Select) or
  Load state makes no move until it is let go, as a held button makes none.
- `D012_COMBOS_AS_BUTTONS=1` (PortableKit's switch, `<prefix>_COMBOS_AS_BUTTONS`): the keys press their two buttons as
  before, and the battle's queries are the game's own.

They are rebound like any other row (`input.bind.dodge`, `input.bind.dash`, `input.bind.ex_mode`,
`input.bind.summon`, `input.bind.brave_assist`, `input.bind.hp_assist`, `input.bind.paradigm_shift` in
`settings.ini`), take a mouse button or the
wheel, and reach player 2 when player 2 plays on the keyboard. Holding R or L and pressing the face button still
works as before. **Use the classic keyboard layout** keeps them, apart from a key the classic layout takes.

The rows are the profile's (`GameProfile::combos`): PortableKit reads the key and adds the row's own bit to the pad
(its buttons, for a row with no own bit or with the switch set). The touch controls' move buttons on Android do the
same.

### Paradigm Shift (L and R)

> 22 December 2026, PortableKit patch 0164.

KNIGHT asked on Discord for L and R together on one button of the pad, L3. **Paradigm Shift (L + R)** is a row on
both pages, on no key or button until the player picks one (`input.bind.paradigm_shift`, `input.pad.paradigm_shift`).
In a fight it does what L and R together do: Lightning changes paradigm, and in the Emendatus disc mod Aerith raises
her field. It does not turn lock-on off or on as L does, or block as R does, and does nothing in the menus. Held, it
shifts once. It has no touch button: L and R can be held together there.

It is made differently from the other six. The pad's action table has a bit for L and R together (`{0, 0x20000}`),
but in the fights traced (`D012_TRACE_PAD_CALLS=1`, Lightning, and Aerith in Emendatus) nothing asked for it. The
shift's own check (battle `0x08B3315C`) asks for L held and then R pressed, by the bits table A gives them (`0x10000`
and `0x20000`). So the key's own bit (`0x02000000`, the Memory Stick's, which a PSP never gives a game) answers yes to
those two queries, known by where they return to (`0x08B33304` and `0x08B3333C`), and to no other
(`combo_moves::shift_button`).

## Confirm and back in the menus alone

> 18 December 2026. The port's `d012_combo_moves.*`, `d012_profile.cpp`, `d012_title_quit.cpp`,
> `d012_voices_menu.cpp` and `d012_training.cpp`; PortableKit patch 0158 (`ComboControl::touch`,
> `ComboControl::screen` and `ComboControl::shares_keys`, `host/ui/layer.cpp`, `input::PadInput::shared`).

A player on Discord asked for confirm and back on keys of their own: on the keyboard the menus confirm with ×
(Space, the jump) and go back with ○ (the right mouse button or F, an attack). Keys and mouse buttons and Gamepad
buttons each list two more rows after the moves:

| Row | Does | Default | `settings.ini` |
| --- | --- | --- | --- |
| Confirm (menus only) | What × does in a menu | None | `input.bind.menu_confirm`, `input.pad.menu_confirm` |
| Back (menus only) | What ○ does in a menu | None | `input.bind.menu_back`, `input.pad.menu_back` |

Each takes a key or mouse button on Keys and mouse buttons and a pad button on Gamepad buttons, as the other rows
do. × and ○ go on confirming and going back as before. In a fight the two do nothing: no jump, no attack, no block.

**A key can stay on another control as well.** Giving a key or mouse button to either row leaves it where it already
was, so the right mouse button can attack with ○ in a fight and confirm in the menus. Where the row works (below), a
shared key does only what the row does: the right mouse button on ○ and on Confirm (menus only) confirms, and never
also goes back as ○ would. Everywhere else, a fight above all, it does only what its other control does. The row's
help line says so: "The key can stay on another control too: the game decides which of the two acts." Two exceptions:

- **Gamepad buttons** still moves a pad button from one control to the other: a pad has few buttons and no mouse.
- **Player 2 on the keyboard**: a key on both is both in the menus (× or ○ and the menu key in the same press).

Where they work: every menu of the game's own, which is where the game asks for its confirm and cancel: the title
and main menus, Battle Mode, Player Select and its prompts, the stage and rule screen, the battle's pause and its
Forfeit prompt, the result screens, Customization, Story Mode's chapter screens. Also the port's additions to them:
the title's **Close the game?** (Back), the Options row that opens the Japanese voices' disc browser (Confirm), and
Training's pause pages.

And on the port's own screens: the menu opened with Esc, the message screens ("Close the game?", "Load this
data?"), the save and load lists and the keyboard screen. There Confirm does what Enter does and Back what Esc
does, whether it is on a key, a mouse button or a pad button (`ComboControl::screen`: the input layer turns their
presses into Enter, and into Esc's back at once, without the moment Esc waits for a Steam pad). Enter, Esc and the
pad's face buttons work as before, and the hints still name them. Two exceptions: while a text field or the
keyboard screen takes typing, a key types its letter (a pad button still confirms or goes back), and the left
mouse button always clicks. The game's prompts still show × and ○ as their own keys.

How: the game's pad turns × into a "confirm" bit and ○ into a "cancel" bit of the raw pad (main `0x08871E24`, the
confirm button the console's setting names), which the game's table A gives every logical pad as `0x4` and `0x8`.
With `D012_TRACE_PAD_CALLS=1` every menu reached asked for those two and never for ×'s or ○'s own bits, while a
fight asked only for table B's (×'s jump `{0x00100000, 0}` and the rest; the battle's pause asks for `0x4` and
`0x8` again). So each row presses a button bit of its own as the move keys do (`ComboControl::own_bit`: `0x00400000`
and `0x00800000`, the PSP's SCREEN and NOTE buttons, which a PSP never gives a game), and the four LogicalPad
queries answer yes when the raw pad holds that bit the same way and the mask asks for what table A gives the raw
pad's confirm (or cancel) held alone (`combo_moves::menu_logical`, read from table A at `0x089C9738` each time).
The answer is made from the pad's own state each frame, so it reaches player 2's pad, and needs nothing in replays
(a fight never asks) or rollback. The port's own readers of the buttons count the two bits as × and ○: the title's
question, the voices' row (which also keeps the press from the game), and Training's pause, which waits for ×, ○,
START and the menu keys to be let go before a rebuilt page takes a press.

- **Online**, the link sends the whole button word, so both copies see the bits. On the game's own ad hoc exchange
  (16 bits) they press × and ○ instead, as the move keys press their two buttons there, so in such a battle they
  also jump and attack.
- **Touch controls** show no button for them (`touch = false`): their own × and ○ already confirm and back out.
- `D012_COMBOS_AS_BUTTONS=1` (PortableKit's switch) makes them press × and ○ everywhere.

The rows' keycaps in the keyboard picture read "Confirm" and "Back" (the first word of the row).

How a shared key is kept apart (`ComboControl::shares_keys`, which Dissidia sets on the two rows):

- PortableKit's Controls page takes no key from another control for such a row, nor from it for another control
  (`input::assign`, `input::keep_saved`); two such rows never share one key.
- Each read of the keys reports, beside the buttons, those held only by keys that such a row has too
  (`input::PadInput::shared`; the renderer drops those the gamepad or the touch controls also hold;
  `hle_extension::shared_buttons()`, interface version 10, for the last read the game made).
- The port's answer to a query on player 1's logical pad leaves out the table A bits that those buttons alone give
  (`combo_moves::hidden`, `hidden_bits`): the right mouse button held as ○ and as the confirm gives `0x2008` on a
  disc where × confirms (○'s own `0x2000` and the cancel `0x8`), so the main menu, which asks for the cancel first,
  sees only the confirm. A release is hidden when the same read let go of a menu key's bit, as a shared key lets go
  of both. A × or ○ held by another key or by the pad in the same read is not hidden.
- Not while they fight: a fighter's own code asks for table A's circle as well (battle `0x08B36C04`, while the
  fighters move), so nothing is hidden in a battle in its phases 2 to 4 (FIELD `+0x48`) whose flow is at 0 (battle
  `0x08B0CF20`) and whose pause list is closed (FIELD `+0x240`). The pause, the final blow and the results are menus.
- The port's own readers do the same: the title's **Close the game?** is not asked for a ○ that a shared key holds,
  and the voices' Options row takes the shared × or ○ from the game with the confirm. On the ad hoc exchange (16
  bits) a shared key presses only its other control.
- `D012_TRACE_COMBO_MOVES=1` logs each hidden answer (`[move] ... hid 00000008`).

## L2 and R2 beside the moves

> 19 December 2026, [issue 40](https://github.com/VCKing101/Dissidia012-pc/issues/40), PortableKit patch 0159.

A key on L2 or R2 (1 and 3 by default) can also be one of the moves' keys, and a move's key can be added to L2
or R2: neither takes it from the other. The key then does both: in a fight the move, on the loading screen and the
skill pages L2 or R2. With a disc mod on, only L2 shares: R2 needs a key of its own
([gamepad-buttons.md](gamepad-buttons.md#l2-and-r2-beside-the-moves)). Another move or a PSP control still takes it, as before. The rows' help says so. The rule and
why it holds are in [gamepad-buttons.md](gamepad-buttons.md#l2-and-r2-beside-the-moves), where it began, for the
pad's triggers.

## The mouse wheel

**Wheel Up** and **Wheel Down** can be bound to any control. Each notch is one short press: the control is held for
two of the game's pad reads and let go for two, so a menu moves one row per notch however fast the wheel turns. At
most four notches wait; turning the other way drops them. The wheel counts while the window has the pointer (the
**Mouse** row), as the mouse's buttons do.

By default the wheel is D-pad up and down, which moves through the game's lists. A `settings.ini` written before this
version held every binding, so the wheel is added to D-pad up and down there once, where those rows have room and the
wheel is bound nowhere else; the file then says `input.bindings_version=2`, and the wheel is never added again.

In a fight the D-pad moves the camera (up raises it and draws back, down lowers it and comes in close, left and
right swing round; it stays where it is left), and the fighter does not move. So the wheel scrolls the menus and
tilts the battle camera, with the same two bindings.

## Key prompts

**Button prompts** has a sixth choice, **Keyboard**, and Automatic shows it whenever player 1 played last on the
keyboard or the mouse's buttons, or has no controller. Each of the PSP's buttons is drawn as the key or mouse button
bound to it first, on the game's own silver key (the one its L and R already have): `SPACE`, `E`, `Q`, `SHIFT`,
`ENTER`, `BKSP`, arrows, and a mouse with the bound button filled in. The game's hints change with them ("SHIFT + E :
Enter EX Mode", "Press SHIFT while holding Q to Change Paradigms!"), and so does the MANUAL badge. Touching the
controller switches back to its buttons; the textures are drawn again at each switch.
[button-prompts.md](button-prompts.md) has the details.

The port's own message, save and keyboard screens answer Enter and Esc on the keyboard, so in the keyboard style
their hints read "Enter: OK" and "Esc: Back".

## The keypad with Num Lock

> 18 November 2026. PortableKit patch 0112 (`host/input/bindings.*`, the renderer's key read, the Controls page's
> capture, the input script), the port's `d012_button_prompts.cpp`.

A player on Discord moved with the keypad's 8 4 5 6 on the PSP emulator and pressed Num Lock to turn the same keys
into camera keys. The emulator saw Windows' keys: with Num Lock off the keypad sends the keys printed under its
numbers (Up for 8, Left for 4, Right for 6, Clear for 5), and the D-pad, bound to those, turns the camera in a
battle. The port bound keys by their place on the keyboard and never asked Num Lock, so Keypad 8 was Keypad 8 either
way.

Now the keypad's numbers with Num Lock off are keys of their own, named after the keys printed under them: Keypad
Up (8), Keypad Down (2), Keypad Left (4), Keypad Right (6), Keypad Clear (5), Keypad Home (7), Keypad PageUp (9),
Keypad End (1), Keypad PageDown (3), Keypad Insert (0) and Keypad Delete (Period). On the Controls page a keypad key
pressed with Num Lock off is bound as that key. A keypad key bound both ways presses one control with Num Lock on and
the other with it off; bound only one way, it presses that control whatever Num Lock says, so a keypad bound before
this, or bound with Num Lock off and played with it on, works as before. They are not the arrow keys: the arrows stay
bound as they were.

The player's layout:

1. Num Lock on: bind Move forward, back, left and right to Keypad 8, 5, 4 and 6.
2. Num Lock off: add Keypad 8, 5, 4 and 6 to D-pad up, down, left and right. They show as Keypad Up, Keypad Clear,
   Keypad Left and Keypad Right next to the arrow keys. (Camera up and so on work too; in a battle the D-pad already
   turns the camera.)

Then Num Lock switches the four keys between moving and the camera, as on the emulator. The prompts draw a Num Lock
off key as the key printed on it: an arrow for Keypad Up to Right, `HOME`, `PGUP` and so on, `KP5` for Keypad Clear.

## Clicking the game's menus

Not built. The game moves through most of its menus with one shared list cursor (set up by main `0x088D46E4`, moved
by `0x088D688C`, 126 call sites in the menu overlay), so the port could find out which list is live and walk its
cursor to a row with D-pad presses through the input record. But nothing tells where a row is on screen: every
screen has its own table of parts and attachment points. Each screen would need its own row positions, from about an
hour each for the main menu, Battle Mode and Options to days for Customize, and Player Select has a cursor of its own.
The pointer is also captured (hidden) while the game has input, and the left button is △ by default. The wheel
covers moving through lists; a click-to-select for a few screens remains possible if wanted.

## Switches

- `D012_WHEEL_HOLD=N`, `D012_WHEEL_GAP=N`: the game's pad reads a wheel notch is held and let go (2 each).
- `D012_BUTTON_PROMPTS=keyboard`: the keyboard style for this run.
- `D012_NO_NUM_LOCK_KEYS=1`: the keypad's numbers are bound and read as the numbers whatever Num Lock says, as before
  patch 0112.
- `D012_TRACE_PAD=1`: logs the bindings (the combos' too), every change of the buttons the game reads, and Num Lock
  as the bindings see it.
- `D012_COMBOS_AS_BUTTONS=1`: the move keys press their two buttons, as before 10 December.
- `D012_TRACE_COMBO_MOVES=1`: logs each query a move key answered yes (`[move]`: held, pressed, let go or repeat, the
  caller and the mask).

## Tested

On Windows with the clang build and the USA disc, keyboard only (no controller connected), scripted:

- The combos, on the build before this change with a virtual pad pressing both buttons in one read and with R or L
  held first, in a Quick Battle forced into local versus so the opponent stood still (`D012_TRACE_VERSUS` for the
  fighter's state): R + × dodged (and only within two frames of R), R + △ dashed (a burst towards the opponent, not
  △'s own dash), R + □ entered EX Mode and, when hit, EX Revenge, L + ○ and L + □ called Vaan's Brave and HP
  attacks once his gauge allowed. L alone turns lock-on off and on; L + R is Lightning's Paradigm Shift.
- With this build, keys only: C, R, Z, X, G and V each sent their two buttons in one read (`D012_TRACE_PAD`:
  `0x4200`, `0x1200`, `0x2100`, `0x8100`, `0x8200`, `0x2200`); C dodged and G entered EX Mode
  (`D012_TEST_EX_FULL`).
- The wheel on the main menu: one notch down from Story Mode was Battle Mode, another Communications Mode, one up
  Battle Mode again, three down Collection. The earlier build moved one row for presses of one, two and three reads,
  on the main menu and in Battle Mode, unthrottled and at normal speed. In a fight, notches up and down raised and
  lowered the camera.
- `settings.ini` from before (every binding saved, no wheel): D-pad up and down read "Up / Wheel Up" and
  "Down / Wheel Down"; the Controls page listed the six rows with their keys.
- Prompts: the main menu's "Customization" and "Mognet" showed the mouse with its left button and `E`, the MANUAL
  badge `ENTER`, the battle hints `SHIFT + E` and `SHIFT` / `Q`, the autosave notice "Enter: OK". All nine sheets
  drawn outside the game with the default keys, arrows, the wheel, the keypad, F10, PGDN, and nothing bound.
- PortableKit's input, settings and profile tests and the port's tests pass.

Not tested: a summon (none equipped), other fighters than Lightning, player 2 on the keyboard, online and replays
(the combos are plain buttons in the input record, the wheel plain D-pad presses), a real mouse wheel and a
touchpad's fractional scrolling, the Linux build, the Steam Deck, the European disc, the screens the route does not
reach.

Num Lock (18 November), on Windows with the clang build and the USA disc, keyboard only, scripted
(`numlock on|off` sets SDL's Num Lock):

- With Move on Keypad 8 4 5 6 and the D-pad on Up / Keypad Up, Down / Keypad Clear, Left / Keypad Left and Right /
  Keypad Right, at the title menu (`D012_TRACE_PAD`): Num Lock on, Keypad 8, 5 and 4 pushed the stick up, down and
  left; Num Lock off, Keypad 8, 5, 4 and 6 pressed the D-pad's up, down, left and right (`0x10`, `0x40`, `0x80`,
  `0x20`) and not the stick; the arrow keys pressed the D-pad either way; Keypad 2 and 9, bound neither way, pressed
  nothing. The title menu's cursor moved for both.
- With nothing scripted, the game read Num Lock on, as Windows had it, and Keypad 8 moved.
- The Controls page with Num Lock off: Enter on D-pad up, then Keypad 8, read "Up / Keypad Up"; D-pad down and
  Keypad 5 read "Down / Keypad Clear"; Move forward kept Keypad 8, and `settings.ini` kept both.
- Prompts on the main menu with △ on Keypad Down, □ on Keypad Clear and START on Keypad PageUp: a down arrow by
  "Customization", `KP5` by "Mognet" and `PGUP` on the MANUAL badge.
- PortableKit's framework tests but the ad hoc ones, the new Num Lock cases among them. The settings tests link
  again: their target lacked `host/input/players.cpp` (`format_player_device`), which patch 0112 adds.

Not tested: pressing the real Num Lock key while the game runs (the script sets SDL's state; SDL follows the key
and the system's state when the window gains focus), a battle, Linux and the Steam Deck (which has no keypad), a
keyboard without a keypad, player 2 on the keyboard.

The keys making their moves directly (10 December), on Windows with the clang build and the USA disc, keyboard and
the virtual pad, scripted, on copies of the Training and replay test saves:

- Menus: C, R, G, V, Z and X each pressed only its own bit (`D012_TRACE_PAD`: `0x4000000` to `0x80000000`), and
  nothing moved on the title menu, the main menu (where R used to open Customization and G and X Mognet), Quick
  Battle's Player Select and its "Play as this character?" prompt (where C used to answer Yes and V to go back). With
  `D012_COMBOS_AS_BUTTONS=1`, C on the title menu opened Load game again, as before.
- Training, Jecht against Lightning: C dodged (the battle asked whether the dodge's `{0, 0x10}` was pressed, caller
  battle `0x08B31518`). Jecht's motion went from 1 to 400 the next read and back to 1 43 reads later, the same as a
  pad's R + × to the read. R dashed the same as R + △ (state 19, motion 242, 243 fifteen reads on; the dash's
  `0x80` asked as pressed at `0x08B30D48`). G entered EX Mode (`0x100` asked as held at `0x08B31388`). The one difference from the pad is a
  fighter field that mirrors × or △ held (`+0x380`'s third word) for the reads the pad held them. The input display
  showed the keys as `SHIFT` + `SPACE` and `SHIFT` + `E`.
- A Quick Battle, Lightning against Lightning, with C and R in every round: 10 dodges and 11 dashes answered (the
  battle did not ask for the rest, pressed while Lightning attacked or was hit), the replay saved as a
  `PCREPLAY.BIN` of format 2 with 132 frames of moves. Played back it put back the same 132 frames, and the walk
  trace's positions of both fighters matched the battle at every one of the 191 frames both logged (by the replay
  clock, to frame 2283 of 2400). The same replay played with `D012_COMBOS_AS_BUTTONS=1`, so with no moves answered,
  parted from the battle at frame 783 and ended at frame 1903.
- On main with Training's attacks and save state (12 December, PortableKit 0147 and 0148): C dodged and R dashed
  in a Training fight, shown as `Left Shift` + `Space` and `Left Shift` + `Mouse Left`. C held through Select's
  start again made no dodge; R pressed while C was still held dashed, and C dodged again once let go. Whether the
  held C would have dodged without the change was not run.
- The port's tests: the move table (which bits each key gives, from table B's rows) and the track's format 2 (round
  trip, format 1 when there is no move, a move past the end, refusal as newer, format 1 not reading format 2's
  streams).

Not tested: the summon and the assists making their moves (neither test save has a summon or an assist for the
player; V, Z and X were not asked for), an online battle (two copies need someone at the PC for the firewall), the
game's own ad hoc exchange, player 2 on the keyboard, the touch controls on Android, Linux and the Steam Deck.

Confirm and back in the menus alone (18 December), on Windows with the clang build and the USA disc, keyboard and
the virtual pad, scripted, each capture looked at, with `input.bind.menu_confirm=M`, `input.bind.menu_back=N` and
`input.pad.menu_back=Right Paddle 1` in a copy of the Training test save:

- `D012_TRACE_PAD` read M as `0x400000`, N as `0x800000`, the paddle as `0x800000`.
- M chose Load game on the title, Battle Mode, Quick Battle, a fighter and the Yes of each Player Select prompt,
  Enter Battle, the VS screen's Next, Opponent Info's NEXT, Forfeit and its Yes, Return to Battle Setup; N and the
  paddle backed out of Battle Mode; N closed the battle's pause. Each was a `[move]` yes for mask `0x4` or `0x8`.
- In the fight, M and N three times each: no query answered yes (`D012_TRACE_PAD_HITS`), where Space then gave the
  jump's (`{0x00100000, 0}` held and pressed, `0x8` of table B's high word pressed).
- N on the title asked "Close the game?".
- Training's pause: M opened the Moves tab's attack picker, N went back one page (the guard logged "a held press
  (status 2) not taken" for the N still held, where the pause would otherwise have gone back two).
- Gamepad buttons listed both rows (Back on P1, the picture naming P1 "Menu back" before the rename); choosing
  Confirm and pressing Left Paddle 1 saved `input.pad.menu_confirm=Left Paddle 1`. Keys and mouse buttons listed
  Confirm (menus only) M and Back (menus only) N, the keycaps reading "Confirm" and "Back".
- The port's tests (the bits, `menu_as_buttons`, `menu_logical` with table A and table B rows) and PortableKit's
  input, touch, profile (`touch_combo_index`) and settings tests.


The port's own screens (18 December, the same way, `input.pad.menu_back` and then `input.pad.menu_confirm` on Right
Paddle 1):

- Title: N asked "Close the game?", N again closed it; N then M answered No (the focused answer) and the title
  stayed, with no Load opened by the same press.
- Load: M opened the list, N backed out ("LISTLOAD -> cancel (player)") without asking to close the game; M on
  the save asked "Load this data?", N went back to the list, M and M loaded it (`LISTLOAD -> "GameData00"`).
- The Esc menu: M on Resume closed it, and the game's main menu did not move; M on Settings opened it, N went back
  to the list, the paddle (as Back) closed the menu, and with Confirm on it the paddle opened Settings.
- Typing: M on the Controls page's Player name opened the field; M and N then typed "mn" and the field stayed
  open; Return saved `input.name=Playermn`; N afterwards went back a page. A first build held Enter down after M
  opened a field (the key's release was taken as typing), which closed the field again and let N back out: releases
  now always let go.

A key on both (18 December, the same way, with the mouse on and the default keys, the right mouse button on ○ and
`input.bind.menu_confirm=Mouse Right`, the left on △ and `input.bind.menu_back=Mouse Left`, `D012_TRACE_PAD` and
`D012_TRACE_COMBO_MOVES`):

- The right button read `0x402000` (○ and the menu confirm). It chose Load game on the title, without "Close the
  game?"; on the port's Load list it chose the save and Yes (`LISTLOAD -> "GameData00"`).
- Main menu: the left button asked "Save and return to the title screen?" (back), with no Customization (△); the
  right button answered No. The right button on Battle Mode: `pressed ra=089E46A4 ... mask=00000000:00000008 hid
  00000008`, then the confirm's yes, and Battle Mode opened (the menu asks for the cancel first, so before the fix
  the press went back). The same on Quick Battle, a fighter, the CPU, Enter Battle, the VS screen and Opponent Info.
- The setup screen: the left button went back to the CPU's Player Select, no Customization.
- The fight: C (dodge) was asked for by the fighter (`ra=08B31518`), so the player had Lightning; the right button
  made her attack ("Ravager" shown, a swing), with no `hid` line. A first build hid table A's circle there too
  (`ra=08B36C0C ... hid 00002000`); the fight check above came from it.
- The battle's pause: the left button closed it; the right button on Forfeit asked "Forfeit this battle?" (`hid
  00000008` for the pause's cancel), its Yes ended the battle, and on the end menu it chose Return to Battle Setup.
- Controls: the right button opened the page from the Esc menu; F on Confirm (menus only) gave `Mouse Right / F`
  there and kept `input.bind.circle=Mouse Right / F`; the help line read as above. F on the setup screen then
  entered the battle.
- The port's tests (`hidden_bits`: ○ shared on either disc, × held beside it, table B rows, a combination row) and
  PortableKit's input (`assign`, `read` and `keep_saved` with sharing rows) and profile (`sharing_combos`) tests.

Not tested: online and the game's own ad hoc exchange, player 2 on the keyboard, the Japanese voices' Options row,
Story Mode's world map, Android (the touch controls without the two buttons), Linux and the Steam Deck, the European
disc; on the port's screens, the keyboard screen (the game asking for a name), a hold-to-leave wait (Back held, as
Esc held), a real pad and a mouse button. With a shared key: Training's pause, Customization, Story Mode, a disc
where ○ confirms, a release the game acts on (none was seen), input records and replays.

Paradigm Shift (22 December), on Windows with the clang build and the USA disc, the virtual pad and keyboard, scripted,
on copies of test saves, with the row on L3 (Left Stick) and on T:

- Training, Lightning: L3 changed her from Ravager to Medic, L3 held for 40 frames to Commando and no further, T to
  Ravager. `D012_TRACE_COMBO_MOVES=1` showed the two queries above answered and no other. The lock-on stayed.
- Emendatus (its 100% save), Aerith in Training: L3 and T each raised her field, as L and R on the pad then did.
- Menus: on Customization's Abilities and Equipment pages, where R opens the next page, L3 did nothing.
- L3 and R3 together still opened the port's menu. Gamepad buttons showed the row with LS, named L3 "Paradigm Shift" on
  the picture, and added the share button as its second (`input.pad.paradigm_shift=Left Stick / Misc`).
- A Quick Battle won with eight shifts by L3 was saved as a `PCREPLAY.BIN`. Played back in a new run with the row on
  nothing, it made the eight shifts and ended the same way. The 1.0.0 build refused it: "This replay was made by a newer
  version. Update to play it."
- PortableKit's tests but the ad hoc ones, and the port's.

Not tested: a real pad, online, player 2, other fighters whose form changes, Aerith's field in a replay, Emendatus's
starter pack, the European disc, the Steam Deck, Linux, Android.
