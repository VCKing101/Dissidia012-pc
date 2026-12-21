# HUD size

Status: built 19 December 2026 on branch `hud-scale`, from TEEMAD's request on Discord (the battle HUD at about
75%, each block towards its own corner). The owner also wanted the Story Mode world map covered. PortableKit
patch 0160. The gateway boards followed on 20 December 2026 (port side only), and the owner's reports of 20 and 21
December with patch 0162 (`kScaleAnchorAcross`, a point anywhere along a row).

## For the player

- **Video > HUD size**, in the Interface section under Bloom: 50% to 100% in steps of 5. 100% is the game's own
  size and changes nothing. A change shows at once and is kept in `settings.ini` as `game.hud_size`.
- It sizes the HUD **in every fight**: Story Mode, Quick Battle, Arcade, the Labyrinth's fights, Training,
  Player vs Player and online. It also sizes the HUD **on the Story Mode world map and the gateway boards**.
- Each part stays at its corner or edge of the screen:
  - in a fight, the command guide at the top left, the multiplier at the top right, each player's portrait, Brave
    and HP in their bottom corner, and the Brave pool at the bottom middle;
  - on the world map, the level, HP and portrait at the bottom left, Gil, KP, Map and Customization at the bottom
    right, Skill at the top right, and a gateway's card at the left;
  - on a gateway board, the same, with the KP gauge at the top left and Scan Mode's banner at the top middle.
- Not sized: the menus (Customization too), the VS and Opponent Info pages before a fight, the results after it,
  the pause menu, the damage numbers over the fighters, a gateway's or board's title, and the dialogs on a board. Training's pause has its own size on its Display tab.
  The lock-on cursor changes size but stays on the opponent.
- In Player vs Player each player's guide stays in their own half, and the 1P and 2P tags stay by the portraits.
- The row's description suggests a size by screen: 100% on small screens such as handhelds, 75% on monitors,
  50% on very large screens. The HUD grows with the window, so how large it looks depends on the screen's size
  and how far away it is, not on its resolution.
- The HUD is only made smaller: 100% is the largest (20 December 2026, the owner's choice; until then 110%, below
  the 112% at which the two players' HP bars meet).
- `D012_HUD_SIZE=N` overrides the setting; the row then says "Set by D012_HUD_SIZE".

## How it is drawn

`port/host/d012_hud_scale.cpp` (port side) and PortableKit's `VulkanRenderer::set_interface_scale` (renderer
side, patch 0160).

- **The HUD's draws.** The HUD is the 2D texture manager's first sprite list, drawn by main `0x088CED50`. It is drawn
  holder by holder by the layout draw (main `0x088D16F4`..`0x088D2980`). The layout draw walks each holder's
  elements (main `0x088DBE64`, called from `0x088D1874`), then sends all their quads in one `sceGuDrawArrayN` batch
  (main `0x089A05F0`: vertex type `0x0080011E`, 16-byte vertices with s16 x, y, z at +8). An element's texts are
  drawn by main `0x088D9E48(node, z)`. Element fields: +0x0C the animation, +0x10/+0x14 its place, +0x18/+0x1C its
  scale. Holder fields: +0x14 flags (bit 4: the second list), +0x15 the layer.
- **Markers.** GE NOPs `0x00A5xxxx` at libGu's context (`*(0x09AF6830)` + 8) tell the renderer what follows:
  - `0x00A50007` and `0x00A50008` begin and end the scaled draws;
  - `0x00A52000 | high` and `0x00A53000 | low` name the group of the draws that follow (14 bits each);
  - `0x00A51000 | anchor` gives the group's point: 0 automatic, 1 to 9 a point of a 3 × 3 grid of the screen
    (corners, edge middles, the centre), 10 the group's own middle.

  The renderer draws each 2D draw between the markers at the setting's scale about its group's point. It chooses
  the point once a frame from the group's extent in the last frame. An automatic point is the grid point of the
  third of the screen where the group's middle lies. Groups no frame has drawn for 600 frames are forgotten.
