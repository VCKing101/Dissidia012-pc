#pragma once

// Training mode (docs/port/training-mode.md): the Battle Mode row "Training"
// (d012_versus_menu.cpp), a Quick Battle (1-on-1) with this flag, against an
// opponent built from player 1's save, with no rewards, records or replays
// (d012_versus.cpp, d012_replay.cpp), in a battle that never ends (here).

#include "psprecomp/runtime.hpp"

struct Guest;

namespace portablekit {
class HleRegistrar;
}

namespace d012::training {

// The row and the mode: settings.ini's game.training (on when it is not
// there; 0, off or false turns it off). D012_TRAINING overrides it for a run.
[[nodiscard]] bool enabled();
// A Training battle is being set up or played: chosen from the row, until the
// start menu comes back.
[[nodiscard]] bool active();
void set_chosen(bool chosen);
// A Training battle whose opponent is played on a second controller: the
// port keeps a second gamepad for player 2 then (d012_versus.cpp).
[[nodiscard]] bool wants_second_pad();

// The winner decision (battle 0x08B09D88) of a knockout, not a forfeit: in a
// Training battle the fight starts again instead, from its snapshot; true
// then, and the decision is left out.
bool knockout();

// Battle Setup (step 18): the battle set-up screen's state (menu overlay,
// its rows table at +0x71C), its lists kept for the pause's Battle Setup tab
// (d012_versus_menu.cpp, as the screen sets its cursor).
void note_setup(Guest *g, std::uint32_t setup);
// The look the opponent's fighter is to have as Apply and Reload builds it
// again (d012_versus.cpp, after the CPU's side is built), -1 for its own.
[[nodiscard]] int opponent_look();

void install(portablekit::HleRegistrar &hle);
// Between two dispatches: where the reset test saves and loads its snapshot.
void after_dispatch(psprecomp::Runtime &rt);

} // namespace d012::training
