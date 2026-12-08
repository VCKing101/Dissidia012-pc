# Battle videos

> 4 December 2026. Windows: port branch `battle-video` (on main `a1d93654`) with PortableKit patch 0143; the menu
> row and Save Video the same day. Checked on Windows 11 (RX 9070 XT), clang build, USA disc, test data.

Every battle can be recorded as it is played and kept as an MP4 at its end, the way a console's or a graphics
driver's "save what just happened" does. Square on the results keeps it: the game's own Save Replay, which then saves
the replay and the video together, or where the game offers no Save Replay, the port's own Save Video. A battle not
kept leaves nothing behind.

This is the owner's choice over converting saved replays afterwards. The game's own Convert to AVI hangs in the port
([replay-input-track.md](replay-input-track.md)), and it writes the PSP's dated AVI anyway. Converting a saved replay
to MP4 can reuse the same recorder later (step 8 below).

## Using it

- **Video > Record battles**: Off (the default), 720p, 1080p or As drawn (the internal resolution). Kept in
  `settings.ini` as `game.record_battles` (`off`, `720`, `1080`, `drawn`). A change applies from the next fight.
  Where no H.264 encoder opens (Linux, the Deck and Android for now) the row is locked, "Not available on this system
  yet". `D012_RECORD_BATTLES` (below) decides instead, and locks the row.
- **Video > Open videos folder** opens the data folder's `videos\`.
- **Training** battles are not recorded: they never end.
- **At the battle's end**, with the results on screen:
  - Where the game offers Save Replay (Options > Save Battle Replays On), square saves the replay as always, and the
    video with it. "Video Saved" then shows above the game's own "Replay Saved".
  - Where it does not, the port draws **Save Video** in the same plate at the same place, bottom left, with the
    square button's symbol as Controls > Button prompts draws it. Square keeps the video and the plate says "Video
    Saved" for 2.5 s. That is: Save Battle Replays Off; a local versus battle, where the port withholds the
    replay; and a replay that filled up, where the game shows its item unavailable and Save Video sits above it.
  - The plates are the port's own, drawn over the game: they are not in the video.
- The videos are named after the fighters, the player's first, and the time, for example
  `Lightning vs Vaan 2026-12-04 23-34-48.mp4`. The recording in progress is `videos\.recording.mp4`.

## What a video holds

- **From the fight's first frame to the win quote.** The recording starts when the battle reaches phase 2 (FIELD
  `+0x48`, the phases the game's replay recorder runs in), which opens on the fighters' entrance quotes. It is not
  started by the replay's state 0, which is set while the VS and Opponent Info pages are up (phases 0 and 1); a player
  can stay on those for minutes. It stops at whichever comes first:
  - the replay's save screen opening (a save request named `Replay*`; the game's own autosave of its game data does
    not count);
  - phase 6 on, which follows a choice in the end menu (Rematch, Return to Battle Setup); the results and the end
    menu are still phase 4;
  - 15 s after the final blow (the replay's state 3), which covers the final blow, "VICTORY!" and the win quote;
  - the battle being left.
- **The game's own frame at each flip**, 30 a second, as drawn at the internal resolution and scaled on the GPU.
  Frame interpolation's in-between frames are not recorded, and neither are the port's menu, notices and touch
  controls. The game's text is in it, being part of the game's frame.
- **The mixed sound** at the game's own levels, whatever the volume or mute settings.
- **H.264 and AAC in MP4.** H.264 is BT.709 limited range, at about 6.5 bits a pixel a second: 5.9 Mbit/s at 720p,
  about 45 MB a minute. AAC is 192 kbit/s, 44.1 kHz stereo.

## How it works

### PortableKit (patch 0143)

Nothing here knows the game. A port says when to start, stop, keep and throw away.

- `host/movie/video_recorder.{hpp,cpp}`, `movie::VideoRecorder`:
  - `start(folder, size)`, `stop()`, `finish(path)`, `discard()`. Encoding runs on a thread of its own.
  - Pictures wait in a queue of at most 128 MB. Past that, a picture is dropped and counted; the game is never held.
  - Encoders are tried in order: `h264_nvenc`, `h264_amf`, `h264_qsv`, `h264_mf`, `h264_vaapi`, then `libopenh264`.
    One that fails to open is not tried again in that run. Each picture is converted to NV12 or planar 4:2:0 on the
    encoder's thread.
  - A picture's time is the recording's clock when it was taken, at the game's frame rate (60 / `frame_vblanks`). The
    clock stops while the game is paused. The sound's time is its sample count, so the two stay together.
  - The file is written as the battle runs and only renamed when kept.
- `host/gpu/vulkan_renderer.cpp`:
  - At each flip, `present()` records a blit of the flipped target into an image of the recording's size (linear
    filter). It also records a copy into the frame slot's host-cached buffer.
  - `begin_frame()` hands that buffer to the recorder after the slot's fence, which it waits for anyway. Nothing
    waits for the GPU on the recorder's account.
  - The image and buffers are created at the first picture and again when the size changes.
