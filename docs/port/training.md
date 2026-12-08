# Training

Practise your moves against an opponent in a battle that never ends. You can make the opponent stand still, block
or fight back, set the gauges, see your inputs and damage, and start the fight again with one button.

How it was built: [training-mode.md](training-mode.md).

## Starting

1. On the main menu, choose **Battle Mode**, then **Training**.
2. Pick your character, then the opponent, as in Quick Battle. Both fight with the builds from your save.
3. Pick the stage on the set-up screen and start the battle.

Training gives no rewards and saves no replays.

## In the fight

- **Nobody is knocked out.** A hit that would empty a fighter's HP fills it again, so a combo of HP attacks can be
  tried in full.
- **Select starts the fight again**, from where it began. The music plays on.
- **Start** opens the pause with Training's pages.

Select is Back, View, Share or − on a controller, and Backspace on the keyboard. On Android, Start and Select are
the small buttons at the top of the screen.

## The pause

Choose a setting to change it to its next value. **Back**, or the cancel button, goes to the page before. Training
keeps your settings for next time. **Restore defaults** sets a page back as it first was.

| Page | What it has |
| --- | --- |
| **Return to Game** | Back to the fight |
| **Retry** | Starts the fight again (Select does the same) |
| **Opponent** | **Opponent**: Dummy, CPU or Controller 2. **Stance**: Stand or Jump. **Defence**: None, Block, Dodge, Block after a hit, Dodge after a hit or Random. **CPU**: the CPU's strength and type. **Start**: Normal, or Swapped (the fighters start in each other's places) |
| **Gauges** | For you and for the opponent: **HP** (Normal, Refill, Infinite), **Max HP**, **Bravery**, **EX gauge**, **Assist gauge**, and **Refill**, when they are set again (right away, when the combo ends, or only when the fight starts again) |
| **Display** | **Input display** (Off, You, Opponent, Both) and **Damage info** (On, Off) |
| **Move list** | The Bravery and HP attacks you and the opponent have equipped, with their buttons |
| **Leave** | **Change fighters** (back to the character select) or **Exit Training** (back to Battle Mode) |

The Dummy does only what the Opponent page says. With **Controller 2**, a second controller plays the opponent; the
port menu's **Controls** page (Esc, or L3 + R3 together) picks which controller that is.

## On screen

**The input display** lists your button presses, the newest at the top: the stick's direction as an arrow, the
buttons, and how long they were held in milliseconds. The same press again within a second adds to the line
("x4") instead of making a new one. Moving the stick alone makes no line. The opponent's inputs show on the right,
for the Dummy and Controller 2 (not for the CPU).

**Damage info**, at the top right:

- **Last hit**: your last hit's Bravery or HP damage.
- **Combo**: the hits of your current or last combo, its Bravery and HP damage, and Brave Break when it broke the
  opponent. Below it, the EX and Assist it gained.
- **Best combo**: the combo with the most damage since you started.

## Good to know

- Training is offline, 1-on-1 only.
- Video > Record battles does not record Training.
- To remove the Training row, set `game.training=0` in `settings.ini`.
