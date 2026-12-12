# Button prompts for the controller in use

> 10 November 2026. `port/host/d012_button_prompts.cpp`, PortableKit patch 0100. Windows, clang build, USA disc.

The game's prompts show the PSP's buttons: cross, circle, triangle, square, L, R, SELECT and START. The menu's
Controls page now has **Button prompts**: Automatic, PSP, Xbox, PlayStation, Nintendo or Keyboard. Automatic shows the
buttons of the gamepad in use, or the keys when the keyboard was played last or no gamepad is connected (see Keys
on the keyboard, 13 November). The game's own prompts change, the ones inside its
hints too ("Press RB while holding LB to Change Paradigms!"), and so do the port's message, save and keyboard
screens.

| PSP | Xbox | PlayStation | Nintendo |
| --- | --- | --- | --- |
| cross | A | cross | B |
| circle | B | circle | A |
| square | X | square | Y |
| triangle | Y | triangle | X |
| L / R | LB / RB (L1 / R1 on a Steam Deck) | L1 / R1 | L / R |
| L / R with **Swap shoulders and triggers** | LT / RT (L2 / R2 on a Steam Deck) | L2 / R2 | ZL / ZR |
| START | Menu | OPTIONS | + |
| SELECT | View | SHARE | − |

The table is for the default **Confirm button** (Bottom). The face buttons follow where the pad's buttons are, so
a prompt shows the button that sends what the game asks for: with Confirm on the right, the game's cross is the
right button (B on an Xbox pad, circle on a PlayStation pad) and its circle the bottom one.

## L and R on the triggers

> 11 November 2026, PortableKit patch 0102.

The PSP's L and R are on the shoulders (LB/RB, L1/R1) by default. The Controls page's **Swap shoulders and
triggers** puts them on the triggers (LT/RT, L2/R2), and the shoulders take the triggers' place: in this port, the
BGM selector's switch between the menu and the BGM box. The two pairs trade places on every gamepad, player 2's too;
the keyboard keeps its own keys, which Keyboard and mouse rebinds. The game's prompts then show the triggers, as in
the table (the PSP style keeps L and R), and the BGM selector's hints say L1/R1 instead of L2/R2. The Trigger point
setting still says how far a trigger travels before it presses. The menu itself keeps LB/RB for its sections.

Tested on Windows with the clang build and the USA disc, the swap on and Button prompts on Xbox, the script's virtual
gamepad pressing each trigger and shoulder in turn with `D012_TRACE_PAD=1`:

- In a Quick Battle the left trigger sent L (L + circle with circle), the right trigger R, and LB and RB only the
  extra buttons L2 and R2; with the swap off the same script sent the mirror. Lightning's hint read "Press RT while
  holding LT to Change Paradigms!".
- On the Opponent Info pages the BGM hint read "L1/R1 BGM", LB moved the focus to the BGM box ("L1/R1 Done") and back,
  and LT and RT sent L and R.
- The row turned on with the gamepad in the menu, was saved (`input.swap_triggers=1`), and the symbols were drawn again
  at once.
- Every L and R symbol of the nine sheets, drawn by the port's code from the dumped textures in each style (Xbox,
  PlayStation, Nintendo, a Steam Deck) and looked at.

Not tested: a real controller, the Linux build, the Steam Deck, the European disc.

## Keys on the keyboard

> 13 November 2026, PortableKit patch 0103. [keyboard-controls.md](keyboard-controls.md) has the rest of the
> keyboard work.

The **Keyboard** style draws each of the PSP's buttons as the key or mouse button bound to it first (Controls >
Keyboard and mouse): the game's silver key, the one its L and R already have, with the key's name in capitals
(`SPACE`, `SHIFT`, `ENTER`, `BKSP`, `CTRL`, `TAB`, `PGDN`, `KP5` for the keypad, `F10`, any letter, digit or sign), an
arrow for the arrow keys, or a mouse with the bound button or the wheel filled in. A round button becomes a key the
size of the L and R keys, the SELECT and START pills carry the key's name, and so do the MANUAL badge and the plain
L and R letters. A button with nothing bound keeps its PSP shape on the key, or its name (L, R, START, SELECT).

