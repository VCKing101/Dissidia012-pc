// "Random (No Ω)", a second Random in the battle set-up screens' list of
// stages (Quick Battle 1-on-1 and Party, local versus, Training): any stage
// but the Ω ones. MIT licence; see port/README.md.
//
// The game's side (USA; menu overlay unless said):
// - A set-up's lists (screen state +0x710; one for each fight of a Party
//   battle): +0 the place chosen in each list, +6 their counts, +0x11 the
//   list of stages, a byte for each entry, +0x1584 the entry chosen last (-1
//   Random), which the screen starts from when it is filled again.
// - 0x08AB0CC8 fills the lists offline (0x08AB0E30 in an online room), and
//   the 1-on-1 screen fills its stages again with 0x08AB1030 for the opponent
//   chosen (the call that returns to 0x08AA73DC). Ours goes in after each. An
//   online room's list is made from what its players send: it is left alone.
// - An entry's row {entry, name text, text file} is found through the pointer
//   at 0x08AB2344. The game has 35 rows with other data after them, so the
//   pointer is led to a copy in the port's own memory with a row for ours.
// - 0x08AB1510(lists, table) gives the chosen stage's id, by the table of ids
//   at 0x08AB24A8 + 4 * table, and rolls for Random: any place after the
//   first, which would now be ours too. 0x08AB1C24 rolls an entry likewise.
// - 0x08AB1748 gives the chosen entry, which callers add to the number of the
//   picture they show: for ours, Random's.
// - Main 0x0887B3EC makes a text from its number: ours is one past the game's
//   own, and its string is the port's.
// All of these are called from other generated units, so overrides take them.

#include "d012_decomp_harness.hpp"
#include "d012_random_stage_rules.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <span>
#include <vector>

