// The battle moves' own keys answered on the game's pads (d012_combo_moves.hpp).
// MIT licence; see port/README.md.
#include "d012_combo_moves.hpp"

#include "../decomp/pad_types.h"

#include "hle/hle_common.hpp"

#include "psprecomp/common.hpp"
#include "psprecomp/runtime.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>

namespace d012::combo_moves {
namespace {

constexpr std::uint32_t kSceCtrlReadBufferPositive = 0x1F803938u;
// The game's own ad hoc exchange reads the pad at main 0x0890D6EC and packs
// it into 16 bits (0x0890CE58: twelve buttons and four stick directions), so
// an own bit would not reach either copy's battle there. The call returns to
// the word after its delay slot.
constexpr std::uint32_t kExchangeRead = 0x0890D6F4u;
constexpr std::uint32_t kLogicalPadFlags = 0x44u;  // bit 0: disabled (main 0x08872510)
constexpr std::uint32_t kLogicalPadSize = 0x50u;
constexpr std::uint32_t kRawPadMasks = 0x20u;      // held, pressed, released, repeat
constexpr std::size_t kMaxRows = 64u;              // table B has 29

bool in_ram(Guest *g, gaddr address, std::uint32_t length) {
    const std::uint32_t offset = (address & 0x1FFFFFFFu) - GUEST_RAM_BASE;
    return address != 0u && offset < g->ram_size && g->ram_size - offset >= length;
}

} // namespace

bool on() {
    // PortableKit's switch: with it the keys press their two buttons.
    static const bool value = std::getenv("D012_COMBOS_AS_BUTTONS") == nullptr;
    return value;
}

bool answers(Guest *g, gaddr pad, std::uint32_t field, std::uint32_t lo, std::uint32_t hi) {
    if (field >= kRawPadMasks || !in_ram(g, pad, kLogicalPadSize)) return false;
    if ((g_ld32(g, pad + kLogicalPadFlags) & 1u) != 0u || pad_muted(g)) return false;
    const gaddr src = g_ld32(g, pad + LOGICALPAD_SRC);
    if (!in_ram(g, src, kRawPadMasks)) return false;
    // The own bits sit in the raw pad's low word, as the poll stored the
    // button word (main 0x08871E24), with their own edges and repeats
    // (PadBase_setButtons): the same frame's, whatever fed the pad.
    const std::uint32_t own = g_ld32(g, src + field) & kOwnBits;
    if (own == 0u) return false;
    const gaddr table = g_ld32(g, pad + LOGICALPAD_ACTION_MAP);
    std::array<Row, kMaxRows> rows{};
    std::size_t count = 0u;
    for (; count < kMaxRows; ++count) {
        const gaddr at = table + static_cast<gaddr>(count * sizeof(PadMapRow));
        if (!in_ram(g, at, sizeof(PadMapRow))) break;
        const std::uint64_t phys = g_ld32(g, at) | static_cast<std::uint64_t>(g_ld32(g, at + 4u)) << 32;
        if (phys == 0u) break;
        rows[count] = {phys, g_ld32(g, at + 8u) | static_cast<std::uint64_t>(g_ld32(g, at + 12u)) << 32};
    }
    if (count == 0u) return false;
    const std::span<const Row> used(rows.data(), count);
    std::uint64_t actions = 0u;
    for (const Move &move : kMoves)
        if ((own & move.own_bit) != 0u) actions |= together_only(used, move.buttons);
    return ((static_cast<std::uint32_t>(actions) & lo) | (static_cast<std::uint32_t>(actions >> 32) & hi)) != 0u;
}

void install(portablekit::HleRegistrar &hle) {
    if (!on()) return;
    const portablekit::HleFunction previous = hle.bound_function("sceCtrl", kSceCtrlReadBufferPositive);
    if (!previous) return;
    // A battle on the game's own exchange (not the port's link: a watched
    // battle with no relay): the keys press their two buttons there, which
    // the 16 bits carry to both copies alike.
    hle.bind("sceCtrl", kSceCtrlReadBufferPositive, [previous](psprecomp::Runtime &rt, psprecomp::AllegrexContext &ctx) {
        const std::uint32_t buffer = ctx.gpr[4];
        const std::uint32_t count = std::clamp<std::uint32_t>(ctx.gpr[5], 1u, 64u);
        const std::uint32_t caller = ctx.gpr[31];
        previous(rt, ctx);
        if (caller != kExchangeRead || buffer == 0u) return;
        psprecomp::GuestMemory &memory = rt.memory();
        for (std::uint32_t i = 0; i < count; ++i) {
            const std::uint32_t at = buffer + i * 16u + 4u;
            const std::uint32_t buttons = memory.load32(at);
            if ((buttons & kOwnBits) == 0u) continue;
            memory.store32(at, as_buttons(buttons));
            static bool said = false;
            if (!said) {
                said = true;
                std::cout << "[move] the game's own exchange: the move keys press their two buttons" << std::endl;
            }
        }
    });
}

} // namespace d012::combo_moves
