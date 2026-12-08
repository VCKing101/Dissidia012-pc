# Training mode: the feature set

Status: feature set settled with the owner, 6 December 2026 (section 6). Sections 1-6 say **what** Training
does; section 7 plans how the first release (R1) is built.

Players have asked for a training mode many times. Dissidia 012 has none. Dissidia NT shipped without one, and
reviews and forum threads asked for it ("No training mode?", "Any training mode where AI stands still?"). Players
of both games practise today with workarounds: cheats for endless HP and EX, or a CPU set to stand still.

## 1. What other games do

The research covered traditional fighters (Street Fighter 6, Tekken 8, Guilty Gear -Strive-, Mortal Kombat 1,
Fatal Fury: City of the Wolves) and 3D arena games (Dissidia NT, Smash Bros. Ultimate, Dragon Ball Sparking!
Zero, Gundam Extreme Vs., Naruto Storm 4, Pokkén). The sources are in section 8. Most come from community wikis
and guides. SNK's Fatal Fury manual and the Strive and MK1 patch notes are official. The arena games are poorly
documented, so their rows are short.

| Game | Opponent | Recording | Gauges | On screen | Reset | Learning | Stands out |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Street Fighter 6 | stand, crouch, jump; guard all, after first hit, random; reversals after block, hit or wake-up; force counter hits | 8 slots, random, loop, countdown | Drive and Super | input history with frame counts, damage, **frame meter**, **timing bar** for the next input | centre or a corner by direction + reset; save and load state | move list, preset drills, combo trials | Function button for shortcuts; the frame meter |
| Tekken 8 | 11 actions incl. approach and block variants; **actions after hit or block** with weighted random picks; wake-up, tech, counter-hit; CPU levels | 8 slots, 30 s, weighted random | health presets, auto-recover, Heat | command history with frames, frame info, attack info | default, current, wall, swap sides; **one saved state** (R3 save, L3 load) | move list, **punishment training**, combo challenges, sample combos | Punishment training; weighted reactions |
| Guilty Gear -Strive- | counter-attack settings after wake-up, block or hit; character states | 5 slots, delay, random | R.I.S.C., Tension, health | input history with frames, damage, frame data (since 2025) | touchpad | **combo recipe** (record a combo, pin it on screen) | Frame data came late and players had complained |
| Mortal Kombat 1 | block type, recovery, reversals, breaker | random playback | health, super meter | frame data, damage, block type | reset | move list | **Replay takeover**: control either fighter from any point of a saved replay |
| Fatal Fury: CotW | dummy, player or CPU (levels 1-5); stand, crouch, jump; guard count, "1 hit > guard" | 5 slots, countdown, loop, random | health, meters, each with a recovery setting | attack data, input history, virtual pad | centre, left, right by direction + reset | | **Reversals by situation** (down, guard, damage), each with its own slot |
| Smash Ultimate | stand, walk, jump, evade, run, attack, CPU level, controller | none | damage %, fixed damage | last damage, combo count, combo damage | reset to spawn | move list | **Speed 1/4 to 1.5×, frame advance**; trajectory guide; fixed camera |
| Dragon Ball Sparking! Zero | CPU actions (rush chains, lift strikes) or strategies (e.g. guard and gauge recovery), with a strength level; switch control to the CPU's side | | infinite life | | | separate tutorial | Settings change live and apply when the menu closes |
| Gundam Extreme Vs. | CPU STOP, EASY to EXTREME; STOP gets up at once | | infinite timer and gauge (by Free Battle rules) | | | | Practice built from Free Battle rules, not a mode |
| Dissidia NT | Sparring: remove teammates, set the AI to stationary | none | none found | none found | none found | none | No real training mode; reviewers asked for one and a move list |

**Every modern training mode has:** a dummy that stands, blocks (all, after first hit, random) and reacts;
recording with 5 to 8 slots and random playback; health and meter settings; an input display; a damage readout;
frame data; a reset that can pick the start position; a move list; shortcut buttons for reset and recording.

**Loved, but only in one or two games:** Tekken 8's punishment training and weighted reactions; SF6's frame meter,
timing bar and function button; MK1's replay takeover; Fatal Fury's reversals by situation; Strive's pinned
combo recipe; Smash's slow motion and frame advance; one-button save and load of a whole situation.

**What arena games need on top:** a reset that sets distance, height and facing, not only left or right; a
distance readout; dummy movement (approach, run away, circle), not only stances; start positions near a wall
or in the air; chases and wall rushes made to happen on demand; slow motion, because timings are harder to see in
3D.

## 2. What Dissidia adds

Gauges and situations that no surveyed game covers:

- **Brave and HP**: setting either fighter's Brave is how players practise Brave Breaks (opponent low) and HP
  attack damage (player high).
- **Stage Brave**, the amount a Brave Break gives.
- **EX gauge, EX Mode, EX Burst and EX Revenge** (R + Square while being hit).
- **Assist gauge** (two levels; it drains when idle), Assist Lock, and calling the assist while being hit to
  break a combo.
- **Chases, wall rushes and clashes**: situations a player wants to repeat, and the opponent's answers to them.
- **Builds**: level, equipment and abilities change damage and moves, so Training has to say whose build is used.

## 3. Proposed feature set

