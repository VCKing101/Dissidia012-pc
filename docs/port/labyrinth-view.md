# Labyrinth: the map's room cursor and the held Job Cards

> 19 December 2026. `port/host/d012_labyrinth_view.cpp`, `d012_labyrinth_view_rules.hpp` (+ `d012_tests`).
> Windows, clang build, USA disc, the 100% test save as slot 10 with a saved run (Cloister of Beginnings 2F).

Two things the Labyrinth's board did not let a player look at, both asked for by TEEMAD on Discord:

- **The map's rooms.** The map (Select) showed only the player's room by name. Now the D-pad brings out a cursor
  on the room you are in and moves it over the map's rooms, faded or visited. The room's Cloister and floor
  ("Cloister of Encounters 6F") replace the legend while the cursor is out. Circle puts the cursor away and
  brings the legend back; Circle again, or Select, closes the map. L and R still scroll a page, and Cross does
  nothing while the cursor is out.
- **The Job Cards you hold.** Once played, a Job Card sits in the three slots right of the hand, and only the
  Manual described it. Now Square on the board moves the card cursor to the held cards, and the panel shows the
  card under it as it shows a Job Card in the hand: its name, Use or Active, its effect, and its line at the
  bottom. Left and right pick another held card. Square or Circle goes back to the hand; Triangle and Select
  go back too and open Customization or the map, as their prompts say.

Both have a prompt in the top bar beside the game's own, drawn the way the game draws its prompts (the Button
prompts setting changes the button): **Job Cards** with Square on the board, while a card is held, and **Check
rooms** with the D-pad's four arrows on the map.

`D012_NO_LABYRINTH_VIEW=1` turns both off. `D012_TRACE_LABYRINTH_VIEW=1` logs what they do.

## How

The Labyrinth is "Colosseum" inside the game (menu overlay `0x089ED0D8..0x08A1B1F0`, object at
`*(menu 0x08A0B6A0)`, work block at object `+0x14C`; [labyrinth-save.md](labyrinth-save.md)). The decomp branch
(`claude/game-decompile-speedup-bbc65d`) has the pad manager in `docs/research/pad-module.md`.

### Where the buttons are read

- State 7 is the board (`menu 0x08A02358`, work `+0x3278` = 7). While the hand waits for a card it calls the
  map's frame, `menu 0x08A0689C (object, -1)`, every frame (from `0x08A037B4`), whether the map is open or not.
- The map's kind is the work block's `+0x38A0`: 0 none, 1 the start points' map (picking where a run starts), 2 a
  run's map open, 3 a run's map closed. With kind 3 the map's frame opens the map on Select (the raw pad, main
  `0x08872088`) and returns 0, and the board goes on to read Cross, Circle and Triangle. With kind 2 it closes the
  map on Cross, Circle or Select (flag 2 of `+0x38A4` while it closes), steps the view (`menu 0x08A0861C`) by the
  D-pad and L/R, and returns 1, and the board reads nothing more that frame.
- So the port overrides the map's frame: on the board Square opens the Job Card look, and while it is open the
  frame returns 1 for the game's, so the hand and its cursor wait. On the map the D-pad moves the cursor, and the
  game's frame runs with the D-pad taken out of the pad (held, pressed, released and repeating words of the logical
  pad at `0x08C15C50`, put back after), so L and R still scroll a page and nothing else moves.
- The port also overrides state 7, for the prompt each frame and for clearing up when the board is left.

The recompiler turns a call to a function in the same generated unit into a jump, and an override is seen only
by calls that go through the function table. The state dispatcher (`0x089EEFDC`, unit 4) is called only from its
own unit, and the view step (`0x08A0861C`, unit 10) only from the map's frame in the same unit, so overrides of
them never run. State 7 (unit 9) is called through the dispatcher's table, and the map's frame from state 7 in
another unit, so those two do.

### The map

The map block is the work block's `+0x38A0`:

