# Training

Practise your moves against an opponent in a battle that never ends. You can make the opponent stand still, block
or fight back, set the gauges, see your inputs and damage, and start the fight again with one button.

How it was built: [training-mode.md](training-mode.md).

## Starting

1. On the main menu, choose **Battle Mode**, then **Training**.
2. Pick your character, then the opponent, as in Quick Battle. Both fight with the builds from your save.
3. Pick the stage on the set-up screen and start the battle.

The fighters, assists, stage, rules and Judgment can be changed later in the fight, on the Battle Setup tab.

Training gives no rewards and saves no replays.

## In the fight

- **Nobody is knocked out.** A hit that would empty a fighter's HP fills it again, so a combo of HP attacks can be
  tried in full.
- **Select starts the fight again**, from where it began. The music plays on.
- **Start** opens the pause with Training's tabs.

Select is Back, View, Share or − on a controller, and Backspace on the keyboard. On Android, Start and Select are
the small buttons at the top of the screen.

## The pause

The pause has six tabs: **Pause**, **Battle Setup**, **Opponent**, **Gauges**, **Display** and **Moves**. **L1** and **R1** (LB and
RB) go from one to the next. A list too long for the screen scrolls. Each setting shows its value in its row, and the buttons a tab uses are shown at the
bottom of the screen. The cancel button closes the pause. Training keeps your settings for next time.

| Tab | What it has |
| --- | --- |
| **Pause** | **Return to Game**, **Retry** (starts the fight again; Select does the same), **Save state** (keeps the fight as it is now; "State saved" shows), **Load state** (goes back to the saved state; dim until you save one), **Change fighters** (back to the character select) and **Exit Training** (back to Battle Mode) |
| **Battle Setup** | Your fighter and assist, the opponent and its assist, the stage, the rules and the Judgment, then **Apply and Reload** and **Reset to Current** (see below) |
| **Opponent** | **Opponent**: Dummy, CPU or Controller 2. **Stance**: Stand or Jump. **Defence**: None, Block, Dodge, Block after a hit, Dodge after a hit or Random. **Aerial recovery**: Off, Right away or Random (the dummy recovers in the air when a Bravery attack knocks it away; an HP attack's knock-away cannot be recovered from). **Chase**: None, Perfect or Random (when you chase the dummy, it never dodges, dodges each chase attack at the right time, or dodges with random timing so some attacks land). **CPU strength** and **CPU type**. **Start**: Normal, or Swapped (the fighters start in each other's places) |
| **Gauges** | Two columns, you and the opponent: **HP** (Normal, Refill, Infinite), **Max HP**, **Bravery**, **EX**, **Assist**, and **Refill**, when they are set again (right away, when the combo ends, or only when the fight starts again) |
| **Display** | **Input display** (Off, You, Opponent, Both), **Damage info** (On, Off) and **Pause size**: how big the pause menu is drawn (Small, Medium, Large or Original, the game's own size; Medium at first) |
| **Moves** | Your Bravery and HP attacks for each command: on the ground and in the air, with the stick neutral, up and down. Square shows the opponent's |

On the Opponent and Display tabs, left and right change the value. On the Gauges tab, the D-pad moves between the
boxes; Cross gives the next value and Square the one before. Triangle, or **Restore defaults**, sets a tab back as
it first was.

**Changing attacks.** On the Moves tab, choose an attack to see every attack that fits that command, and Empty.
The one equipped now is marked **now**. Choose one to equip it, or press the cancel button to go back. **Default
moveset** (Triangle) puts both fighters' attacks back as the fight began. The changes are for this fight: they stay
through Retry and Select, and end when you leave.

A box under the attacks describes the chosen one, as the Customize menu does: its range, what it does, and effects
such as wall rush or chase.

Lightning has attacks for each paradigm, Cecil for each job and Gabranth for normal and EX Mode. For them the Moves
tab starts with a **Paradigm**, **Job** or **Mode** row: left and right pick which set of attacks to show and
change. The one in use now is marked **now**.

Some Bravery attacks have branches, attacks that can follow them: Onion Knight's Thunder can go on to Thundaga
(Circle) or Flare (Square), and Lightning's Launch to Flourish of Steel. Under such an attack the Moves tab has a
**Branch** row, with its Bravery branch under Bravery and its HP branch under HP (a dash where it has none). An
attack you equip comes with all its branches; choose a branch to change it or empty it.

**Battle Setup.** The tab shows the fight as it is now. Choose **Your fighter** or **Opponent** for a list of the
fighters you have unlocked, and **Your assist** or **Opponent's assist** for **None** and the assists. As in the
Customize menu, a fighter's own character is not on its assist list. On both lists, left and right pick the look:
Normal, Alt 1, Alt 2 and any DLC outfits you have. A box under the assist list shows the chosen assist's attacks:
Bravery and HP, on the ground and in the air. On **Stage**, **Rules** and **Judgment**, left and right go through
the same choices as the set-up screen; a row with only one choice is dim.

A changed value is yellow until you apply it. Changes are not applied until you choose **Apply and Reload**: the
fight starts again from the VS screen with the new choices. **Reset to Current** puts the tab back as the fight is
now. After a reload, a saved state is dropped; the attacks you changed are kept for a fighter that stays.

The Dummy does only what the Opponent tab says. With **Controller 2**, a second controller plays the opponent; the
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