R1 = first release, R2 = second, Later = after that. R1 covers what the owner asked for (an opponent that does not
move, the moves in the pause menu, the opponent's CPU on and off, an input display) plus the basics every game
above has.

### 3.1 Getting in

| Feature | What | When |
| --- | --- | --- |
| Training row | A **Training** row in Battle Mode, next to Player vs Player. Pick your character, the opponent, the stage, then play | R1 |
| Endless battle | No time limit; the battle never ends with a win or loss; no EXP, AP, gil, PP or records; nothing in the story changes | R1 |
| Builds | **Your saved builds** (level, equipment and abilities from the save), chosen the way Player vs Player chooses them | R1 |
| Fixed builds | The same level and no equipment for both fighters | Later |
| Change fighters | Back to the character and stage pickers from the pause menu, without leaving Training | R1 |

### 3.2 The pause menu

Training's options are rows in the game's own pause menu (PAUSED), which keeps the battle visible around it: the
owner's choice on 7 December, over a full-screen menu of the port's own. Its pages are **Opponent**, **Gauges**,
**Display**, **Recording**, **Position**, **Move list**, **Change fighters** and **Exit Training**. Every page has
**Restore defaults**. Settings are kept between runs. This is the order most of the games above use. The game's
list holds seven rows at most (7.3 step 2), so pages open as lists of their own in the same panel.

### 3.3 Opponent

| Feature | Choices | From | When |
| --- | --- | --- | --- |
| Control | **Dummy** / **CPU** / **Controller 2** / **Recording** | Fatal Fury, Smash, Tekken | R1 (Recording R2) |
| CPU | The game's own CPU strength and behaviour rows (e.g. Tactician), as in Quick Battle | Gundam, Sparking! Zero | R1 |
| Stance | Stand / Jump again on landing | all | R1 |
| Defence | None / Block / Dodge / Block after first hit / Dodge after first hit / Random | SF6, Tekken, Fatal Fury | R1 |
| Movement | Still / Approach / Run away / Circle you / Random | Smash, Tekken (stand and approach) | R2 |
| After blocking or being hit | Nothing / a chosen Bravery attack / HP attack / dodge / jump away / a recording slot; several picks with weights | Tekken 8, Fatal Fury | R2 |
| Recovering after a knock-away | Late / Early / Random | all (wake-up, tech) | R2 |
| In a chase | Nothing / Block / Dodge / Attack (clash) / Random | Dissidia | R2 |
| EX Revenge | Off / Uses it when hit with a full EX gauge | Dissidia | R2 |
| Assist | Off / Calls it like the CPU / Breaks your combo with it when it can | Dissidia | R2 |
| EX Mode | Never / When the gauge is full / Always in EX Mode | SF6 and Strive character states | R2 |

### 3.4 Gauges

Each row is set for you and the opponent separately.

| Feature | Choices | When |
| --- | --- | --- |
| HP | Normal / Refill / Infinite / A set maximum | R1 |
| Brave | Normal / Set value (0 to 9,999) and refill | R1 |
| EX gauge | Normal / Full / Empty / Refill | R1 |
| Assist gauge | Normal / Level 1 / Full / Empty / Does not drain | R1 |
| Refill timing | Right away / When the combo ends / Only on reset | R1 |
| Stage Brave | Normal / Set value | R2 |
| EX Mode time | Normal / Does not run out | R2 |
| Summons | Off / A chosen summonstone / Recharges at once | Later |
| Character gauges | e.g. Lightning's paradigm, Vaan's weapon | Later |

With HP on Normal, a KO resets both fighters (section 3.6) instead of ending Training.

### 3.5 On screen

| Feature | What | From | When |
| --- | --- | --- | --- |
| Input display | The last 16 or so inputs, newest on top, each with how long it was held; button icons follow the Button prompts setting; the stick shown as an arrow. You, the opponent or both; left or right side | all | R1 |
| Damage info | Last hit's Brave; combo hits and total Brave; last HP attack's damage; Brave Break; wall rush; best combo; EX and Assist gained | all | R1 |
| Opponent state | What the dummy is doing: blocking, dodging, hit, knocked away, in a chase, EX Mode | Tekken in-battle status | R2 |
| Distance | Distance between the fighters and the height difference | Smash grid, arena games | R2 |
| Attack data | Last attack's name, how long until it hits, how long it lasts, when you can act again, whether it hit or was blocked, and who can act first after it, by how much (in milliseconds) | Tekken, Strive, MK1, SF6 | R2 |
| Frame meter | A bar of both fighters' startup, active and recovery, frame by frame | SF6 | Later |
| Timing lines | The Jecht timing lines for other characters' timed follow-ups and for EX Burst inputs | SF6 timing bar | Later |
| Hit areas | The attacks' and fighters' hit shapes in 3D | SF6, 2XKO | Later |

### 3.6 Reset and positions

| Feature | What | From | When |
| --- | --- | --- | --- |
| Reset | One shortcut: both fighters to the chosen start, gauges set again, any chase or EX Mode ended | all | R1 |
| Start position | The stage's start / Swap sides | all | R1 |
| More start positions | Middle / Near a wall / In the air / Close, mid or far apart | Tekken (wall), arena games | R2 |
| Save and load situation | Save the whole battle as it is with one shortcut, load it with another; reset can go to it | Tekken status record, SF6 | R2 |
| Game speed | 100% / 75% / 50% / 25%, and frame advance while paused | Smash | R2 |

### 3.7 Recording

| Feature | What | From | When |
| --- | --- | --- | --- |
| Record | A shortcut gives you the opponent, counts down, and records up to 20 s | SF6, Fatal Fury | R2 |
| Slots | 5 slots, each on or off for playback | Strive, Fatal Fury | R2 |
| Playback | Once / Loop / Random from the slots that are on, with weights | Tekken, SF6 | R2 |
| Start | Right away / After the dummy blocks / After it is hit / After it recovers / In a chase | Fatal Fury reversals | R2 |
| Where it plays from | Where the dummy is now / The place it was recorded from | arena games | R2 |
| Keep recordings | Saved to disk per character; files that can be shared | | Later |
| Replay takeover | Play a saved replay and take control of either fighter at any moment | MK1 | Later |

### 3.8 Learning

| Feature | What | From | When |
| --- | --- | --- | --- |
| Move list | Your character's Bravery and HP attacks on the ground and in the air, with their commands; equipped ones marked; EX Mode and EX Burst. The game's own names and descriptions. A page for the opponent's moves too | all | R1 |
| Punishment training | The dummy does its moves one by one; you block or dodge, then punish; each is marked hit or missed | Tekken 8 | Later |
| Combo trials | Set combos per character, checked as you do them; files the community can write | SF6, Tekken, Pokkén | Later |
| Pinned combo | Record a combo you did and keep it on screen | Strive | Later |

### 3.9 Shortcuts and the rest

| Feature | What | When |
| --- | --- | --- |
| Shortcut button | **Select**. Press it to reset. Hold it and press a face button for the rest: Record, Play, Save situation, Load situation, Take the opponent. In Training, Select no longer recentres the camera; R3 still does. On keys too | R1 (Reset), R2 (the rest) |
| Controller 2 | A second player controls the opponent, through the same set-up as Player vs Player | R1 |
| Music | The game's music choice for the battle | R1 |

## 4. Releases

**R1, the one the owner asked for:** the Training row, an endless battle, saved builds; the pause menu; the opponent as
Dummy, CPU or Controller 2, with stance and defence; the gauges; the input display and damage info; reset and swap
sides with a shortcut; the move list.

**R2, the arena layer:** dummy movement and reactions (chases, EX Revenge, assist); recording and playback; more
start positions; save and load situation; game speed and frame advance; distance, opponent state and attack data.

**Later:** frame meter, timing lines for other characters, hit areas, punishment training, combo trials, replay
takeover, kept recordings, summons and character gauges, Fixed builds.

## 5. Left out

- Training online with another player.
- Party battles (more than one opponent) in Training.
- Story Mode Skills.

## 6. Decisions (the owner, 6 December 2026)

1. **Where it lives:** a Training row in Battle Mode.
2. **Builds:** saved builds for now, chosen the same way Player vs Player chooses them. Fixed builds moved to Later.
3. **Times on screen:** milliseconds, as the Jecht timing lines use.
4. **The shortcut button:** Select. In Training it no longer recentres the camera; R3 does that alone.
5. **The R1 list:** as written in section 4.

## 7. Building R1

Addresses come from the port code on main and from the decomp branch (`claude/game-decompile-speedup-bbc65d`,
c64b9cdb: `docs/research/fighter-control.md` and `src/battle`). A **lead** is a fact nobody has checked in a running
game yet.

### 7.1 Shape

- A new module, `port/host/d012_training.cpp` and `.hpp`, bound in `d012_hle.cpp` next to versus. Choices that need
  no game memory go in `d012_training_rules.hpp`, with tests in `port/tests/d012_tests.cpp`, as the other `*_rules`
  files do. They are the input history, combo counting, gauge rules, the dummy's defence and reading the settings.
- Training is Quick Battle 1-on-1 with a port flag, the way Player vs Player is (`versus::active()`,
  `d012_versus.cpp:1523`). It has its own flag, `training::active()`. The versus code it shares (builds, rewards,
  records) checks either flag.
- The work happens once per game pad read, in the `sceCtrlReadBufferPositive` wrapper, as the Jecht timing lines do
  (`d012_jecht_timing.cpp:782-799`). It reads the battle, applies the settings and picks the dummy's buttons. The
  drawing reads a copy taken under a lock.
- Settings are kept in settings.ini under `training.*`. They are read, changed and written back the way
  `game.versus_fov` is (`d012_versus.cpp:1450-1470`).
- Training's own state stays in host memory, outside the rollback snapshot. A reset then undoes neither the
  settings nor the input history.

### 7.2 First: checks in a running game

Several facts are leads. A trace switch, `D012_TRACE_TRAINING`, logs them in a Quick Battle so they are settled
before the features that need them. Runs go through `tools/port/pk_ctest.cmd`, and every capture is looked at.

| Check | Needed for | Leads |
| --- | --- | --- |
| Position and facing fields | Swap sides; distance (R2) | `+0x80` position, `+0x90` facing (decomp `fighter-control.md`, `moveset-format.md:56-58`); the port's trace reads `+0x30..+0x38` (`d012_versus.cpp:436-460`) |
| Gauge fields | Gauges | status block `*(fighter+0x52C)`: `+0x08` damage, `+0x0C` max HP, `+0x14` Brave (integer), `+0x18` EX (float, 0 to 10,000), `+0x1C` Assist (float; 5,000 a level is a lead) |
| How being hit, guarding, knocked away, downed and in a chase show | Defence, combo count, refill when the combo ends | state kind at `*(fighter+0x3A4)` (1 knocked, 0x15 downed or rising, 0x13 guard break); `+0x193` bits (downed, guarding, airborne); the game's guard test battle 0x08B2F44C; hit records at `+0x5D8` with a mask at `+0x6D8`; motion id `+0x540` (port code) or `+0x180` (decomp) |
| Does holding R keep a guard up? | Block: hold R, or press R as an attack comes | `perfect_guard_window` event; AI guard window battle 0x08A6C568 |
| Reset by snapshot, with the picture and sound on | Reset | `online-next.md` tested it headless only. Check the picture, what the music does, Windows and the Deck |
| How a battle is left from the game's own pause, and where it returns to | Exit Training, Change fighters | the pause opens at battle 0x08B20458 |
| The time limit field | Endless battle | not found; the Rules row sets it |
| Where the AI keeps strength and behaviour during a battle | CPU strength in the Training menu | slot `+0xF36` / `+0xF38` are read at set-up; AI mode 2 forces strength 15 inside 0x08A64078 |
| Where the Customize screen gets its command text (e.g. Up + Circle) | Move list | slot-to-command mapping at battle 0x08B3526C, not decoded |
| Six rows in Battle Mode | Training row | frame part 0x16 has five row slots; Party already sits below slot 0 when Labyrinth is open |

#### What the checks found (6 December)

The checks ran in two Player vs Player battles: Jecht (Lv100) against Lightning (Lv5) held by an idle controller 2,
the build at main a1d93654 plus the trace module (`port/host/d012_training.cpp`, `D012_TRACE_TRAINING`,
`D012_TRAINING_RESET_TEST` and `D012_TRAINING_CMD`). Runs, logs and shots are in `build/port/training/a1` and `a2`.
The game reads the pad once a frame (60 a second), so "frames" below are reads.

| Check | Found |
| --- | --- |
| Position and facing | `+0x80` is the position. `+0x30` holds the same coordinates and follows a write to `+0x80` on the next frame. `+0x90` is a unit facing vector, and `+0x9C` the yaw that matches it. A position write sticks, and the game carries on from there: gravity, falls and facing all go on as usual |
| Swap sides | Exchanging `+0x80..+0x88` and `+0x90..+0x9C` swaps the fighters. Each camera follows its own fighter, and the game turns both to face each other again |
| Gauges | `+0x08` damage and `+0x0C` max HP, as known. `+0x14` is two shorts: `+0x14` the current Brave, `+0x16` the base Brave (156 / 156 for Lightning; a hit took `+0x14` to 109 and left `+0x16`). `+0x18` is the EX gauge, 0 to 10,000: a write of 10,000 filled it on the HUD, with "Enter EX Mode" in the guide. `+0x1C` (Assist) went back to 0 on the next frame. This battle had no assist chosen; check it again with one |
| Stage Brave | A 0x40-byte object on the heap holds the start value twice and then the current value (`0x338, 0x338, 0x8C2`: 824 at the start, 2,242 now). The HUD keeps a copy at HUD `+0x2B0` (HUD = FIELD `+0x7A4`). Nothing in RAM points at the object, so its owner is still to find (R2). A fall into the void moved Brave into Stage Brave (Jecht lost 1,404, and Stage Brave gained 1,404). The rule sets also have an **Initial Stage Bravery** setting (below) |
| Hit, knocked away, falling | Shown by the motion id at `+0x180`, not by the state record. 1 idle, 1110 the battle intro's pose, 100 jump, 101 falling, 102 landing, 470 guard, 500 a first hit's reaction, 700 then 701 knocked away, 10000 and up the attacks. The state kind `*(+0x3A4)` stays 0 during a 500 reaction, and is 2 at the start of a knock, 1 while knocked or falling, and 21 (0x15) while guarding. `+0x540` stayed -1 for both fighters, and the "hit mask" at `+0x6D8` stayed 0. A hit also shows as a drop in `+0x14` |
| Does holding R keep a guard up? | **No.** A press of R starts a guard (state 21, motion 470) that ends on its own after 34 frames (about 570 ms), even with R still held. Pressing R on controller 2, 4 frames after Jecht's attack, guarded the same way. So the dummy's Block presses R as each attack comes, as step 3 planned for the timed case |
| Reset by snapshot | Works with the picture on. The save took 17 ms and the load 1.7 ms. After a load, Brave, Stage Brave, EX and positions were back at their start values (4,560 / 1,000 / 3,387 back to 7,003 / 156 / 824). The HUD, cameras and split screen were right, and the battle went on normally. **The sound was not heard**: whether the music jumps back is for the owner's ears. Phase 0 already counts on the Opponent Info screen, where both motions read -1. Training saves on the first frame where both fighters leave the intro's pose (1110) for idle (1) |
| Leaving a battle | The game's pause has **Return to Game**, **Retry** and **Forfeit**. Forfeit asks "Forfeit this battle?", then shows the loss and the game's own menu, **Return to Battle Setup** or **Rematch**. In a Player vs Player battle, Return to Battle Setup goes straight back to the set-up screen with no rewards. From there, Back goes to the pickers and then to Battle Mode. Change fighters and Exit Training can take this path |
| Time limit | **There is none.** The set-up screen's Rules row picks a rule set: None, Official, Official (Skill), ... BRV-Centric. Viewing a set (LB) lists its battle rules, ending with EX Revenge Duration, with no time limit. Judgment stayed None. An endless battle only has to stop KOs |
| CPU strength and behaviour | The AI's `+0x30` (type) and `+0x34` (strength), as battle 0x08A640CC and 0x08A64100 store them. Battle 0x08B2F274 is not the type: it gives the AI a table of play (0x08A64134) from the side set-up's `+0xF40`, for controller type 2. Written in a battle in step 3 |
| Command text | Not found in the recovered code (battle 0x08B3526C has no source). A menu loader of a "command list" file is a lead (menu 0x08AD103C, 0x28-byte entries) |
| Six rows in Battle Mode | With three game rows the menu shows five: Quick Battle (1-on-1), Quick Battle (Party), Arcade Mode, Player vs Player (1-on-1), Player vs Player (Party). There is room on the screen below the last row for a sixth and a seventh. Training is drawn below slot 0, as Party already is when Labyrinth is open |

**Rule sets, a lead for R2.** The game's rule sets carry: Initial Stage Bravery, Stage Bravery Recovery Time, Banish Trap
and Warp Damage, Critical Hit Rate and Damage, EX Core Appearance Rate and Absorption, EX Force Absorption, EX Mode
Duration, Wall Rush Damage, Bravery Bonus, Stage Bravery (on/off), Assist Break Rate, EX Break Rate, Assist Gauge
Charge (Attack, Hit), Assist Lock Duration, Assist Gauge Depletion Rate, EX Damage from Assist Attack and EX Revenge
Duration. Several R2 gauge rows (Stage Brave, EX Mode time, Assist drain) could be a rule set that Training writes,
rather than writes every frame.

### 7.3 Steps

1. **Training row and an endless battle.** Built, 6 December (runs `build/port/training/t1` to `t6`).
   - **The row.** `d012_versus_menu.cpp` now keeps a list of port rows (`kPortRows`: Player vs Player (1-on-1),
     Player vs Player (Party), Training), each with its parts (Training: 75 and 76), its texts (private words 6 to 8
     at 0x08800A80) and its strings (Training's at 0x08801400 and 0x08801440). The rows shown take the frame's free
     slots, then go below slot 0 one row apart (`versus_rules::port_row_place`, tested in `d012_tests`): with three
     game rows Training is one row below slot 0, with four (Labyrinth) two. The row tables moved to 0x08801500 and
     0x08801600, which have room for 32 and 16 entries. Choosing Training writes Quick Battle destination 2 and sets
     `training::set_chosen(true)`; it needs no second controller. Checked: the row, its highlight, the hand pointer
     and the help line with three and four game rows, and the cursor back on Training after a battle.
   - **The switch.** settings.ini's `game.training` (on when missing; `D012_TRAINING` for a run). With local versus
     off Training is the only port row, in slot 1. The menu hooks, the rewards and build overrides and the save
     guard now install when either mode is on; the lobby's own hook of main 0x088D44EC stands down then, as it does
     for local versus (two hooks of one function stopped the game in run t4).
   - **The pickers** are Quick Battle's own: your character, then the opponent ("CPU Select", on controller 1).
     The set-up screen takes Player vs Player's rows (Stage, Rules, Judgment) but keeps the red "CPU" badge: the
     opponent's level and equipment come from your save, so the CPU rows would mean nothing there. The CPU's strength
     and type go on the Training menu's Opponent page instead (step 3).
   - **Builds, rewards, records, replays:** as Player vs Player (`run_build_cpu_side`, `run_give_rewards`,
     `run_list_rewards`, `guard_save`, `no_replay_reason`). Checked: "the opponent's 31 from player 1's save: level 5",
     "no rewards for a Training battle", and the save's changed bytes put back after a forfeit.
   - **Endless: a knockout starts the fight again.** The hit that knocks a fighter out decides it there and then:
     both fighters stop (fighter `+0x380` gets bit 1) and a frame later the battle update asks the winner decision
     (battle 0x08B09D88). Giving the HP back at the next pad read was too late (run t1: the battle still ended), and
     skipping only the winner decision left both fighters standing still for good (t2). So a snapshot of the battle
     is saved as the fight starts (the first read where both fighters leave the intro's pose, motion 1110, for
     another; 13 to 19 ms), and the winner decision of a knockout in Training loads it instead (1.5 to 1.7 ms). A
     forfeit still ends the battle. The split view's override of the winner decision asks Training first; with
     local versus off Training overrides it itself. Checked: two knockouts of player 1 and one of the opponent, each
     back to the fight's start with the fight going on; a rematch saves a new snapshot. This is the plan's "HP on
     Normal" (3.4); Infinite and Refill (step 4) need the damage stopped before the hit decides the knockout.
2. **The Training menu: rows in the game's pause.** Built 6 December as a full-screen menu of the port's own
   (runs t7 to t9); rebuilt 7 December, at the owner's word, as rows in the game's own pause (runs p1 to p7).
   - **The game's pause** is its list widget (main 0x088D7xxx) on the battle manager (FIELD). Battle 0x08B1EBE8
     (pause, pad, row) clears the list (FIELD +0x230), adds the rows of the battle's mode (main 0x088D72E8: list,
     row id, help message, two callbacks, a flag; seven rows at most, 0x44 bytes each from list +0x60, the count at
     list +0x23C), finishes it (main 0x088D73B4) and opens it on a row. Quick Battle's rows: 0 Return to Game, 1
     Retry, 2 Forfeit (help messages 0x13 to 0x15). A row's label is the message of its id, made by main
     0x088D8FD0 through main 0x0887A3C8; its help is made the same way from the help line (main 0x088CD754).
     Battle 0x08B1F538 answers a choice: the list's status (main 0x088D75D4: 1 chosen, 2 backed out) and the
     chosen id (main 0x088D75F0); 0 closes the pause, 2 and 4 open the forfeit question, and an id it does not know
     is a retry. The AP Chance band is FIELD +0xB0, shown by main 0x088CCD50 from battle 0x08B1DED8. (The pause at
     battle 0x08B20050 to 0x08B20834, with Return to Game and Forfeit only, is Communication Mode's.)
   - **In a Training battle** the pause reads **Return to Game**, **Retry**, **Change fighters**, **Exit Training**:
     as the list is finished, Forfeit is left out, Retry's help becomes "Start the fight again from where it
     began.", and Training's rows are added (ids 0x80 on, help 0x90 on). Their labels and help are texts the port
     makes from its own strings, for the list's label and help line only (`run_label`). The AP Chance band is not
     shown: a Training battle gives no AP.
   - **Retry** loads the fight's snapshot at once and answers as Return to Game. **Change fighters** and **Exit
     Training** answer as Forfeit: the game's question opens under a cover ("Back to the character select...",
     "Leaving Training..."), and the way out presses for the player: left and Cross (YES); once the battle is in
     its menu after the fight (phase 14), Cross (Return to Battle Setup); then Circle until the character room is
     at the opponent's pick (states 8 to 11), at player 1's (4 to 7), and for Exit Training out of the room
     (`versus::room_state`). The menus' presses repeat every second while the game is not yet where they lead (run
     t8: the menu after the fight takes input only some time after its phase begins); each step gives up after
     30 s and hands the pad back.
   - Checked (p7): the rows and their help, no AP Chance band, Retry back to the fight's start, Change fighters to
     Player Select, a new fight with its own snapshot, Exit Training to Battle Mode on the Training row, and a
     plain Quick Battle's pause as the game has it.
   - With four rows taken, three are left for the pages (steps 3 to 7): a page opens as a list of its own in the
     same panel, with Back, as the list can be cleared and filled again while the pause is open.
   - Settings kept between runs and Restore defaults come with the first page that has settings (step 3).
