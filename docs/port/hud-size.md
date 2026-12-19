# HUD size

Status: built 19 December 2026 on branch `hud-scale`, from TEEMAD's request on Discord (the battle HUD at about
75%, each block towards its own corner). The owner also wanted the Story Mode world map covered. PortableKit
patch 0160.

## For the player

- **Video > HUD size**, in the Interface section under Bloom: 50% to 110% in steps of 5. 100% is the game's own
  size and changes nothing. A change shows at once and is kept in `settings.ini` as `game.hud_size`.
- It sizes the HUD **in every fight**: Story Mode, Quick Battle, Arcade, the Labyrinth's fights, Training,
  Player vs Player and online. It also sizes the HUD **on the Story Mode world map**.
- Each part stays at its corner or edge of the screen:
  - in a fight, the command guide at the top left, the multiplier at the top right, each player's portrait, Brave
    and HP in their bottom corner, and the Brave pool at the bottom middle;
  - on the world map, the level, HP and portrait at the bottom left, Gil, KP, Map and Customization at the bottom
    right, Skill at the top right, and a gateway's card at the left.
- Not sized: the menus, the VS and Opponent Info pages before a fight, the results after it, the pause menu, the
  damage numbers over the fighters, and the gateway boards. Training's pause has its own size on its Display tab.
  The lock-on cursor changes size but stays on the opponent.
- In Player vs Player each player's guide stays in their own half, and the 1P and 2P tags stay by the portraits.
- The largest is 110% because the two players' HP bars meet in the middle at about 112%.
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
  - A holder (one layout) is one group, about the edge or corner nearest to it. A card or window then stays whole:
    its rows are placed elsewhere than its frame.
  - A holder with parts in more than one column of the screen is **spread**: each element is a group of its own,
    about the grid point its place is nearest. Examples are the gauges (player 1's at 0,272, player 2's at
    480,272), the depth-only slanted quads that cut the bars to length, and the Brave pool's digits beside player
    2's.
  - An element no wider than half the screen whose quads lie in another column than its place goes by where it
    was drawn. Player 2's half of the command guide in a split view is placed as player 1's (0,39 and 0,64) and
    drawn in the right half.
  - The lock-on cursor is placed by battle `0x08B418C8` (main `0x088D9C60`) on the opponent: it is scaled about its
    own middle.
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
  | 0 and 1 | the VS page and Opponent Info (mode 4); the world map (mode 0) | the world map only |
  | 2 | the fighters' entrance | no |
  | 3 | the fight | yes, in every mode (`+0x4C`: 0 Story, 4 Quick Battle and Training, 5 online, 9 replays) |
  | 4 | VICTORY, the banners, the results and the rematch menu | no |
  | 6, 7 | leaving the battle | no |

  The VS page and Opponent Info are drawn in the same list as the HUD, so sizing them broke their layout. The
  world map has fighters 0 and HUD 0 at FIELD `+0x38`/`+0x3C`/`+0x7A4`. Customization opened from the world map
  runs without the battle overlay, so it is left alone.
- **The port's own tags.** The 1P and 2P tags of Player vs Player (`d012_versus.cpp`) are drawn by the port. They
  scale towards the portraits' corners by `hud_scale::drawn_scale()`, the size the HUD layer was last drawn at.
- **The hooks.** The HUD layer, the second list and the node texts come from Training's overrides of them
  (`d012_training.cpp`). The layout walk, the batches and sprite placing come from the split view's
  (`d012_split_view.cpp`). When those modules are off, this file installs the same overrides itself.
- **Probe.** `D012_TRACE_HUD_SCALE=N` logs every Nth HUD layer's holders and elements: places, draws, grid points,
  "spread" or "whole", and FIELD's words. `D012_TRACE_INTERFACE_DRAWS=N` (PortableKit) logs every Nth frame's 2D
  draws with their groups and points.

## Verified (19 December 2026)

Windows, recompiled build (`tools/local/port/build-d012-hudscale`, PortableKit branch `hud-scale`), copies of
port data folders only. Captures in `build/port/hudscale/<run>/`.

| Run | What it showed |
| --- | --- |
| `s1`..`s5` | Training at 75%. Every HUD block moved to its corner. Player 2's bar went from 269..428 to 322..441. The Brave counters and HP numbers stayed with their bars. Training's pause was unchanged, and the counters behind it stayed at 75% |
| `w1`, `w2` | The world map at 75% and 100% (`worldmap_corners_100_vs_75.png`): level, HP and portrait at the bottom left, Gil, KP, Map and Customization at the bottom right, Skill at the top right |
| `z50`, `z150` | 50% was clean. At 150% the bars, HP numbers and pool overlapped in the middle; the bars touch at about 112%, hence the 110% limit |
| `q3` | Quick Battle to a win and the next battle, at 75%. The fight was sized. The rematch menu, Battle Setup, the VS page and Opponent Info were not, and their layout was intact |
| `g2`, `g3` | Story Mode to a gateway at 75%. The gateway's card shrank whole towards the left edge. The gateway board was not sized |
| `mr2` | Video > HUD size: Left five times showed 75%, `game.hud_size=75` was saved, and the world map was at 75% when the menu closed |
| `pv0`, `pv4` | Player vs Player (1-on-1), split view, at 100% and 75% (`pvp_100_vs_75.png`). Both players' panels shrank to their corners. Each guide stayed in its own half (at 100% they overlap). The 1P and 2P tags followed the portraits |

## Not verified

- Story Mode, Arcade and Labyrinth fights, online battles and replays: the same phase rule covers them, but they
  were not run.
- An EX Burst in Player vs Player: the banners' 1P and 2P tags are placed from the banners' own places, not
  scaled.
- Aspect ratio Stretch and wide windows, where the dialogs' fit (issue 26) also moves 2D draws.
- Linux, the Steam Deck and Android. The renderer code is shared, but none was run.
- At sizes between 50% and 110% other than 75%, only 50% was looked at.

## Other modes that could follow

- **The gateway boards.** They have the world map's HUD (level, HP, portrait, Gil, KP, Skill) and a KP gauge, so
  the HUD changes size between the world map and a gateway. The board runs in the menu overlay (`DUNGEON::MEMORY`)
  with FIELD still at mode 0, like Customization opened from the world map. It needs a board-only signal, for
  example the board camera's update (menu `0x08B3329C`) running that frame.
- **The Labyrinth's board:** its party and card HUD.
- **The results after a fight**, as whole cards, if players want them smaller too.
