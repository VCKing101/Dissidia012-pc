# Recomp Project under the title screen's logo

> 10 December 2026. `port/host/d012_title_name.cpp`. Windows, clang build, USA disc. It said "Renovatio" until
> 21 December 2026.

The title screen shows **Recomp Project** under the game's logo, centred below "012". It is text
only, drawn by the port over the game's picture; the logo and the rest of the title are the game's, unchanged.

## The letters

- **Face:** Cinzel SemiBold (Natanael Gama, SIL Open Font License 1.1), the menu's heading face, already compiled
  into the program (`port/CMakeLists.txt`, `kHeadingFont`). Its lowercase letters are small capitals, so each
  word is a capital with small capitals after it.
- **Size and place**, on the PSP's 480x272 screen: the R 12.5 pixels high, the baseline at 225.75, centred on
  x = 240. That is under the logo's "012", above the copyright line and left of the title's menu.
- **Spacing:** an even gap of 0.30 em between the letters' ink, closed up for the open pairs (PR −0.04 em, RO
  −0.04, CT −0.03), and 0.75 em between the words. The letters are placed one by one, so the face's own
  kerning does not apply.
- **Finish:** a vertical shade from dark bronze at the top of the capitals to champagne at their foot (stops
  `#342C22` at 0, `#625846` at 0.45, `#AAA088` at 0.80, `#D6CEB8` at 1), a sepia rim `#1C150D` 0.35 PSP pixels
  wide, a pale edge `#EEE6CD` outside it to 0.625 pixels, a soft shadow (0.5, 0.75) pixels down and to the right,
  and a faint white glow up to 2.5 pixels out that keeps the letters apart from the Cosmos art behind them. No
  ornaments or pictures: only the letters.

It is drawn with Dear ImGui on the foreground draw list (`ui::add_game_overlay`), at the window's own resolution,
so it is as sharp at Resolution ×4 or on a 4K screen as at ×1. Each effect is the letters drawn again: rings of
copies for the glow, shadow, edge and rim, and the fill in three bands clipped between the shade's stops, each
band's vertices coloured by their height. ImGui starts text on a whole pixel, so every copy is drawn there and its
vertices moved the rest of the way. When the picture is stretched (Aspect ratio Fill), the name is widened with it.

## When it shows

The title's handler asks for player 1's pad once a frame from `menu:0x089DF330` while its menu (New Game, Load
Game, Extras) takes input, and not while the title fades in or out ([title-quit.md](title-quit.md)). The override
of main `0x08872088` that the title quit uses notes the time of each of those calls
(`title_quit::menu_last_seen()`, `d012_title_quit.hpp`); it is installed when either feature is on.

- The name fades in over 0.4 s once the menu takes input, and out over 0.4 s when those calls stop for 150 ms (a
  row chosen, the title fading out, the attract movie). After New Game the game flashes the row for about half a
  second before its own fade, and the name goes in the same few frames as the logo.
- The port's menu (Esc) with the game paused runs in a loop of its own (`ui::run_menu()`) that draws none of the
  port's pictures over the game, so the name is not under it, like the BGM selector and Save Video. On the first
  frame after it, or after any gap of 150 ms between frames, the name stays as it was, so it does not dip while the
  title's menu catches up. Under the menu over the running game (Pause the game off) it stays as it was too.
- The Load list covers the title: the name is gone at once and fades in again with the menu.
- The port's questions over the title ("Close the game?", the update notice) are drawn instead of the pictures over
  the game, so the native dialogs draw the name first, under their dimming and band
  (`title_name::draw_under_dialog()`, `d012_dialogs.cpp`). With PortableKit's own look for dialogs
  (`D012_NO_NATIVE_DIALOGS=1`) the name is not drawn while a question is up.

| Variable | Effect |
| --- | --- |
| `D012_NO_TITLE_NAME=1` | No name under the logo: the title as the game draws it |

## Verified (10 December 2026, Windows, clang build, USA disc, Resolution ×4)

Through input scripts, with window captures (a test data folder, no saves):

- 21 December 2026, "Recomp Project": the title only, looked at. The rest below was run with "Renovatio".
- The title: the name under "012", clear of the menu's hand and the copyright line. It appears once the menu has
  slid in.
- Circle: "Close the game?" over the title with the name under its dimming; No: the title and the name as before.
- Esc and Esc again: the paused menu without the name, then the title with the name at once.
- Load Game with no saves: the name gone before the Load page and its "There is no saved data." notice.
- New Game: the name through the row's flash, gone with the logo's fade.
- `D012_NO_TITLE_NAME=1`: the game's title, and circle still asks. `D012_NO_TITLE_QUIT=1`: the name, and circle does
  nothing.

Not verified: Linux, the Steam Deck and Android; the European disc; Aspect ratio Fill and ultrawide windows; the
update notice over the title; a community HD pack that redraws the logo; the attract movie.
