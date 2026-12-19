// The Opponent Level cheat (the Cheats page's Opponent level row,
// d012_cheats.cpp): the CPU opponent fights at the level chosen, your level
// and an amount or a level of its own. MIT licence; see port/README.md.
//
// The game builds both sides of a battle before it starts (main 0x0891CFC4,
// from the battle request; main 0x08887730 from the field set-up), your side
// first, each into its set-up (main 0x09AFB8A0 + side * 0x1060, which starts
// with the side's 0x778-byte character record). The opponent's level is an
// argument of the builder, and the builder works out the rest from it: the
// abilities for that level, the record's level the battle's stats and
// rewards come from. So the cheat changes only that argument:
//
//   - a preset opponent (an `enmp` row: Story Mode's gateways):
//     main 0x088F9F88(side, enemy, level, ..., $t1 = 1 for your side), its
//     level -1 for the preset's own (main 0x088BBAB4: the row's +5). This
//     overrides it for side 1 when $t1 is 0;
//   - a CPU character (Quick Battle 1-on-1 and Party, Arcade, the
//     Labyrinth): main 0x088FA2AC(side, character, -, level, ..., $t1 your
//     level), a level above 0 used as it is (main 0x088B3B98; 0 or less is
//     the Auto level, which Arcade asks for; the Labyrinth passes its
//     card's). d012_versus.cpp overrides it and asks cheat_opponent_level()
//     first.
//
// Only the battle's record changes: what the game shows before it (a Story
// board's pieces, the Labyrinth's cards, Quick Battle's set-up) keeps the
// game's level.
//
// Your level is the game's: main 0x088CBAD0 on your side's record (the
// level Customization's Adjust Level set for the set in use, else the
// character's), as Quick Battle's Auto level reads it.
//
// Other opponents (a character from a save, friend cards, stored records)
// are built by other builders and keep their level.
#include "d012_opponent_level.hpp"

#include "d012_cheats.hpp"
#include "d012_decomp_harness.hpp"
#include "d012_opponent_level_rules.hpp"

#include <cstdint>
#include <iostream>

namespace d012 {
namespace {

namespace decomp = d012::decomp;

constexpr std::uint32_t kBuildPresetSide = 0x088F9F88u;  // main
constexpr std::uint32_t kLevelOf = 0x088CBAD0u;          // main: a record's level
constexpr std::uint32_t kYourSide = 0x09AFB8A0u;         // side 0's set-up, its record first

GuestRegs arguments(const decomp::CallState &in) {
    GuestRegs regs{};
    for (int i = 0; i < 8; ++i) regs.a[i] = in.gpr[4 + i];
    for (int i = 0; i < 4; ++i) regs.f[i] = in.fpr[12 + i];
    return regs;
}

void run_build_preset_side(Guest *g, const decomp::CallState &in, GuestRegs &) {
    GuestRegs regs = arguments(in);
    if (in.gpr[4] == 1u && (in.gpr[9] & 0xFFu) == 0u)
        if (const std::uint32_t level = cheat_opponent_level(g, "preset", static_cast<std::int32_t>(in.gpr[6]));
            level != 0u)
            regs.a[2] = level;
    decomp::call_original(g, kBuildPresetSide, regs);
}

struct Install {
    Install() {
        // 0x088F9F88 is called from other units (0x0891CFC4, 0x08887730),
        // so the override takes those calls; main 0x088FA11C's, in its own
        // unit, builds a side you play and is left alone.
        static const decomp::Override overrides[] = {
            {kBuildPresetSide, "cheat_opponent_level", decomp::Module::Main, decomp::Returns::Nothing,
             &run_build_preset_side},
        };
        decomp::add_overrides(overrides, sizeof overrides / sizeof overrides[0], true);
    }
} install_overrides;

} // namespace

std::uint32_t cheat_opponent_level(Guest *g, const char *what, std::int32_t games_level) {
    const std::size_t setting = opponent_level_setting();
    if (setting == 0u) return 0u;
    // Your side is built first; a record without a character (id -1) has no level.
    const bool yours = g_ld8s(g, kYourSide) >= 0;
    const std::uint32_t your_level = yours ? g_call1(g, kLevelOf, kYourSide) : 0u;
    const std::uint32_t level = opponent_level::level_for(setting, your_level);
    std::cout << "[cheats] opponent level (" << what << "): " << level << ", yours " << your_level << ", the game's "
              << games_level << std::endl;
    return level;
}

} // namespace d012
