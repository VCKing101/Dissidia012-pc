// The battle moves made from two buttons together, each on a key of its own
// (docs/port/keyboard-controls.md): the dodge, the dash, EX Mode, the summon,
// the two assists and Lightning's Paradigm Shift (L and R).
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
// Paradigm Shift is the exception. Table B has a bit for L and R together
// ({0, 0x20000}), but nothing asks for it: the shift's own check (battle
// 0x08B3315C) asks for table A's L held, then its R pressed. So its key
// answers those two queries, known by where they return to, and no other: a
// yes to L or R anywhere else would lock on or block. Every form changed in a
// fight goes through that check, and so does Aerith's field in the Emendatus
// disc mod.
//
// D012_COMBOS_AS_BUTTONS=1: the keys press their two buttons as before
// (PortableKit's switch), and the queries are the game's own.
//
// Menu confirm and Menu back (docs/port/keyboard-controls.md) are two more
// rows of the same kind, for one button each: a key or pad button that
// confirms or backs out in the game's menus and does nothing in a fight. The
// game's pad turns cross into a "confirm" bit and circle into a "cancel" bit
// on the raw pad (main 0x08871E24), which table A gives the logical pad as
// 0x4 and 0x8; every menu asks for those, while a fight asks only for table
// B's bits. So each key presses an own bit, and a query for the bits table A
// gives confirm (or cancel) is answered yes while the raw pad holds the key's
// bit the same way.
//
// Their keys may also be another control's (ComboControl::shares_keys): a
// confirm on the mouse button that attacks with circle. Such a key presses
// circle and the confirm's own bit together, and the menus would take the
// circle as a cancel. PortableKit reports the buttons only such keys hold
// (hle_extension::shared_buttons()), and outside a fight a query on player
// 1's logical pad leaves out the table A bits those alone give (hidden()):
// the menus see the confirm and nothing else, a fight the circle and nothing
// else. Not table A against table B: a fighter's own code asks for table A's
// circle too (battle 0x08B36C04), so while they fight nothing is hidden.
//
// MIT licence; see port/README.md.
#pragma once

#include "../decomp/guest.h"
#include "../decomp/pad_types.h"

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
// a frame's moves as bit i for kMoves[i], so this order is fixed: a new one
// goes last, and into a newer format of the track (kFormat2Moves of
// d012_replay_track.hpp).
inline constexpr std::array<Move, 7> kMoves{{
    {"dodge", kR | kCross, 1u << 26},
    {"dash", kR | kTriangle, 1u << 27},
    {"ex_mode", kR | kSquare, 1u << 28},
    {"summon", kR | kCircle, 1u << 29},
    {"brave_assist", kL | kCircle, 1u << 30},
    {"hp_assist", kL | kSquare, 1u << 31},
    {"paradigm_shift", kL | kR, 1u << 25},  // the Memory Stick's bit, which a game is never given
}};
inline constexpr std::uint32_t kOwnBits = 0xFE000000u;
inline constexpr std::size_t kParadigmShift = 6u;  // its place in kMoves

// Where the Paradigm Shift check's two queries return to (battle 0x08B3315C):
// "is L held" and "was R pressed".
inline constexpr std::uint32_t kShiftAsksL = 0x08B33304u, kShiftAsksR = 0x08B3333Cu;
// The button that the query returning to `from` asks the Paradigm Shift key
// for, `field` the mask's offset as answers() takes it; 0 for any other query.
[[nodiscard]] constexpr std::uint32_t shift_button(std::uint32_t from, std::uint32_t field) {
    if (from == kShiftAsksL && field == PAD_HELD) return kL;
    if (from == kShiftAsksR && field == PAD_PRESSED) return kR;
    return 0u;
}

// A development PSP's R2, which the game's pad gets only while a disc mod
// plays (GameProfile::patched_game_extras): Emendatus' Adjacents.
inline constexpr std::uint32_t kDevkitR2 = 0x0800u;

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
// own exchange). A menu key's bit stays as it is.
[[nodiscard]] constexpr std::uint32_t as_buttons(std::uint32_t buttons) {
    std::uint32_t out = buttons & ~kOwnBits;
    for (const Move &move : kMoves)
        if ((buttons & move.own_bit) != 0u) out |= move.buttons;
    return out;
}

