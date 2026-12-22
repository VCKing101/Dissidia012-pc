// The battle moves' and the menu keys' own bits answered on the game's pads
// (d012_combo_moves.hpp).
// MIT licence; see port/README.md.
#include "d012_combo_moves.hpp"

#include "../decomp/pad_types.h"
#include "../decomp/replay_types.h"

#include "hle/hle_common.hpp"

#include "portablekit/hle_extension.hpp"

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
constexpr gaddr kTableA = 0x089C9738u;             // const, applied to every logical pad (main 0x088726B0)
constexpr gaddr kRawPad0 = 0x08C15B90u;            // the pad manager's raw[0]: player 1's, the one sceCtrl feeds
constexpr gaddr kConfirmIsCross = 0x089D5F1Du;     // 1: cross confirms (main 0x08871E24)
// The battle overlay is in: two words of battle 0x08B2F2E4 (as d012_battle_video.cpp checks).
constexpr gaddr kBattleCode = 0x08B2F2E4u;
// *(battle 0x08B0CF20) + 8: the battle's flow, 0 while they fight (1 to 3 the final blow, ...).
constexpr gaddr kFlow = 0x08B0CF20u;
// FIELD +0x230 + 0x10: the pause list's state, 0 while it is closed (d012_training.cpp).
constexpr std::uint32_t kPauseListState = 0x240u;

bool in_ram(Guest *g, gaddr address, std::uint32_t length) {
    const std::uint32_t offset = (address & 0x1FFFFFFFu) - GUEST_RAM_BASE;
    return address != 0u && offset < g->ram_size && g->ram_size - offset >= length;
}

// A mapping table's rows, up to the one that ends it (phys {0, 0}).
std::size_t read_rows(Guest *g, gaddr table, std::array<Row, kMaxRows> &rows) {
    std::size_t count = 0u;
    for (; count < kMaxRows; ++count) {
        const gaddr at = table + static_cast<gaddr>(count * sizeof(PadMapRow));
        if (!in_ram(g, at, sizeof(PadMapRow))) break;
        const std::uint64_t phys = g_ld32(g, at) | static_cast<std::uint64_t>(g_ld32(g, at + 4u)) << 32;
        if (phys == 0u) break;
        rows[count] = {phys, g_ld32(g, at + 8u) | static_cast<std::uint64_t>(g_ld32(g, at + 12u)) << 32};
    }
    return count;
}

// A fight under way, where a fighter's own code reads the pad, table A's
// bits included (battle 0x08B36C04 asks for its circle): a battle in its
// phases 2 to 4, its flow at 0 and its pause list closed. Anything else (the
// screens before and after, the final blow, the pause) is a menu.
bool fighting(Guest *g) {
    if (!in_ram(g, kBattleCode, 8u) || g_ld32(g, kBattleCode) != 0x27BDFFF0u ||
        g_ld32(g, kBattleCode + 4u) != 0x2CA60006u)
        return false;
    const gaddr field = g_ld32(g, G_BATTLE);
    if (!in_ram(g, field, kPauseListState + 4u)) return false;
    const std::int32_t phase = static_cast<std::int32_t>(g_ld32(g, field + FIELD_PHASE));
    if (phase < 2 || phase > 4) return false;
    const gaddr flow = g_ld32(g, kFlow);
    return in_ram(g, flow, 12u) && g_ld32(g, flow + 8u) == 0u && g_ld32(g, field + kPauseListState) == 0u;
}

} // namespace

bool on() {
    // PortableKit's switch: with it the keys press their two buttons.
    static const bool value = std::getenv("D012_COMBOS_AS_BUTTONS") == nullptr;
    return value;
}

std::uint32_t hidden(Guest *g, gaddr pad, std::uint32_t field) {
    if (field >= kRawPadMasks || !in_ram(g, pad, kLogicalPadSize)) return 0u;
    const gaddr src = g_ld32(g, pad + LOGICALPAD_SRC);
    if (src != kRawPad0 || !in_ram(g, src, kRawPadMasks) || fighting(g)) return 0u;
    const auto mask = [&](std::uint32_t at) {
        return g_ld32(g, src + at) | static_cast<std::uint64_t>(g_ld32(g, src + at + 4u)) << 32;
    };
    std::uint64_t held = mask(PAD_HELD);
    std::uint32_t shared = 0u;
    if (field == PAD_RELEASED) {
        // The read that let go: what the pad held before it, less what a
        // menu key let go of with it.
        const std::uint64_t released = mask(PAD_RELEASED);
        if ((released & kMenuBits) == 0u) return 0u;
        held |= released;
        shared = static_cast<std::uint32_t>(released);
    } else {
        shared = portablekit::hle_extension::shared_buttons();
    }
    if ((shared & 0xFFFFu) == 0u) return 0u;
    std::array<Row, kMaxRows> rows{};
    return hidden_bits(std::span<const Row>(rows.data(), read_rows(g, kTableA, rows)), held, shared,
                       g_ld8(g, kConfirmIsCross) == 1u);
}

bool answers(Guest *g, gaddr pad, std::uint32_t field, std::uint32_t lo, std::uint32_t hi, std::uint32_t from) {
    if (field >= kRawPadMasks || !in_ram(g, pad, kLogicalPadSize)) return false;
    if ((g_ld32(g, pad + kLogicalPadFlags) & 1u) != 0u || pad_muted(g)) return false;
    const gaddr src = g_ld32(g, pad + LOGICALPAD_SRC);
    if (!in_ram(g, src, kRawPadMasks)) return false;
    // The own bits sit in the raw pad's low word, as the poll stored the
    // button word (main 0x08871E24), with their own edges and repeats
    // (PadBase_setButtons): the same frame's, whatever fed the pad.
    const std::uint32_t own = g_ld32(g, src + field) & (kOwnBits | kMenuBits);
    if (own == 0u) return false;
    std::array<Row, kMaxRows> rows{};
    std::uint64_t actions = 0u;
    // A menu key: what table A, which every logical pad applies, gives the
    // raw pad's confirm or cancel.
    if ((own & kMenuBits) != 0u)
        actions |= menu_logical(std::span<const Row>(rows.data(), read_rows(g, kTableA, rows)), own);
    // Paradigm Shift: table A's L, then its R, to the shift's own check alone.
    if ((own & kMoves[kParadigmShift].own_bit) != 0u) {
        if (const std::uint32_t button = shift_button(from, field); button != 0u)
            actions |= translate(std::span<const Row>(rows.data(), read_rows(g, kTableA, rows)), button);
    }
    // Any other move: what the pad's own table B gives the move's two buttons.
    if ((own & kOwnBits) != 0u) {
        const std::span<const Row> used(rows.data(), read_rows(g, g_ld32(g, pad + LOGICALPAD_ACTION_MAP), rows));
        for (std::size_t i = 0; i < kMoves.size(); ++i) {
            if (i != kParadigmShift && (own & kMoves[i].own_bit) != 0u)
                actions |= together_only(used, kMoves[i].buttons);
        }
    }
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
            std::uint32_t buttons = memory.load32(at);
            if ((buttons & (kOwnBits | kMenuBits)) == 0u) continue;
            // A key that is another control's too is only that control, as in any battle.
            if ((portablekit::hle_extension::shared_buttons() & buttons) != 0u) buttons &= ~kMenuBits;
            memory.store32(at, as_buttons(menu_as_buttons(buttons)));
            static bool said = false;
            if (!said) {
                said = true;
                std::cout << "[move] the game's own exchange: the move keys press their two buttons, the menu keys "
                             "cross and circle"
                          << std::endl;
            }
        }
    });
}

} // namespace d012::combo_moves
