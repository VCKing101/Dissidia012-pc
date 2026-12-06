# HD texture packs

The port draws texture packs in the format PPSSPP defined: a folder holding a `textures.ini` and the images it
names, each image replacing one of the game's textures wherever the game draws it. This page covers using a pack,
what the port supports, and making one with **Dump textures**. The code is PortableKit's (`host/gpu/texture_pack*`,
`replacement_textures*`, `host/ui/texture_pack_screen.cpp`); [texture-loading.md](texture-loading.md) has the
research on where the game's textures come from and how late a replacement appears.

## 1. Installing a pack

Put the pack's files in a folder named **`ULUS10566`** (the USA game's id) in the `textures` folder of the data
folder, so that `textures.ini` is directly inside it. Use that name with the European disc too: its textures are the
same.

| Installed with | Put the pack in |
| --- | --- |
| The Windows setup | `data\textures\ULUS10566\` in the install folder |
| `setup.ps1` (from source) | `build\port\data\textures\ULUS10566\` |
| The Steam Deck package | `data/textures/ULUS10566/` in its folder |

Two other places work without importing (PortableKit patch 0088):

- **One folder deeper**, the way a downloaded zip unpacks (`textures/ULUS10566/D012FFRT-main/textures.ini`): the
  pack is read from that folder, as long as it is the only one there holding a `textures.ini`.
- **Where PPSSPP keeps packs**, in the memory stick folder: `data/ms0/PSP/TEXTURES/ULUS10566/` (or one folder deeper),
  for a pack copied in by a pack's own instructions for PPSSPP. It is read only while `textures/ULUS10566` holds no
  pack.

Either is read where it is, like a pack used in place. A pack copied into `textures/ULUS10566` itself always comes
first.

Or import it from the menu: open it (Esc, or L3 + R3 on a controller), go to **Video**, and choose **Import texture
pack…**. Pick a folder and the port finds the pack in it, in any of these layouts:

- the pack folder itself (it holds `textures.ini`);
- a port's data folder (`textures/ULUS10566/textures.ini`);
- a `TEXTURES` folder (`ULUS10566/textures.ini`) or PPSSPP's memory stick (`PSP/TEXTURES/ULUS10566/textures.ini`);
- a pack named for another release whose `textures.ini` lists `ULUS10566` under `[games]`.

It checks the pack (keys, images, missing files, size, free space) before anything is copied, then offers:

- **Copy into the data folder** (or **Copy and replace**): copies the pack to `textures\ULUS10566`. A pack already
  there moves to `textures\.backup\<date>_<time>`; nothing is deleted.
- **Use it where it is**: reads the pack from its own folder and copies nothing. The folder must stay where it is.
  The **Pack used from** row shows it, and **Stop using the pack folder** goes back to the installed pack.

The **Texture pack** row turns packs on and off (on by default) and says what is loaded: how many textures the pack
has and how many images are on the GPU, or where the port looked when there is none. **Open the textures folder**
shows the folder in Explorer.

## 2. What is supported

- **`textures.ini`**, in the sections PPSSPP defined:
  - `[options]`: `hash` (`xxh64`, `xxh32` or `quick`: section 4; required), `ignoreAddress`,
    `reduceHash`, `ignoreMipmap`,
    `skipLastDXT1Blocks128x64`, `skipLastDXT1Blocks128x128`.
  - `[hashes]`: `key = image`, the image's path relative to the pack. An empty image keeps the game's texture.
  - `[hashranges]`, `[reducehashranges]`, `[filtering]` (`nearest`, `linear` or `auto` per key).
  - `[games]`: `ULUS10566 = textures.ini` (or `true`). The value names the ini file to use for that game, not the
    game's title; another file named there is read on top of `textures.ini`.
- **Images named by their key** (`0000000034bb2152a65d22ce.png`) in the pack's top folder count without a line in
  `textures.ini`; a line for the same key wins. A folder made by **Dump textures** is a pack this way.
- **PNG images**, up to 8192 pixels a side. Names are matched without regard to case when the exact name is missing,
  so packs made on Windows work on Linux.

Not supported yet:

- `.dds`, `.ktx2` and `.zim` images (some newer PPSSPP packs use them): the ini loads, those images fail, and the
  game's own textures are drawn.
- Zipped packs (`textures.zip`): unpack them first. The import says so.

## 3. How replacement behaves

- **A replaced texture appears one game frame late** the first time it is drawn (33 ms; two frames on a 60 Hz
  display), and two or three frames late for 2048x2048 images: the image is decoded on a background thread, and
  the game's own texture is drawn until it is on the GPU. After that it stays, and later draws are replaced at once.
  Decoding images while the game loads them would remove this; that is planned (see
  [texture-loading.md](texture-loading.md)).
- **GPU memory:** replacement images may use 1 GB of GPU memory. Above that, the images not drawn for a few frames
  are dropped and decoded again when next drawn. `D012_TEXTURE_PACK_MEMORY=<MB>` sets another limit (64 at least).
- **Texture filter:** the **Texture filter** setting (smooth or sharp) applies to replacement images too, unless
  the pack's `[filtering]` names a filter for that texture. Replacement images get mipmaps, so large images stay
  smooth when drawn small.
- **What cannot be replaced usefully:** lines of text are drawn by the game into textures while it runs (512x32,
  most of the distinct textures in a battle), so their keys change with the text; Sharp text draws them at the
  internal resolution instead ([sharp-text.md](sharp-text.md)). Render targets and screen copies
  (glow, the EX Burst background) are never looked up.
- **Button prompts:** while Button prompts shows a controller's buttons or the keyboard's keys, the nine sheets of
  button symbols are drawn by the port, not from the pack. Turn off **Prompts over texture pack** on the Controls
  page (on by default) to see the pack's images of them ([button-prompts.md](button-prompts.md)).
- **Same texture, different places:** the game often loads one texture at different addresses in different scenes.
  Packs with `ignoreAddress = true` (what the dump writes) match it everywhere.

## 4. Packs made with `hash = quick`

PPSSPP's first hash, `quick`, is what older packs use, a community HD pack for this game among them. Since PortableKit
patch 0095 the port computes it as PPSSPP does, so a quick pack's keys find their textures directly, like any other
pack's. That includes images the pack redrew rather than upscaled, such as that pack's title screen, which looks
nothing like the game's.

Checked on 8 November 2026 with that pack (2,324 keys) installed in `textures\ULUS10566`, on the USA disc: the
Square Enix logo, the opening credits, the redrawn title screen, the first-run Data Config screen and the main menu
were replaced (13 images by the main menu), and a Quick Battle at the Old Chaos Shrine drew 98 of its images: every
fighter icon, the whole stage, the battle HUD and Lightning's portraits in both costumes. Before, matching by picture
found 4 by the main menu and 62 in a battle, and none of the title screen. Not checked: story mode, the world map,
other quick packs, the European disc, the Steam Deck.

### Matching by picture

`D012_QUICK_BY_PICTURE=1` goes back to how quick packs loaded before patch 0095, when the hash was not computed: a
key's first 16 digits (the texture's size and palette) are the same with any hash, so each texture was found among
the pack's images by picture. `D012_NO_QUICK_MATCH=1` refuses quick packs.

1. **When the pack loads**, every image it names is shrunk to a 16x16 signature and a thumbnail of at most 64
   pixels. This is saved, so only new or changed images are read again (2,116 images took 5 to 30 seconds the
   first time, depending on the disk; the game runs meanwhile).
2. **The first time the game draws a texture** the pack's keys do not cover, a background thread compares it with
   the images of its shape whose key's first half is its own or zero: the four closest signatures, then their
   thumbnails. The game's texture is drawn until then; a match appears a frame or two later.
3. **A match is taken only when it is clear**: it scores below 45 (colour difference where both are solid, plus
   the share of pixels solid in only one), the next image is at least 1.7 times further off or is the same picture,
   and it is not a recolour (another costume's colours: at most 8% of the blurred picture may differ in hue).
   Anything else keeps the game's own texture. An image the pack redrew (another background, other colours) is
   never matched.
4. **Matches are kept** in `textures\.matched\<pack id>.ini` in the data folder, as a `textures.ini` in the port's
   own keys, with the textures that matched nothing under `[unmatched]`. The next session uses them at once.
   Delete the file to match everything again. A match made for a key with no address or palette half applies to
   the texture at any address, or in any palette, as such keys do in the format.

`D012_TRACE_TEXTURE_PACK=1` logs each comparison with its scores:

```text
[texpack] textures.ini uses hash = quick: 2324 keys are matched to the game's textures by picture
[texpack] matching by picture: 2116 images ready (2116 read in 5.0 s, 10 unreadable)
[texpack] 00000000fe215bc66a68ded1 256x256 matched characters/cecil/cecilmenuport.png (12.5, next 93.1, alike 93.9, recoloured 0%)
[texpack] 00000000e451fb3aa01e08e7 128x128 not matched: closest characters/lightning/lightningbattleport.png (41.6, next 70.7, alike 67.1, recoloured 11%)
```

**How the limits were set:** the same pack against 622 textures dumped from the menus and Quick Battles at the Old
Chaos Shrine. Every one of the 64 textures matched was checked by eye and was right; the closest wrong candidates had
a next image at most 1.26 times further off. The fan-made Naofumi costume pack (5 keys, no `ignoreAddress`) matched
all 5 with scores under 1.

## 5. Making a pack

1. Open the menu, go to **Video**, and turn on **Dump textures**. It is off again each time the game starts, so a
   dump left on cannot fill the disk unnoticed.
2. Play the scenes you want to change. Each texture the game loads is written once, as a PNG named by its key, into
   `textures\dump\ULUS10566\` in the data folder. Turning the option on also writes the textures already on screen.
   The row's note counts the images written.
3. Copy the images you want to change to a new pack folder, with the dump's `textures.ini`, and edit or upscale
   them, keeping their names. Keep the texture's shape: a 256x128 texture's image should be 2:1, ideally a whole
   multiple of its size (4x gives 1024x512).
4. Put the pack folder in `textures\ULUS10566` (or import it, or use it where it is) and look at the scene. After
   changing images, turn **Texture pack** off and on again to reload them.

To start from a dump without the menu, start the game with `D012_TEXTURE_DUMP=<folder>` set; it dumps into that
folder from the first frame.

**Keys.** A key is 24 hex digits: 16 for the texture's size (and its palette, for the game's indexed textures)
and 8 for the hash of its pixels. Two things catch pack makers out:

- **A 512-pixel-tall texture can have two or more keys.** When the game draws only its top part, the key covers the
  rows drawn so far; when it later draws further down, the same texture gets a new key, and the dump writes a second
  file. The title screen's 512x512 picture has two (`…a65d22ce` before the menu appears, `…979fe307` after). A pack
  needs an image for each; point both keys at one image in `textures.ini` rather than shipping two copies:

  ```ini
  [options]
  version = 1
  hash = xxh64
  ignoreAddress = true

  [games]
  ULUS10566 = textures.ini

  [hashes]
  0000000034bb2152a65d22ce = title/title.png
  0000000034bb2152979fe307 = title/title.png
  ```

- **The same picture with another palette is another texture.** Indexed textures mix their palette into the key,
  so a recoloured variant (a costume, a team colour) needs its own image.

## 6. Checking a pack

Start the game with `D012_TRACE_TEXTURE_PACK=1` set. The log then lists each texture the game uses, the first time
it is drawn, with its address, size, format, key and whether the pack has an image for it:

```text
[texpack] 1 textures from ...\textures\ULUS10566
[texpack] 0x8c63e30 512x512 fmt=5 key 0000000034bb2152a65d22ce -> title/title.png
[texpack] 0x8c63e30 512x512 fmt=5 key 0000000034bb2152979fe307 (not in the pack)
[texpack] decoded title/title.png 2048x2048
[texpack] frame 1028: uploaded title/title.png (21888 KiB with mips)
```

`(not in the pack)` on a texture you meant to replace usually means a second key (section 5) or another palette.
`cannot use <image>` means the image is missing or not a PNG. Every 60 frames the log also says how many draws
were replaced and how much GPU memory the images use.

Setting a variable:

- **Windows install:** open a Command Prompt in the install folder and start the game from it:

  ```bat
  set D012_TRACE_TEXTURE_PACK=1
  D012Native.exe
  ```

  The log is `data\logs\D012Native.log`.
- **Steam Deck** (not tried): in the game's Steam properties, set the launch options to
  `D012_TRACE_TEXTURE_PACK=1 %command%`.
- **From source:** set it in PowerShell (`$env:D012_TRACE_TEXTURE_PACK = "1"`) before `tools\port\play_d012.ps1`,
  or pass `--env NAME=VALUE` to `tools/port/run_d012.py`.

## 7. Tested

On Windows, with the clang build (1 November 2026): a pack made from a dump of the title screen, with its images
four times the size, replaced the whole title screen; a pack of four-times images of everything a Quick Battle at the
Old Chaos Shrine loads (135 images, text lines left out) was drawn through the battle without slowing it; the menu's
**Dump textures** wrote both of the title picture's keys and turned off cleanly. Not tried: a community pack, story
mode, the world map, and the Steam Deck.

On Windows, with the clang build (7 November 2026), the community pack
[D012FFRT](https://github.com/Niosa/D012FFRT) (1,041 textures, xxh64) loaded from `textures/ULUS10566`, from the
memory stick's `PSP/TEXTURES/ULUS10566`, and from `textures/ULUS10566/D012FFRT-main`; its button icons and character
art were drawn in the menus and a Quick Battle, with a build of 6 November too. About 220 of its entries name images
the pack does not have yet (Old Chaos Shrine's textures among them); those textures keep the game's own pictures, as
in PPSSPP. Not tried: the import screen's review of a pack found these ways, the Linux build and the Steam Deck.