| Offset | What |
| --- | --- |
| `+0x112`, `+0x114` | the view's left and top cell (s16); 40 cells across and 12 down are shown |
| `+0x116`, `+0x118` | their largest values |
| `+0x1544` | the marks drawn on the map, 8 bytes each: id (s8), lit, x and y in pixels (s16), a room's value or -1; their count (u32) at `+0x26D64` |
| `+0x26D6C` | the rooms, 8 bytes each: flags, a byte, the floor (u16, the room's name), x and y in cells (s16); their count at `+0x2D16C` |

A room is a floor ("Cloister of Beginnings 2F"). Room flags: 1 shown on the map, 2 visited, 4 a start point, 8 a
goal. On the test floor 231 of the 246 rooms have flag 1: every room drawn, faded until visited. The 15 without
it are hidden and not drawn, and the cursor passes over them. Rooms sit 4 cells apart across, at odd rows; a cell
is 11 pixels.

- **The cursor box.** The start points' map has one: mark 1, moved to the chosen room by `0x089FE33C`. A run's
  map has none, so the port adds mark 1 to the marks when the cursor comes out, moves it with `0x089FD1F0
  (object, 1, x, y)`, and the map's refresh, `0x089FE180`, draws it in the game's own cyan. It is taken off again
  when the cursor goes away or the map closes.
- **Moving.** The D-pad (and the stick, if it sends the logical pad's stick bits) moves to the nearest room
  that way. "Nearest" counts a step across the press twice, so a row stays a row and a column a column
  (`labyrinth_view_rules::step`). The view moves only as far as it takes to keep the room and a cell on each
  side in sight (`follow`).
- **The name.** The start points' name text: `0x089FBB90 (object, floor, 1)` makes "<name> <n>F" (message
  0x60). It and a dark copy one pixel down and right go on the legend's plate (map part 17), centred, coloured as
  the legend's texts (130 and 138) at scale 0.6. The legend's texts (130 to 145) and icons (map parts 18 to 25)
  are hidden while it shows, and hidden again after each frame of the game's.

### The held Job Cards

- The held cards are the work block's `+0x2E70`: three slots of 4 bytes, the card's id (s8, -1 empty) first.
- The info panel draws the record at `+0x3158` (`0x08A00C38`). A card in the hand reaches it through
  `0x089F43D8`: the hand's entry is copied to `+0x30D4`, a countdown of 1 put at `+0x30D0`, and `0x08A00D98`
  copies it over next frame and draws it. A held card goes the same way, as a record of kind 3 (a Job Card) with
  the card's id at `+1`: its name, Use or Active, and its effect come from the Job Cards' table as for a card in
  the hand.
- The line at the bottom is the card's effect line (the table's row `+0xE`: "Card Luck will not decrease!"),
  set with main `0x0888550C (*(0x089D69E8), messages, 0, message)` as `0x089F41C8` sets the hand's.
- The cursor (board part 0x1F) is posed on the held cards' model (part 0xE6), on its frame for the slot (2, 1 and 0
  for slots 1 to 3, the table at `0x08A0B410`), as `0x089F30E8` poses it on the hand. Back on the hand,
  `0x089F43D8` and `0x089F30E8` put back the hand's card and the cursor.

### The prompts

The top bar's prompt is the board's text 0, on part 0, right-aligned at x 470. The port's prompt is a text of its
own made with the game's font, attached to part 0 and given text 0's colours, scale and flags each frame, so it
shows and hides with it. It ends with two spaces, as the game's prompts do, and goes where text 0 starts as drawn.

That start is not text 0's width times its scale. A text's glyphs (`+0`) keep its width at scale 1 (`+0xE`) and
the runs it is drawn in (`+0x1C`: a run's width at `+0`, flags `0x1800` at `+0xC` for a run of button icons, the
next at `+0x10`). Letters are drawn at the text's scale (0.5 here), but button icons fill their 18-unit cells at
scale 1. The board's "Map" and "Customization" are 240 units wide, so 120 pixels at 0.5, but are drawn 147 pixels
wide. The sum over the runs matched the screen to a pixel on the board and the map.

Glyphs (`0x1E` then the code `<< 8 | 1`): Square `0x30`; the D-pad with its up, down, left and right arm lit
`0x28` to `0x2B` (the game's own picture, which the Button prompts setting leaves as it is). The game uses
`0x2A 0x2B` for left and right ("Square + left/right: Jump to Start", message 210).

## Tests

- `d012_tests`: the moves between rooms and held cards, the start room and the view (`test_labyrinth_view_rules`).
- In the game, on the test run: the prompt on the board and on the map, beside the game's; Square to the Ninja
  card (Active), and with two more cards put in the held slots, left and right through White Mage (Use) and Blue
  Mage (Active); Circle back; Select and Triangle from the held cards; the cursor over faded rooms on the map, its
  name, Circle putting it away and the legend back, Select closing the map with it out, the map opened again
  without a box left behind; Customization and back to the board, the prompt made again.
- Not seen: a battle started with a prompt shown (the prompt is cleared as state 7 is left, as for Customization),
  the PlayStation and Nintendo button styles and the keyboard (only the button pictures differ), Linux and the Deck.
