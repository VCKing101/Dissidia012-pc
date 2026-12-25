# Random (No Ω)

> 26 December 2026. `port/host/d012_random_stage.cpp`, rules and tests in `d012_random_stage_rules.hpp`. USA disc;
> the European disc has the same code.

The **Stage** row of the battle set-up has a second Random after the game's own: **Random (No Ω)** picks any stage you
have unlocked except the Ω ones. **Random** picks from all of them, as before.

- **Where:** Quick Battle, Player vs Player on one screen and Training, 1-on-1 and Party (each fight's own Stage), and
  Training's Battle Setup tab.
- **Not in online rooms:** a room's list of stages is made from what its players send, and is left as it is.
- **Only with an Ω stage unlocked.** Before that it would do the same as Random, so it is not on the list.
- It shows Random's picture, and the stage is chosen when the battle starts.

## How it works

The set-up screen keeps a list of entries, a byte each: 0 Random, 1 to 19 the stages, 20 to 34 their Ω forms. The port
puts entry 64 after Random once the game has filled the list (menu `0x08AB0CC8`, and `0x08AB1030` when the 1-on-1 screen
fills its stages again for the opponent). 64 is past what the game's 64-bit mask of unlocked stages can give.

| Game function | What the port changes |
| --- | --- |
| menu `0x08AB1510`: the chosen stage's id | Rolls for both Randoms, with the game's own random numbers. The game's roll takes any place after the first, which would be ours too |
| menu `0x08AB1C24`: a random entry | The same |
| menu `0x08AB1748`: the chosen entry, for its picture | Random's for ours |
| main `0x0887B3EC`: a text from its number | Number `0x6FFF`, which the game does not have, is our name |

An entry's name is found through a table of 35 rows (menu `0x08AB21A0`) with other data after it, so the pointer to it
(`0x08AB2344`) is led to a longer copy at `0x08803000`, below the game's program. If a disc mod has changed that table,
the list stays the game's.