3. **The opponent.** Built 7 December (runs o1 to o3, s1 to s3 and c1).
   - **The Opponent page.** The pause's Top page reads Return to Game, Retry, **Opponent**, Change fighters, Exit
     Training. Opponent opens a page in the same panel: **Opponent** (Dummy, CPU, Controller 2), **Stance** (Stand,
     Jump), **Defence** (None, Block, Dodge, Block after a hit, Dodge after a hit, Random), **CPU strength**
     (Minimal, Very Low, Low, Average, High, Very High, Maximum), **CPU type** (Random, Tactician, Valiant,
     Survivor, Cautious, Calm, Extreme, Conservative, Vicious), **Restore defaults**, **Back**: seven rows, as many
     as the list takes. Confirm steps a setting to its next value; Back, or the back button, returns to the Top
     page. A page is the same list filled again while the pause stays open: battle 0x08B1EBE8 called again with the
     pause (main 0x089D683C points at it, on the heap: +0xC its fighter, +0x30 the list, +0x38 the AP Chance band)
     and its fighter's pad (+0x5A0). The choice is taken from the list's status (main 0x088D75D4, run from battle
     0x08B1F538): the list is filled again and the pause told nothing happened. A setting's help has an id for each
     value (Opponent 0xB0 on, Stance 0xB4 on, Defence 0xB8 on, CPU strength 0xC0 on, CPU type 0xC8 on), as the
     help line asks again only when the id changes. Should a list not fill again, the pause closes rather than wait
     on a choice. The rows' strings: see step 4.
   - **Settings** are kept in settings.ini: `training.opponent` (dummy, cpu, controller2), `training.stance` (stand,
     jump), `training.defence` (none, block, dodge, block_after_hit, dodge_after_hit, random),
     `training.cpu_strength` (minimal, very_low, low, average, high, very_high, maximum), `training.cpu_type`
     (random, tactician, valiant, survivor, cautious, calm, extreme, conservative, vicious). Restore defaults puts
     back Dummy, Stand, None, Average, Random.
   - **The opponent's AI mode** is its AI's `+0x54` (as battle 0x08A64078 stores it: battle 0x08A976E4 only writes
     it), set at every pad read of the fight: 0 for CPU, 1 for Dummy and Controller 2. A reset's snapshot has the
     CPU's, and the next read sets it again.
   - **The CPU's strength and type** are its AI's `+0x34` and `+0x30`, written at every pad read while the opponent
     is the CPU. The AI's part at `+0x24` holds them at its `+0x10` and `+0xC` (battle 0x08A64100 and 0x08A640CC
     store them there once its first byte is set); the field setup (main 0x0888BA0C) stores the side set-up's
     `+0xF38` and `+0xF36` so. Quick Battle's CPU side is built by main 0x088FA2AC: TYPE (CPU) is 0 to 7 in the
     set-up's order (Tactician to Vicious), Random a pick of the eight; STRENGTH (CPU) is a pick in a range of a
     table (`*0x089D7304`, 0x14 bytes a step: the lowest and highest value, then the step's equipment and level
     offsets). Read in run s1, the set-up's nine steps are Minimal 10, Very Low 9, Low (Actions) 8 to 9, Low
     (Equipment) 8, Average 6 to 7, High (Equipment) 5, High (Actions) 3 to 4, Very High 1 to 2, Maximum 0: 0 is the
     CPU at its best. Training's opponent keeps the level and equipment of your save, so its seven steps are the
     play's alone, each the strongest of its range: 10, 9, 8, 6, 3, 1, 0. CPU type Random keeps the type the game
     picked for the fight, read as its snapshot is saved.
   - **Dummy and Controller 2** feed raw pad 1 (0x08C15BF0: +0x44 the buttons, +0x48 and +0x49 the stick, +0x50 1),
     as Player vs Player does. Controller 2 is player 2's pad without Start and Select; the port keeps a second
     gamepad for player 2 while it is chosen (`training::wants_second_pad`, in `d012_versus.cpp`'s pad read, with
     local versus on or off).
   - **The dummy's presses.** Defence, at each new attack of the player's (its motion becomes another of 10000 and
     up): R for 3 reads (block) or R + Cross (dodge). "After a hit": once one of the player's hits has landed (the
     dummy's motion 500 to 799), until it has stood for a second. Random: none, block or dodge, a third each.
     Stance Jump: Cross for 3 reads whenever it stands (motion 1), at most every 20 reads.
   - Checked (o1 to o3): the dummy standing still (AI mode 1, idle, the same place for minutes); Block, guarding
     the read after the attack starts (motion 470, the attack bounces off, motion 901); Dodge (400 on the ground,
     440 in the air, every attack missed); Jump (1, 100, 101, 102, again every 36 reads); Block after a hit (the
     first attack lands, the next is blocked); CPU (AI mode 0, it attacks); Controller 2 (the script's second pad's
     Circle is the opponent's attack); Restore defaults and settings.ini.
   - Checked (c1), Lightning as the CPU against an idle Jecht: the seven rows and their help; Vicious and Minimal
     gave the AI 7 and 10 and held; at Minimal the CPU began 7 attacks of 2 kinds in about 1,400 reads, at Maximum
     13 attacks of 8 kinds in about 1,300; CPU type Random put back the fight's own type (5); after Retry the next
     read set the strength again; Restore defaults and settings.ini. Not checked: whether the type changes how the
     CPU plays.
4. **Gauges.** Built 7 December (runs g1 and g2).
   - **The pages.** The Top page reads Return to Game, Retry, Opponent, **Gauges**, Change fighters, Exit Training:
     six of the list's seven rows, so one is left for the pages of steps 5 to 7 (see the note below). Gauges opens
     **Your gauges**, **The opponent's gauges**, Restore defaults (both fighters' gauges) and Back. Each fighter's
     page: **HP** (Normal, Refill, Infinite), **Max HP** (Normal, 1,000, 3,000, 5,000, 9,999), **Bravery** (Normal,
     0, 100, 500, 1,000, 2,000, 5,000, 9,999), **EX gauge** (Normal, Full, Empty), **Assist gauge** (Normal, Level
     1, Full, Empty, Does not drain), **Refill** (Right away, When the combo ends, Only on reset) and Back. Back,
     or the back button, goes up one page. Kept in settings.ini as `training.gauges.you.KEY` and
     `training.gauges.opponent.KEY` (hp, max_hp, bravery, ex, assist, refill).
   - **The writes**, at each pad read of the fight (the pause too), into the status block `*(fighter +0x52C)`:
     `+0x08` the HP damage, `+0x0C` the maximum HP, the short `+0x14` Bravery, the floats `+0x18` EX (0 to
     10,000) and `+0x1C` Assist (5,000 a level: battle 0x08B3418C and 0x08B341E8; only for a fighter with an
     assist, fighter `+0x12AC`). Max HP, HP Infinite and Assist "Does not drain" hold at every read; the rest are
     set at the refill time. Max HP Normal puts back the build's maximum, read as the fight's snapshot is saved.
     A lower Max HP than the damage leaves 1 HP.
   - **The refill time.** Right away: every read. When the combo ends: once neither fighter has been in a hit's
     reaction (motions 500 to 999: hits, knocked away) for 40 reads; a knocked-away fighter falling (101) counts
     as out of it. Only on reset: when the fight's snapshot is saved or loaded (Retry, a knockout). A change of
     the settings sets them all once.
   - **No knockout with HP Refill or Infinite.** Battle 0x08AEFF40 applies HP damage, and damage that leaves no
     HP decides the knockout there (fighter `+0x388`, before any pad read; its fourth argument makes a hit leave
     1 HP instead, as damage over time does). It and its callers share one 16 KiB unit, so it cannot be
     overridden from them, but their caller, battle 0x08AF02C0 (handler, kind, {target, &attacker}, data), is
     reached only through the handler's table. Training overrides it: for kinds 0x1D (an HP attack's damage),
     0x0A and 0x0B (damage over time) on a fighter whose HP is Refill or Infinite, the fighter's `+0x0C` is
     raised by 0x10000000 for the call and put back after it, and the damage is then held at 0 (Infinite) or
     below the maximum (Refill). The hit shows and counts its own damage.
   - **The pause's list, two fixes.** A shorter page left the page before's last rows drawn: the list's clear
     (main 0x088D727C) only counts them out. After the page's rows are added, the rows past them have their text
     (main 0x088D8A98) and bar (main 0x088DA060) let go, as the row's update (main 0x088D8BF0) does once the list
     is shut; a later page makes them again. And a list filled again took the back button still held from the
     press that filled it as a new press (run g1: one press went two pages back); until Cross and Circle are let
     go, a press is not taken and the list is filled again instead (logged with D012_TRACE_TRAINING).
   - **Texts only for the pause's list.** Training's labels and help (ids 0x80 to 0xF7 since step 5) are made only for a label
     whose descriptor is one of the pause list's rows (row +8) or a help one of its rows has, as other lists while
     Training is chosen could ask for the same ids. A page row's help is its id + 0x20 (0xA0 to 0xB2); a
     setting's help has an id for each value (Opponent 0xC0, Stance 0xC3, Defence 0xC5, CPU strength 0xCB, CPU
     type 0xD2, HP 0xDB, Max HP 0xDE, Bravery 0xE3, EX 0xEB, Assist 0xEE, Refill 0xF3). The strings are in UTF-16
     below the EBOOT: labels at 0x08802400 (0x40 bytes, 19 rows), help at 0x08802900 (0x80 bytes, 19 rows and
     Retry's), clear of the lobby's string (0x08802000) and main's Labyrinth rows (0x08803800).
   - Checked (g2), Jecht (9,999 Bravery) against the dummy Lightning: the pages and their help; Back one page at
     a time; Bravery 9,999 and EX Full for you, Bravery 0 for the opponent (the game shows BREAK); HP Infinite
     against a 9,999 HP attack ("damage 9999 of 1242, held at 0", no knockout, the HP bar full); HP Refill with
     Max HP 3,000 and When the combo ends (damage 2,999, then 0 forty reads after the knock-away); Max HP back to
     the build's 1,242; Restore defaults; Bravery 500 with Only on reset (a Bravery attack took it to 5,445, Retry
     back to 500).
   - **Not checked or not built:** the Assist rows (neither fighter in the test save has an assist); battle
     cheats that write the same gauges still run in Training (the cheat engine has no switch Training could use:
     it needs a PortableKit change). An HP hit in Training still shows the game's "Received EXP" line; whether
     that EXP reaches the save is still to check (Training gives no rewards, and the save guard puts back what a
     battle changed, step 1).
   - **Rows left on the Top page: one.** Step 5 takes it (Start); step 6 puts Change fighters and Exit Training
     under one Leave row to make room for Display.
