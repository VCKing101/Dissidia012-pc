// Emendatus's Adjacents (its 12.25.26 on) for player 2 and in replays: a
// second set of attacks a fighter uses while R2 is held. MIT licence; see
// port/README.md and docs/port/disc-mods.md.
//
// The mod looks for the held button in the fighter's raw pad (bit 0x800) and
// takes the attack from, first, a copy of the Adjacents in the side's battle
// set-up (main 0x09AFB8A0 + side * 0x1060):
//
//   +0xF40  "ADJ1", u8 character, u8 set, 2 bytes 0, then the set's 0x5A
//           bytes: the ability keys, a row of 0x1E for each form
//
// and, without one that fits the fighter, from the player's own save, but
// only for a pad the game reads itself. The mod makes the copy only for the
// game's own online exchange. So a pad that is fed (raw pad +0x50 = 1) in a
// battle on this computer, player 2's and both of a replay's, always got the
// ordinary attacks: a replay of a fight with Adjacents became another fight.
//
// This makes the copy as the mod does, for both sides of every battle that is
// neither online nor a replay, as the game stores the set-ups in its replay
// (main 0x088C990C, called by the battle's builder): the replay's file then
// has it too. Nothing is done unless the mod's own two routines, the one that
// makes the copy and the one that reads it, are in memory as they were when
// this was written: a version that changes them is left alone.
#include "d012_decomp_harness.hpp"
#include "d012_disc_mod.hpp"
#include "../decomp/pad_types.h"
#include "../decomp/replay_types.h"

#include <cstdint>
#include <iostream>

namespace d012 {
namespace {

namespace decomp = d012::decomp;

constexpr std::uint32_t kStoreSetup = 0x088C990Cu;  // main: (replay object), the set-ups into it

constexpr gaddr kSideSetups = 0x09AFB8A0u;
constexpr std::uint32_t kSideSetupSize = 0x1060u;
constexpr std::uint32_t kSetCharacter = 0xC6u;  // u8: the first set's character
constexpr std::uint32_t kSetIndex = 0x773u;     // s8: the set in use
constexpr std::uint32_t kCopy = 0xF40u, kCopyEnd = 0x1058u;
constexpr std::uint32_t kTag = 0x314A4441u;  // "ADJ1"

// The mod's Adjacents in the loaded save (*0x089D6C78): made (4), each
// character's made, and the keys.
constexpr gaddr kSave = 0x089D6C78u;
constexpr std::uint32_t kSaveMade = 0x7840u, kSaveCharacterMade = 0x7810u, kSaveKeys = 0x3C40u;
constexpr std::uint32_t kCharacters = 0x22u, kSets = 5u, kKeys = 0x5Au;

constexpr std::int32_t kModeCommunication = 5;

// One of the mod's routines: its first word, its size and its checksum
// (FNV-1a of its bytes). Neither has an address of its own in it.
struct Routine {
    std::uint32_t first, size, sum;
};
constexpr Routine kMakesCopy{0x80690773u, 0xC8u, 0x701C774Bu};
constexpr Routine kReadsCopy{0x3C0909AFu, 0x78u, 0xAD705B9Au};
// Where the mod's own code is.
constexpr gaddr kModStart = 0x0BE00000u, kModEnd = 0x0C000000u;

bool is_at(Guest *g, const Routine &routine, gaddr at) {
    if (g_ld32(g, at) != routine.first) return false;
    std::uint32_t sum = 0x811C9DC5u;
    for (std::uint32_t i = 0; i < routine.size; ++i) sum = (sum ^ g_ld8(g, at + i)) * 0x01000193u;
    return sum == routine.sum;
}

bool in_memory(Guest *g, const Routine &routine, gaddr &found) {
    if (found != 0u && is_at(g, routine, found)) return true;
    for (gaddr at = kModStart; at + routine.size <= kModEnd; at += 4u)
        if (is_at(g, routine, at)) {
            found = at;
            return true;
        }
    return false;
}

void make_copy(Guest *g, std::uint32_t side) {
    const gaddr setup = kSideSetups + side * kSideSetupSize;
    for (std::uint32_t i = kCopy; i < kCopyEnd; i += 4u) g_st32(g, setup + i, 0u);
    const std::uint32_t character = g_ld8(g, setup + kSetCharacter);
    const std::uint32_t set = g_ld8(g, setup + kSetIndex);
    const gaddr save = g_ld32(g, kSave);
    if (character == 0u || character > kCharacters || set >= kSets || save == 0u) return;
    if (g_ld8(g, save + kSaveMade) != 4u || g_ld8(g, save + kSaveCharacterMade + character - 1u) == 0u) return;
    const gaddr keys = save + kSaveKeys + ((character - 1u) * kSets + set) * kKeys;
    for (std::uint32_t i = 0; i < kKeys; ++i) g_st8(g, setup + kCopy + 8u + i, g_ld8(g, keys + i));
    g_st8(g, setup + kCopy + 4u, static_cast<std::uint8_t>(character));
    g_st8(g, setup + kCopy + 5u, static_cast<std::uint8_t>(set));
    g_st32(g, setup + kCopy, kTag);
}

void run_store_setup(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    static const bool modded = !disc_mod::playing_name().empty();
    if (modded) {
        const gaddr field = g_ld32(g, G_BATTLE);
        const std::int32_t mode = field != 0u ? g_ld32s(g, field + FIELD_MODE) : kModeCommunication;
        static gaddr makes = 0u, reads = 0u;
        if (mode != kModeCommunication && mode != FIELD_MODE_REPLAY && in_memory(g, kMakesCopy, makes) &&
            in_memory(g, kReadsCopy, reads)) {
            for (std::uint32_t side = 0; side < 2u; ++side) make_copy(g, side);
            static bool said = false;
            if (!said) std::cout << "[disc mod] Adjacents for player 2 and replays" << std::endl;
            said = true;
        }
    }
    GuestRegs regs{};
    for (int i = 0; i < 8; ++i) regs.a[i] = in.gpr[4 + i];
    for (int i = 0; i < 4; ++i) regs.f[i] = in.fpr[12 + i];
    decomp::call_original(g, kStoreSetup, regs);
    out.v0 = regs.v0;
}

struct Install {
    Install() {
        // Called from the battle's builder (0x0888C4C8), in another unit.
        static const decomp::Override overrides[] = {
            {kStoreSetup, "mod_adjacents", decomp::Module::Main, decomp::Returns::Integer, &run_store_setup},
        };
        decomp::add_overrides(overrides, 1u, true);
    }
} install;

} // namespace
} // namespace d012