- `host/audio/audio_sink.cpp`: `retire()` hands the recorder the mix as the device takes it, where `AUDIO_DUMP` takes
  it. `set_paused()` (the in-game menu) stops the recording's clock.

### The port

- `port/host/d012_battle_video.{hpp,cpp}`: `poll()` runs from the pad's dead-zone hook (`d012_replay.cpp`, every
  frame, the menus too). It first checks that the battle overlay is loaded (as `d012_discord.cpp` does), then reads
  FIELD's mode and phase and the replay's state. A replay playing (mode 9) is not recorded, and neither is a
  Training battle (`training::active()`). The fighters' names come
  from each side's set-up (`0x09AFB8A0 + side * 0x1060 + 0x1058`, as the Discord status reads them; FIELD `+0x54` is
  the player's side) when the fight starts.
- **The results:** the ending, battle `0x08B07324`, runs once as they come up. Nothing calls it directly: it sits in
  a state table at battle `0x08B0D020`, so an override of it is reached. It sets the Save Replay item's state with
  Save Battle Replays On (battle `0x08B05040`: 0 offered, 1 shown unavailable; `d012_replay.cpp`'s override of that
  call tells `game_offer()`), then works out and lists the rewards. After the original, the port offers Save Video
  unless the item was offered. The results are up in phase 4; the prompt goes when the phase changes, when any save
  starts (the game's own autosave follows the results) or when the battle is left.
- **Square:** player 1's buttons from the frame's input record (`d012_input.hpp`, the game's pad read), in `poll()`,
  which runs before the results act on them. A press in the first 0.3 s of the prompt does not count. The game takes
  the same press too: on the results it moves the text on, as circle does.
- **Keeping it:** Save Video, or `before_save` when the replay being saved is the battle just recorded. That is the
  same test that decides `PCREPLAY.BIN`: the recording's sticks give the replay's own bits. So saving an older
  replay later (Collection > Creation, Edit, then Save) never takes the video.
- **The save screen:** the `sceUtilitySavedataInitStart` wrapper (the one that explains a refused replay) stops the
  recording for a save named `Replay*`.
- **Throwing it away:** a recording not kept is discarded when the next fight starts, when the battle is left, or
  when the game closes.
- **The plates:** a game overlay (`portablekit::ui::add_game_overlay`), drawn like the game's own item, measured
  from it at 2x: a plate 19 PSP pixels high from the left edge at y 249, the rims `(84, 113, 180)`, the body
  `(33, 56, 91)` with a lighter left end, fading out from x 120; the text in the game's font, bold, with its shadow.
  The square's symbol is the game's own picture, through `d012_dialogs.cpp`'s `draw_symbol()`, which follows
  Controls > Button prompts.

## Measured

The encoder alone, earlier on the same PC (a test pattern, no game; `ffmpeg -benchmark`):

| Encoder | 1080p60 | CPU |
| --- | --- | --- |
| `h264_amf` (AMD) | 9× real time; 4K60 3.2× | under a tenth of a core |
| `h264_mf` (Windows) | 8× | about 60% of a core (it ran in software) |
| `libopenh264` | 4.5×; 720p60 10× | about a quarter of a core |

In game, at 720p (1270×720 from scale 4, 1920×1088), with frame interpolation at 60. Quick Battle, Lightning against
Vaan on Old Chaos Shrine; the seconds whose frames drew more than 1,500 draws:

| | Render thread | GPU | Game frame rate (lowest) | Shown (lowest) |
| --- | --- | --- | --- | --- |
| Recording | 3.80 ms | 1.50 ms | 30.0 (30.0) | 59.9 (53.1) |
| Not recording | 3.45 ms | 1.50 ms | 30.0 (29.9) | 59.9 (56.2) |

- Four battles recorded with no picture dropped. Three were kept, and one was discarded when the rematch started.
  Video and sound ended within 70 ms of each other in each kept file (95.37 / 95.43 s, 33.70 / 33.76 s,
  46.70 / 46.77 s).
- On the AMD card `h264_nvenc` fails to open ("Operation not permitted") and `h264_amf` opens.
- The recording's worst single frame was 124 ms, against 81 ms without. It is probably the recording's start: the
  buffers are created after a `device_wait_idle`, and the encoder opens on its own thread. That was not measured.
- Pictures look right (orientation, colours, text), and the sound averages −18 dB with the game muted. All three
  were looked at in contact sheets of the files.

The menu row and Save Video (the same build, Quick Battle, Lightning against Vaan):

- The row shows on the Video page under "Battle videos", changes between its four values and writes
  `game.record_battles`; with `D012_RECORD_BATTLES=720` it is locked and says so.
- Save Battle Replays Off: Save Video showed bottom left with the win quote, in the game's plate. Square kept
  `Lightning vs Vaan 2026-12-04 23-34-48.mp4` (22.5 s: the fight to the win quote, without the plate) and showed
  "Video Saved"; the game moved its results text on and autosaved as usual.
- Save Battle Replays On: no Save Video; square on the game's Save Replay saved `ULUS10566Replay08` and kept
  `Lightning vs Vaan 2026-12-04 23-42-34.mp4`, and "Video Saved" showed above the game's "Replay Saved" for 2.5 s.
- `d012_tests` pass.

Online (6 December; two copies of the branch's build on this PC through `dissidia012-server --loopback`,
`D012_NET_SIM=40,10,1`, Communications Mode's Online Lobby, 1-on-1, Lightning against Vaan, Save Battle Replays On
in both saves):

- Each copy recorded its own side and named it with its own fighter first: `Lightning vs Vaan` on one,
  `Vaan vs Lightning` on the other, the same time on both.
- **Lockstep** (2 frames of input delay): square on each copy's Save Replay saved `ULUS10566Replay14` and kept a
  video on each (184.4 s and 184.0 s; sound within 0.1 s). One ends on VICTORY and the win quote, the other on
  DEFEATED.
- **Rollback** (`D012_NET_ROLLBACK=7`): the same, `ULUS10566Replay15` and two videos of 111.8 s and 111.5 s. The
  copies went back 40 and 56 times (up to 4 frames at once) and stayed in step; no picture was dropped and the
  videos look as the fight did.
- **The results move on by themselves online**, a few seconds after they come up, to keep both players together.
  In the first battle square came too late on both copies: they were already past the end menu, and the
  recordings were thrown away as for any battle left unkept.
- Both copies closed normally after the battles, with no crash.

## Plan

In order:

1. ~~**A menu row**~~: Video > Record battles and Open videos folder (above).
2. ~~**Square when the game does not offer it**~~: Save Video (above).
3. **60 frames a second**, from what is shown with frame interpolation on, as an option. It doubles the encoder's
   work.
4. **Scaling quality.** One linear blit from a high internal resolution skips pixels, for example scale 8 to 720p.
   Halving in steps would fix that. So would a compute shader that scales and converts to NV12 at once, which also
   halves the bytes read back.
5. **The copy on the game thread.** `begin_frame()` copies each picture, 3.6 MB at 720p, out of the mapped buffer.
   Handing the buffer to the recorder would avoid that copy, and so would step 4.
6. **Linux and the Deck.** PortableKit's Linux FFmpeg is built from source with decoders only
   (`--disable-everything`). It needs the `mp4` muxer, the `aac` encoder and an H.264 encoder:
   - `h264_vaapi`: AMD's hardware encoder. FFmpeg then links `libva`, so check that the AppImage still starts where
     `libva.so.2` is missing.
   - `h264_vulkan`: whether RADV on the Deck encodes is not known.
   - `libopenh264`: software, 720p on the Deck.

   Try them on the Deck.
7. **Android.** Our FFmpeg there is decoders only. The phone's own encoder through the NDK (`AMediaCodec`,
   `AMediaMuxer`) needs no FFmpeg. Save into Movies.
8. **Saved replays to MP4.** The same recorder could run while a saved replay plays (FIELD mode 9), in place of
   Convert to AVI.
9. **Where videos go:** the data folder (as now) or the system's Videos folder.

## Switches

| Variable | Effect |
| --- | --- |
| `D012_RECORD_BATTLES=360\|720\|1080\|drawn` | Records battles at that size (any other value: 720); `0`, none; whatever the menu says |
| `D012_TRACE_BATTLE_VIDEO=1` | Logs each square press `poll()` sees, and whether Save Video was up |
| `D012_RECORD_TAIL_MS=<ms>` | How long after the final blow the recording may go on (default 15000) |
| `D012_VIDEO_ENCODER=<FFmpeg encoder>` | Only that encoder, for example `libopenh264` or `h264_mf` |

## Not checked

- Save Video over a replay that filled up (the game's item shown unavailable), and in a local versus battle: the
  same code as Save Battle Replays Off, but neither was run. Save Video online (Save Battle Replays Off there).
- Online through the public server, Group Battle, and a Windows copy against a Linux or Deck copy.
- Open videos folder was not pressed in the tests (it would open a window on the desktop); it is the function the
  save rows' folder buttons use.
- Battles other than Quick Battle 1-on-1: online (rollback runs frames again; the recording takes what was shown),
  Group Battle, Party battles, Story Mode, Arcade.
- The recording stopping at the save screen. In the test, square came after the 15 s limit had already stopped it.
- The NVIDIA and Intel encoders. Media Foundation and OpenH264 in the game.
- The pause menu during a recorded battle, and the internal resolution changed during one (pictures of another size
  are skipped and counted).
- A replay save that fails, for example a full memory stick: the video is kept anyway, because `before_save` runs
  before the write.
- With `D012_REPLAY_TRACK=0` the game's Save Replay keeps no video, since `before_save` and the save wrapper do
  nothing then. Save Video does not depend on it (not run that way).
- Linux, the Deck, Android, the EU disc.
