#pragma once

// The cheats the port offers on its menu's Cheats page (GameProfile::cheats).

#include "profile.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace d012 {

[[nodiscard]] std::span<const portablekit::BuiltinCheat> builtin_cheats();

// The AP row's amount, or 0 when it is off (or Use cheats is). Read by the
// battle's rewards (d012_ap_cheat.cpp).
[[nodiscard]] std::uint32_t ap_after_battle();

// Whether the Jecht timing row is on (and Use cheats, and the game is not
// online). Read by d012_jecht_timing.cpp.
[[nodiscard]] bool jecht_timing_on();

// Whether the 10 Skills row is on (and Use cheats). Read by the Skill pages
// (d012_skill_pages.cpp).
[[nodiscard]] bool skill_pages_on();

// The Opponent Level row's setting: 0 Off, n its n-th choice
// (d012_opponent_level_rules.hpp); 0 too while Use cheats is off or the game
// is online. Read as the game builds the opponent (d012_opponent_level.cpp).
[[nodiscard]] std::size_t opponent_level_setting();

} // namespace d012