// Confirm and back for the game's menus alone.
struct MenuKey {
    const char *key;        // settings.ini after "input.bind." and "input.pad."
    std::uint32_t button;   // the PSP button the menus take it for (the USA and European discs confirm with cross)
    std::uint32_t own_bit;  // the bit its key presses
    std::uint64_t raw;      // the raw pad's bit the game makes from that button, {lo, hi} (pad-module.md 3.3)
};
// SCREEN and NOTE: buttons a PSP keeps for its system and never gives a game.
inline constexpr std::array<MenuKey, 2> kMenuKeys{{
    {"menu_confirm", kCross, 1u << 22, std::uint64_t{0x1} << 32},
    {"menu_back", kCircle, 1u << 23, std::uint64_t{0x2} << 32},
}};
inline constexpr std::uint32_t kMenuBits = 0x00C00000u;
inline constexpr std::uint32_t kMenuConfirm = kMenuKeys[0].own_bit, kMenuBack = kMenuKeys[1].own_bit;

// A button word with the menu keys' bits replaced by cross and circle: for
// what reads the buttons itself to confirm or back out of a menu (the
// title's Close the game?, the Options row the port opens, the game's own
// exchange, whose 16 bits cannot carry them).
[[nodiscard]] constexpr std::uint32_t menu_as_buttons(std::uint32_t buttons) {
    std::uint32_t out = buttons & ~kMenuBits;
    for (const MenuKey &key : kMenuKeys)
        if ((buttons & key.own_bit) != 0u) out |= key.button;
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

// The logical bits the menu keys whose own bits are in `own` stand for: what
// `table` (the game's table A, main 0x089C9738) gives each one's raw bit
// held alone. Confirm gives 0x4 and back 0x8.
[[nodiscard]] constexpr std::uint64_t menu_logical(std::span<const Row> table, std::uint32_t own) {
    std::uint64_t logical = 0u;
    for (const MenuKey &key : kMenuKeys)
        if ((own & key.own_bit) != 0u) logical |= translate(table, key.raw);
    return logical;
}

// The table A bits (logical bits 0..19, the low word) that a raw pad holding
// `held` ({lo, hi}) gives only through the buttons in `shared`, counting the
// confirm or cancel bit the poll makes from cross and circle: what a menu's
// query must not see. `cross_confirms`: the disc confirms with cross (byte
// 0x089D5F1D is 1), as the USA and European ones do.
inline constexpr std::uint32_t kTableABits = 0x000FFFFFu;
[[nodiscard]] constexpr std::uint32_t hidden_bits(std::span<const Row> table_a, std::uint64_t held,
                                                  std::uint32_t shared, bool cross_confirms) {
    constexpr std::uint64_t confirm = std::uint64_t{0x1} << 32, cancel = std::uint64_t{0x2} << 32;
    std::uint64_t mask = shared & 0xFFFFu;  // the PSP's buttons
    if ((shared & kCross) != 0u) mask |= cross_confirms ? confirm : cancel;
    if ((shared & kCircle) != 0u) mask |= cross_confirms ? cancel : confirm;
    mask &= held;
    if (mask == 0u) return 0u;
    return static_cast<std::uint32_t>(translate(table_a, held) & ~translate(table_a, held & ~mask)) & kTableABits;
}

// The bits a query on a LogicalPad (`field` as answers() takes it) leaves
// out: on player 1's, hidden_bits for the buttons that its last read held
// only by keys a menu key has too; for a release, those let go in the same
// read as a menu key's own bit, as a shared key lets go of both. 0 on any
// other pad (player 2's, the opponent's, a replay's), and 0 during a fight:
// a battle in its phases 2 to 4 (FIELD +0x48) whose flow is at 0 (battle
// 0x08B0CF20) and whose pause list is closed.
[[nodiscard]] std::uint32_t hidden(Guest *g, gaddr pad, std::uint32_t field);

// The game's query on a LogicalPad (main 0x08872740 held, 0x0887279C
// pressed, 0x088727F8 released, 0x08872854 repeat; `field` the mask's offset,
// PAD_HELD and so on) that its own answer said no to: yes when the raw pad
// under it has a move's own bit in that mask and the move's action bits meet
// `lo:hi`, or a menu key's own bit and the bits table A gives its confirm or
// cancel meet them. No for a disabled or muted pad; no move for a pad with
// no table B. `from`: where the query returns to, for Paradigm Shift
// (shift_button).
[[nodiscard]] bool answers(Guest *g, gaddr pad, std::uint32_t field, std::uint32_t lo, std::uint32_t hi,
                           std::uint32_t from);

// Whether the keys press their own bits (no D012_COMBOS_AS_BUTTONS).
[[nodiscard]] bool on();

// Wraps sceCtrlReadBufferPositive after the input record (d012_input.cpp):
// where the game's own ad hoc exchange reads the pad, whose 16 bits cannot
// carry an own bit, each held move's bit becomes its two buttons and each
// menu key's its button (cross or circle, so there it also jumps or attacks),
// unless a key that is also another control's holds it: that key is only the
// other control there, a battle.
void install(portablekit::HleRegistrar &hle);

} // namespace d012::combo_moves
