# Keyboard and mouse: battle moves, the mouse wheel, key prompts

> 13 November 2026. PortableKit patch 0103 (`host/input/bindings.*`, `host/input/button_prompts.*`, the renderer's
> keyboard and wheel, the Controls page, settings), the port's `d012_profile.cpp`, `d012_button_prompts.cpp` and
> `d012_dialogs.cpp`. Windows, clang build, USA disc.
>
> 10 December 2026: the move keys make their moves directly and press nothing in the menus (`ComboControl::own_bit`
> in PortableKit's `host/profile.*` and the renderer, the port's `d012_combo_moves.*`, `d012_decomp_pad.cpp`, the
> replay track's moves streams).

Players on the keyboard asked on Discord for one key per battle move that takes two buttons, the mouse wheel in the
menus, and prompts that show their keys. All three are in; clicking the game's menu items is not (see the end).
The gamepad's buttons, the six moves included, are rebound in the same way since 12 December:
[Gamepad buttons](gamepad-buttons.md).

## One key for a two-button move

The Controls page's **Keyboard and mouse** section opens **Keys and mouse buttons**, a page of its own since
12 December ([Gamepad buttons](gamepad-buttons.md#pages-of-their-own)), which lists six more rows after the PSP's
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

On a pad the game takes these moves only when both buttons go down within two frames of each other: with R down
three or more frames before × or △, Lightning blocks and the dodge or dash never comes, which is what made them hard
to play on two keys. A held L still makes the assists, and a held R still enters EX Mode.

**The keys press neither button.** Until 10 December each key pressed its two buttons, so in a menu C was R and ×
(confirm), V and Z were ○ (back), G and X were □ (Mognet on the main menu), and R was △ (Customization). Now a key
makes its move and nothing else: the menus do not see it, and in a fight it is the move alone, not also ×'s jump or
○'s Brave attack (with no summon equipped, R + ○ on a pad is a Brave attack; V is nothing).

How: each key presses a button bit of its own (`ComboControl::own_bit`, bits 26 to 31 of the PSP's button word,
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
  replay track ([replay-input-track.md](replay-input-track.md), format 2) and plays them back. A battle with a move by
  its own key is saved as a `PCREPLAY.BIN`.
- **Training's input display** shows a key's move as its two buttons. A move key held through Retry (Select) or
  Load state makes no move until it is let go, as a held button makes none.
- `D012_COMBOS_AS_BUTTONS=1` (PortableKit's switch, `<prefix>_COMBOS_AS_BUTTONS`): the keys press their two buttons as
  before, and the battle's queries are the game's own.

They are rebound like any other row (`input.bind.dodge`, `input.bind.dash`, `input.bind.ex_mode`,
`input.bind.summon`, `input.bind.brave_assist`, `input.bind.hp_assist` in `settings.ini`), take a mouse button or the
wheel, and reach player 2 when player 2 plays on the keyboard. Holding R or L and pressing the face button still
works as before. **Use the classic keyboard layout** keeps them, apart from a key the classic layout takes.

The rows are the profile's (`GameProfile::combos`): PortableKit reads the key and adds the row's own bit to the pad
(its buttons, for a row with no own bit or with the switch set). The touch controls' move buttons on Android do the
same.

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