5. **Reset and Swap sides.** Built 7 December (runs s5 to s8).
   - **Reset is Retry.** The fight's snapshot (saved at the first fighting frame, step 1) loaded and the gauges set
     again, as Retry in the pause and a knockout already did. Retry's help now reads "Start the fight again. Select
     does the same."
   - **Select.** A press of Select in a Training fight does what Retry does, with the pause shut and the fight on
     (phase 0, the snapshot saved, not leaving); Backspace is Select on the keyboard. With the pause open it does
     nothing (logged "Select: not now"). The pause's list (FIELD `+0x230`) has its state at `+0x10`: 0 shut, 3
     opening, 4 open, 5 closing (run s5). Training takes Select out of player 1's samples in a Training fight, so
     it no longer recentres the camera. R3 still does: the camera's wrapper adds Select for it before Training's
     read sees the samples (Training is installed after the camera, `d012_hle.cpp`), and Training leaves Select in
     while R3 is held. The "Defeat with Select" cheat reads the game's pad, so it should not fire in Training
     either (not checked).
   - **Start** (the Top page's seventh row, after Retry): **Normal** or **Swapped**, kept in settings.ini as
     `training.start` (help ids 0xF6, 0xF7). Swapped puts each fighter in the other's place at each start of the
     fight, the first included: after the snapshot is saved or loaded, the fighters' positions (`+0x80..+0x88`)
     and facings (`+0x90..+0x9C`) are exchanged, and the game turns both to face each other (7.2). The camera
     follows its fighter there but stays off to one side (run s7: a swap alone left Jecht at the screen's edge),
     so Training then presses the game's recentre, Select, for four reads, as R3 does. The game's own placement
     function (battle 0x08A58510) was not needed.
   - **Restore defaults** on the Opponent page now sets back the opponent's five rows only (not Start, not the
     gauges).
   - **Buttons held through a restart.** Loading the snapshot also loads the game's record of the buttons held
     then (none), so a button still held from the press that started the fight again counted as a new press:
     Cross from confirming Retry made the fighter jump at the fight's first reads (the owner, 7 December; runs s5
     and s6 show it too, motion 100 right after each Retry). After a load, the buttons (Triangle, Circle, Cross,
     Square, L, R) are taken out of player 1's samples, and Controller 2's pad, until each is let go. Checked
     (s12): Retry with a tap and with Cross held a second, no jump; a later press of Cross jumped.
   - Checked: Select after moving put both fighters back with the gauges (s5); Select with the pause open did
     nothing (s5); Start: Normal and Swapped with their help on the Top page (s5); Select and Retry with Swapped
     exchanged the positions (s5: P1 from -20.1 to 19.1 on x; s6 on another stage), the camera behind Jecht after
     it (s6, s7); a Training battle's first fight with Swapped already in settings.ini started swapped, the camera
     behind Jecht (s8); R3 still recentred (s5, "[camera] R3: recentre"); the unit tests. Not checked: a knockout
     with Swapped (the same code as Select and Retry), Linux, the Deck, Android.