Automatic shows the keys when player 1 last pressed a bound key or mouse button rather than the controller, or has
none (on a phone without a controller, the PSP's: it is played on the screen). Moving the mouse alone does not
switch. The port's dialogs answer Enter and Esc on the keyboard, so in this style their hints read "Enter: OK"
and "Esc: Back"; the keyboard screen's keys come from the same sheet.

## Prompts over texture pack

> 7 December 2026, PortableKit patch 0144.

A texture pack can have its own image of the nine sheets: an HD pack draws the PSP's symbols again, and some packs
draw a controller's. The Controls page's **Prompts over texture pack**, under Button prompts, draws the port's
symbols instead (`input.prompts_over_pack`); it is on by default. The rest of those nine pictures is then the game's
own, scaled up, not the pack's; every other texture is still the pack's. Turned off, the pack's image is drawn, as
for any other texture.

It changes nothing while the prompts are the PSP's (Button prompts on PSP, or Automatic with no controller): the
pack's image of the PSP's symbols is drawn then. The pack's images are still looked up, so the setting shows at once
both ways. The port's message, save and keyboard screens draw their hints from the disc's own sheet, with or without
a pack.

Tested on Windows with the clang build and the USA disc, a local pack holding all nine sheets at four times their
size with red and blue swapped, and the main menu's hints (triangle Customization, square Mognet) and MANUAL START
badge:

- Off with Button prompts on Xbox: the pack's swapped PSP symbols.
- On with Xbox: Y Customization, X Mognet and the Menu icon on the badge, the same as with no pack.
- On with PSP: the pack's symbols.
- No setting saved, with Xbox: the same picture as On, to the pixel.
- The row turned on and off in the menu: the main menu's hints changed when the game was resumed, both ways, and
  `settings.ini` kept the choice.
- PortableKit's tests (all but ad hoc) and the port's tests pass.

Not tested: a real texture pack (an HD pack, D012FFRT's controller sets), the other eight sheets on screen, Linux,
Android, the Steam Deck, the European disc.

## Gamepad buttons

> 12 December 2026, PortableKit patch 0149.

The Controls page's **Gamepad buttons** puts each of the PSP's controls on any button of the pad, and the prompts
follow it: a control on a face button is drawn as that face button, one on a shoulder, trigger, stick click or
paddle as the silver key with the button's name (RB, L1, ZR, RS, P1, R4), one on the D-pad as an arrow. The port's
own texts (the BGM selector's hints, Training's labels, the Jecht timing lines, the skill pages) name the button
the control is on. See [Gamepad buttons](gamepad-buttons.md).

## Where the symbols are

The game draws its prompts from textures in its menu and battle files, not from its font: a Quick Battle route
with `D012_TRACE_FONT=1` asked the font for no button symbol, and every prompt on the menus, the customization
screens, battle setup and a battle came from these nine (found with **Dump textures**; the keys are as it names
the files):

| Key | Size | Symbols in it |
| --- | --- | --- |
| `00000000c1a4601a0f4147e8` | 128x128 | The icon sheet: SELECT, START, L, R, triangle, circle, square, cross. Menu bars, hints, the port's dialogs |
| `00000000077b753ce322c2b0` | 128x128 | A large cross, in battle |
| `00000000292b5c3bdf76a538` | 128x128 | Triangle beside LOOK, customization |
| `00000000f78fbcba7c0a4ec6` | 64x32 | Small cross, triangle, square, circle: EX defense |
| `000000004da4c8c7207c3a18` | 128x32 | Circle and cross beside NEXT |
| `000000002923c51e34372acf` | 64x64 | Small cross, triangle, circle, square, and an R key |
| `00000000eecbc58d528a24c2` | 64x32 | MANUAL START |
| `00000000f5efd5f2c2280980` | 128x128 | Blue and white L and R |
| `000000009e70b4097ca59bf2` | 128x128 | Opponent Info's L R page switch |

The community pack [D012FFRT](https://github.com/Niosa/D012FFRT) also replaces two textures this route never
loaded, its ability customization icons (`00000000e51b77084959dd20`) and rules icons (`0000000036786f58dfede80a`);
story mode, the world map, Labyrinth and the results screens were not looked through. A sheet not listed keeps the
PSP's symbols.

## How they are drawn

PortableKit hands the port each listed texture as it loads (`GameProfile::edited_textures`, patch 0100), and the
port draws it again at four times its size:

1. The game's pixels, scaled up as the Texture filter samples them: smooth, or the nearest pixel with Sharp.
2. Each PSP symbol painted over. A round button keeps the game's rim and glow; its dark face is painted again and
   the new symbol drawn on it. The silver L/R keys and the dark SELECT/START pills are drawn again in the game's
   colours. A symbol drawn on its own gets a dark border.
3. Letters are strokes, not a font, so they look the same on every system. Xbox letters are in Xbox's colours,
   PlayStation shapes in the PS4's, Nintendo letters light grey.

The bigger picture is drawn with the same texture coordinates, as a texture pack's image is. A texture pack's own
image for one of these textures is drawn instead only when **Prompts over texture pack** is off (above). When the
setting, the gamepad in use, the Confirm button or the Texture filter changes, the renderer drops its cached textures
and they are drawn again. The port's dialogs draw
their hints from the same sheet (`00000000c1a4601a0f4147e8` is the dialogs' "button symbols" picture, fingerprint
`0x1D66DFA8877D95E2`), drawn by the same code.

Nothing of the game's is in the port but where its symbols sit.

## Switches

- `D012_BUTTON_PROMPTS=auto|psp|xbox|playstation|nintendo|keyboard`: the setting for this run (`input.button_prompts` in
  `settings.ini`).
- `D012_SWAP_TRIGGERS=1`: Swap shoulders and triggers on for this run (`input.swap_triggers` in `settings.ini`).
- `D012_PROMPTS_OVER_PACK=0`: Prompts over texture pack off for this run, so a pack's image of the sheets is drawn
  (`input.prompts_over_pack` in `settings.ini`, on by default); `=1` on.
- `D012_NO_TEXTURE_EDITS=1`: the game's own symbols whatever the setting.
- `D012_NO_PAD_BUTTONS=1`: the pad's usual layout whatever Gamepad buttons says ([Gamepad buttons](gamepad-buttons.md)).
- Each change of style is logged: `[render] button prompts: xbox` (`xbox, L and R on the triggers` with the swap).
- So is each change of Prompts over texture pack: `[render] button prompts over the texture pack: on`.

## Tested

On Windows with the clang build and the USA disc, a scripted Quick Battle (main menu, Player Select, the Assist
screen, battle setup, a battle with Lightning's paradigm hint), with each setting:

- Xbox, PlayStation and Nintendo drew the menu bars, the hint, the MANUAL badge and the autosave notice's hint
  as in the mock-ups the owner approved (SHARE instead of CREATE).
- Xbox with Confirm on the right showed B for the game's cross and A for its circle, and B on the notice's OK.
- Automatic started with the PSP's symbols and changed to Xbox's when the script's virtual gamepad was plugged in.
- PSP, and Xbox with `D012_NO_TEXTURE_EDITS=1`, drew the same prompts as the build before.
- All nine sheets in every style, Confirm on the right, and Sharp, drawn by the port's code from the dumped
  textures outside the game and looked at.
- PortableKit's input tests (the mapping for each pad and setting) and the port's tests pass.

The owner then played it on Windows with a DualSense and DS4Windows, whose virtual pads SDL names "PS4
Controller" and "Xbox 360 Controller". Automatic showed PlayStation's buttons for the DualSense and the virtual
DS4 and Xbox's for the virtual Xbox 360 pad. Every change of the setting in the menu showed at once, and so did
switching DS4Windows' output from one virtual pad to the other.

The prompts follow player 1's gamepad. A gamepad connected while player 1 still has one is player 2's (with Local
versus) or unused, and when player 1's is unplugged a pad held as player 2's stays player 2's: until it is
connected again, player 1 has no gamepad and Automatic shows the PSP's buttons. DS4Windows connects its new
virtual pad before it removes the old one, so a switch of its output does this.

Not tested: a real Xbox, Nintendo or Steam Deck controller, the Linux build, the European disc, a texture pack
that replaces one of the sheets, and the screens the route does not reach. Steam Input can present a controller
as an Xbox pad, so under Steam, Automatic may show Xbox's buttons for another pad; choosing the style by name
avoids it.
