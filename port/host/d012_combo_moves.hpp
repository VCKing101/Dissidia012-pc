// The battle moves made from two buttons together, each on a key of its own
// (docs/port/keyboard-controls.md): the dodge, the dash, EX Mode, the summon
// and the two assists.
//
// The game makes these moves from its pad's action table (table B of
// docs/research/pad-module.md 3.2): R and cross held together give the dodge's
// action bit, and so on, and the battle asks the fighter's pad for those
// bits. A key that pressed R and cross also pressed them in every menu. So
// each key presses a button bit of its own instead (ComboControl::own_bit),
// one the game never reads: its menus and its replay and network formats
// never see it. When the battle asks a pad whether one of the move's action
// bits is held, pressed, let go or repeating, the port answers yes while the
// raw pad under it holds the move's own bit the same way (d012_decomp_pad.cpp,
// the four LogicalPad queries). The bits the move gives are the ones the
// table gives the two buttons together and neither alone, read from the pad's
// own table, so the key makes the move and nothing else: not R's block, not
// cross's jump.
//
// D012_COMBOS_AS_BUTTONS=1: the keys press their two buttons as before
// (PortableKit's switch), and the queries are the game's own.
//
// MIT licence; see port/README.md.
#pragma once

#include "../decomp/guest.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace portablekit {
class HleRegistrar;
}

namespace d012::combo_moves {

inline constexpr std::uint32_t kL = 0x0100u, kR = 0x0200u, kTriangle = 0x1000u, kCircle = 0x2000u,
                               kCross = 0x4000u, kSquare = 0x8000u;

struct Move {
    const char *key;        // settings.ini after "input.bind.": as the Controls rows always named it
    std::uint32_t buttons;  // the PSP buttons the game makes it from
    std::uint32_t own_bit;  // the bit its key presses: a SceCtrlButtons bit the PSP does not have
};

// In the order of the Controls rows (d012_profile.cpp). A replay track keeps
// a frame's moves as bit i for kMoves[i], so this order is fixed.
inline constexpr std::array<Move, 6> kMoves{{
    {"dodge", kR | kCross, 1u << 26},
    {"dash", kR | kTriangle, 1u << 27},
    {"ex_mode", kR | kSquare, 1u << 28},
    {"summon", kR | kCircle, 1u << 29},
    {"brave_assist", kL | kCircle, 1u << 30},
    {"hp_assist", kL | kSquare, 1u << 31},
}};
inline constexpr std::uint32_t kOwnBits = 0xFC000000u;

// The moves a button word holds by their own bits: bit i for kMoves[i].
[[nodiscard]] constexpr std::uint8_t moves_of(std::uint32_t buttons) {
    std::uint8_t moves = 0u;
    for (std::size_t i = 0; i < kMoves.size(); ++i)
        if ((buttons & kMoves[i].own_bit) != 0u) moves = static_cast<std::uint8_t>(moves | 1u << i);
    return moves;
}
// The other way: the own bits of the moves in `moves`.
[[nodiscard]] constexpr std::uint32_t bits_of(std::uint8_t moves) {
    std::uint32_t bits = 0u;
    for (std::size_t i = 0; i < kMoves.size(); ++i)
        if ((moves & (1u << i)) != 0u) bits |= kMoves[i].own_bit;
    return bits;
}
// A button word with each move's own bit replaced by its two buttons: for
// what knows only the PSP's buttons (Training's input display, the game's
// own exchange).
[[nodiscard]] constexpr std::uint32_t as_buttons(std::uint32_t buttons) {
    std::uint32_t out = buttons & ~kOwnBits;
    for (const Move &move : kMoves)
        if ((buttons & move.own_bit) != 0u) out |= move.buttons;
    return out;
}

// A row of a pad's mapping table (PadMapRow): when every phys bit is held, the
// logical bits are. Masks are 64 bits, {lo, hi} as the game keeps them.
struct Row {
    std::uint64_t phys = 0u;
    std::uint64_t logical = 0u;
};

// The game's translation (main 0x0887263C): the logical bits of every row
// whose phys bits are all held.
[[nodiscard]] constexpr std::uint64_t translate(std::span<const Row> rows, std::uint64_t held) {
    std::uint64_t logical = 0u;
    for (const Row &row : rows)
        if (row.phys != 0u && (held & row.phys) == row.phys) logical |= row.logical;
    return logical;
}

// The logical bits a table gives `buttons` held together and none of them
// alone: R and cross give the dodge's {0, 0x10}, not R's {0, 0x20} or cross's
// two.
[[nodiscard]] constexpr std::uint64_t together_only(std::span<const Row> rows, std::uint32_t buttons) {
    std::uint64_t alone = 0u;
    for (std::uint32_t rest = buttons; rest != 0u; rest &= rest - 1u) alone |= translate(rows, rest & (0u - rest));
    return translate(rows, buttons) & ~alone;
}

// The battle's query on a LogicalPad (main 0x08872740 held, 0x0887279C
// pressed, 0x088727F8 released, 0x08872854 repeat; `field` the mask's offset,
// PAD_HELD and so on) that the game's own answer said no to: yes when the
// raw pad under it has a move's own bit in that mask and the move's action
// bits meet `lo:hi`. No for a disabled or muted pad, or one with no table.
[[nodiscard]] bool answers(Guest *g, gaddr pad, std::uint32_t field, std::uint32_t lo, std::uint32_t hi);

// Whether the keys press their own bits (no D012_COMBOS_AS_BUTTONS).
[[nodiscard]] bool on();

// Wraps sceCtrlReadBufferPositive after the input record (d012_input.cpp):
// where the game's own ad hoc exchange reads the pad, whose 16 bits cannot
// carry an own bit, each held move's bit becomes its two buttons.
void install(portablekit::HleRegistrar &hle);

} // namespace d012::combo_moves