6. **On screen.** Built 7 December (runs s9 to s11).
   - **The Top page** is now Return to Game, Retry, Start, Opponent, Gauges, **Display**, **Leave**: the list's seven
     rows. Leave opens Change fighters, Exit Training and Back (they answer as before, as the game's Forfeit).
     Display opens **Input display** (Off, You, Opponent, Both; You by default) and **Damage info** (On, Off; On by
     default), Restore defaults and Back. Kept in settings.ini as `training.input_display` and
     `training.damage_info`. Row ids 0x94 to 0x97; help ids 0xF8 to 0xFD; the labels' strings now run from
     0x08802400 to 0x08802A00 and the help's from 0x08802A00 to 0x08803680, still below main's Labyrinth rows.
   - **Where they are drawn:** over the game (`ui::add_game_overlay`, ImGui on the foreground list, in the game
     picture's 480 x 272 coordinates, the Jecht lines' text with its dark edge), while the fight runs (the
     snapshot saved, phase 0, not leaving) and the pause is shut. Your inputs go down the left edge from y 70,
     under the game's command lines; the opponent's down the right edge; damage info at the top right under the
     level, with the opponent's column below it.
   - **Input display.** A line for each change of the stick's direction (8 ways and none, from the stick with a
     dead zone of 40 of 128, and the d-pad) or of the buttons (Start and Select left out), newest on top, 16 kept
     (14 fit on the left). Each line: an arrow (a dot for none), the buttons as the Button prompts setting names
     them (the PSP's and PlayStation's symbols drawn as shapes, Xbox and Nintendo letters, shoulders as L/R, L1/R1,
     LB/RB, LT/RT or ZL/ZR, keyboard key names), and the time held in milliseconds. A pad read is a battle update,
     30 to a second of game time, so a line's time is its reads at 1000/30 ms (run s9: a 1.6 s push of the stick
     read 1,667; a tap 133). The pause's time is not counted. Your column reads the game's pad record
     (`input::current().player1`); the opponent's what Training fed it as the Dummy or Controller 2. The CPU uses
     no pad, so its column stays empty.
   - **Damage info**, for your hits on the opponent: Last hit (Bravery or HP), the combo (hits, Bravery, HP, Brave
     Break in yellow), EX and Assist gained in it (shown when there were any), and the best combo (the most
     Bravery and HP together). The hits come from the hit's events (battle 0x08AF02C0, run s10, logged with
     D012_TRACE_TRAINING): each Bravery hit sends the target kind 0x11 (the attacker 0x10, 0x0 and 0x25, the
     target 0x2 too), a Brave Break 0xF, an HP hit 0x5, 0x1D and 0x3 (its HP damage is made inside 0x1D). The
     Bravery has already moved by then, so a Bravery hit's damage is read at the next pad read: what the
     opponent lost, or what you gained once it is broken and has none to lose. The break's bonus to you comes
     later with no hit, and is not counted. A combo ends once the opponent has been out of a hit's reaction
     (motions 500 to 999) for 10 reads; a new start of the fight ends it too.
   - Checked (s9 to s11, Jecht against the dummy Lightning, Xbox prompts from the script's pad): the pages and their
     help; the idle, stick and button lines and their times; two Bravery hits of 47 and 59 (Lightning 156 to 50,
     Jecht 7,003 to 7,109) as "Combo: 2 hits, 106 Bravery"; Jecht's HP attack as 6 hits: 5 Bravery hits of 23
     each, Brave Break, then 8,048 HP and the knockout ("Last hit: 8,048 HP"), best combo kept over the reset;
     Both, with the dummy on Block: its R presses (RB, 100 ms) in the right column; Exit Training from the Leave
     page back to Battle Mode. Not checked: the EX and Assist line (no gains in these runs; shown only when there
     are), the keyboard's and Nintendo's names in the column, Controller 2's column, Linux, the Deck, Android.
     Not done: the opponent's hits on you, and wall rushes.
   - **Rows left on the Top page: none.** The move list (step 7) needed one: step 7 moved Start to the Opponent
     page.
7. **The move list.** Built 7 December (runs c2, m1 and m2).
   - **The pages.** The Top page is now Return to Game, Retry, Opponent, Gauges, Display, **Move list**, Leave. To
     make room, Start moved to the Opponent page, and CPU strength and CPU type went under one **CPU** row there:
     Opponent, Stance, Defence, CPU, Start, Restore defaults (all of the page's settings, Start and the CPU's
     included), Back. Move list opens **Your Bravery attacks**, **Your HP attacks**, **The opponent's Bravery
     attacks**, **The opponent's HP attacks** and Back. Each opens the fighter's equipped attacks of that kind, in
     the order of the game's Abilities screen, then Back. A move's row does nothing when chosen (the pause would
     take an id it does not know as Retry).
   - **How the game lays the attacks out** (the Abilities screen, run c2): Bravery attacks and HP attacks each have
     three Land slots (the button with the stick neutral, toward the opponent, away from it) and three Air slots
     (neutral, up, down). The slots are the set's first 12 bytes in the per-player battle setup block
     (`0x09AFB8A0 + side * 0x1060`; the set in use at `+0x10 + block[0x773] * 0xC6`): 0 to 5 Bravery, 6 to 11 HP,
     each three Land then three Air. A byte is the ability's key (its id is the set's character, `+0xB6`, `<< 8 |
     key`; 0xFF empty). Run m1 read Jecht's (slot 0 Jecht Rush, 3 Jecht Stream, 6 Jecht Blade (ground), 9
     Triumphant Grasp) and Lightning's (0 Launch, 1 Blitz, 3 Smite, 6 Razor Gale, 9 Crushing Blow), as the
     screen shows them. Only the first form's row is read: Cecil's and Lightning's other forms are left out.
   - **Names** are the game's own: main 0x088B1D9C finds the ability's record (system.bin `ablt`: `+0x02` its
     name, `+0x0C` its command, `+0x16` Bravery 0 or HP 1, `+0x17` ground 0 or air 1), and main 0x0887AFBC
     (messages, id, 0) gives the name from the ability names the game keeps at 0x09B49108 (main_lang.bin
     `ability.bin`, attached by main 0x088B1CC0). Their codes come with them (Jecht Blade's small "(ground)").
   - **Commands** use the game's button symbols in text: code 0x1E and an icon (0x2C01 L, 0x2D01 R, 0x2E01
     triangle, 0x2F01 circle, 0x3001 square, 0x3101 cross, as the ability help texts use them), so they follow the
     Button prompts setting. A row reads "○ Jecht Rush", "→○ Blitz" or "Air ↑○ ..." (U+2192 toward, U+2190 away,
     U+2191 up, U+2193 down; the font has the arrows the help texts use); the help line says it in words: "On the
     ground: ○ with the stick toward the opponent."
   - **Strings:** 30 rows now, so the labels moved to 0x08801800 (to 0x08801F80, free since step 4 moved them
     out), the help to 0x08802400 (to 0x08803380), and the move rows' labels and help to 0x08803380 and 0x08803500
     (to 0x08803800, main's Labyrinth rows). Row ids 0x98 to 0x9D; the move rows 0x100 to 0x105, their help 0x110
     to 0x115.
   - Checked (m1, m2): the pages; Jecht's and Lightning's attacks with their names, icons and help; a move's row
     chosen and then Back, one page at a time; the Opponent page with CPU and Start, the CPU page, Back to the CPU
     row, Start toggled there. Not checked: the ← arrow (no attack equipped in an "away" slot in the test save),
     follow-up attacks and the other 18 slots (`main:0x088B7AB8`, not shown), EX Mode and EX Burst (not listed),
     the descriptions (the help line holds one line; the Abilities screen's three-line texts are in the menu's
     pack, not in memory during a fight), Linux, the Deck, Android.
   - **After the owner's first test (7 December; runs d1 to d3, e1, e2):**
     - **The move list's ground commands** are up and down, as the owner plays them (the Abilities screen draws
       them as toward the opponent and away from it): "↑○" and "↓○", "with the stick up / down".
     - **Names run on** ("Delta Attack (midair)" ran into the next name, "Reverse Polarity", on Kain's HP page,
       and Exdeath's list ran off the panel): a plain message table (the USA disc's) has no end mark; a string
       is its length in bytes (the u16 before it; a u32 in an OFF4 table) and the next string follows. A name
       is now read to its length; a UTF-8 table's copy (main 0x0887A940) ends with 0.
     - **Page headings.** Every page but the first shows where it is under PAUSED ("Move list > Your Bravery
       attacks", "Gauges > The opponent's gauges", "Leave"), drawn over the game in the space between PAUSED
       and the first row. The owner asked for PAUSED to move up for it; PAUSED is drawn as part of the panel's
       own part (the list's +0x4C block, part at +8: moving its x and y at +0x10 and +0x14 moved PAUSED, the rows
       and the hand together; a row's bar part is placed again each frame), so moving PAUSED alone needs the
       panel's layout data changed, which is not done.
     - **The input display** shows presses only: a line is a press of buttons with the stick's direction then
       (no arrow when neutral), the buttons, how long it was held, and "xN" when the same press came again within
       a second, so a masher's taps make one line (run d2: four taps of square read "□ x4 133"). The stick alone
       makes no line. It stays on screen in the pause (gathered only with the pause shut).
     - **Battle Mode's lit port rows** had a heavy dark edge where the game's lit rows have a thin shadow: a port
       row's dark label stayed shown on its label part under the lit bar's white copy. It is now hidden while the
       row is lit (d012_versus_menu.cpp, light_row). The rows' texts are also made as the menu makes its own
       (main 0x0887D868's fourth argument 0, kept at the text's +0xC) and the bar has the game's second copy at
       locator 0 (the game's texts table, menu 0x089E6CCE); neither changed the look alone.
     - **The way out in one step.** Change fighters and Exit Training answer the pause with id 13 instead of
       Forfeit. The pause answers an id it does not know as it answers Retry: it fades the picture and the
       music out and hands the id to the battle's events (battle 0x08B1DEF4, then 0x08B1DC94), and 13 calls main
       0x0888A688, which tears the battle down (FIELD +0x48 = 7) and sets exit slot 2 (callbacks at FIELD
       +0x744, load-the-menu bytes at +0x750) to main 0x0888A664, the start menu in Battle Mode. Training
       overrides main 0x0888A688 (called from the battle module): Exit Training fills slots 0 and 1 the same way
       (the battle takes FIELD +0x50's slot); Change fighters calls main 0x0888A5F4 instead (main 0x0888A5B0 in
       every slot: Quick Battle's character room on player 1's pick, the Training flag kept). The pressed
       buttons under a cover (step 2) are gone. Checked: Change fighters landed on Quick Battle's Player Select
       (e1); Exit Training on Battle Mode's Training row in about three seconds, "Training off" logged (e2).
     - **The music plays on through a restart** (the owner: it started again from where it was when the fight
       began). The battle music is an ATRAC stream: main 0x088A0098 runs its stream manager (state at
       0x089D6C50, 4 playing; slot at 0x089D6C40; open file at 0x089D6C3C); the sound library *0x089DA420 has
       four players (+0x08..+0x14), the music's the one whose +0x00 is the slot (+0x04 its ATRAC id, +0x40 a
       read on, +0x44 the file offset of its next data); the mixer thread (main 0x08991D60) names it at the
       library's +0x8FC when its buffer runs low, and the manager asks the ATRAC context where the next data is
       (main 0x08992780), seeks when +0x44 is not that offset, reads and adds (main 0x08990680). The snapshot
       put all of that back. Now a load, when the same track plays as at the fight's start, asks PortableKit to
       leave the music's ATRAC context as it is (patch 0146: `keep_atrac_through_restore`), and sets the
       player's +0x44 to no offset after the load, so its next read seeks to where the kept context is. The
       start's snapshot waits a read or two when a read of the music is on (its data would land in the kept
       context). Another track, no music, or `D012_TRAINING_KEEP_MUSIC=0`: the music starts again as before
       (logged with the reason). The player's buffer (a few decoded frames) is not carried over, so up to about
       90 ms of the music as it was at the fight's start can play at a load. Checked (k1): three Select restarts,
       the music's ATRAC context decoding on from where it was each time (`D012_TRACE_ATRAC`), its stream read
       on from the next offset, no ATRAC errors, no silence in an audio dump (`D012_AUDIO_DUMP`). Not checked by
       ear (the owner's), a restart from the pause, after a knockout, with sound effects or a voice playing at
       the load, Linux, the Deck, Android.
     - **No knockouts.** With HP on Normal a knockout used to start the fight again (step 1), which cut short a
       combo of several HP attacks. Now no fighter is knocked out in Training: the hit's event (battle
       0x08AF02C0) raises the fighter's maximum HP for every hit, whatever its HP setting, and on Normal a hit
       that would have left no HP fills it again; the fight goes on, and the hit shows and counts its own damage
       (logged "P2's HP went to 0 ... filled again"). A lower Max HP than the damage fills it again too on Normal.
       The winner decision's override (a knockout loads the start's snapshot) stays for any knockout that does
       not come through a hit. Checked (ko1): Jecht's HP attack on Lightning (1,242 HP), its hits of 7,118 and
       1,779 left her full, no knockout and no load, the fight on.
     - **Tests and tools:** D012_TRAINING_CMD now has peekf, poke and pokef; D012_TRACE_TRAINING logs every hit
       event and every status the pause's list reports.
