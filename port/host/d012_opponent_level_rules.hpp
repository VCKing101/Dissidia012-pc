#pragma once

// The Opponent Level cheat's choices and the level each gives
// (d012_cheats.cpp, d012_opponent_level.cpp): no game here, so d012_tests
// checks them. MIT licence; see port/README.md.

#include <cstddef>
#include <cstdint>
#include <iterator>

namespace d012::opponent_level {

// A choice of the row: your level and an amount, or a level of its own.
struct Choice {
    const char *label;
    int amount;  // added to your level when `level` is 0
    int level;   // the opponent's level, 1 to 100; 0 for your level and `amount`
};

inline constexpr Choice kChoices[] = {
    {"Yours -10", -10, 0}, {"Yours -5", -5, 0}, {"Same as yours", 0, 0}, {"Yours +5", 5, 0},
    {"Yours +10", 10, 0},  {"Yours +20", 20, 0}, {"1", 0, 1},            {"10", 0, 10},
    {"25", 0, 25},         {"50", 0, 50},        {"75", 0, 75},          {"100", 0, 100},
};

// The game's levels (main 0x088CB408 keeps a character's at 100 at most).
inline constexpr int kLowest = 1;
inline constexpr int kHighest = 100;

// The opponent's level for the row's setting (0 Off, n the n-th choice) and
// your level as the game has it (main 0x088CBAD0), or 0 to leave the game's
// own: the row is off, or the choice needs your level and it is not one.
[[nodiscard]] constexpr std::uint32_t level_for(std::size_t setting, std::uint32_t your_level) {
    if (setting == 0u || setting > std::size(kChoices)) return 0u;
    const Choice &choice = kChoices[setting - 1u];
    if (choice.level != 0) return static_cast<std::uint32_t>(choice.level);
    if (your_level < static_cast<std::uint32_t>(kLowest) || your_level > static_cast<std::uint32_t>(kHighest)) return 0u;
    const int level = static_cast<int>(your_level) + choice.amount;
    return static_cast<std::uint32_t>(level < kLowest ? kLowest : level > kHighest ? kHighest : level);
}

} // namespace d012::opponent_level
