#pragma once

// The Opponent Level cheat (d012_opponent_level.cpp). MIT licence; see
// port/README.md.

#include "../decomp/guest.h"

#include <cstdint>

namespace d012 {

// The level the cheat gives the CPU opponent being built now, or 0 to leave
// the game's own: the row is off (or Use cheats is, or the game is online),
// or your side has no character yet. `what` names the builder in the log.
[[nodiscard]] std::uint32_t cheat_opponent_level(Guest *g, const char *what, std::int32_t games_level);

} // namespace d012