8. **Platforms and release.** Started 8 December (runs l1 to l3).
   - Windows, Linux (the Deck) and Android. On Android, Start and Select must be on the touch layer.
   - Deck tests go to the test install only, and only when the owner asks.
   - A short player page in the port docs.
   - **Linux.** The native build of the branch (`tools/port/linux_build.sh` in WSL, its own root, PortableKit
     eb24290 with patch 0145, corpus recomp-issue19) built with no errors, and `d012_tests` all passed. Runs l1 to
     l3 played it in a WSL window on Mesa's software Vulkan (about 40 % speed; the script counts frames, so it only
     takes longer): the Training row; the fight's snapshot saved at read 4369, as on Windows; Select starting the
     fight again with the music kept through the load ("the music plays on through the load"); the pause's pages
     with their headings and the move list (Xbox symbols: the run's pad is a virtual one); Bravery hits on the
     dummy (placed with `place 2`) shown as Last hit, Combo with Brave Break, EX gained and Best combo; an HP hit
     of 8,048 on Lightning's 1,242 HP filled again with the fight going on; Exit Training on Battle Mode's
     Training row. Tool: `build/port/training/tt_linux.py start NAME ROUTE` runs the Linux build in WSL with
     tt.py's folders, so `tt.py send`, `wait` and `last` work on it; a WSL path given with `--env` from Git Bash
     needs `MSYS_NO_PATHCONV=1`, or Git Bash makes it a Windows path (run l2). Not checked: the Deck itself, the
     sound by ear.
   - **On main.** 8 December the branch was rebased on main 5a329857 (battle videos, Labyrinth save, prompts over
     texture packs, issues 33 and 34). Main had taken patch number 0145 (issue 34), so Training's is now 0146, on
     PortableKit 630e520 as a1de3c9. The Linux build made again: no errors, `d012_tests` all passed, and run r1
     played the same route (snapshot at read 4369), hits with the damage info, Select with the music kept, the
     pause's pages and Exit Training on the Training row. That build went to the Deck's test install for the
     owner's test before a release; the owner: "Works great on the deck".
   - **Battle videos skip Training.** A Training fight never ends, so with Video > Record battles on it was recorded
     until it was left, and then thrown away. On the owner's word, `battle_video::poll` starts no recording while
     `training::active()`; the log says "a Training battle: not recorded". Checked on Windows (the rebased branch
     built again, `d012_tests` all passed) with `D012_RECORD_BATTLES=720`: run v1, Training, nothing recorded, not
     after Select either, no `videos\` folder made; run v2, a Quick Battle, recorded as before and Save Video
     offered at the results. Linux, the Deck and Android record nothing yet (the row is locked there).
   - **Android.** PortableKit's touch layer already has START and SELECT, small buttons at the top middle of the
     screen (`host/input/touch_controls.cpp`), and Training takes Select from the pad's samples whatever made the
     press, so nothing had to change. The developer's app of the branch (`tools/port/android_build.sh`,
     app id ...dissidia012.dev, its own data) built with no errors (sha256 4a88c291...). Not checked on the phone
     yet. To look at there: the input display sits at the picture's left edge, and on a screen wider than 16:9
     the touch D-pad may cover it.
   - **The player page:** [training.md](training.md), linked from the README's features and from
     [the port's notes](README.md).

### 7.4 Risks

- **Defence timing** (step 3) may need the CPU-guard fallback.
- **Reset by snapshot** works with the picture on (7.2). Nobody has listened to it yet: a load may take the music
  back to where the snapshot was saved, unless sound is left out of the load.
- **Six or seven rows** fit on the Battle Mode screen; the work is drawing Training below slot 0, as Party is.
- **The snapshot's memory:** one copy is about 34 MiB, which is fine on the PC and the Deck. On Android it needs a
  check.

## 8. Sources

Traditional fighters:

- SF6: https://clip.dor.gg/en/blog/street-fighter-6-training-mode ,
  https://happindie.pages.dev/posts/how-to-use-training-mode-to-improve-in-street-fighter-6 ,
  https://www.eventhubs.com/news/2023/sep/21/quality-life-improvements-coming-street-fighter-6s-training-mode/ ,
  https://www.eventhubs.com/news/2024/jun/21/sf6-bison-update-training/ ,
  https://tcrf.net/Street_Fighter_6/Revisional_Differences/2026_Version_Update_Patches
- Tekken 8: https://wavu.wiki/t/Training_mode ,
  https://www.thegamer.com/tekken-8-training-mode-practice-tips-tricks-guide/ ,
  https://steamcommunity.com/app/1778820/discussions/0/4843149028232718379
- Guilty Gear -Strive-: https://www.guiltygear.com/ggst/en/upd-img/2472 (official, Ver. 1.46),
  https://www.thegamer.com/guilty-gear-strive-tips-training-mode/
- Mortal Kombat 1: https://www.mortalkombat.com/en-us/patch-notes (official),
  https://kotaku.com/mortal-kombat-1-replay-takeover-how-to-use-explained-1851708774
- Fatal Fury: City of the Wolves: https://www.snk-corp.co.jp/webmanual/fatalfury-cotw/training/?lang=en-US
  (official manual)

Arena games:

- Dissidia NT: https://kotaku.com/dissidia-final-fantasy-nt-is-pretty-bad-at-telling-play-1822665463 ,
  https://gamefaqs.gamespot.com/boards/210982-dissidia-final-fantasy-nt/76276875 ,
  https://gamefaqs.gamespot.com/boards/259519-dissidia-final-fantasy-nt-free-edition/77274657
- Smash Ultimate: https://www.ssbwiki.com/Training_Mode
- Dragon Ball Sparking! Zero: https://mirtheon.pages.dev/posts/complete-training-guide-for-dragon-ball-sparking-zero ,
  https://steamcommunity.com/app/1790600/discussions/0/4702412991285481775
- Gundam Extreme Vs.: https://dengekionline.com/articles/76827/ (Extreme Vs. 2, arcade),
  https://gamefaqs.gamespot.com/boards/731138-kidou-senshi-gundam-extreme-vs-full-boost/68551557
- Pokkén Tournament DX: https://serebii.net/pokkendx/modes.shtml
- Dissidia 012 assists: https://siliconera.com/see-dissidia-012duodecims-assist-system-in-action
- Dissidia 012 cheats players use: https://almarsguides.com/retro/walkthroughs/psp/games/dissidia012finalfantasy/cwcheat/usa/

Not found: Dissidia NT's sparring options in detail, Gundam Maxiboost ON's and Naruto Storm 4's practice menus,
and anything from the Dissidia community's own Discord or forums.
