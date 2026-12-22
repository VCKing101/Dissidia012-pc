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
| Recovering after a knock-away | Off / Right away / Random (step 15: **Aerial recovery**) | all (wake-up, tech) | R2 |
| In a chase | Nothing / Block / Dodge / Attack (clash) / Random (steps 19 and 23: **Chase**, None / Perfect / Random) | Dissidia | R2 |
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
| Save and load situation | Save the whole battle as it is with one shortcut, load it with another; reset can go to it (step 16: **Save state** and **Load state** in the pause, no shortcut yet) | Tekken status record, SF6 | R2 |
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
     take an id it does not know as Retry). Step 9 made the rows change the attack.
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

9. **Changing attacks.** Built 9 December (runs eq1, eq2, mv1 to mv4). The owner (9 December): all of a
   character's attacks, for both fighters, kept only until the fight is left, and a **Default moveset** row that
   puts back what the fight began with.
   - **Where the battle reads the attacks.** As the fight starts each fighter gets its own copy of its setup block
     (fighter +0x30C, copied from `0x09AFB8A0 + side * 0x1060`). The battle reads the copy whenever it picks an
     attack: battle 0x08AB7F40 marks the combos of the equipped abilities through main 0x088CBDFC, asked again
     each time. A key written to the copy is the attack at the next press, with its name banner and effect, an
     ability the build never had included (eq1: Jecht's block counters; eq2: Jecht Beam). The block itself is read
     only at the fight's start: a write there mid-fight does nothing.
   - **Forms.** The set's first 0x5A bytes are a row of 0x1E for each form (the 12 attack slots, then 18 follow-up
     slots). battle 0x08ACF234 gives the form in use (fighter +0xD5C a table of 0x20-byte records, +0xD60 the
     index; 0 when the record's +0x1C is set). The move list now reads and changes the form in use in the
     fighter's copy (step 7 read the block, and the first form only).
   - **The choices** come from the game's ability table (`*0x089D7294`, sorted by id, its count at `*0x089D7290`
     +8; a mod's abilities, as Bartz's OG ones, are in it): the character's abilities of the slot's kind (+0x16:
     Bravery 0, HP 1) and place (+0x17: ground 0, air 1, either 0xFF), in the table's order, after Empty. The
     rules are in `d012_training_rules.hpp`, checked by `d012_tests` (test_training_attacks).
   - **The pages.** A move list page shows all six slots, "Empty" for an empty one. Cross or right on a row steps
     its slot to the next attack, left to the one before (the D-pad or the stick); the page is filled again on the
     same row with the new name. The Move list page has a new row before Back, **Default moveset**: both fighters'
     attacks as the fight began. (Step 10 replaced these pages with the Moves tab.)
   - **Left and right go as Cross.** The pause's list filled again at a frame with no press keeps its old labels
     and has no row chosen from then on (mv2: one step, then -1 for every press after). So on an attack's row
     Training sets Cross in the pad's samples for the read of the press, and keeps which way it steps for the
     pause's answer, which takes it as Cross's.
   - **Kept through loads.** The fight's snapshot holds the copies as the fight began, so a load (Retry, Select, a
     knockout) puts the build back. As the snapshot is saved Training reads each fighter's 0x5A bytes (its build);
     after a change it keeps them as they are (Training's); after a load it writes Training's again for a fighter
     whose differ from its build ("written again after the load"). A new fight's snapshot drops them, so changes
     last until the fight is left. The save and the setup block are never written.
   - **Strings.** 31 rows now, the new one 0x9E (help 0xBE): the labels run to 0x08801FC0; the move rows' labels
     moved to 0x08802100 (to 0x08802280, after the lobby's string), so the help has 32 places (Retry's last, to
     0x08803400); the move rows' help stays at 0x08803500.
   - **Start backs out one page.** Start answers the pause as Circle does, but a held Start was not counted as a
     held press when the list was filled again, so one press went two pages back (mv3). It is counted now.
   - Checked (mv1 to mv4, Jecht against Lightning): the pages with Empty slots and the new row; Cross, right, left
     and the stick stepping a slot each way; Jecht Beam set as the ground HP attack and used (motion 10093, its
     banner), and again after Select's load; Default moveset putting Jecht Blade back (motion 10085); Lightning's
     air HP attack changed to Thunderfall, kept through Retry, and used with Controller 2 (motion 10075; Crushing
     Blow after Default moveset, 10074); Start one page back at a time. Not checked: another form (Cecil,
     Lightning's paradigms), the follow-up slots (not shown), the CPU choosing a changed attack, Linux, the Deck,
     Android.

10. **The pause in tabs.** Built 9 December (runs pt1 to pt13), from the owner's pick of the layout designs: tabs
    with values in the rows (design 2), You | Opponent columns for the gauges (design 3), a Bravery | HP grid for the
    moves (design 4), and a list that scrolls for the attacks (design 1). The owner: the column titles must read as
    a heading, not a row that can be chosen.
    - **Tabs.** Pause, Opponent, Gauges, Display and Moves, their names drawn by the port under PAUSED, where the
      page heading was; L1 and R1 go between them. The Pause tab has the game's Return to Game and Retry, then
      Change fighters and Exit Training. There are no sub-pages: each setting has its value in its row.
    - **Rows made of columns.** Each row is one text of the game's, made by the port: the setting's name, then its
      values, padded with spaces to their columns. The game lays text out with the font's advances
      (sceFontGetCharInfo, answered from `portablekit::fonts::metrics`), so the port measures with the same
      advances and the columns line up in any font (MS Gothic, and Arial in pt13). A row wider than the bar gets a
      size code (0x11), down to 0.7; a name still too wide is cut short with "...". The column titles (You and
      Opponent, Bravery and HP) are drawn by the port in the list's place 0, and the game's rows start at place 1
      (main 0x088D73F4(list, 1)), so the heading cannot be chosen.
    - **The open list's state** (list +0x10) is 4 while it waits for a choice, 3 only as it opens (pt1).
    - **Buttons.** While the pause is open L1, R1, Square and Triangle are taken out of the list's samples. A press
      Training acts on (a tab, a value, a column, a scroll) is set in the samples as Cross for the read of the
      press, and the pause's answer to it (status 1) is taken as that action; the list is then filled again on the
      same row. What is held is tracked at every read, the list's opening included, so a press is taken once (pt2:
      one R1 went two tabs on). Directions held as the list is filled again stay out of it until let go, as the new
      list takes a held direction as a new press (pt11: the picker scrolled down, then wrapped to its top).
    - **Help lines.** The game shows a row's help again only when the chosen row's help message changes, so each
      help Training shows has its own number: a move's by side, column and row (0x140 to 0x157), a pick's by its
      place among all the picks (from 0x200). Before that, showing the opponent's attacks kept your attack's help
      (pt8). A help line has the attack's name at one size: the game puts a button's picture that comes after a
      size change too far right, over the next word.
    - **The picker.** Cross on a Moves box lists every attack that fits the command (step 9's choices), the one
      equipped marked "now" by the port. Seven rows show; with more, up or down at the end of the list scrolls it
      (the port fills the list again one row on), and the list wraps from end to end. A scroll bar and arrows are
      drawn at the right. Cancel goes back to Moves.
    - **Names the game's table cut short.** Step 9 read at most 26 units of a name. "Jecht Block #3 (ground)" is
      27, so its last size code lost its argument: the text took the string's end as the argument and read on
      into an older help line (pt8). Names are read to 64 units now, and a code missing its arguments at the end is
      dropped.
    - **Text memory.** A text's buffer comes from the text heap (manager `*0x089D6998` +0x14, 0x19000 bytes; a
      heap has its start, end and bytes in use at +0, +4, +8) and is freed two Update passes after the text is
      released. A list filled again releases its rows' texts and makes the new ones at once, so for two frames it
      holds both. The Moves grid's rows are 448 px wide (5.8 KB each at 4 bits a pixel, 26 lines), and two sets of
      them with their help lines need more than the ~69 KB the text heap has free in a battle: main 0x0887D7B8 got
      no block and wrote through it (pt3 to pt6, as the box moved to the HP column). Training's texts are now made
      from the font library's heap (+0x0C, 0x2EC00 bytes, ~155 KB free; put in +0x14 for the call) whenever the text
      heap has under 48 KB free, and not made at all when both are short (the row shows no text). A block keeps the
      heap it came from and is freed to it.
    - **Strings.** One string place, 0x08802100 (0x800 bytes): main 0x0887D868 reads the string while it makes the
      text and keeps nothing of it. Step 9's label and help tables are gone.
    - Checked (pt8 to pt13, Jecht against Lightning, 4x window): every tab; values changed with left and right, Cross
      and Square, on lower rows too; Restore defaults and Default moveset; the Gauges box moving between columns;
      the Moves grid for both fighters, with its help; the picker opened on the equipped attack, scrolled both ways,
      wrapped, and an attack equipped from it (Jecht Block #3 as your ground Bravery attack, Cura as the
      opponent's); fourteen R1 presses in a row; closing the pause and opening it again (it opens on the Pause
      tab); Arial as the font. Not checked: holding up or down to keep scrolling, the Deck (Noto Sans CJK), Linux,
      Android, the keyboard, names longer than these.

11. **The pause drawn smaller.** Built 9 December (runs dt1 to dt3, zm1 to zm3). The owner (9 December): the pause
    still kept the size the game drew for a 480x272 screen; it should suit a 1080p screen at least, its rows, icons,
    text and PAUSED made smaller.
    - **One call draws it.** Main 0x088CEE0C(screen) draws the second layer of the battle's 2D screen, and while the
      pause list is not shut that is the whole pause: PAUSED, the bars, the cursor, the rows' texts, the help band
      and its line (dt1 to dt3, every layout draw and text draw in order). The first layer, 0x088CED50, has the
      HUD's tip ("attack can win it!") and, as step 20 found, the HUD itself; the dimmed fight is drawn before both. The list's state is 3
      as it opens and 5 as it closes (five frames each), then 0: the pause is drawn smaller from its first frame
      to its last, so it does not jump in size as it comes and goes.
    - **Port markers.** Training's override of 0x088CEE0C writes a port marker into the display list before and
      after the call (GE NOPs, kMarkerTag 0xA5, as the split screen's), and its override of 0x088D9E48 (a layout
      node's texts, with the pictures in them) another pair around each node's texts. PortableKit's renderer
      (patch 0147, `VulkanRenderer::set_interface_zoom`) draws the 2D draws between the first pair at the setting's
      size about a point over the screen's middle (240, 126); a draw whose middle is below y 218 (the help band)
      keeps the screen's foot instead, and keeps its width and place across unless it is text, so the band stays
      across the screen, only lower. A draw that covers the whole screen is left as it is. The glyphs of the game's
      text (Sharp text) are made at the size they are shown at, so text stays sharp. The scissor goes with the draw.
    - **The overlay's parts** (tabs, column titles, the box, the picker's marks, the prompts) are drawn on a canvas
      made smaller about the same points.
    - **Pause size**, on the Display tab: Small (60%), Medium (70%, the default), Large (85%) and Original (the game's
      own size, no markers at all), kept as `training.pause_size`. It changes as soon as it is set, with the pause
      open.
    - Checked (zm2, zm3, 4x window, Jecht against Lightning): every size and the wrap from Original to Small; the
      Pause, Moves and Display tabs and the picker at 70%; the opening and closing; the dimmed fight still dimmed
      (0.41 of its brightness, as before); text sharp at 1920x1088. Not checked: the Deck, Linux, Android (touch on
      the pause), Fill (not offered for Dissidia), the overlay under Stretch.
    - Step 12 changed where PAUSED goes and what is drawn between it and the band (below).

12. **The pause's rows drawn by the port.** Built 9 December (runs nt1 to nt3). The owner (9 December): with the
    pause smaller, PAUSED should move up and leave room for more rows. Of a scrolling list of seven, two settings to
    a row, the port drawing the rows, or rewriting the game's list for more, they chose the port drawing them, and
    sent Dissidia NT's pause and tutorial menus as the look to aim for.
    - **The game's list holds one row.** It has room for seven at most (its memory, and 17 checks of 7 in its code,
      main 0x088D6E00 to 0x088DA200). Training now fills it with the chosen row alone, its id and help, and hides
      it: the help line shows its help, and Cross and Circle answer through it as before. The port keeps the page's
      rows (`fill_page`), the cursor and the first row shown. While the pause is up, up, down, left, right, L, R,
      Square and Triangle are taken out of the samples (`pause_buttons`) and taken once a frame as the pause asks
      its list for an answer (`panel_input`); a cursor move writes the one row's id and help (`set_carrier`), and
      the help line asks for the new help as it changes. Up and down go round at the ends and repeat while held
      (after 12 reads, then every 4). Cross on a row of Training's is taken as before and the list filled again.
    - **A refill opens on a row id.** The guard against a press still held now lasts until Cross, Circle and Start
      have been up for two reads: the list answered Circle a read after it was let go (runs nt1, nt2: backing out
      of the picker closed the pause).
    - **The renderer** (patch 0147): the zoom gains `shift_y` and a hidden band. PAUSED is drawn at the Pause size
      about the middle of its letters (y 49; 40 to 58) and moved to the top (to 8 + 9.5 x the size); the help band
      as in step 11; anything the game draws with its middle from y 62 to 218 (the one row's bar, label and cursor)
      is left out. Original moves PAUSED too. The battle tip (the first layer, main 0x088CED50) is not drawn while
      Training's pause is up, as the tabs are where it was (until step 20 the whole first layer, the HUD with it).
    - **The overlay** draws a rule under PAUSED, the tabs, the column titles and the rows (`panel_layout`,
      `draw_rows`), after NT's: dark bars with a thin edge, the chosen one blue with a white glove pointing at it
      (step 13: the game's own hand); a setting's name at the left and value at the right (arrows either side on the chosen row), two columns on
      Gauges and Moves, the text made smaller to 0.8 when a page is too wide and then cut back with "..."; a scroll
      bar when a page has more rows than fit. The rows fill the space from the tabs to the band: up to 16 at Small
      and Medium, 14 at Large, 11 at Original (one fewer under column titles). The panel fades in as the pause
      opens and out as it closes. Return to Game and Retry are the port's own labels, in English.
    - Checked (nt1 to nt3, 4x window, Jecht against Lightning): every tab; the picker (ten attacks at once) and
      backing out of it; every size; left, right and Cross on a setting; holding down (the cursor went round); Retry;
      closing and opening again (it opens on the Pause tab); the scroll bar, with a build held to six rows (nt4: the
      picker's ten attacks, going round from the top). Unit tests for the cursor and the view. Not checked: the
      Deck, Linux, Android (touch on the pause), the keyboard, the mouse.

13. **Forms, descriptions and the game's hand.** Built 10 December (runs cz1, lt1, hp1 to hp4, gh1, gh2). The owner
    (10 December): Lightning has three movesets, one for each paradigm, but the picker offered all her attacks in any
    of them; with the room the pause now has, a box should show the chosen attack's description as the Customize
    screen does (wall rush, chase and so on). Then: the port's glove should be the game's own hand, so a texture
    pack's hand follows.
    - **Forms.** An ability's record (system.bin ablt) has the forms it is in at `+0x1E`, a bit for each:
      Cecil (Dark Knight 1, Paladin 2), Gabranth (Normal 1, EX Mode 2, his HP attacks too), Lightning (Commando 1,
      Ravager 2, Medic 4) and Chaos (1 and 2); everything else 7. A build keeps a row of twelve slots for each form
      (`set + form * 0x1E`). `training_attacks::form_count` and the form given to `choices` keep the picker to the
      form's own attacks (unit tests: Lightning's, Cecil's, a mask of 0).
    - **The form's row.** For a fighter with forms the Moves tab has a row above the column titles: Paradigm
      (Lightning), Job (Cecil), Mode (Gabranth) or Form, its value the form's name from the game's menu texts
      (`mess_pk_customize_resident_0.bin` messages 79 to 82 and 168 to 170) with "now" on the one in use. Left,
      right and Cross change the form shown; the grid, the picker (its heading names the form) and Equip are that
      form's. A new pause, L/R and Square show the form in use again. The other forms' rows are the game's own: the
      fighter uses them when it changes form.
    - **The description box.** On Moves and in the picker, a box under the rows shows the chosen attack's
      description, as the Customize screen's Abilities page does (menu 0x08AD1924): "Branching from" and the
      Bravery attack an HP attack follows on from (record `+0x06`, message 61), then the description (record
      `+0x04`, the first table of `mess_pk_customize_ability_0.bin`), its effect line in a light purple (the game's
      is purple on a light box). Four lines at most (the most any attack has: 3 lines of up to 35 characters, plus
      "Branching from"). The texts are read once from the disc's PACKAGE.BIN in the game's language (main
      0x08867924's code), English when the disc has none in that language. Not read: a mod's replacement of those
      files, or descriptions a disc mod adds (such an attack's box is empty).
    - **The game's hand.** The list's hand (pause list `+0x244`, its part at `+4`, the part's place `+0x10` and
      `+0x14`; main 0x088D7CB0 places it from the game's table) is moved 100 pixels lower for the pause's draw, into
      empty space under the list's one row, and put back after. The renderer (patch 0147 gains a pin) draws
      whatever is drawn there at the port's chosen row, its fingertip at the row's left edge, as tall as the row:
      the hand is the game's texture, so a pack's hand shows. An override of 0x088D7CB0 is never called (run hp2),
      so the move is done in the layer's draw. `D012_TRAINING_HAND_PROBE=1` leaves it unpinned and prints its place
      (125, 85: run hp3).
    - Checked (4x window, Jecht against Lightning): the three paradigms and their grids; the picker's choices for
      Ravager on the ground (Thundaga, Fire, Aerora, Army of One) and Commando's HP attacks; an attack equipped into
      Ravager while Commando was in use (form 1's row written, the grid stayed on Ravager); "Branching from Launch"
      on Flourish of Steel; the hand on the Pause, Display and Moves tabs, the form's row and the picker at Small,
      Medium, Large and Original; Jecht's Moves (no form row). Not checked: Cecil, Gabranth and Chaos in a fight;
      Lightning changing paradigm in the fight onto a row changed in the pause; another language's texts; a texture
      pack with its own hand; the Deck, Linux, Android.

14. **Branches.** Built 10 December (runs br1, br2, ok1). The owner (10 December) asked about attacks that branch,
    such as Onion Knight's Thunder, Thundaga and Flare.
    - **Where they are.** A form's row of 0x1E bytes is the 12 attack slots, then three for each Bravery slot
      (`+0x0C + slot * 3`): main 0x088B7AB8 reads one, 0x088BCD34 writes an attack and its branches from a build.
      The game's own builds (system.bin `eqaa`, 366 records of 0x5E bytes: the character at `+2`, then for each of
      three forms six Bravery slots of four bytes, the attack and its three branch slots, and six HP slots of one)
      show the rules. A branch's record has the attack it follows at `+0x06` (step 13 read it for "Branching
      from"); an attack's branches follow it Bravery first, then HP, one of each at most, with no gap; no branch is
      ever in one of the 12 (one build, of character 0x13, has a branch of another attack). 40 attacks of 12
      fighters have branches: Onion Knight's four spells and blade attacks one of each (Thunder > Thundaga, Flare),
      each of Tifa's eight first parts any of eight second parts (all Bravery), and 28 more one HP attack
      (Lightning's Launch > Flourish of Steel). `training_attacks::branch_choices`, `branches_of`, `branch_slots`
      and `first_branches` hold the rules (unit tests: Onion Knight's, Tifa's, a branch in one form).
    - **The picker.** A branch is no longer among a slot's choices (step 13 offered Flourish of Steel for
      Lightning's ground HP slots).
    - **The Branch row.** Under a Bravery attack that has branches in the form shown, the Moves tab has a Branch row:
      the attack's Bravery branch in the Bravery column, its HP branch in the HP column, and "-" where it has none
      of that type (help "Launch has no Bravery branch.", no Cross). Cross opens a picker of that type's branches
      and Empty (heading "... > Ground > Launch > HP branch"). An attack put in a Bravery slot comes with the first
      branch of each type, the whole combo as once its branches are learnt; Empty clears them. Default moveset puts
      them back with the rest (the 0x5A bytes kept since step 9 hold them). The rows now scroll under the form's
      row, with the scroll bar, where they do not all fit (Lightning at Original).
    - Checked: Lightning's Branch row ("-" and Empty, then Flourish of Steel equipped) and its picker; her ground
      HP pickers without Flourish of Steel; her page at Original, scrolled under the Paradigm row. Onion Knight
      (level 1, his build without Thundaga or Flare): his four Branch rows at Medium (ten rows); Thunder put in
      the air slot came with Thundaga and Flare; in the fight Thunder then Square gave Flare (its name shown; his
      air HP attack, Comet, did not come out), Thunder then Circle a bolt and a second hit of 6 Bravery (Thundaga;
      Bravery attacks show no name); Thunder, Circle, then Square gave no Flare: Thundaga sends the foe off and
      offers a chase. Not checked: Tifa's second parts; Gabranth, Cecil and Chaos with branches in a form; Default
      moveset on a changed branch (only on a slot); the Deck, Linux, Android.

15. **Aerial recovery.** Built 10 December (runs rc1 to rc3). The owner (10 December) asked for the opponent to
    recover in the air by itself.
    - **The game.** Found by a probe that tapped one button for the dummy while it was knocked away (rc1, rc2).
      A Bravery attack's knock-away is motion 700, then 701 for the flight; Cross during the flight gives the
      recovery, motion 300 (the fighter flips and is upright in the air), and then a fall (101). Untouched, the
      flight ends in a fall or at a wall (702, a wall rush), 15 to 30 reads in. R gave motion 471 once the
      flight was over, Triangle and Circle nothing. An HP attack's knock-away (700 or 750, then 704 or 754)
      took none of Cross, R, Triangle, Circle, Square or L, tapped through all of it. 751 is taken to be 701
      from behind, as 750 and 754 are for HP attacks (not seen in the runs).
    - **The row.** Opponent tab, under Defence: **Aerial recovery**, Off (default) / Right away / Random, kept as
      `training.recovery`, helps 0x164 to 0x166. For the dummy only, as Stance and Defence are. While the dummy
      flies (701 or 751) Training taps Cross for it, three reads down and three up, until the flight ends.
      Right away taps from the flight's first read; Random, at each knock-away, none one time in three, else
      from 0 to 23 reads in (a wall may come first). The log says which, and "the dummy recovered in the air".
      The Opponent tab now has eight rows; at Original size (seven places) it scrolls.
    - Checked: the row's three values and their helps (Medium); Right away against Jecht Rush (Jecht against
      Lightning): recovered on the flight's second read, the flip in the shots; Random over five knock-aways:
      none, 4 reads (recovered), 15 (the wall came first), none, 1 (recovered); Off: the flight into the wall,
      no taps. Not checked: a knock-away from behind (751); Original size's scroll on this tab; other fighters;
      the Deck, Linux, Android.

16. **Save state and Load state.** Built 10 December (run sv1). The owner (10 December) asked for a second snapshot
    under Retry: Save state to make it, Load state to go back to it as Retry goes back to the start, and left
    how to show whether a state is saved to us.
    - **Save state** answers as Return to Game, as Retry does, so the pause shuts; the save waits until the
      pause's list is shut (state 0) at a read of the fight, so the snapshot is the fight's and never holds an
      open pause. It waits, as the start's does, while a read of the music is on, and keeps the music then.
      Saving again replaces it. "State saved" shows at the top, in the middle, for 1.5 s (fading over its last
      third of a second; not under an open pause).
    - **Load state** is Retry's load with the saved state: the music plays on through it when the track is the
      same, the attacks Training set are written over the build it puts back, and held buttons are kept from
      the game until let go. Unlike Retry it keeps the saved gauges (none set as on a start) and does not swap
      the sides. While nothing is saved the row is dim, its help reads "No state saved yet. Choose Save state
      first.", the prompts have no Cross and Cross does nothing.
    - The saved state goes with the fight's snapshot: a new fight (Change fighters) or leaving Training drops
      it. Retry keeps it. Rows 0x8A and 0x8B, helps 0xAA, 0xAB and 0xAC (nothing saved).
    - Checked: Load state dim with its help, Cross on it did nothing; Save state shut the pause and showed the
      notice (saved in 2.33 ms); after Bravery attacks and a run, Load state put both fighters at the saved
      places (the same positions in the trace) with the saved Bravery (5,599 and 156), the music played on
      (1.64 ms); Retry, then Load state, went to the start (7,003) and back to the saved state. Not checked: a
      save during an attack, a knock-away or EX Mode; Change fighters dropping it; another track playing at
      the load; the Deck, Linux, Android.

17. **Change assist.** Built 11 and 12 December (runs ac1 to ac12). The owner (11 December) asked for a quick way to
    change the assist and start the battle again with it, then chose a list page like the attack picker, all 31
    assists, the same for the opponent, and a box under the list with the assist's attacks.
    - **The rows.** Pause tab, under Load state: **Change assist** (row 0x82). Opponent tab, under CPU type:
      **Assist** (row 0x94), its value the opponent's assist now, Cross to open. Both open the assist page:
      **None**, then the 31 assists in the game's order (assist.bin has no record for Chaos 23, Feral Chaos 32
      or 34; `d012::training_assists` in `d012_training_rules.hpp`), each with its look (Normal, Alt 1, Alt 2;
      left and right). The side's own fighter is left off its list (its set-up's +0x1058), as the game's
      Customize menu does (the owner, 12 December), so a row's place is not its assist: the rows keep the
      assist's id and the page reads it from the chosen row. The assist now is marked **now**, after its name
      (the look and its arrows are at the right). Cross on another starts the fight again with it;
      the cancel button goes back to the tab. Rows 0x600 on, helps 0x640 on (by side and look) and 0xBB, the
      rows dim with "The assists cannot be changed in this battle." when no request entry is found.
    - **The request.** The battle request (*0x089D8508) has a block per side (stride 0xEA8) of entries of
      0x2E8: the source a halfword at +0x68 (4 a player, 5 the CPU), the arguments from +0x78 (character,
      costume, assist, assist look). Which entry is in use is a byte per side, +0x2A05 + side * 0xD. Change
      assist writes the assist and its look there.
    - **The restart.** main 0x0888A578 (no arguments) ends the battle as the game's own "from the start" does:
      the battle manager's +0x48 = 7 and exit slot 2, then main 0x0888B8FC builds the fight again from the
      request, through the VS screen and Opponent Info, the stage the same (the start point can differ).
      Training presses Cross on those screens, 3 reads in each 40, until the new fight's intro or start
      (the fighters exist already on the VS screen, run ac1), 1,800 reads at most.
    - **The CPU's set-up.** Player 1's set-up (0x09AFB8A0 + side * 0x1060) is made again from the request; the
      CPU's is made without its assist (ac4 to ac6: the request had the new one, the set-up none four reads
      after the teardown; source 5 in builder 0x0891CFC4 is skipped). So Training writes the side's set-up at
      each read until the new fight: the set's +0xB8/+0xB9, the assist's object (main 0x088FB934 with the
      assist flag; 0xFFFF for none) at +0xF3E, and +0x105A/+0x105B. Run ac7: written again at the teardown,
      the fight's assist object 0x3E6, and the opponent's fighter linked to an assist (+0x1108).
    - **Attacks and states.** The attacks Training set are kept through the restart when the build is the same.
      The fight's snapshot and the saved state are dropped (Load state dims), and a new snapshot is taken, so
      Retry keeps the new assist.
    - **The box.** An assist fights with one of the game's builds (main 0x08888424 to 0x08888448): its
      assist.bin record's u16 at +4 names a record of the builds table (*0x089D73B0's +4: a count at +4,
      records of 0x5E from +8, the u16 id at +0; main 0x088BC798 finds one), which main 0x088BC17C copies into
      the assist's set. A build has the character at +2 and three form rows of 0x1E from +4: the six Bravery
      attacks 4 bytes each (the key, then its branch), then the six HP attacks a byte each. An assist has the
      neutral four. Cecil's, Gabranth's and Lightning's are in a later form's row; Onion Knight's and Prishe's
      Bravery attacks have a branch. The box shows "Bravery on the ground", "Bravery in the air", "HP on the
      ground" and "HP in the air" with the game's names ("then" and the branch's name after it). A line too
      long is drawn smaller, to 0.8. Nothing for None.
    - Checked: Jecht left off your list (Tidus, then Shantotto) and Lightning off the opponent's (Vaan, then
      Aerith), Jecht on the opponent's; Shantotto Alt 1 under the gap chosen for you (the set-up 0x15, look 2)
      and Aerith Alt 1 for the opponent (0x21, look 2); each list reopened on its assist, marked **now** (ac11,
      ac12). Your assist changed to Cloud and Cloud Alt 1 (VS screen, the call with LB+B), Onion Knight (the
      call: two ice hits of 47, then two of 83, so the branch is used), Prishe, None (the set-up 0xFF) and Jecht
      for Jecht (the call); Retry after the change kept Prishe; a saved state was dropped; the opponent's
      changed to Squall (the set-up and the fight's assist object; with the CPU and a full gauge it called an
      assist that hit); all 31 builds read from a dump of the table, and the box on screen for Squall, Onion
      Knight, Cecil, Gabranth, Prishe, Lightning, Aerith and Jecht (before Jecht was taken off Jecht's list, a
      Jecht assist for Jecht worked). Not checked: the opponent's Alt look on screen (only its set-up); what
      the character select shows after Change fighters; Controller 2 with an assist; the assist
      list limited to unlocked assists (all are offered but the fighter); the Deck, Linux, Android.
    - The test route `build/port/training/to_training.txt` ends with Cross at read 4700, in the fight: scripted
      runs must wait past it.
    - Step 18 moved the assist page under the Battle Setup tab: Change assist (0x82) and the Opponent tab's
      Assist row (0x94) are gone, and choosing an assist no longer starts the fight again by itself.

18. **Battle Setup.** Built 13 December (runs bs2 to bs8, bd1 and bd2). The owner (13 December) asked for a tab
    with the fight's choices (your fighter, your assist, the opponent, its assist, the stage, the rules and the
    Judgment), **Apply and Reload** and **Reset to Current** rows, a yellow help saying changes wait for Apply
    and Reload, and no Cross pressed for the player on the VS screen.
    - **The tab.** Second, after Pause. Rows 0x700 to 0x708; helps 0x710 (yellow, the game's colour code: "Changes
      are not applied until you choose Apply and Reload.") and 0x711 ("This battle cannot be set up again.", all
      rows dim, when a side's request entry is not found). The tab keeps a draft and the fight's choices: a draft
      value that differs is drawn yellow. Reset to Current reads the fight again into the draft. Your fighter and
      Opponent open a fighter page, the assist rows the assist page of step 17 (for the draft's fighter); Stage,
      Rules and Judgment step with left and right (`d012::training_setup` in `d012_training_rules.hpp`: names,
      steps and looks, with tests).
    - **The set-up screen's lists.** Its object (where +0x71C is 0x08AA87A8 in Training) is noted as the screen
      starts (`d012_versus_menu.cpp`): +0x710 the six indices (stage, strength, level, type, Judgment, rules),
      +0x716 their counts, the lists at +0x721 + k * 0x40 (bytes), and rules records r >= 1 at +0x8A4 +
      (r - 1) * 0x154. Stages are entries of the stage table (main 0x089D6F54, 12-byte records {id, index,
      unlock flag}; 0 Random), 35 names with the Ω forms at 20 to 34. A New Game save has 15 stages and one
      Judgment, so its Judgment row is dim (bs8).
    - **The fight's choices.** The battle request (*0x089D8508) gets the set-up screen's at Enter Battle: +0x1D98
      the stage id (u16; Random is chosen then), +0x1D9A the Judgment (u16, 0 None, 1 Cosmos, 2 Chaos, 3 Double),
      +0x1DAC the rules record (0x154 bytes; None is an empty name and the defaults), each side's summary at
      +0x27E4 + side * 0x68 (+4 character, +5 level, +7 look). Rules are matched by record; the records' last
      word differs between copies of the same rules, so it is not compared.
    - **Looks.** The look a fighter or assist has on screen is its object's costume, not set-up +0x1059 (bs6: the
      CPU's Lightning had look 4 there): the object at set-up +0xF3A (fighter) or +0xF3E (assist), its objentry
      row by main 0x088470B8, +7 the costume. Costumes 4 to 12 are the DLC outfits ("DLC 1" to "DLC 9"). The
      save's unlocked fighters (main 0x088D5AC8) carry a look mask that includes a DLC look when its files are
      there; an assist's DLC looks are those with an object row with the assist flag (main 0x088470DC) whose model
      is there (main 0x08844BC4). Without the DLC files the game shows Normal (the owner's report, bd1).
    - **Apply and Reload.** Writes each side's request entry (character, look, assist, assist look), its summary
      (character, look, the save's level of that character), the stage (Random chosen here), the Judgment (Random
      likewise) and the rules record, then ends the battle as step 17 did (main 0x0888A578). The VS screen and
      Opponent Info now wait for the player's Next; nothing is pressed for them. The CPU is built from the save
      (run_build_cpu_side), so `d012_versus.cpp` sets the opponent's look after: its object (main 0x088FB934),
      +0x1059, the record's costume +0x774 and the entry's +0x79. Training writes the assists into the set-ups
      as step 17 does. In a mirror match with the same look the game's own second colour is left alone.
    - Checked: the rows and their values for the fight (bs5 to bs7), yellow while changed; Cloud Alt 1 applied gave
      object P_SEV100_2P (costume 2); your assist None gave no object; Random stage and Judgment resolved to
      Crystal World and Chaos Judgment, as the VS screen showed; AST-Centric rules in the battle's copy; New Game:
      15 stages, the Judgment row dim, 31 fighters with Normal looks; Circle from the fighter page back to the
      tab. With the DLC (bd2): Lightning (DLC 1) on the tab; Cloud (DLC 1) with a Vaan (DLC 1) assist chosen for
      the opponent, Reset to Current put every row back (white), and after Apply the fight had P_SEV100_4P and
      P_GST120_4P_A; the owner checked the DLC looks and Reset to Current in their own runs. Not checked: the
      mirror guard; Controller 2 after a reload; the Deck, Linux, Android.

19. **Chase.** Built 13 December. The owner (13 December) saw the Dummy dodge in a chase and asked for a setting:
    no dodge, always dodge and random.
    - **The game.** From the owner's runs with the training trace on (scripts cannot time a chase): the chaser
      is in motion 800 in pursuit, a chase attack is 810, 811 or 812 (not 10000 and up, as other attacks are),
      back to 800, and 801 at the chase's end, then a fall (101). The one chased stays in 700 and 701 (704 after
      an HP chase attack) unless it dodges: Cross, as the game's guide says, gives it motion 822, and then it was
      in 800 and 801 itself (owner-chase-2.log). The dodging the owner saw was Training's own: Aerial recovery taps Cross while the dummy flies (701).
    - **The row.** Opponent tab, under Aerial recovery: **Chase**, No dodge (default) / Dodge / Random, kept as
      `training.chase`, row 0x94, helps 0x170 to 0x172. For the dummy only. While either fighter is in a chase
      motion (800 to 899), only Chase presses for the dummy; Aerial recovery and Defence wait for the chase to
      end. At each new chase attack of the player's (an 8xx motion but 800 and 801), Dodge taps Cross for 12 reads
      (three down, three up), Random does so one time in two, No dodge never. The log says "chase on", each
      motion, "your attack N, the dummy dodges" or "does not dodge", and "chase over".
    - The first build looked for attacks of 10000 and up and so never dodged (owner-chase-1.log). Checked by the
      owner (owner-chase-2.log): a chase attack dodged (822); Random let two attacks through in two chases and No
      dodge five in one; in the first build's three chases No dodge never dodged, Aerial recovery on or off. Not checked: Random's split; a chase from behind; Controller 2 and the CPU (Chase does nothing for
      them); the Deck, Linux, Android.
    - Step 23 replaced the values with None / Perfect / Random and timed the dodge by the attack.

20. **The HUD under the pause.** Fixed 13 December (runs pz1 to pz5). The owner (13 December, after 0.10.1): with
    the game paused, nearly all of the interface under the pause was gone.
    - **Only Training.** v0.10.1 (build of 56a2614b): Quick Battle's pause showed the HUD dimmed under it, as the
      game does (pz2); Training's showed only the two Bravery numbers (pz1). Step 12 left the first layer (main
      0x088CED50, the menu manager's sprite list 0) out under Training's pause for the battle tip, but that list
      also holds the HUD (docs/port/local-versus.md): the portraits, gauges, timer, Lv marker and lock-on ring.
    - **The fix.** The first layer is drawn, all but the battle guide's lines at the top left (the HUD, FIELD
      +0x7A4, +0xA8C, the player's half at +0x124 + 0x1C, its lines from +0x810, a line's sprite at +0x10, as
      the Jecht guide reads them). For the draw each line's sprite is moved off the screen (y -1000) and put back
      after, which takes its picture and rule away; its text the sprite-list renderer draws for the sprite node
      at the place it had (pz4: 0x088D9E48 with that node, return 0x088D2930), so Training's override of
      0x088D9E48 skips a moved sprite's text.
    - Checked (pz5, New Game, Jecht against Lightning, Medium): under the pause and on Battle Setup the portraits,
      Lv x1.5, the frames and the Bravery numbers show (the timer and gauges under the help band, as under the
      game's own pause), "A X attack can win it!" does not; after the pause it is back with its rule. Not
      checked: two guide lines at once; the other Pause sizes; the Deck, Linux, Android.

21. **The hand over the rows.** Built 13 December (runs ph1 to ph4). The owner (13 December): the pointing hand
    was drawn under the rows; it should be over them, with everything else still under them.
    - **Why it was under.** The hand is the game's own (step 13), drawn into the game's frame where the pin puts
      it; the rows are the port's, drawn with ImGui over the finished frame, so anything of the game's lies
      under them.
    - **PortableKit patch 0152.** `InterfaceZoom::pin_by_profile`: a pinned draw is not drawn into the frame; the
      renderer keeps its texture (the descriptor set, which ImGui's Vulkan backend takes as an ImTextureID: the
      game's texture descriptors have ImGui's layout, one combined image sampler at binding 0; a texture pack's
      picture when one is drawn), its texture coordinates at two corners, its colour (doubled with the draw's
      colour doubling) and its place by the pin, up to 16 a frame, for `VulkanRenderer::pinned_parts()`.
    - **Training** sets it and draws the parts after the rows (`draw_hand`), so the hand lies over them and under
      nothing else of the pause; it fades with the pause. The pin's box also takes bits of the game's list frame,
      3 pixels a side (ph2), which lay under the rows before; only a part 8 pixels across or more is drawn (the
      hand is 22). `D012_TRAINING_HAND_IN_FRAME=1` draws the hand in the frame, under the rows, as before.
    - Checked (ph3, ph4, Medium): the fingertip over the chosen row's bar on Pause, Battle Setup and Moves, the
      hand following the cursor down, nothing left when the pause closes, the frame bits gone. Not checked: a
      texture pack's hand; the other Pause sizes; Fill; the Deck, Linux, Android.

22. **Training with Emendatus.** Built 14 and 15 December (runs em0 to em5, ft1, ft2, rt1 to rt3, st1 to st3). A player on Discord: with the Emendatus
    patch the pause could not be moved through, and Training could not be left (the game stuck).
    - **Why.** Emendatus asks for 64 MiB, and its stack, the pad buffer with it, is near the top: the game reads the
      pad into `0x0BFBF9E0` (from main `0x08871EF4`). Training took only the first 32 MiB as the guest's memory
      (`ram()`), so it never saw a button there: no D-pad or shoulder press reached the pause, Select did not start
      the fight again, and the D-pad was not taken from the game's own list while the pause was open, so its
      hidden cursor moved under Training's rows and Cross answered for a row the player did not see.
    - **The fix.** `ram()` takes the guest's 64 MiB (`d012_profile.cpp`). The game's own blocks stay in the first
      32, so the release disc is as before. `D012_TRAINING_TRACE_CTRL=1` logs each pad read Training sees (caller,
      buffer, count, buttons).
    - **Checked** with `Emendatus12.5.26.xdelta` (prepared in a scratch data folder; Training's test save, then the
      100% test save in `ms0-patched` for Aerith): every tab moves and changes; Exit Training and Change fighters
      (back to Battle Mode, Player Select), and Circle out of Player Select; Retry and Select; Save and Load state;
      Apply and Reload with Aerith as the opponent (on the list only because she was in the fight: see Aerith in
      Battle Setup below); Aerith's
      attacks on the Moves tab, Firaga equipped there and hitting; L+R gives Aerith's field, again after a Retry.
      The release disc (rt1): pause, tabs and Exit as before; `d012_tests` pass.
    - **The pause in a fight's intro** (run ft1; the owner saw it: Emendatus's intros are long). Until the fight's
      start is kept, the pause is drawn as the game's, its one row Return to Game, but Training still took the
      D-pad and RB for its own rows: Down then Cross answered Retry, a row not shown, and the battle went back to
      the VS screen. Now `run_status` drops those presses until the snapshot is there, so the cursor stays on
      Return to Game (ft2 with Emendatus, rt2 on the release disc: Down, Down, RB, Cross went back to the fight).
    - **Restore defaults left Chase** (ft2): step 19 had not put the row in the Opponent tab's defaults. It is now
      (rt2: Dodge, Restore defaults, No dodge).
    - **Every tab with Emendatus** (ft2, the 100% test save, Aerith then Cloud against Lightning): Load state takes
      Aerith back; Battle Setup's assist picker (Cloud, Alt 1, his attacks), the opponent's assist, stage, rules and
      Judgment, Apply and Reload (the VS screen shows them), Reset to Current, Your fighter Cloud in Alt 1 (it
      clears the assist when that was Cloud); the Gauges rows, Square's value before, Restore defaults, the values
      in the fight; both assists called (Brave and HP); Opponent: Jump and Stand, Block (Lightning guards
      Firaga), CPU (High, Tactician: it fights), Start Swapped on Retry, Aerial recovery Right away (recovers in
      the air), Off and Random (no recovery this time), Controller 2, Restore defaults; Display: the opponent's
      inputs and both, Pause size Large, Restore defaults; Moves: Square for the opponent's (Lightning's
      paradigms and branch rows), an attack equipped and used, Triangle's Default moveset; a 9,999 HP attack
      filled again with HP on Normal, and with a set maximum; Exit Training to Battle Mode.
    - **Aerith in Battle Setup** (st1, 15 December). Emendatus makes Aerith a fighter: its hook at the end of the
      fighter list (main `0x088D5AC8`, at `0x088D5CB8`) adds her, as on its Player Select. Step 18's `read_fighters`
      dropped character 33, so she was on the fighter pages only when she was already in the fight. While a disc
      mod plays she is now kept (st3: 32 fighters, Aerith last; st2: chosen as your fighter, Apply and Reload gave
      her with her assist). The release disc's list does not have her and the code still drops her there (rt3: 31
      fighters). Chaos (23) stays off: Emendatus offers him on Player Select, but a battle with him stops the game
      ([disc-mods.md](disc-mods.md)), and the list is asked for without him.
    - **With the mod's own save** (st1 to st3, 15 December). The runs above used the 100% test save, made on the
      release disc. The owner pointed to the 100% save in Emendatus's starter pack, with its builds and its official
      and fan DLC (364 files in `ms0-patched/PSP/GAME/ULUS10566`, in a scratch data folder). Everything again,
      Cloud against Lightning (assist Aerith) on Empyreal Paradox: the save's Lv100 builds on the Moves tab, Square
      for Lightning's paradigms, Default moveset; Save and Load state; DLC looks on the fighter pages (Cloud:
      Normal, Alt 1, Alt 2, DLC 1, 5 and 9), Cloud in DLC 1 through Apply and Reload with another stage, Off.
      (Skill) and Chaos Judgment (VS screen and fight); Aerith from Battle Setup, her L+R field and Moves tab; the
      intro pause (Down, Down, RB, Cross: back to the fight); Gauges: HP Infinite (the CPU's hits held at 0),
      Bravery 9,999, EX Full and EX Mode, Assist Full and the assist called, Refill Combo end, the opponent's Max HP
      1,000 filled again after each HP hit; Opponent: CPU, Dodge, Chase set to Dodge, Controller 2 (a second pad
      moves Lightning and her attack hits), Start Swapped on Retry; Display: Input display Off, Damage info Off,
      Pause size Small; each tab's Restore defaults (the settings line all defaults); Change fighters and back;
      Exit Training to Battle Mode.
    - **Cloud's neutral ground Bravery attack** does nothing with either save. Both builds keep attack 01, Sonic
      Break, there, and in 12.5.26 Sonic Break is an HP attack: the Moves tab's lists (the game's own) have it in
      the ground HP list and not the Bravery one, and equipped in the ground ↑ HP slot it comes out and hits. A
      plain Quick Battle does the same (st2: Cloud standing, Lightning away, Circle does nothing), so it is the
      save's build against the new patch, not Training. (ft2 put it down to the release-disc save; the starter
      save shows otherwise.)
    - **Dodge can be caught** (st2, rt3). The dummy dodges on the read after an attack starts (motion 400), and an
      attack that follows it, Cloud's ↑ Circle, can still hit it after the roll: with Emendatus every time (three
      of three), on the release disc two of three. The same on both discs, so not the mod's; step 3's "every
      attack missed" was against other attacks.
    - **Not reached:** a chase (Cloud did not knock Lightning into one in the scripted runs, with either save), so
      Chase's Dodge is checked only as a setting.
    - **Seen, not changed:** the damage info lines (top right) are drawn over the pause's value column when they
      are long (Opponent, Moves, Display tabs). This is Training's layout, not Emendatus's.
    - **Left as the mod's.** A CPU Aerith stands still and Opponent Info shows no name for her, as in Quick Battle
      (aerith addon notes). L and R pressed together raise her field; since 22 December one key or button can
      too ([Paradigm Shift](keyboard-controls.md#paradigm-shift-l-and-r)). With
      the starter save, Cloud's neutral Circle (above).
    - Not checked: Emendatus on the Deck, Linux or Android; a mod's learned code compiled (the runs interpreted it).

23. **Chase timing.** Built 17 December. The owner (17 December): the Chase row should set when the dummy dodges,
    Perfect, Random or None; a Bravery chase attack is dodged right away, an HP one has a small wind-up and is
    dodged slightly later. It followed a player's report that Aerial recovery "doesn't happen right away": runs ar1
    to ar3 and er1 found Right away recovering on the first read the game allows, on the release disc and with
    Emendatus, and a second controller mashing Cross no sooner. The knock-away's first motion, 700 (36 reads after
    Slashing Blow, the same against the CPU in Quick Battle), takes no Cross, nor do 702, 704 and 752.
    - **The game.** Every main moveset (all decompiled with `tools/moveset.py`, 17 December) has the same chase
      attacks. The Bravery ones, 810 (CHASE_ATTACK), 811 (UP), 812 (LO), 815, 816 and 820 (the counter chase's),
      hit at motion frames 24 to 28 (22 to 28 in one of Bartz's archives, p_eht200); the HP ones, 813
      (CHASE_ABILITY, slot class 2) and 821 (the counter chase's), at 56 to 60. A motion runs two frames a read:
      reads 12 to 14 and 28 to 30 after the attack begins. The dodge, 822 (track 22, variant 2), is invincible for
      frames 0 to 20.
    - **The row.** **Chase**: None (default) / Perfect / Random, kept as `none`, `perfect`, `random` (the old
      `no_dodge` and `dodge` are read as None and Perfect). At each chase attack of the player's the dummy holds
      Cross for three reads. Perfect: at once for a Bravery attack (as step 19's Dodge, which the owner saw dodge:
      822 the next read, its invincibility over before the hit, and the attack missed), 16 reads in for an HP
      attack, the same time before its hit (`kChasePerfectHp`, one number to change). Random: that one time in two,
      else after a Bravery attack's hit (reads 15 to 20), or well before or after an HP attack's (0 to 9, 31 to
      35). Step 19 tapped Cross on and off for twelve reads; one press now, so a wrong time is not saved by a
      later tap. The log says "your Bravery attack N, the dummy dodges R reads in" (or HP, or "does not dodge").
    - Not checked in a chase: scripts did not make one (Slashing Blow's launch cannot be chased, and the test
      save's Bartz sets lack the owner's chase combo). The HP timing rests on the moveset data and the owner's
      description; the owner checks it.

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
