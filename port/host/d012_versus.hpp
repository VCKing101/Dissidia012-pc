#pragma once

// Local versus: player 2 on a second controller (docs/port/local-versus.md,
// section 1), reached from the Battle Mode row "Quick Battle (Player vs
// Player)" (d012_versus_menu.cpp). MIT licence; see port/README.md.

#include <cstdint>

namespace portablekit {
class HleRegistrar;
}
namespace psprecomp {
class GuestMemory;
}

namespace d012::versus {

// D012_LOCAL_VERSUS: 0 leaves the game as it was (no row, no overrides);
// unset or anything else builds the mode in. 1 also makes every Quick Battle
// (1-on-1) a versus one, without the row (scripted tests). Without the
// variable, settings.ini's game.local_versus=0 leaves the game as it was too.
[[nodiscard]] bool enabled();
[[nodiscard]] bool forced();
// A versus battle is being set up or played: chosen from the row (until the
// start menu comes back), or forced.
[[nodiscard]] bool active();
void set_chosen(bool chosen);
// The versus battle is Player vs Player (Party): Quick Battle (Party) with
// player 2 in the CPU party's place (docs/port/local-versus.md 0.2). As of
// the game's last pad read.
[[nodiscard]] bool party();
// In Player vs Player (Party), the character room is on the party's battle
// setup (room states 28 and 29), as of the game's last pad read.
[[nodiscard]] bool party_setup();
// The start menu is up: player 2's gamepad is looked for, so that the row
// knows whether there is one.
void note_start_menu();
[[nodiscard]] bool second_pad_connected();
// The notice "Connect a second controller", for a few seconds.
void ask_for_second_pad();

// Player 2's right stick as of the game's last pad read (centre 0x80), for
// the right-stick camera of the opponent's fighter (d012_camera.cpp). The
// camera calls note_camera_live() whenever player 2's camera takes input, so
// that R3 presses SELECT, the game's recentre, only then.
struct RightStick {
    std::uint8_t x = 0x80u;
    std::uint8_t y = 0x80u;
};
[[nodiscard]] RightStick player2_right_stick();
void note_camera_live();

// Whether the battle frame the split task last saw was drawn split
// (d012_split_view.cpp): the 1P / 2P tags show only then, not on the
// pre-battle VS screen or a full-screen moment.
void note_split_frame(bool split);
// A versus battle drawn split within the last few pad reads.
[[nodiscard]] bool split_recently();

// The EX Burst banners (d012_split_view.cpp, issue 33), each with a 1P or 2P
// tag at its left end (issue 37): where each player's banner text is, in the
// PSP's pixels, and how strong (0 when that player has no banner up), as the
// split task last saw them.
struct BurstBanner {
    float x = 0.0f;
    float y = 0.0f;
    float alpha = 0.0f;
};
void note_burst_banners(const BurstBanner &player1, const BurstBanner &player2);

// The split halves' field of view, in percent of the game's own: the menu's
// Video page, kept as settings.ini's game.versus_fov (100 when it is not
// there). D012_VERSUS_FOV overrides it for a run.
constexpr int kSplitFovMin = 80;
constexpr int kSplitFovMax = 150;
[[nodiscard]] int split_fov_percent();

// The pad-read wrapper: controller 2 into raw pad 1, and into the game's own
// pad while the opponent is picked. The opponent's AI-mode override goes in
// from this file's static initialiser.
void install(portablekit::HleRegistrar &hle);
// The character room's state while it is up (docs/port/local-versus.md 7.16:
// 4 to 7 player 1's pick, 8 to 11 the opponent's, 12 to 15 the battle
// setup), or -1: for Training's way out (d012_training.cpp).
[[nodiscard]] int room_state(psprecomp::GuestMemory &memory);

} // namespace d012::versus
