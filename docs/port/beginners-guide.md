# Beginner's guide: the portable version on Windows

This guide takes you from nothing to playing, one step at a time. It uses the **portable version**: one folder that
holds the whole game, with nothing installed on your PC. Then it shows the port's menu, how to bring in your saves and
DLC, and how to add your own battle music.

On Linux, the Steam Deck, Android or a Mac, follow the [README](../../README.md#installing) instead.

**On this page**

1. [What you need](#1-what-you-need)
2. [Download the zip](#2-download-the-zip)
3. [Unzip it](#3-unzip-it)
4. [The first start](#4-the-first-start)
5. [Playing: keys and buttons](#5-playing-keys-and-buttons)
6. [The port's menu](#6-the-ports-menu)
7. [Bring in a save from PPSSPP or a PSP](#7-bring-in-a-save-from-ppsspp-or-a-psp)
8. [Add DLC](#8-add-dlc)
9. [Add your own battle music (Battle BGM Maker)](#9-add-your-own-battle-music-battle-bgm-maker)
10. [Update, move or remove the game](#10-update-move-or-remove-the-game)
11. [If something goes wrong](#11-if-something-goes-wrong)

**Words used in this guide**

| Word | What it means |
| --- | --- |
| **The port** | This PC version of *Dissidia 012 Duodecim Final Fantasy*. |
| **ISO** or **disc image** | The whole game disc in one file. Its name ends in `.iso`. |
| **Zip** | A packed folder. You unpack it (Windows calls this "extract") before you use it. |
| **Data folder** | The folder named `data` inside the game's folder. Your saves, settings and mods are kept there. |
| **The port's menu** | The menu this PC version adds to the game. **Esc** opens it. |
| **×, ○, □, △** | The PSP's buttons: cross, circle, square and triangle. |

> **Tip: show file extensions.** Windows hides the end of file names (`.iso`, `.exe`, `.zip`) unless you ask for it.
> In File Explorer, open **View**, then **Show**, then tick **File name extensions** (on Windows 10: the **View** tab,
> **File name extensions**). It makes the files in this guide easier to find.

## 1. What you need

- **A Windows 10 or 11 PC** (64-bit) with a graphics card from about 2016 or later. Install the newest driver for your
  graphics card from AMD, NVIDIA or Intel.
- **About 2.5 GB of free space.**
- **Your own copy of the game as an `.iso` file**: the USA release (**ULUS10566**) or the European release
  (**ULES01505**). The Japanese and Asian releases do not work. The game is **not** included: this project gives no
  game files and links to none.
- **A controller, if you want one.** Xbox, PlayStation, Nintendo and most other controllers work. The keyboard and
  mouse work too.

## 2. Download the zip

1. Open the [latest release page](https://github.com/VCKing101/Dissidia012-pc/releases/latest).
2. Scroll down to **Assets**. If you only see a few files, click **Assets** to show them all.
3. Click the file whose name ends in **`-Windows-x64-Portable.zip`**, for example
   `Dissidia012-PC-0.10.1-Windows-x64-Portable.zip`. The numbers change with each version.
4. Your browser saves it in your **Downloads** folder.

The other files on that page are not needed. "Source code" is this project's code for developers. It is not the game.

## 3. Unzip it

The game cannot run from inside the zip. Unpack it into a folder of its own first.

1. Open your **Downloads** folder (File Explorer, then **Downloads** on the left).
2. **Right-click** the zip, then choose **Extract All…**.
3. Windows asks where to put the files. Type a folder of your own, for example `C:\Games\Dissidia012-PC`, or click
   **Browse…** and pick one. Windows makes the folder if it is not there yet.
   - Any folder you can write to is fine: your Documents, another drive, a USB drive.
   - **Not** inside `Program Files`.
4. Click **Extract**. When it finishes, the folder opens.

The folder now holds the game's files. These are the ones you need to know:

| File | What it is |
| --- | --- |
| `D012Native.exe` | **The game.** Double-click it to play. |
| `BgmMaker.exe` | The Battle BGM Maker, for adding your own music ([part 9](#9-add-your-own-battle-music-battle-bgm-maker)). |
| `README.txt` | A short version of this guide. |

Leave the other files where they are: the game needs them. A `data` folder appears after the first start.

> **Tip: a desktop shortcut.** Right-click `D012Native.exe`, choose **Show more options** (Windows 11 only), then
> **Send to**, then **Desktop (create shortcut)**.

## 4. The first start

The first start sets the game up from your ISO. It takes a few minutes, once. Later starts go straight to the game.

**1. Double-click `D012Native.exe`.** Windows may show a blue box that says "Windows protected your PC". It says this
about programs it does not know yet. Click **More info**, then **Run anyway**.

**2. The welcome screen.** Click **Choose disc image**. You can also drag your `.iso` file from File Explorer and drop
it onto this window. The mouse, the keyboard (arrow keys and Enter) and a controller all work on these screens.

![The welcome screen: "Welcome to Dissidia 012 Native", the data folder, and the buttons Choose disc image and Quit](../images/beginners/setup-1-welcome.png)

**3. Find your ISO.** The buttons along the top go to your Home folder, Desktop, Documents and each drive. Click a
folder to open it, and click your `.iso` file to choose it. Only `.iso` files are shown. **System dialog…** opens the
usual Windows file window instead, if you prefer it.

![The Choose the disc image screen, open at G:\Games, with the file Dissidia 012 Duodecim Final Fantasy (USA).iso of 1.8 GB](../images/beginners/setup-2-choose.png)

**4. Keep a copy, or use it where it is?** The game checks the file first. A green line says it passed. Then choose:

- **Copy it into the data folder** (recommended). The game keeps its own copy, so it keeps working if
  you move or delete your ISO later. It needs 1.8 GB more space.
- **Use it where it is.** Saves the space, but your ISO must then stay where it is. If you move it, the game asks you
  to set it up again.

![The Disc image found screen: the disc passed its checks, with the choices Copy it into the data folder (Recommended) and Use it where it is](../images/beginners/setup-3-found.png)

**5. Play with a disc mod?** If you don't know what this is, choose **Continue without a mod**. You can add one later,
on the menu's [Disc mods](#disc-mods) page. If you have a mod for the game's disc, such as Emendatus, choose
**Choose a disc mod…** and its `.xdelta` file. It is set up after the game, which adds a few minutes.

![The Play with a disc mod? screen, with the choices Continue without a mod and Choose a disc mod…](../images/beginners/setup-disc-mod.png)

**6. Wait while the game is made.** The game turns your disc into a program for your PC. This takes a few minutes
(about 4 to 6 on a recent PC, longer on an older one). Nothing is downloaded and nothing leaves your PC. You can
**Cancel**: the next start goes on from where it stopped.

![The Making the game's code from your disc screen, with a progress bar at 12% and About 319 s left](../images/beginners/setup-4-making.png)

**7. All set.** Click **Play**.

![The All set screen: The game is ready. Later starts go straight to it. A Play button.](../images/beginners/setup-5-all-set.png)

**8. The game's own first questions.** The game shows a note about saving, then its **Data Config** screen. For a new
game, choose **Create New Data**, then enter a nickname and answer its questions.

> **Have a save from PPSSPP or a PSP?** Bring it in now, before **Create New Data**: see
> [part 7](#7-bring-in-a-save-from-ppsspp-or-a-psp).

## 5. Playing: keys and buttons

### With a controller

The PSP's buttons are on your controller like this (Xbox names; a PlayStation controller uses the same places):

| PSP | Controller |
| --- | --- |
| × (confirm) | A (bottom) |
| ○ (back) | B (right) |
| □ | X (left) |
| △ | Y (top) |
| L and R | LB and RB |
| START and SELECT | Menu and View |
| Analog stick | Left stick |
| D-pad | D-pad |
| Camera | Right stick (click it to recentre) |
| Battle music choice | LT and RT ([part 9](#play-your-music-in-a-battle)) |
| **The port's menu** | **Both sticks clicked in together** (L3 + R3) |

Every button can be changed: [Gamepad buttons](#controls).

### With the keyboard and mouse

| PSP | Key |
| --- | --- |
| Move | W, A, S, D |
| × (confirm) | Space |
| ○ (back) | F or the right mouse button |
| □ | E |
| △ | The left mouse button |
| L | Q |
| R | Left Shift |
| START | Enter or Tab |
| SELECT | Backspace |
| D-pad | The arrow keys (and the mouse wheel for up and down) |
| Camera | I, J, K, L, or move the mouse |
| Battle music choice | 1 and 3 |
| **The port's menu** | **Esc** |

Some battle moves need two buttons at once. These keys do each one alone:

| Move | Key | Same as |
| --- | --- | --- |
| Dodge | C | R + × |
| Dash | R | R + △ |
| EX Mode | G | R + □ |
| Summon | V | R + ○ |
| Brave assist | Z | L + ○ |
| HP assist | X | L + □ |
| Paradigm Shift (Lightning) | None: pick one | L + R |

Every key can be changed: [Keys and mouse buttons](#controls).

## 6. The port's menu

Press **Esc**, or click both sticks in together on a controller. The game pauses behind it.

![The port's menu over a battle: Resume, Settings, Controls, Cheats, the quick settings Resolution and Frame rate, and Quit game](../images/beginners/menu-pause.png)

| Item | What it does |
| --- | --- |
| **Resume** | Back to the game. Esc does the same. |
| **Settings** | All the settings, on pages: Video, Audio, Controls, Network, Cheats, Disc mods and System. |
| **Controls** | Goes straight to the Controls page. |
| **Cheats** | Goes straight to the Cheats page. |
| **Resolution** and **Frame rate** | The two settings people change most, right here. |
| **Quit game** | Closes the game. Save in the game first. |

**Moving around the menu**

| To | Keyboard | Controller | Mouse |
| --- | --- | --- | --- |
| Move | Arrow keys | D-pad or left stick | |
| Choose | Enter | A | Click it |
| Change a value | Left and right arrows | D-pad left and right | Click the arrows |
| Go back | Esc | B | |
| Next or previous page | W and Q | RB and LB | Click the page name |

**Every row is explained on the right** when you highlight it. Changes are kept at once, and the game remembers them
the next time. **Restore video defaults**, **Restore audio defaults** and **Restore control defaults**, at the end of
their pages, put a page back the way it came.

> **Esc does nothing?** The game's own message boxes take Esc first. Close the message, then press Esc again.

### Video

![The Video page: Resolution ×2 960×544 highlighted, with close-ups of what each resolution looks like on the right](../images/beginners/menu-video.png)

| Row | What it does |
| --- | --- |
| **Resolution** | How sharp the game is drawn. ×1 is the PSP's own size; each step up is sharper and needs a stronger graphics card. **Auto** follows the window's size. |
| **Display** | **Window** or **Fullscreen**. |
| **Window size** | How big the window is. You can also drag its edges. |
| **Aspect ratio** | **Original** keeps the PSP's shape, with black bars. **Stretch** stretches it to fill the screen. **Fill** shows more of the scene to fill a wide screen. |
| **Scaling filter** and **Texture filter** | **Smooth** or **Sharp** (blocky, pixel-art look). |
| **Texture pack**, **Import texture pack…** | Turn HD texture packs on or off, and add one ([README](../../README.md#hd-texture-packs)). |
| **Frame rate** | The game runs at 30 frames a second. 60, 90 or 120 add frames in between for smoother movement. |
| **Fast loading** | Makes loading screens shorter. |
| **Font**, **Weight**, **Sharp text** | How the game's text looks. |
| **Bloom** | The game's glow effect. |
| **Split-screen field of view** | How wide each player's view is in two-player split screen. |
| **Record battles**, **Open videos folder** | Records your battles. On the results screen, □ saves the fight as a video. |

### Audio

![The Audio page: Volume 100%, Mute off, the sound device, and Restore audio defaults](../images/beginners/menu-audio.png)

**Volume**, **Mute**, and the sound device in use.

### Controls

![The Controls page, with the Gamepad buttons row highlighted and a picture of the controller showing which PSP button is on each of its buttons](../images/beginners/menu-controls.png)

The most useful rows:

| Row | What it does |
| --- | --- |
| **Player 1**, **Player 2** | Which controller (or the keyboard and mouse) each player uses. |
| **Confirm button** | Which face button confirms: the bottom one or the right one. |
| **Swap shoulders and triggers** | Puts L and R on the triggers (LT and RT) instead. |
| **Button prompts** | Shows the game's button hints as Xbox, PlayStation or Nintendo buttons. **Automatic** follows the controller you use. |
| **Stick dead zone** | How far the stick must move before the game notices. Raise it if your character drifts on their own. |
| **Gamepad buttons** | Opens a page where you can put any control on any button. See below. |
| **Analog movement in battle** | Smooth movement in any direction. Off gives the PSP's eight directions. |
| **Stick camera speed**, **Mouse turn limit** | How fast the stick and the mouse turn the camera. |
| **When the game asks for a name** | Type names on the on-screen keyboard, or give the name below at once. |
| **Mouse**, **Mouse sensitivity**, **Invert mouse…** | The mouse camera. |
| **Keys and mouse buttons** | Opens a page where you can put any control on any key. See below. |
| **Restore control defaults** | Puts every control back the way it came. |

**Gamepad buttons.** Choose a row, then press the button you want for it. If another control had that button, the two
swap. Each control can have two buttons, so a back paddle can be a second ×, or a dodge. **Default buttons** at the
top puts them all back. The picture shows where everything is.

![The Gamepad buttons page: each PSP control with its button (× on A, ○ on B, and so on) and a picture of the controller](../images/beginners/menu-gamepad-buttons.png)

**Keys and mouse buttons.** The same for the keyboard and mouse: choose a row, then press a key or mouse button.

![The Keys and mouse buttons page: Move forward W, Move left A, and so on, with a picture of the keyboard and mouse showing each key's control](../images/beginners/menu-keys.png)

### Network

Play against other people online. **Play online** puts you in the game's lobbies with everyone else, with nothing to
set up. The [online guide](play-online.md) shows each step.

### Cheats

![The Cheats page: Use cheats, then rows for Gil, KP, PP and AP, and items such as All equipment ×99](../images/beginners/menu-cheats.png)

Turn on **Use cheats**, then the cheats you want: Gil, KP, PP and AP, all equipment, all summons and more. Cheats
change your save, so back it up first: **System**, **Back up saves…**.

### Disc mods

![The Disc mods page: Playing The game's own disc, Mod Not set, Choose the mod…, and Play the modded disc](../images/beginners/menu-disc-mods.png)

For mods that change the game's disc, such as Emendatus. Most players can skip this page.
[Disc mods](disc-mods.md) has the details.

### System

![The System page: Resume, Pause the game when the menu opens, Open the data folder, Set up game data again…, Quit game, Menu theme, and the Saves rows with Import save… highlighted](../images/beginners/menu-system.png)

| Row | What it does |
| --- | --- |
| **Pause the game when the menu opens** | On: the game stops while the menu is open. |
| **Open the data folder** | Opens the `data` folder in File Explorer. |
| **Set up game data again…** | Choose your ISO again, for example after you moved it. |
| **Menu theme** | The colours of the port's menu. |
| **Import save…**, **Export save…** | Bring a save in, or copy yours out ([part 7](#7-bring-in-a-save-from-ppsspp-or-a-psp)). |
| **Back up saves…** | Copies all your saves to a backups folder. |
| **Open the saves folder** | Opens the folder your saves are in. |
| **Check for updates** | Asks whether a newer version is out. |
| **Show on Discord** | Shows what you are playing on your Discord profile while Discord is open. |

The **About** box at the bottom right shows your data folder and saves folder.

## 7. Bring in a save from PPSSPP or a PSP

The port reads the same saves as a PSP and PPSSPP, so you can carry on where you left off. Nothing is deleted: if a
save is replaced, the old one is kept in a backup folder.

**First, find the save folder.**

- **PPSSPP** keeps saves in a folder named `PSP\SAVEDATA`. It is usually `Documents\PPSSPP\PSP\SAVEDATA`. If you use
  PPSSPP from a folder of its own, it is `memstick\PSP\SAVEDATA` inside that folder. In PPSSPP, **File**, **Open
  Memory Stick** shows where it is.
- **A PSP:** connect it to your PC with a USB cable, then choose **Settings**, **USB Connection** on the PSP. Its memory
  stick shows up as a drive in File Explorer, with the folder `PSP\SAVEDATA` on it.

The game's saves are the folders whose names start with `ULUS10566` (USA) or `ULES01505` (Europe).

**Then bring it in:**

1. Start the game and press **Esc** to open the port's menu.
2. Choose **Settings**, go to the **System** page (press **W** until it is highlighted), and choose **Import save…**.
3. Find the `SAVEDATA` folder with the buttons along the top (Home, Documents, the drives) and by opening folders.
   Then choose **Import from this folder**.

   ![The import folder screen, open at G:\Games\PPSSPP\memstick\PSP\SAVEDATA, with Import from this folder highlighted and the folder ULUS10566GameData00 below](../images/beginners/save-1-folder.png)

4. The game lists the saves it found. **Save to import** is the one you are bringing in; **Current save** is the one
   you have now, if any. Choose **Import this save** (or **Replace and import**).

   ![The Import saves screen: Save slot 1, Save to import Saved 2026-12-13, 283 KB, Current save None, and the buttons Import this save, Choose another folder and Cancel](../images/beginners/save-2-import.png)

5. Choose **Restart now**. The game reads saves when it starts, so it restarts at the title screen with your save.

   ![The import result: Save slot 1 Imported, a note that the game reads its saves at the title screen, and the buttons Restart now and Later](../images/beginners/save-3-restart.png)

**To take your save the other way** (to a PSP, PPSSPP or another PC), use **Export save…** on the same page and
choose a folder.

You can also copy save folders by hand while the game is closed: they go in `data\ms0\PSP\SAVEDATA` in the game's
folder.

## 8. Add DLC

The game's own DLC (music packs and costumes) works once you add it. This project does not give or link to any DLC.

1. Close the game.
2. In the game's folder, open `data`, then `ms0`, then `PSP`.
3. If there is no folder named `GAME`, make one: right-click an empty space, **New**, **Folder**, and name it `GAME`.
4. Open `GAME` and make a folder named after your disc: **`ULUS10566`** for the USA disc, or **`ULES01505`** for the
   European disc. The name must be exact, or the game does not see the DLC.
5. Copy the DLC's files straight into that folder: the `.edat` files (with names like `8c0b30f1.edat`) and
   `PARAM.PBP`. Not into another folder inside it.
6. Start the game.

The folder should look like this:

```text
Dissidia012-PC\
└── data\
    └── ms0\
        └── PSP\
            └── GAME\
                └── ULUS10566\
                    ├── PARAM.PBP
                    ├── 8c0b30f1.edat
                    └── (the other .edat files)
```

**To see it in the game:**

- **Costumes:** at character select, press □ (E on the keyboard) to step through a character's looks. The DLC ones are
  named "DLC 1", "DLC 2" and so on.
- **Music:** DLC tracks join the battle music list under their own game ([below](#play-your-music-in-a-battle)).

Fan-made packs made with DissDlcToolkit go in a different place: a folder of their own inside `data\dlc` (make the
`dlc` folder if it is not there). More in the [README](../../README.md#fan-made-dlc-packs).

## 9. Add your own battle music (Battle BGM Maker)

The Battle BGM Maker adds your own songs to the game's battle music list. It never replaces the game's music: your
songs are added after the game's own. What it makes is called a **mod**: a folder in `data\mods` that the game reads
when it starts.

**Before you start:** close the game, and have your music files ready: MP3, Ogg, Opus, FLAC or WAV (BRSTM, BCSTM and
BFSTM work too).

**Double-click `BgmMaker.exe`** in the game's folder. Its four steps are tabs along the top. **Next** and **Back** at
the bottom walk through them, and a tick on a tab means that step is done. **Ctrl+Z** undoes a change.

### Step 1: Mod

Click **+ New mod** and fill in:

- **Id**: a short name for the mod, in lower-case letters, digits and `-` (for example `my-music`).
- **Name**: the name the game shows in its mod list.
- **Version** (leave `1.0.0`), and if you like an **Author** and a **Description**.

![Step 1 of the Battle BGM Maker: the New mod form with the fields Id, Folder, Name, Version, Author and Description](../images/beginners/bgm-1-mod.png)

### Step 2: Music

1. Click **+ Series** and give it a name, for example `MY FAVOURITES`. A series is a group of songs. The game's music
   choice shows it next to the game's own (FINAL FANTASY VII, and so on).
2. Drag your music files from File Explorer onto the series, or click **Add files…**. The files are copied into the
   mod, so your originals are not touched.
3. Each song's title comes from the file. Click a song to change its title. Drag songs to put them in another order.

![Step 2: the series MY FAVOURITES with two songs, First Song and Second Song, and the series' Name, Key, Short name and Order](../images/beginners/bgm-2-music.png)

### Step 3: Loops

A battle can last longer than a song, so each song needs to know what to do at its end. Pick one for each song:

- **Whole file**: the song starts again from the beginning. The easy choice.
- **Custom loop**: the song plays its intro once, then repeats a part of it. This is how the game's own music works.
- **None**: the song plays once, then stops.
- **Auto**: uses the loop stored in the file, if it has one.

For a **Custom loop**, the green **S** flag is where the repeat starts and the red **E** flag is where it ends.

- **Suggest loops** finds good places by itself. Try its suggestions and keep the one that sounds right.
- **Audition seam** plays the few seconds around the jump from the end back to the start. If you hear a bump, move a
  flag a little and listen again.
- **Space** plays from where you clicked. **S** and **E** put the flags where the music is playing. You can also drag
  the flags.

![Step 3: First Song's waveform with the loop start S at 0:06.857 and the loop end E at 0:20.571, the Play, Audition seam and Suggest loops buttons](../images/beginners/bgm-3-loops.png)

### Step 4: Check and save

The Battle BGM Maker checks the mod. When it says **"The game would load this mod as it is"**, click **Save** (or
press **Ctrl+S**). If something is wrong, it says what and takes you to the step to fix it.

**Try in game** starts the game with its music choice already on the song you pick: start a battle to hear it.

![Step 4: Check says The game would load this mod as it is, then Save, Try in game, and Make a PSP / PPSSPP ISO (optional)](../images/beginners/bgm-4-check.png)

### Play your music in a battle

Before each battle, the loading screen has a **BATTLE BGM** box:

1. Press **LT** or **RT** on a controller (**1** or **3** on the keyboard). The D-pad now moves the music choice.
2. **Left** and **right** change the series: your mod's series come after the game's own.
3. **Up** and **down** change the song.
4. Press **LT** or **RT** again to go back to the screen's own menu.

![The BATTLE BGM box on the loading screen, showing a mod's series 3/5 with its tracks on a wheel](../images/bgm-playlist-mod-series.png)

More about mods: [the mod folder](mod-folder.md) and its
[Battle BGM Maker section](mod-folder.md#8-making-a-mod-with-the-battle-bgm-maker).

## 10. Update, move or remove the game

**To update.** When a new version is out, the title screen says so. Then:

1. Download the new `-Windows-x64-Portable.zip` ([part 2](#2-download-the-zip)).
2. Right-click it, **Extract All…**, and choose **the same folder** as before.
3. When Windows asks, choose **Replace the files in the destination**.
4. Start `D012Native.exe`. If the new version needs it, it makes the game again first (a few minutes).

Your saves, settings and mods stay: the zip has no `data` folder, so it never touches yours.

**To move the game.** Move the whole folder. Everything goes with it. If you chose **Use it where it is** for your ISO,
the ISO must stay where it was, or the game asks you to choose it again.

**To remove the game.** Delete the folder. This deletes your saves too, so copy them out first if you want to keep
them (**Export save…** or **Back up saves…**).

## 11. If something goes wrong

| Problem | What to do |
| --- | --- |
| "Windows protected your PC" | Click **More info**, then **Run anyway**. |
| The setup says the file can't be used | The file is not the USA or European release, or it is damaged. The Japanese and Asian releases do not work. |
| "Not enough free space" | Free some space on that drive, or choose **Use it where it is** for your ISO. |
| The game says it can't start its graphics | Install the newest driver for your graphics card from AMD, NVIDIA or Intel, even if you think you have it. |
| The controller does nothing | Open the port's menu with the keyboard (Esc), then **Settings**, **Controls**, **Player 1**, and pick your controller. |
| The game crashes or freezes | [Open an issue](https://github.com/VCKing101/Dissidia012-pc/issues/new/choose) and attach the log: `data\logs\D012Native.log` in the game's folder. If you started the game again after the crash, attach `D012Native-previous.log` instead. |

**Help:** ask on the [Discord server](https://discord.gg/9GrbdQwPbS). People there help with setting up and find
others to play online.