- **Groups.** The layout draw's batches are sent again in pieces, one per element, each named first.
  - A holder (one layout) is one group. A card or window then stays whole: its rows are placed elsewhere than its
    frame. Its point (21 December 2026) is chosen by the port once a layer, from where the holder is drawn in this
    layer and the last: the edge column it is placed in (left or right), else the column of the screen its middle
    is in, and the row it is placed in. A holder placed in
    two rows goes to the edge they share (top and middle rows: the top edge), and one whose middle is within 15
    lines of the screen's middle goes to the middle row. A holder as wide as the screen (432 or more) is left to
    the renderer's own choice. Before, the renderer chose by the group's middle in the last frame:
    - the battle's message log is placed in rows growing down from 0,39, so its middle crossed into the middle
      row as lines were added, and the EXP lines after a fight started at the left edge's middle and then jumped
      to the top-left corner (the owner's report of 21 December);
    - a gateway's window on the world map (placed at 12,73 and 34,140..158, drawn 9..217 x 71..193) was placed in
      its first frame by its first part alone, so it came in from above (the same report);
    - the command guide's lines (Chase, Attack, Aerial Recovery; placed at x 0) slide in from the right, and by the
      column they were drawn in they went to the top middle mid-slide and back (the owner's second report of 21
      December). A window placed in the middle column but drawn by the right edge still goes by where it is drawn.
  - A holder with parts in more than one column of the screen is **spread**: each element is a group of its own,
    about the grid point its place is nearest. Examples are the gauges (player 1's at 0,272, player 2's at
    480,272), the depth-only slanted quads that cut the bars to length, and the Brave pool's digits beside player
    2's.
  - An element no wider than half the screen whose quads lie in another column than its place goes by where it
    was drawn. Player 2's half of the command guide in a split view is placed as player 1's (0,39 and 0,64) and
    drawn in the right half.
  - The lock-on cursor is placed by battle `0x08B418C8` (main `0x088D9C60`) on the opponent: it is scaled about its
    own middle.
  - A popup by a fighter keeps its place and is scaled about its own middle: HIT! and the Brave damage digits
    (list 0 holder `08B89E50`, list 1 holder `08B89D1C` in Training), placed where the hit was. In a fight, a
    spread holder's element drawn wholly inside the screen, 40 pixels or more from every edge (x 40..440, y
    40..232), or a whole holder all drawn there, is a popup; the HUD's parts all lie along an edge. A spread
    holder's popup parts are one group per half of the screen, about its middle: one group per digit kept each
    digit's place, so at 75% the digits of a damage figure stood apart (the owner's report, 20 December).
  - In the Brave counters' list everything but a popup (a part placed in the screen's middle row, drawn inside)
    goes with the counters: to the bottom corner of the half it is drawn in, or to the bottom edge when it is drawn
    about the middle (x 200..280: the Brave pool). That covers parts with no place (0,0), placed by their animation
    alone (BREAK beside player 2's counter; the digits rolling as a counter changes, strips one digit wide and 320
    tall), and a summon's stones and the bar of its effect. As one holder about the centre, BREAK moved away from
    the counter at 75%; by the screen's thirds, player 2's effect bar (placed at 307,222, drawn to 337) and the
    stone under it went different ways, and as a popup the bar stayed where it was while the stones went to the
    corners (the owner's reports of 20 December).
  - In a fight, a part with no place drawn across the screen is drawn at full size, out of the scaled draws: in
    the counters' list one 160 wide and 200 tall or more (a summon's art: list 1 holders `08B8ABE4` and
    `08B88D20`, about 300 wide and the screen's height), in the HUD's list one 432 by 245 or more (the summon's
    full-screen quad, holder `08B8ABB8`; THE FINAL BLOW's banner as it starts). Shrunk, the summon's art showed its
    top edge, the screen's edge at full size, as a cut in mid-air, and went to player 2's corner.
  - So is a summon's name and the banner it slides in on (list 1, holders `08B8A740` for the banner, about 245
    wide and 37 tall, and `08B8A76C` for the name, placed by its left middle; also `08B89E7C`/`08B89E50`): any
    list-1 part with no place or a place in the screen's middle row, 100 wide or more, 25 to 45 tall, between y 80
    and 180. Shrunk, the banner went toward the bottom edge like BREAK while the name stayed, so the name sat above
    it. The name slides in: its place crosses from the left third into the middle one (139,137 to 167,137 in
    `su75`), so a rule for a left-middle place alone let it switch between the two sizes.
    The results' menu rows (layer 200, 235 by 28) fit too and are at full size anyway.
  - A part of the counters' list on its way across the screen (it moved 6 pixels or more across between two layers
    in the last 20) is drawn about a point of the bottom edge that moves with it: player 1's corner up to x 150,
    player 2's from x 330, evenly between, through the bottom middle at 240. Magic Pot's Mimic flies player 2's
    Brave digits (list 1, layer 50, holder `08B8B0B4`, placed 239..334 then 131..147) and a spark (`08B8B190`) to
    player 1's counter; by the screen's thirds each digit jumped between the bottom middle and a corner on the way
    (the owner's report of 21 December). The renderer takes such a point as `0x800 | row << 9 | x`
    (`kScaleAnchorAcross`, 21 December, not yet in a patch file).
  - In a fight, a whole holder whose parts have no place and lie on both sides of the screen, none across its
    middle, is a group for each side, to that side's corner; an element whose quads lie that way is drawn in two
    runs the same way. Ultros's ink over both Brave counters went to the bottom middle at 50% and missed the
    counters (the owner's report of 21 December). Which layout draws the ink was not traced, so this rule is a
    guess at its shape.
  - On the world map and a board no holder is spread: each is one group. The party along the bottom (every holder
    whose placed parts are all at y 217 or lower on the screen and left of x 400: the portraits, one holder each,
    the frames, the names, levels and bars) goes to the bottom-left corner, so that the row keeps its shape. By
    the column each was drawn in, the portraits went one way and the frames another (the owner's reports of 20
    and 21 December, Story Mode chapter 000 with a party of five). A chest's window and the party battle's window,
    placed in the middle column but drawn by the right edge, now go right with their icons; before, the chest's
    window went to the screen's middle and the party battle's icons went apart from their window.
  - On the world map and a board, a layout with a strip across the screen (432 wide or more, under 100 tall) is
    drawn at full size with its texts: the KP banner after a fight on a board (holders `08B89E50`, `08B8B0B4`,
    `08B88DD0`; the strip is drawn -347..827). Shrunk, the strip no longer reached the screen's edges (the owner's
    report of 21 December).
  - Draws inside the layer that are no element's go by their side of the screen (216 and 264 split the columns) and
    their caller. These are the HP numbers and the level and Bravery bonus figures, drawn by battle code from
    inside the layer.
- **The second list** (main `0x088CEE0C`) has the pause menus and the Brave counters. Only the counters' holders
  (layer 50) are scaled, each between its own begin and end markers. In Training's pause zoom the counters step
  out of the zoom first, so they stay with the gauges behind the pause.
- **When.** Only when the battle overlay is loaded (the words at battle `0x08B2F2E4`) and FIELD (`*(0x089D6A10)`)
  says the HUD is up:

  | FIELD `+0x48` (phase) | Screen | Sized |
  | --- | --- | --- |
  | 0 and 1 | the VS page and Opponent Info (mode 4); the world map after a fresh start (mode 0) | the world map only |
  | 2 | the fighters' entrance | no |
  | 3 | the fight | yes, in every mode (`+0x4C`: 0 Story, 4 Quick Battle and Training, 5 online, 9 replays) |
  | 4 | the final blow, VICTORY, the banners, the results and the rematch menu | the fight's layouts, until a layer draws only others |
  | 6, 7 | leaving the battle | no |

  The VS page and Opponent Info are drawn in the same list as the HUD, so sizing them broke their layout. A fight
  is phase 3 **with its fighters**: FIELD `+0x38`/`+0x3C` (the fighters) or `+0x7A4` (the fight's HUD) set, as
  they are from the VS page to the end of a fight. The world map is the battle overlay loaded with all three 0.
  Its phase and mode are no guide: after a fight elsewhere they keep that fight's last values on the world map
  (after a Quick Battle, mode 4 and phase 8), which until 20 December 2026 left the world map and the boards
  unscaled after any Quick Battle (the owner's test; scripted runs had always started Story Mode from a fresh
  start). Customization opened from the world map runs without the battle overlay, so this rule leaves it alone.

  Phase 4 starts at the final blow, while the fight's HUD is still up, then has VICTORY, the results and the
  rematch menu. The layouts drawn in phase 3 are kept (holder and its first word). In phase 4 only those are scaled;
  the scale ends before any other layout (THE FINAL BLOW, VICTORY) and begins again before the next of the fight's.
  Draws inside the layer that are no element's (the damage numbers, the messages) are scaled while the last layer
  drew one of the fight's layouts, and only from callers that drew in phase 3's layers. A node's texts go with
  the node's holder (node `+0x24`), also for a node no element is (one with no parts): a line spoken over a
  defeat in Story mode is such a node of the defeat's layout. It was named by the holder last drawn, or by no
  holder at all in a layer of no layouts, so it was drawn at the HUD size until the defeat's window was drawn
  (in the owner's trace of 21 December, layers 2460 to 2480: the line at 162..318 x 218..238, node `08B8D790`;
  the window's holder `08B8A3FC` from layer 2490), then at full size. The caller rule of 20 December did not
  change that: the text is a node's, not a loose draw. A layer of phase 4 with layouts and none of the fight's ends the sizing until
  the phase changes. Until 20 December 2026 phase 4 was not sized at all, and the HUD jumped to 100% at the final
  blow (the owner's report).
- **The gateway boards.** A board runs in the menu overlay (`DUNGEON::MEMORY`), without the battle overlay. FIELD
  is still there, with the same words as in Customization opened from the world map or a board, and the menu overlay is the same module in both. The board camera's update (menu `0x08B3329C`) is only
  reached by jumps inside its own recompiled unit, so an override of it would never run. So the layer itself
  decides:
  - with the battle overlay not loaded and FIELD there, the layer is scaled from the first layout of the field
    HUD it draws: one with a part placed at (19,236) (the portrait's pieces), (20,217) (level and HP) or (478,259)
    (Gil and KP), the same places as on the world map. Customization draws none of them;
  - on the world map and a board, a layout whose draws span the screen's width (432 of 480 or more) and either
    its height or with every part placed at (0,0) is a title, a fade, a dialog's window or a menu. It and every
    layout after it in the layer are drawn as they are. On a board the HUD's layouts come first, then the title;
    in a dialog the HUD is hidden and the dialog's window, arrow and portrait follow its full-screen fade.
- **The port's own tags.** The 1P and 2P tags of Player vs Player (`d012_versus.cpp`) are drawn by the port. They
  scale towards the portraits' corners by `hud_scale::drawn_scale()`, the size the HUD layer was last drawn at.
- **The hooks.** The HUD layer, the second list and the node texts come from Training's overrides of them
  (`d012_training.cpp`). The layout walk, the batches and sprite placing come from the split view's
  (`d012_split_view.cpp`). When those modules are off, this file installs the same overrides itself.
- **Probe.** `D012_TRACE_HUD_SCALE=N` logs every Nth HUD layer's holders and elements: places, draws, grid points,
  "spread" or "whole", and FIELD's words (also when the battle overlay is not loaded). `D012_TRACE_INTERFACE_DRAWS=N` (PortableKit) logs every Nth frame's 2D
  draws with their groups and points.

## Verified (19 December 2026)

Windows, recompiled build (`tools/local/port/build-d012-hudscale`, PortableKit branch `hud-scale`), copies of
port data folders only. Captures in `build/port/hudscale/<run>/`.

| Run | What it showed |
| --- | --- |
| `s1`..`s5` | Training at 75%. Every HUD block moved to its corner. Player 2's bar went from 269..428 to 322..441. The Brave counters and HP numbers stayed with their bars. Training's pause was unchanged, and the counters behind it stayed at 75% |
| `w1`, `w2` | The world map at 75% and 100% (`worldmap_corners_100_vs_75.png`): level, HP and portrait at the bottom left, Gil, KP, Map and Customization at the bottom right, Skill at the top right |
| `z50`, `z150` | 50% was clean. At 150% the bars, HP numbers and pool overlapped in the middle; the bars touch at about 112%, the reason for the old 110% limit |
| `q3` | Quick Battle to a win and the next battle, at 75%. The fight was sized. The rematch menu, Battle Setup, the VS page and Opponent Info were not, and their layout was intact |
| `g2`, `g3` | Story Mode to a gateway at 75%. The gateway's card shrank whole towards the left edge. The gateway board was not sized |
| `mr2` | Video > HUD size: Left five times showed 75%, `game.hud_size=75` was saved, and the world map was at 75% when the menu closed |
| `pv0`, `pv4` | Player vs Player (1-on-1), split view, at 100% and 75% (`pvp_100_vs_75.png`). Both players' panels shrank to their corners. Each guide stayed in its own half (at 100% they overlap). The 1P and 2P tags followed the portraits |

20 December 2026, the gateway boards:

| Run | What it showed |
| --- | --- |
| `b75`, `b100` | Story Mode into the first gateway's board at 75% and 100% (`board_cmp.png`). On the board the KP gauge went to the top left, Skill to the top right, level, HP and portrait to the bottom left, Gil, KP, Scan Mode and Customization to the bottom right. The board's title and its dialog (window, arrow, portrait) were drawn as at 100%; in Scan Mode its banner shrank towards the top middle. Customization opened from the board was not sized. The frames as the HUD came back after the dialog (every 4th, `board_return.png`) were all at 75%. The world map, the gateway's card and the gateway's title were as before (`board_wm_cmp.png`) |
| `qs2` | A Quick Battle, then back to the main menu, Story Mode, the world map and the first gateway, at 75%. In the Quick Battle only the fight was sized (not the VS page, VICTORY or the rematch menu). The world map, the gateway's card and the board were sized; the board's title, its dialog and Customization were not. Before the fix (`qs`) the world map was at 100% here |
| `fb75` | The board route from a fresh start after the fix: the HUD corners matched `b75` exactly |
| `q4`, `pv5` | Checks after the change: Quick Battle's Opponent Info, results and rematch menu intact; Player vs Player's split fight still at 75% |

20 December 2026, popups, the final blow and summons:

| Run | What it showed |
| --- | --- |
| `h75b` (against `h100`) | Training hits at 75%. BREAK stayed beside player 2's Brave counter, as at 100% (it was up and left of it before). HIT! and the damage digits stayed by the fighter, at 75% |
| `qe75b` | A Quick Battle to the final blow at 75%: the gauges, Brave counters and HIT! stayed at 75% from the final blow until the HUD went (`qe75b_zoom.png`, 7860 before and 7960 after). THE FINAL BLOW, VICTORY, the results and the rematch menu were at full size. Before the change (`qe75`) the trace showed every phase-4 layer unscaled |

| `sm`, `su75`, `su100` | Summons, on a copy of the 100% test save in a scratch data folder (Lightning with Ifrit AUTO equipped; the save's player 1 fights as COM). At 75% the summon stones beside the Brave counters stayed with them. Before the full-size rule the summon's art (Ifrit in `sm`, Vaan's in `su75`) was shrunk towards a corner with a hard top edge (`su_cmp.png`). The rule was checked against the `su75` trace: in scaled layers it takes the summon's art and quad, THE FINAL BLOW's banner and one final-blow flash, and nothing in `h75b`. Four more runs (`sva`..`svd`) had no summon, so the art at full size within a 75% HUD was not seen |

21 December 2026, the owner's third report:

| Run | What it showed |
| --- | --- |
| `qe75e` | A Quick Battle to its end at 75%: the HUD at 75% through the final blow; "accessory created!" and "Received 108!" at the top left in every capture (every 20 frames) |
| `wm1` | The 100% test save (scratch data folder), Story Mode chapter 000 with a party of five, at 75%: the five portraits together at the bottom left, as at 100% |
| `gw1` | Story Mode to the first gateway at 75%, captures every 6 frames: the gateway's window faded in from the right at one height (5522, 5528). The board's HUD matched `b75` |
| `bd1` | The first gateway's board at 75%. Its fight (the save's player fights as COM) was lost twice; the second defeat, captured every 8 frames: the HUD at 75% until the fade, then "I lost?" at full size and in one place from its first frame to its last (layout `08B8A4AC`, which also draws texts during the fight). Scan Mode on a chest: the Treasure Chest window at the right edge (drawn 320..472 at 75%; 264..472 at 100%) |


### 21 December 2026, the owner's fourth report

- HIT! and the damage figures (a popup by a fighter: wholly inside the screen, clear of its edges) are drawn as the
  game puts them, at full size (`kScaleAnchorNone`). Each part shrunk about its own middle, so on a wall rush HIT!
  and the figures under it no longer lined up, and they were small. Checked at 50% in a Quick Battle (qg2).
- A layout whose placed parts are all in one row goes to that row. The message log's thin line beside its lines
  grows to most of the screen's height as it comes in, so for a few frames the layout's middle was the screen's
  and the rule for a window about the middle sent the EXP lines after a fight on a board to the left edge's
  middle (the owner's seventh report, 21 December; seen frame by frame in the owner's video).
- On the world map and a board, a layout placed in more than one row goes to the row of its first part (a
  window's frame): the party battle's window on a board (holder `08B8A5E0`, its frame placed at 267,124, drawn
  264..472 x 122..281) has icons placed in the middle and bottom rows and an Info page (R1) without them, so it
  went from the bottom to the middle and back. It now stays at the right edge's middle, where the owner wants it.
- A layout asked for before any of its parts are walked in a layer (its texts come first) takes the point it had in
  the list's last layer. By its last extent alone, with no places, the point was the bottom edge, and it was kept for
  the whole layer. The party battle's window still came in at the bottom for about 9 frames before this, and no
  longer does (confirmed by the owner, 21 December). The order is inferred from the code: the trace taken before the
  change did not log the points. It does now (`point of HOLDER`, before each layer's header).
- A layout placed in a corner is never moved with a window around it: Gil and KP (placed at the bottom-right
  corner) lie inside the party battle's window in the first frames of its slide in from the right, so by the skill
  icon's rule they went with it to the right edge's middle (the trace's layers 4078 and 4080). Confirmed fixed by
  the owner.
- A layout with nothing drawn yet, in this layer or the last, goes by its places alone: the message log's first
  lines after a fight on a board (holder `08B896C0` in the owner's trace) had their texts drawn before their
  parts had a size, and by the renderer's own choice the lines went to the left edge's middle for a few frames.
  The EXP lines stay at the top left after a fight won on a board (confirmed by the owner, 21 December).
- On the world map and a board, a layout drawn wholly inside another, smaller than it, goes about that one's point:
  the icon of a skill being used (holder `08B8AA00`, 295..311 x 136..152) is a layout of its own inside the skill's
  window (`08B8A9D4`, 264..472 x 122..210), and went to the screen's middle while the window went right. Checked on
  a board at 75% (the opponent's and a chest's windows with their icons); the skill window itself was not reached.
- A layout placed in one edge column never falls back to the renderer's own choice, even drawn wider than the
  screen: the message log's lines are, as they slide in, and after a fight on a board the EXP lines went to the
  bottom-left corner for a few frames (holder `08B89F84`, the owner's trace layers 19920..19930).
- Moving parts of the counters' list share one point a layer, by the first of them: a point for each by its own
  middle moves faster than the parts and spread the digits apart. A part counts as moving only after it moved 2
  pixels or more the same way across in 3 layers in a row: a counter's digits shift once by 8 pixels when the count
  of its digits changes (player 2's, holder `08B89878`, in the owner's trace of an EX Burst), and by the holder's
  middle they jumped for 20 layers (the owner's fifth report, 21 December). Not checked in a run: Mimic and the
  EX Burst were not reached by a script.

## Not verified

- Story Mode, Arcade and Labyrinth fights, online battles and replays: the same phase rule covers them, but they
  were not run.
- An EX Burst in Player vs Player: the banners' 1P and 2P tags are placed from the banners' own places, not
  scaled.
- Aspect ratio Stretch and wide windows, where the dialogs' fit (issue 26) also moves 2D draws.
- Linux, the Steam Deck and Android. The renderer code is shared, but none was run.
- At sizes between 50% and 100% other than 75%, only 50% was looked at.
- Seen in `qe75d` (75%): the HUD and the damage digits (95, together) still at 75% after the final blow.
- Not seen after the 21 December changes: Ultros's ink, the KP banner (the board's fight was lost, not won), a
  chest's window when walking onto the chest (only Scan Mode's), the skill window, Magic Pot's and an EX Burst's
  Brave counters after their last change, and the party row inside a gateway with a party of five. The summon bars and
  stones and the summon name.
- The summon art at full size was seen by the owner (20 December, Bahamut, 75%); the name banner fix after their
  report (name above the banner) was not seen. Manual summons and summons outside Quick Battle.
- Boards other than the first gateway's, a board's battles started from the board, treasure and shop dialogs on a
  board, and the menus and screens reached from a board other than Customization. A menu that keeps FIELD at mode
  0 and draws a layout placed where the field HUD's parts are, before any full-screen layout, would be sized.

## Other modes that could follow

- **The Labyrinth's board:** its party and card HUD.
- **The results after a fight**, as whole cards, if players want them smaller too.