namespace d012::random_stage {
namespace {

constexpr std::uint32_t kFill = 0x08AB0CC8u;        // (lists, index, c, a, b)
constexpr std::uint32_t kFillStages = 0x08AB1030u;  // (lists, -, mask of unlocked stages)
constexpr std::uint32_t kFillAgain = 0x08AA73DCu;   // the 1-on-1 screen's call of it ($s0 the screen)
constexpr std::uint32_t kPickedStage = 0x08AB1510u;  // (lists, table) -> stage id
constexpr std::uint32_t kRollEntry = 0x08AB1C24u;    // (lists) -> an entry
constexpr std::uint32_t kChosenEntry = 0x08AB1748u;  // (lists) -> the entry
constexpr std::uint32_t kTextOfNumber = 0x0887B3ECu;    // main: (files, file, a, number, b, c) -> text
constexpr std::uint32_t kTextFromString = 0x0887D868u;  // main: (font, a, UTF-16, 0, 0, b, c, 0) -> text
constexpr std::uint32_t kFont = 0x089D6998u;

constexpr std::uint32_t kCount = 6u, kList = 0x11u, kChosen = 0x1584u;  // in the lists
constexpr std::uint32_t kScreenState = 0x1EE4u, kStateFlags = 0x1E70u, kOnlineFlag = 1u;
constexpr std::uint32_t kRowsAt = 0x08AB2344u;  // -> the rows, then their number
constexpr std::uint32_t kRows = 0x08AB21A0u, kRowBytes = 12u;
constexpr std::uint32_t kIdTablesAt = 0x08AB24A8u;
constexpr std::uint32_t kStageNamesFile = 2u;
constexpr std::uint32_t kRandomState = 0x09B6F454u;  // main: the game's random numbers

// Below the EBOOT, after Training's string (to 0x08802900) and before the
// Labyrinth's rows (0x08803800).
constexpr std::uint32_t kOwnRows = 0x08803000u;
constexpr std::uint32_t kOwnName = 0x08803400u;
static_assert(kOwnRows + static_cast<std::uint32_t>(kNoOmega + 1) * kRowBytes <= kOwnName);
constexpr std::uint32_t kNameText = 0x6FFFu;  // the game's texts are a few thousand at the most
constexpr std::array<std::uint16_t, 14> kName16 = {'R', 'a', 'n', 'd', 'o', 'm', ' ', '(', 'N', 'o', ' ', 0x03A9, ')', 0};

GuestRegs arguments(const decomp::CallState &in) {
    GuestRegs regs{};
    for (int i = 0; i < 8; ++i) regs.a[i] = in.gpr[4 + i];
    for (int i = 0; i < 4; ++i) regs.f[i] = in.fpr[12 + i];
    return regs;
}

void original(Guest *g, std::uint32_t address, const decomp::CallState &in, GuestRegs &out) {
    GuestRegs regs = arguments(in);
    decomp::call_original(g, address, regs);
    out.v0 = regs.v0;
    out.v1 = regs.v1;
}

std::vector<std::uint8_t> stages(Guest *g, gaddr lists) {
    const std::uint32_t count = g_ld8(g, lists + kCount);
    if (count == 0u || count > kListRoom) return {};
    const auto *at = static_cast<const std::uint8_t *>(g_ptr(g, lists + kList, count));
    return {at, at + count};
}

// The rows with ours. The overlay comes with its own pointer each time it is
// loaded, so this is done whenever a list is filled. False when the menu is
// not the one known (a disc mod's).
bool add_row(Guest *g) {
    const std::uint32_t rows = g_ld32(g, kRowsAt);
    if (rows == kOwnRows) return true;
    if (rows != kRows || g_ld32(g, kRowsAt + 4u) != static_cast<std::uint32_t>(kGameEntries)) return false;
    for (std::uint32_t e = 0; e < static_cast<std::uint32_t>(kGameEntries); ++e) {
        if (g_ld32(g, kRows + e * kRowBytes) != e) return false;
        for (std::uint32_t k = 0; k < kRowBytes; k += 4u) g_st32(g, kOwnRows + e * kRowBytes + k, g_ld32(g, kRows + e * kRowBytes + k));
    }
    const std::uint32_t ours = kOwnRows + static_cast<std::uint32_t>(kNoOmega) * kRowBytes;
    g_st32(g, ours, static_cast<std::uint32_t>(kNoOmega));
    g_st32(g, ours + 4u, kNameText);
    g_st32(g, ours + 8u, kStageNamesFile);
    g_st32(g, kRowsAt, kOwnRows);
    return true;
}

void offer(Guest *g, gaddr lists) {
    const std::vector<std::uint8_t> now = stages(g, lists);
    if (now.empty()) return;
    const std::vector<std::uint8_t> with = with_no_omega(now);
    if (with.size() == now.size() || !add_row(g)) return;
    for (std::uint32_t i = 0; i < static_cast<std::uint32_t>(with.size()); ++i) g_st8(g, lists + kList + i, with[i]);
    g_st8(g, lists + kCount, static_cast<std::uint8_t>(with.size()));
    // The game looked for the entry chosen last before ours was there.
    const std::uint8_t place = g_ld8(g, lists);
    if (g_ld8(g, lists + kChosen) == static_cast<std::uint8_t>(kNoOmega)) g_st8(g, lists, 1u);
    else if (place != 0u) g_st8(g, lists, static_cast<std::uint8_t>(place + 1u));
}

// The game's own roll (its C library's rand()).
std::uint8_t roll(Guest *g, const std::vector<std::uint8_t> &from) {
    const std::uint32_t next = g_ld32(g, kRandomState) * 0x343FDu + 0x269EC3u;
    g_st32(g, kRandomState, next);
    return from[((next >> 16u) & 0x7FFFu) % from.size()];
}

void run_fill(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    original(g, kFill, in, out);
    offer(g, in.gpr[4]);
}

void run_fill_stages(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    original(g, kFillStages, in, out);
    if (in.gpr[31] != kFillAgain) return;
    if ((g_ld32(g, g_ld32(g, in.gpr[16] + kScreenState) + kStateFlags) & kOnlineFlag) != 0u) return;
    offer(g, in.gpr[4]);
}

void run_picked_stage(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    const gaddr lists = in.gpr[4];
    const std::vector<std::uint8_t> list = stages(g, lists);
    const std::uint32_t place = g_ld8(g, lists);
    if (!offered(list) || place >= list.size() || !random(list[place])) {
        original(g, kPickedStage, in, out);
        return;
    }
    const int choice = list[place];
    const std::uint8_t entry = roll(g, pool(list, choice));
    g_st8(g, lists + kChosen, choice == kNoOmega ? static_cast<std::uint8_t>(kNoOmega) : std::uint8_t{0xFFu});
    const auto id = static_cast<std::uint16_t>(g_ld16s(g, g_ld32(g, kIdTablesAt + 4u * in.gpr[5]) + 2u * entry));
    out.v0 = id;
    if (choice == kNoOmega) std::cout << "[stages] " << kName << ": entry " << static_cast<int>(entry) << ", stage " << id << std::endl;
}

void run_roll_entry(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    const std::vector<std::uint8_t> list = stages(g, in.gpr[4]);
    if (offered(list)) out.v0 = roll(g, pool(list, kRandom));
    else original(g, kRollEntry, in, out);
}

void run_chosen_entry(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    original(g, kChosenEntry, in, out);
    if (out.v0 == static_cast<std::uint32_t>(kNoOmega)) out.v0 = static_cast<std::uint32_t>(kRandom);
}

void run_text_of_number(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    if (in.gpr[7] != kNameText) {
        original(g, kTextOfNumber, in, out);
        return;
    }
    // Read as the text is made, and not kept.
    for (std::uint32_t i = 0; i < kName16.size(); ++i) g_st16(g, kOwnName + 2u * i, kName16[i]);
    out.v0 = g_call8(g, kTextFromString, g_ld32(g, kFont), in.gpr[6], kOwnName, 0u, 0u, in.gpr[8], in.gpr[9], 0u);
}

struct Install {
    Install() {
        using decomp::Module;
        using decomp::Returns;
        static const decomp::Override overrides[] = {
            {kFill, "stage_list_fill", Module::MenuOverlay, Returns::Nothing, &run_fill},
            {kFillStages, "stage_list_fill_again", Module::MenuOverlay, Returns::Nothing, &run_fill_stages},
            {kPickedStage, "stage_list_picked", Module::MenuOverlay, Returns::Integer, &run_picked_stage},
            {kRollEntry, "stage_list_roll", Module::MenuOverlay, Returns::Integer, &run_roll_entry},
            {kChosenEntry, "stage_list_chosen", Module::MenuOverlay, Returns::Integer, &run_chosen_entry},
            {kTextOfNumber, "stage_list_name", Module::Main, Returns::Integer, &run_text_of_number},
        };
        decomp::add_overrides(overrides, sizeof overrides / sizeof overrides[0], true);
    }
} install;

} // namespace
} // namespace d012::random_stage
