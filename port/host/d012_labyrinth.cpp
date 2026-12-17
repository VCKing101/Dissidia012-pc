// Labyrinth runs that can be saved and continued later (docs/port/labyrinth-save.md).
//
// On a PSP a player left a Labyrinth run in sleep mode; the game itself has no
// way to stop a run and go on with it later. The port adds one:
//
//   - "Save run and exit" on the question the Labyrinth asks when the player
//     leaves (the tent question): the run is written to LABYRINTH.RUN in the
//     save's own folder, and the game leaves as for "Exit without pitching a
//     tent" (its results confirmed at once), which puts the save's own things
//     back and keeps no prizes;
//   - the next time the player chooses Labyrinth in Battle Mode, a screen asks
//     to continue the saved run, discard it and start a new one, or go back.
//     Continuing deletes the file: a run is saved once and continued once.
//
// What a run is (found by watching the game's memory; the doc has the details):
//
//   - the board block, work block +0x2724, 0x9AC bytes: the game copies it to a
//     buffer of its own (pointer in the mode block +0x10) before a battle and
//     back after it, and builds the board from it again;
//   - the mode block, main 0x09B6DA40: +0 the entry mode (0 a new run, 1 and 2
//     back from a battle, 3 back from Customize), +4 the run's first
//     character, +8 the board's state to come back to, +0xC the floor's
//     resource;
//   - the save's Labyrinth section, root +0x1E208: as a run starts the game
//     puts the save's gil, equipment, accessories and summonstones away there
//     (main 0x088F2E68) and each party member's equipment (main 0x088F3550),
//     and sets the inventory's counts to zero; during the run the counts are
//     what the run found. Leaving puts them back (main 0x088F40F0).
//
// Saving takes the board block, the mode block's three words, the party
// records' characters and the inventory, right before the game's own exit
// puts the save's things back. Continuing does what the game does as a run
// starts, on the save as it is now (so levels, equipment and items gained
// meanwhile stay), then the run's own inventory counts, and enters as back
// from Customize with the board in a buffer: the game builds the board from it
// as after a battle.
//
// D012_NO_LABYRINTH_SAVE=1: no saving and no entry screen. Research switches:
// D012_TRACE_LABYRINTH=1 logs the Labyrinth's entry mode, its board state and
// the board block's changes; D012_LABYRINTH_DUMP_DIR=<dir> also writes the
// whole of guest RAM there at those moments and when <dir>/dump.req appears,
// and pokes board words listed in <dir>/poke.req.
//
// MIT licence; see port/README.md.

#include "d012_labyrinth.hpp"

#include "d012_decomp_harness.hpp"
#include "d012_discord_rules.hpp"
#include "d012_labyrinth_rules.hpp"
#include "d012_versus.hpp"

#include "hle/hle_common.hpp"
#include "install/user_data.hpp"
#include "portablekit/hle_extension.hpp"
#include "psprecomp/runtime.hpp"

#if defined(PORTABLEKIT_HAS_RENDERER)
#include "ui/choice_screen.hpp"
#endif

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace d012::labyrinth {
namespace {

namespace fs = std::filesystem;
namespace rules = d012::labyrinth_rules;

// menu overlay: the Labyrinth ("Colosseum" inside the game)
constexpr std::uint32_t kCodeStart = 0x089ED0D8u, kCodeEnd = 0x08A1B1F0u;
constexpr std::uint32_t kSingleton = 0x08A0B6A0u;  // its object; +0x14C the work block
constexpr std::uint32_t kWork = 0x14Cu;
constexpr std::uint32_t kWorkSize = 0x33C90u;
constexpr std::uint32_t kBoard = 0x2724u;        // in the work block
constexpr std::uint32_t kBoardState = 0x3278u;   // the board's state: 7 waiting for a card, 11 the results
constexpr std::uint32_t kBoardFlags = 0x3280u;
constexpr std::uint32_t kFloorTable = 0x34u;     // work block: the floors' records, 0x30 bytes each
constexpr std::uint32_t kSetMode = 0x089EF05Cu;  // (object, mode, first character or -1): starts the Labyrinth
constexpr std::uint32_t kModeFromCustomize = 3u;
constexpr std::uint32_t kLeaveBoard = 0x089EEEC0u;  // returns from main 0x088CB054 there
// The Character Select's start (object, purpose), from Battle Mode's Labyrinth
// row (menu 0x089E0E68) and from the Labyrinth's end (menu 0x089EEFC0).
constexpr std::uint32_t kStartCharacterSelect = 0x08A86A2Cu;
constexpr std::uint32_t kFromBattleMode = 0x089E0E70u, kFromLabyrinthEnd = 0x089EEFC8u;
// The start menu, as the Character Select's back starts it (menu 0x08A875E8).
// Not from the start menu's own end (its launcher, menu 0x089E0CEC), which
// would start it again inside its own task's end: that waits for the game's
// next wait for the vertical blank, between two frames.
constexpr std::uint32_t kStartMenu = 0x089E0BDCu, kStartMenuObject = 0x089E75C4u;
// main
constexpr std::uint32_t kModeBlock = 0x09B6DA40u;
constexpr std::uint32_t kSaveRootPointer = 0x089D712Cu;
// The save root holds the game's request for DISSIDIA.BIN (load and autosave):
// its game name ("ULUS10566") and its save's folder ("GameData09").
constexpr std::uint32_t kGameName = 0x21Cu;
constexpr std::uint32_t kSlotName = 0x22Cu;
constexpr std::uint32_t kSection = 0x1E208u;   // save root: the Labyrinth section
constexpr std::uint32_t kPartyRecord = 0xD8u;
constexpr std::uint32_t kImage = 0xF08u;       // save root: the save image
constexpr std::uint32_t kInventory = 0xE7D8u;  // save image
constexpr std::uint32_t kPp = 0x1CEF8u;        // save image
constexpr std::uint32_t kPpEarned = 0xFDF0u;   // save image: all the PP ever won (rises with kPp)
// (section, keep): the save's things back, the run area cleared. Called from
// the Labyrinth's exit ends (menu 0x089F9D88, 0x08A04BE8, 0x08A06AD8).
constexpr std::uint32_t kEndRun = 0x088F40F0u;
constexpr std::uint32_t kParkInventory = 0x088F2E68u;   // (section)
constexpr std::uint32_t kParkCharacter = 0x088F3550u;   // (section, slot, character)
// (save root +0xF58, character) -> the character's record (0x778 bytes, its
// ID first; a shared blank record, ID 0xFF, for a character without one).
constexpr std::uint32_t kRecordOf = 0x088CB164u;
constexpr std::uint32_t kRecords = 0xF58u;
constexpr std::uint32_t kRecordSize = 0x778u;
constexpr std::uint32_t kAllocate = 0x08862758u;        // (size) -> block
constexpr std::uint32_t kLogicalPad = 0x088729A0u;
constexpr std::uint32_t kAfterLeave = 0x088CB054u;
// The board block
constexpr std::uint32_t kBoardFloor = 0x0Au;    // u16, the floor's record
constexpr std::uint32_t kBoardPoints = 0x80u;   // u32
constexpr std::uint32_t kBoardParty = 0x760u;   // 5 x s32
constexpr std::uint32_t kBoardAssists = 0x788u; // 5 x s32
// The board state the game comes back to from Customize (mode block +8).
constexpr std::uint32_t kBackToBoard = 6u;

constexpr const char *kRunFile = "LABYRINTH.RUN";

using Clock = std::chrono::steady_clock;

bool flag(const char *name) {
    const char *value = std::getenv(name);
    return value != nullptr && *value != '\0' && std::strcmp(value, "0") != 0;
}

struct State {
    bool enabled{};
    bool trace{};
    fs::path dump_dir;
    int dumps{};
    Clock::time_point last_check{};
    // "Save run and exit" was chosen: the exit's end saves the run.
    bool saving{};
    std::uint32_t pp_before{};
    std::uint32_t pp_earned_before{};
    // The run was saved: the Labyrinth's end goes to the start menu.
    bool saved{};
    // D012_TEST_LABYRINTH_SAVE_ON_EXIT=1: every "Exit without pitching a tent" saves.
    bool test_save_on_exit{};
    // Cancel on the entry screen: the start menu starts on the next frame.
    bool start_menu_next_frame{};
    // The results of the run being saved were confirmed for the player.
    bool results_confirmed{};
};

State &state() {
    static State s;
    return s;
}

bool in_ram(Guest *g, std::uint32_t address, std::uint32_t length) {
    const std::uint32_t offset = (address & 0x1FFFFFFFu) - GUEST_RAM_BASE;
    return address != 0u && offset < g->ram_size && g->ram_size - offset >= length;
}

std::string hex(std::uint32_t value) {
    char text[16];
    std::snprintf(text, sizeof text, "0x%08X", value);
    return text;
}

GuestRegs arguments_of(const decomp::CallState &in) {
    GuestRegs regs{};
    for (int i = 0; i < 8; ++i) regs.a[i] = in.gpr[4 + i];
    for (int i = 0; i < 4; ++i) regs.f[i] = in.fpr[12 + i];
    return regs;
}

std::vector<std::uint8_t> read(Guest *g, std::uint32_t address, std::size_t size) {
    const auto *p = static_cast<const std::uint8_t *>(g_ptr(g, address, static_cast<std::uint32_t>(size)));
    return {p, p + size};
}

void write(Guest *g, std::uint32_t address, const std::vector<std::uint8_t> &bytes) {
    std::memcpy(g_ptr(g, address, static_cast<std::uint32_t>(bytes.size())), bytes.data(), bytes.size());
}

std::string text(Guest *g, std::uint32_t address, std::uint32_t most) {
    std::string s;
    for (std::uint32_t i = 0; i < most; ++i) {
        const char c = static_cast<char>(g_ld8(g, address + i));
        if (c == '\0') break;
        s += c;
    }
    return s;
}

std::uint32_t root(Guest *g) { return g_ld32(g, kSaveRootPointer); }

// The work block while the Labyrinth's object has one; 0 otherwise.
std::uint32_t work(Guest *g) {
    const std::uint32_t object = g_ld32(g, kSingleton);
    if (!in_ram(g, object, kWork + 4u)) return 0u;
    const std::uint32_t w = g_ld32(g, object + kWork);
    return in_ram(g, w, kWorkSize) ? w : 0u;
}

// The board's counts (work block; menu 0x089F26E0 steps one: +4 the value,
// +8 the steps, +0xA the step reached, +0xC the handle of its ticking sound,
// cleared once the sound is stopped). The results' two are +0x3250 and +0x3264.
constexpr std::uint32_t kCounts[] = {0x31E8u, 0x31FCu, 0x3210u, 0x3224u, 0x3250u, 0x3264u};
constexpr std::uint32_t kCountSound = 0xCu;

// The counts' sounds still playing (for the trace).
int count_sounds(Guest *g, std::uint32_t w) {
    int playing = 0;
    for (const std::uint32_t count : kCounts)
        if (g_ld32(g, w + count + kCountSound) != 0u) ++playing;
    return playing;
}

// ---- The run file ----------------------------------------------------------

fs::path memory_stick() {
    fs::path ms0 = portablekit::memory_stick_path();
    if (!ms0.empty()) return ms0;
    if (const char *dir = portablekit::hle_extension::env("MEMORY_STICK_DIR"); dir != nullptr && *dir != '\0')
        return portablekit::install::path_from_utf8(dir);
    try {
        return portablekit::install::user_data_directory() / "ms0";
    } catch (const std::exception &) {
        return {};
    }
}

// The loaded save's folder: the run is kept with the save it belongs to.
fs::path run_path(Guest *g) {
    const std::uint32_t r = root(g);
    const std::string game = text(g, r + kGameName, 13u), slot = text(g, r + kSlotName, 20u);
    const fs::path ms0 = memory_stick();
    if (ms0.empty() || game.empty() || slot.empty()) return {};
    return ms0 / "PSP" / "SAVEDATA" / (game + slot) / kRunFile;
}

bool write_file(const fs::path &path, const std::vector<std::uint8_t> &bytes) {
    std::error_code ec;
    fs::create_directories(path.parent_path(), ec);
    const fs::path temporary = path.string() + ".tmp";
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!out) return false;
    }
    fs::rename(temporary, path, ec);
    return !ec;
}

std::optional<std::vector<std::uint8_t>> read_file(const fs::path &path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return std::nullopt;
    return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

std::uint64_t section_check(Guest *g) {
    const std::vector<std::uint8_t> section = read(g, root(g) + kSection, rules::kSectionSize);
    return rules::fnv1a(section.data(), section.size());
}

// A playable character's record in the save; 0 for any other ID.
std::uint32_t record_of(Guest *g, std::int32_t character) {
    if (character < 1 || character > 0x22) return 0u;
    const std::uint32_t record = g_call2(g, kRecordOf, root(g) + kRecords, static_cast<std::uint32_t>(character));
    return in_ram(g, record, kRecordSize) && g_ld8s(g, record) == character ? record : 0u;
}

// ---- Saving ------------------------------------------------------------------

// The run as it is while the board is up, before the exit puts the save's
// things back.
std::optional<rules::Run> capture(Guest *g) {
    const std::uint32_t w = work(g);
    if (w == 0u) return std::nullopt;
    const std::uint32_t r = root(g);
    rules::Run run;
    run.game = text(g, r + kGameName, 13u);
    run.slot = text(g, r + kSlotName, 20u);
    run.entry_param = g_ld32(g, kModeBlock + 0x4u);
    run.sub_state = g_ld32(g, kModeBlock + 0x8u);
    run.floor_resource = g_ld32(g, kModeBlock + 0xCu);
    for (std::uint32_t i = 0; i < rules::kPartySlots; ++i)
        run.party_slots[i] = g_ld32s(g, r + kSection + kPartyRecord * i);
    run.board = read(g, w + kBoard, rules::kBoardSize);
    run.inventory = read(g, r + kImage + kInventory, rules::kInventorySize);
    // Each member's HP, EX gauge and the gear worn in the run, which the end
    // of the run clears and gives the character's own gear back over.
    for (const std::int32_t id : run.party_slots) {
        const std::uint32_t record = record_of(g, id);
        if (record == 0u) continue;
        rules::Member m;
        m.character = id;
        m.ex = static_cast<std::uint16_t>(g_ld16s(g, record + rules::kRecordEx));
        m.hp_lost = g_ld32(g, record + rules::kRecordHpLost);
        const std::vector<std::uint8_t> sets = read(g, record + rules::kRecordSets, rules::kSets * rules::kSetSize);
        for (std::size_t n = 0; n < rules::kSets; ++n) m.gear[n] = rules::take_gear(sets.data() + n * rules::kSetSize);
        run.members.push_back(m);
    }

    rules::Summary &s = run.summary;
    const std::uint32_t board = w + kBoard;
    s.floor_index = static_cast<std::uint16_t>(g_ld16s(g, board + kBoardFloor));
    const std::uint32_t floors = g_ld32(g, w + kFloorTable);
    if (in_ram(g, floors + 0x30u * s.floor_index, 0x30u)) {
        s.floor_number = static_cast<std::uint16_t>(g_ld16s(g, floors + 0x30u * s.floor_index + 6u));
        s.cloister_text = static_cast<std::uint16_t>(g_ld16s(g, floors + 0x30u * s.floor_index + 8u));
    }
    for (std::uint32_t i = 0; i < rules::kPartySlots; ++i) {
        s.party[i] = g_ld32s(g, board + kBoardParty + 4u * i);
        s.assists[i] = g_ld32s(g, board + kBoardAssists + 4u * i);
    }
    s.medals = rules::board_medals(run.board);
    s.points = g_ld32(g, board + kBoardPoints);
    return run;
}

// The exit's tally turns the run's medals into PP (and adds them to the PP
// ever won); a saved run is tallied when it really ends, so neither changes.
void remember_pp(Guest *g, State &s) {
    s.pp_before = g_ld32(g, root(g) + kImage + kPp);
    s.pp_earned_before = g_ld32(g, root(g) + kImage + kPpEarned);
}

void restore_pp(Guest *g, const State &s) {
    const std::uint32_t pp = root(g) + kImage + kPp;
    const std::uint32_t earned = root(g) + kImage + kPpEarned;
    if (g_ld32(g, pp) != s.pp_before || g_ld32(g, earned) != s.pp_earned_before) {
        std::cout << "[labyrinth] the exit gave " << static_cast<std::int32_t>(g_ld32(g, pp) - s.pp_before)
                  << " PP; taken back" << std::endl;
        g_st32(g, pp, s.pp_before);
        g_st32(g, earned, s.pp_earned_before);
    }
}

// main 0x088F40F0 (section, keep): the end of a run puts the save's things
// back. From the exit of a run being saved: the run is taken first and
// written once the save is back as it was; the PP stays as it was when the
// player chose to save.
void run_end_run(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    State &s = state();
    GuestRegs regs = arguments_of(in);
    const std::uint32_t caller = in.gpr[31];
    const bool from_labyrinth = caller >= kCodeStart && caller < kCodeEnd;
    if (s.trace) {
        const std::uint32_t w = work(g);
        std::cout << "[labyrinth] end of a run from " << hex(caller) << "; count sounds playing: "
                  << (w != 0u ? count_sounds(g, w) : 0) << std::endl;
    }
    if (s.test_save_on_exit && from_labyrinth && !s.saving) {
        s.saving = true;
        remember_pp(g, s);
        std::cout << "[labyrinth] D012_TEST_LABYRINTH_SAVE_ON_EXIT: this exit saves the run" << std::endl;
    }
    if (!s.saving || !from_labyrinth) {
        decomp::call_original(g, kEndRun, regs);
        out.v0 = regs.v0;
        return;
    }
    s.saving = false;
    std::optional<rules::Run> run = capture(g);
    decomp::call_original(g, kEndRun, regs);
    out.v0 = regs.v0;
    restore_pp(g, s);
    const fs::path path = run_path(g);
    if (!run || path.empty()) {
        std::cout << "[labyrinth] the run could not be saved: "
                  << (!run ? "no board (object " + hex(g_ld32(g, kSingleton)) + ")"
                           : "no save folder (\"" + text(g, root(g) + kGameName, 13u) + "\" \"" +
                                 text(g, root(g) + kSlotName, 20u) + "\", memory stick \"" + memory_stick().string() + "\")")
                  << std::endl;
        return;
    }
    run->section_check = section_check(g);
    if (!write_file(path, rules::encode(*run))) {
        std::cout << "[labyrinth] the run could not be written to " << path.string() << std::endl;
        return;
    }
    s.saved = true;
    std::cout << "[labyrinth] run saved to " << path.string() << ": " << rules::location(run->summary) << ", medals "
              << run->summary.medals << std::endl;
    for (const rules::Member &m : run->members) {
        int worn = 0;
        for (const rules::SetGear &set : m.gear)
            for (std::size_t i = 0; i < 14u; ++i)  // equipment and accessories, s16 each
                if (set[2u * i] != 0xFFu || set[2u * i + 1u] != 0xFFu) ++worn;
        std::cout << "[labyrinth]   member " << m.character << ": HP lost " << m.hp_lost << ", EX " << m.ex
                  << ", pieces worn in the five sets " << worn << std::endl;
    }
}

// ---- Continuing --------------------------------------------------------------

// Puts a saved run back as the game starts one, on the save as it is now.
bool apply(Guest *g, const rules::Run &run) {
    const std::uint32_t r = root(g);
    const std::uint32_t section = r + kSection;
    for (std::uint32_t i = 0; i < rules::kPartySlots; ++i) {
        if (g_ld32(g, section + kPartyRecord * i) != 0u) {
            std::cout << "[labyrinth] the save is in the middle of a run; the saved run is not put back" << std::endl;
            return false;
        }
    }
    // As a run starts: the save's gil, equipment, accessories and summonstones
    // put away, then each party member's equipment.
    g_call1(g, kParkInventory, section);
    for (std::uint32_t i = 0; i < rules::kPartySlots; ++i)
        if (run.party_slots[i] > 0) g_call3(g, kParkCharacter, section, i, static_cast<std::uint32_t>(run.party_slots[i]));
    // Each member as the run left them: HP, EX gauge and the run's gear in
    // the sets the join has just cleared.
    for (const rules::Member &m : run.members) {
        const std::uint32_t record = record_of(g, m.character);
        if (record == 0u) continue;
        g_st16(g, record + rules::kRecordEx, m.ex);
        g_st32(g, record + rules::kRecordHpLost, m.hp_lost);
        std::vector<std::uint8_t> sets = read(g, record + rules::kRecordSets, rules::kSets * rules::kSetSize);
        for (std::size_t n = 0; n < rules::kSets; ++n) rules::put_gear(sets.data() + n * rules::kSetSize, m.gear[n]);
        write(g, record + rules::kRecordSets, sets);
    }
    if (run.members.empty()) std::cout << "[labyrinth] a run saved by v0.10: the party's HP and gear were not kept" << std::endl;
    // What the run had found.
    const std::uint32_t inventory = r + kImage + kInventory;
    write(g, inventory, rules::merge_inventory(read(g, inventory, rules::kInventorySize), run.inventory));
    // The board, in a buffer of the game's own as after a battle.
    const std::uint32_t buffer = g_call1(g, kAllocate, rules::kBoardSize);
    if (!in_ram(g, buffer, rules::kBoardSize)) {
        std::cout << "[labyrinth] no memory for the board" << std::endl;
        return false;
    }
    write(g, buffer, run.board);
    g_st32(g, kModeBlock + 0x4u, run.entry_param);
    g_st32(g, kModeBlock + 0x8u, run.sub_state != 0u ? run.sub_state : kBackToBoard);
    g_st32(g, kModeBlock + 0xCu, run.floor_resource);
    g_st32(g, kModeBlock + 0x10u, buffer);
    return true;
}

enum class Choice { Continue, Discard, Back };

#if defined(PORTABLEKIT_HAS_RENDERER)
Choice ask(const std::optional<rules::Run> &run, const std::string &problem) {
    namespace ui = portablekit::ui;
    const bool can_continue = run.has_value() && problem.empty();
    std::vector<ui::ChoiceSkinItem> items;
    if (can_continue) items.push_back({"Continue saved run", rules::details(run->summary, &discord_rules::character_name)});
    items.push_back({"Discard run and start new", "Deletes the saved run and starts a new one."});
    items.push_back({"Cancel", "Returns to Battle Mode."});
    const int picked = ui::choose_over_game([&](ui::ChoiceView &view) {
        view.title = "Labyrinth";
        view.prompt = can_continue ? "You have a saved run." : "Your saved run cannot be continued: " + problem;
        view.items = items;
    });
    const int discard = can_continue ? 1 : 0;
    if (picked < 0 || picked > discard) return Choice::Back;
    if (can_continue && picked == 0) return Choice::Continue;
    return Choice::Discard;
}
#else
Choice ask(const std::optional<rules::Run> &run, const std::string &problem) {
    return run.has_value() && problem.empty() ? Choice::Continue : Choice::Discard;
}
#endif

// menu 0x08A86A2C (object, purpose): the Character Select starts. From
// Battle Mode's Labyrinth row with a saved run: the entry screen first. From
// the Labyrinth's end after a run was saved: the start menu instead.
void run_start_character_select(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    State &s = state();
    GuestRegs regs = arguments_of(in);
    const std::uint32_t caller = in.gpr[31];
    if (caller == kFromLabyrinthEnd && s.saved) {
        s.saved = false;
        std::cout << "[labyrinth] the run was saved: back to the start menu" << std::endl;
        out.v0 = g_call2(g, kStartMenu, g_ld32(g, kStartMenuObject), 0u);
        return;
    }
    const fs::path path = caller == kFromBattleMode ? run_path(g) : fs::path();
    std::error_code ec;
    if (path.empty() || !fs::exists(path, ec)) {
        decomp::call_original(g, kStartCharacterSelect, regs);
        out.v0 = regs.v0;
        return;
    }
    std::optional<rules::Run> run;
    std::string problem;
    if (const auto bytes = read_file(path)) run = rules::decode(*bytes, problem);
    else problem = "it could not be read.";
    if (run && run->section_check != section_check(g)) problem = "it belongs to another save.";
    if (!problem.empty()) std::cout << "[labyrinth] " << path.string() << ": " << problem << std::endl;

    switch (ask(run, problem)) {
    case Choice::Continue:
        if (apply(g, *run)) {
            fs::remove(path, ec);
            std::cout << "[labyrinth] continuing the saved run: " << rules::location(run->summary) << std::endl;
            out.v0 = g_call3(g, kSetMode, g_ld32(g, kSingleton), kModeFromCustomize, run->entry_param);
            return;
        }
        break;
    case Choice::Discard:
        fs::remove(path, ec);
        std::cout << "[labyrinth] saved run discarded" << std::endl;
        break;
    case Choice::Back:
        std::cout << "[labyrinth] back to Battle Mode" << std::endl;
        s.start_menu_next_frame = true;
        out.v0 = 0u;
        return;
    }
    decomp::call_original(g, kStartCharacterSelect, regs);
    out.v0 = regs.v0;
}

// The game's wait for the vertical blank, once a frame on its own thread: the
// start menu after Cancel on the entry screen.
void before_vblank_wait(psprecomp::Runtime &rt, psprecomp::AllegrexContext &ctx) {
    State &s = state();
    if (!s.start_menu_next_frame) return;
    s.start_menu_next_frame = false;
    GuestRegs regs{};
    regs.a[0] = rt.memory().load32(kStartMenuObject);
    regs.a[1] = 0u;
    try {
        decomp::call_game(rt, ctx, kStartMenu, regs);
        std::cout << "[labyrinth] back in Battle Mode" << std::endl;
    } catch (const std::exception &e) {
        std::cerr << "[labyrinth] the start menu could not start again: " << e.what() << std::endl;
    }
}

// ---- The tent question's fourth row -------------------------------------------
//
// The Labyrinth's questions are one dialog (menu 0x08A05F60) built from a
// table of kinds (menu 0x08A0B574, 0x24 bytes each: type, body text, three
// row texts, ..., the rows' sounds at +0x18). Kind 0 is the tent question,
// kind 2 the cottage one; both are type 2, three rows on a frame (part 308)
// with row slots 2, 1 and 0. Each row is a plate (parts 310 to 312, layout
// 71, animation 1 lit and 2 not), a glow shown on the chosen row (313 to
// 315), its text (114 to 116) and a copy of it shown on the chosen row (117
// to 119). The parts are in the work block's array by ID (+0x488), the texts
// in its array by ID (+0xA8C). The hand (309) goes to the chosen row's slot.
//
// The fourth row is two more parts from the same layout (316 and 317) one row
// below slot 0, as the versus rows are below Battle Mode's (d012_versus_menu.cpp),
// and two texts of the port's own in words below the EBOOT. The dialog's
// cursor (work block +0x3468, its row at +0x346C) gets a last row of 3. The
// game's highlight (menu 0x089FB174) and its hand and texts (menu 0x089FB324,
// each frame) know three rows: with the fourth chosen they run on row 2,
// which is then put out, and the fourth lit. Choosing a row plays its sound
// (menu 0x08A0649C) before the dialog reads the row back to answer 4 + row:
// on the fourth the row becomes 1, "Exit without pitching a tent".
constexpr std::uint32_t kDialogKind = 0x3460u;    // work block: the open question's kind, -1 none
constexpr std::uint32_t kDialogCursor = 0x3468u;  // work block: its cursor; +4 the row
constexpr std::uint32_t kLayouts = 0x88u, kParts = 0x488u, kTexts = 0xA8Cu;  // work block: arrays by ID
constexpr std::uint32_t kKindTent = 0u, kKindCottage = 2u;
constexpr std::uint32_t kDialogLayout = 71u;
constexpr std::uint32_t kFrame = 308u, kHand = 309u, kFirstPlate = 310u, kFirstGlow = 313u, kFirstCopy = 117u;
constexpr std::uint32_t kRowPlate = 316u, kRowGlow = 317u;
constexpr std::uint32_t kRow = 3u;
constexpr std::uint32_t kPlateLit = 1u, kPlateOut = 2u;
constexpr std::uint32_t kTextFlags = 18u;  // as the dialog's text table places its rows' texts
// menu
constexpr std::uint32_t kDialogPartsTable = 0x08A09506u;  // the dialogs' parts, released together
constexpr std::uint32_t kCursorFromDialog = 0x08A06240u;  // main 0x088D46E4 returns there, rows dialogs
constexpr std::uint32_t kSoundFromDialog = 0x08A064A4u;   // main 0x088D4BF4 returns there, a row chosen
constexpr std::uint32_t kHighlight = 0x089FB174u;         // (object, parts)
constexpr std::uint32_t kPlaceHand = 0x089FB324u;         // (object, parts)
// main
constexpr std::uint32_t kCursor = 0x088D46E4u, kFreeParts = 0x088D3C24u, kMenuSound = 0x088D4BF4u;
constexpr std::uint32_t kPartClone = 0x088DAA68u;    // (layout) -> part, hidden
constexpr std::uint32_t kPartAnimate = 0x088D9F5Cu;  // (part, animation, 1)
constexpr std::uint32_t kPartShow = 0x088D9CD8u, kPartHide = 0x088D9CFCu, kPartFree = 0x088DA060u;
constexpr std::uint32_t kLocator = 0x088DA0A8u;      // (part, slot, &matrix 0x40, &colour)
constexpr std::uint32_t kPartMatrix = 0x088D9B84u;   // (part, &matrix)
constexpr std::uint32_t kPartColour = 0x088D9AF4u;   // (part, &colour)
constexpr std::uint32_t kTextOnPart = 0x088D4584u;   // (parts, part, a2, text), as menu 0x089FB324 does
constexpr std::uint32_t kTextFromString = 0x0887D868u;  // (font, 0, utf16, -1, 0, 0, 0, 0)
constexpr std::uint32_t kTextCopy = 0x0887E534u, kTextSetUp = 0x0887BA04u, kTextFree = 0x0887BA5Cu;
constexpr std::uint32_t kTextShow = 0x0887B924u, kTextHide = 0x0887B944u;
constexpr std::uint32_t kFont = 0x089D6998u;  // -> the text font
constexpr std::uint32_t kTextVisible = 0x400u;  // text +0x10
// The kinds' table: each kind's texts layout (text, flags, part, slot) at +0x14.
constexpr std::uint32_t kKinds = 0x08A0B574u, kKindSize = 0x24u, kKindTexts = 0x14u;
constexpr std::uint32_t kAttachParts = 0x088D3CF0u;  // (layouts, parts, layout): animated and attached
constexpr std::uint32_t kAttachTexts = 0x088D428Cu;  // (parts, texts, table, 1): texts put on parts
constexpr std::uint32_t kPlaceTexts = 0x088D44ECu;   // (parts, texts, table): each frame, texts placed on them
// A layout's parts are a list, drawn from its tail (+0) to its head (+4): the
// dialog's frame near the tail, the hand at the head. A part: +0x3C the one
// before, +0x40 the one after.
constexpr std::uint32_t kLayoutTail = 0x0u, kLayoutHead = 0x4u, kPartBefore = 0x3Cu, kPartAfter = 0x40u;
// Below the EBOOT: the row's two texts (label, lit copy), its string, and the
// layout of its two parts.
constexpr std::uint32_t kRowTexts = 0x08803800u;
constexpr std::uint32_t kRowString = 0x08803840u;
constexpr std::uint32_t kRowLayout = 0x08803880u;
constexpr std::uint32_t kRowTextTable = 0x088038C0u;
constexpr const char kRowLabel[] = "Save run and exit.";

std::uint32_t dialog_work(Guest *g) {
    const std::uint32_t w = work(g);
    if (w == 0u) return 0u;
    const std::uint32_t kind = g_ld32(g, w + kDialogKind);
    return kind == kKindTent || kind == kKindCottage ? w : 0u;
}

// The row's parts exist (they are only made on the tent and cottage questions).
bool row_made(Guest *g, std::uint32_t w) {
    return w != 0u && g_ld32(g, w + kParts + 4u * kRowPlate) != 0u && g_ld32(g, kRowTexts) != 0u;
}

float ldf(Guest *g, std::uint32_t a) {
    float v;
    std::memcpy(&v, g_ptr(g, a, 4u), 4u);
    return v;
}

// As the dialog puts a part on a row's slot (main 0x088DA0A8, 0x088D9B84,
// 0x088D9AF4): one row below slot 0, the step from slot 1 to slot 0 carried on.
void below_slot0(Guest *g, std::uint32_t parts, std::uint32_t child) {
    const std::uint32_t frame = g_ld32(g, parts + 4u * kFrame), part = g_ld32(g, parts + 4u * child);
    if (frame == 0u || part == 0u) return;
    const std::uint32_t buffer = g_push(g, 0xA0u);
    const std::uint32_t slot0 = buffer, colour = buffer + 0x40u, slot1 = buffer + 0x50u, spare = buffer + 0x90u;
    g_call4(g, kLocator, frame, 0u, slot0, colour);
    g_call4(g, kLocator, frame, 1u, slot1, spare);
    for (std::uint32_t i = 0; i < 16u; ++i) {
        const float a = ldf(g, slot0 + 4u * i), b = ldf(g, slot1 + 4u * i);
        g_stf(g, slot0 + 4u * i, a + (a - b));
    }
    g_call2(g, kPartMatrix, part, slot0);
    g_call2(g, kPartColour, part, colour);
    g_pop(g, 0xA0u);
}

void set_visible(Guest *g, std::uint32_t text, bool visible) {
    if (text == 0u) return;
    const std::uint32_t flags = g_ld32(g, text + 0x10u);
    g_st32(g, text + 0x10u, visible ? flags | kTextVisible : flags & ~kTextVisible);
}

// A part moved to just after its layout's head, so that it is drawn after
// (over) everything but the head.
void draw_late(Guest *g, std::uint32_t layout, std::uint32_t part) {
    const std::uint32_t head = g_ld32(g, layout + kLayoutHead);
    if (head == 0u || head == part) return;
    const std::uint32_t before = g_ld32(g, part + kPartBefore), after = g_ld32(g, part + kPartAfter);
    if (before != 0u) g_st32(g, before + kPartAfter, after);
    if (after != 0u) g_st32(g, after + kPartBefore, before);
    else g_st32(g, layout + kLayoutTail, before);
    const std::uint32_t next = g_ld32(g, head + kPartAfter);
    g_st32(g, part + kPartBefore, head);
    g_st32(g, part + kPartAfter, next);
    g_st32(g, head + kPartAfter, part);
    if (next != 0u) g_st32(g, next + kPartBefore, part);
    else g_st32(g, layout + kLayoutTail, part);
}

void make_row(Guest *g, std::uint32_t w) {
    const std::uint32_t parts = w + kParts;
    if (g_ld32(g, parts + 4u * kRowPlate) != 0u || g_ld32(g, parts + 4u * kRowGlow) != 0u) {
        std::cout << "[labyrinth] parts 316 and 317 are taken; no \"Save run and exit\" row" << std::endl;
        return;
    }
    const std::uint32_t layout = g_ld32(g, w + kLayouts + 4u * kDialogLayout);
    if (layout == 0u) return;
    for (const std::uint32_t id : {kRowPlate, kRowGlow}) {
        const std::uint32_t part = g_call1(g, kPartClone, layout);
        g_st32(g, parts + 4u * id, part);
        if (part == 0u) return;
        g_call3(g, kPartAnimate, part, kPlateOut, 1u);
        below_slot0(g, parts, id);
    }
    // Animated and attached to the frame as the dialog does its own parts
    // (main 0x088D3CF0 with a layout of their own: part, animation, parent,
    // slot), which puts them among the parts drawn; then one row lower.
    std::uint32_t n = 0;
    for (const std::uint32_t id : {kRowPlate, kRowGlow}) {
        g_st16(g, kRowLayout + 8u * n, static_cast<std::uint16_t>(id));
        g_st16(g, kRowLayout + 8u * n + 2u, static_cast<std::uint16_t>(kPlateOut));
        g_st16(g, kRowLayout + 8u * n + 4u, static_cast<std::uint16_t>(kFrame));
        g_st16(g, kRowLayout + 8u * n + 6u, 0u);
        ++n;
    }
    g_st32(g, kRowLayout + 8u * n, 0xFFFFFFFFu);
    g_st32(g, kRowLayout + 8u * n + 4u, 0xFFFFFFFFu);
    g_call3(g, kAttachParts, w + kLayouts, parts, kRowLayout);
    below_slot0(g, parts, kRowPlate);
    below_slot0(g, parts, kRowGlow);
    g_call1(g, kPartHide, g_ld32(g, parts + 4u * kRowGlow));
    // A clone joins its layout's list at the tail, under the frame: drawn
    // over the frame instead, the glow under the plate as the rows have it.
    draw_late(g, layout, g_ld32(g, parts + 4u * kRowGlow));
    draw_late(g, layout, g_ld32(g, parts + 4u * kRowPlate));
    for (std::size_t i = 0;; ++i) {
        g_st16(g, kRowString + 2u * static_cast<std::uint32_t>(i), static_cast<std::uint8_t>(kRowLabel[i]));
        if (kRowLabel[i] == '\0') break;
    }
    const std::uint32_t label = g_call8(g, kTextFromString, g_ld32(g, kFont), 0u, kRowString, 0xFFFFFFFFu, 0u, 0u, 0u, 0u);
    std::uint32_t copy = 0u;
    if (label != 0u) {
        g_call1(g, kTextSetUp, label);
        copy = g_call1(g, kTextCopy, label);
        if (copy != 0u) g_call1(g, kTextSetUp, copy);
    }
    g_st32(g, kRowTexts, label);
    g_st32(g, kRowTexts + 4u, copy);
    // Both on the plate, as the dialog's text table puts a row's (text, flags,
    // part, slot): attached once, placed each frame (run_place_hand). The copy
    // first, as the game's table has it (117 before 114): drawn under the
    // label, it is the lit label's shadow.
    std::uint32_t t = 0;
    for (const std::uint32_t id : {1u, 0u}) {
        if (g_ld32(g, kRowTexts + 4u * id) == 0u) continue;
        g_st16(g, kRowTextTable + 8u * t, static_cast<std::uint16_t>(id));
        g_st16(g, kRowTextTable + 8u * t + 2u, static_cast<std::uint16_t>(kTextFlags));
        g_st16(g, kRowTextTable + 8u * t + 4u, static_cast<std::uint16_t>(kRowPlate));
        g_st16(g, kRowTextTable + 8u * t + 6u, 0u);
        ++t;
    }
    g_st32(g, kRowTextTable + 8u * t, 0xFFFFFFFFu);
    g_st32(g, kRowTextTable + 8u * t + 4u, 0x0000FFFFu);
    g_call4(g, kAttachTexts, parts, kRowTexts, kRowTextTable, 1u);
    set_visible(g, label, true);
    set_visible(g, copy, false);
    if (state().trace) std::cout << "[labyrinth] \"Save run and exit\" row made" << std::endl;
}

// The fourth row lit or put out, as menu 0x089FB174 does a row.
void light_row(Guest *g, std::uint32_t parts, bool lit) {
    g_call3(g, kPartAnimate, g_ld32(g, parts + 4u * kRowPlate), lit ? kPlateLit : kPlateOut, 1u);
    g_call1(g, lit ? kPartShow : kPartHide, g_ld32(g, parts + 4u * kRowGlow));
    const std::uint32_t copy = g_ld32(g, kRowTexts + 4u);
    if (copy != 0u) g_call1(g, lit ? kTextShow : kTextHide, copy);
}

bool fourth_chosen(Guest *g, std::uint32_t w) { return g_ld32(g, w + kDialogCursor + 4u) == kRow; }

// The fourth row chosen, as menu 0x089FB324 does the chosen row: the hand on
// it and its texts on its plate.
void place_fourth(Guest *g, std::uint32_t w) {
    const std::uint32_t parts = w + kParts;
    const std::uint32_t label = g_ld32(g, kRowTexts), copy = g_ld32(g, kRowTexts + 4u);
    below_slot0(g, parts, kHand);
    g_call4(g, kTextOnPart, parts, kRowPlate, 1u, label);
    if (copy != 0u) g_call4(g, kTextOnPart, parts, kRowPlate, 0u, copy);
}

// menu 0x089FB174 (object, parts): the chosen row lit, the others put out.
// The fourth chosen: the game's three put out as it puts out a row (its
// plate, glow and lit copy, then the texts placed by the question's table),
// and the fourth lit.
void run_highlight(Guest *g, const decomp::CallState &in, GuestRegs &) {
    const std::uint32_t w = dialog_work(g);
    if (!row_made(g, w) || !fourth_chosen(g, w)) {
        GuestRegs regs = arguments_of(in);
        decomp::call_original(g, kHighlight, regs);
        if (row_made(g, w)) light_row(g, w + kParts, false);
        return;
    }
    const std::uint32_t parts = w + kParts;
    for (std::uint32_t i = 0; i < 3u; ++i) {
        g_call3(g, kPartAnimate, g_ld32(g, parts + 4u * (kFirstPlate + i)), kPlateOut, 1u);
        const std::uint32_t copy = g_ld32(g, w + kTexts + 4u * (kFirstCopy + i));
        if (copy != 0u) g_call1(g, kTextHide, copy);
        g_call1(g, kPartHide, g_ld32(g, parts + 4u * (kFirstGlow + i)));
    }
    const std::uint32_t kind = g_ld32(g, w + kDialogKind);
    g_call3(g, kPlaceTexts, parts, w + kTexts, g_ld32(g, kKinds + kKindSize * kind + kKindTexts));
    light_row(g, parts, true);
    g_call3(g, kPlaceTexts, parts, kRowTexts, kRowTextTable);
    place_fourth(g, w);
}

// menu 0x089FB324 (object, parts), each frame: the hand on the chosen row and
// its texts on its plate (the fourth's here instead of the game's); the
// fourth row kept below the frame's slot 0 and its texts on it.
void run_place_hand(Guest *g, const decomp::CallState &in, GuestRegs &) {
    const std::uint32_t w = dialog_work(g);
    const bool made = row_made(g, w);
    const bool fourth = made && fourth_chosen(g, w);
    if (!fourth) {
        GuestRegs regs = arguments_of(in);
        decomp::call_original(g, kPlaceHand, regs);
    }
    if (!made) return;
    const std::uint32_t parts = w + kParts;
    below_slot0(g, parts, kRowPlate);
    below_slot0(g, parts, kRowGlow);
    // As the game's rows: placed by the table, then the chosen row's again.
    g_call3(g, kPlaceTexts, parts, kRowTexts, kRowTextTable);
    if (fourth) place_fourth(g, w);
    set_visible(g, g_ld32(g, kRowTexts), true);
    set_visible(g, g_ld32(g, kRowTexts + 4u), fourth);
}

// ---- The results of a run being saved ---------------------------------------
//
// "Exit without pitching a tent" shows the results (board state 11, menu
// 0x08A04AF8) until the player confirms them. Confirming (menu 0x08A04DD8..)
// fades the music out (main 0x0889F264 on the sound object at main
// 0x089D6C30, over main 0x088D4C5C's frames), sets the board's flags bit 1 and
// clears bit 4, and starts a white screen fade (main 0x08873D34, its colour by
// main 0x08873DB0) whose end (menu 0x089FE5D8) sets bit 4 again; with both
// bits the handler ends the run (the save), starts the autosave and leaves.
// For a run being saved the port confirms them on their first frame, from the
// handler's call to the results' update (menu 0x089F9C08).
//
// The results count up with a ticking sound (menu sound 21, its handle kept
// with the count, kCounts), which the count stops when it reaches its end
// (menu 0x089F26E0). The game takes a confirm
// only once the counts are done (work block +0x3238 bit 0x200); a press before
// that ends them at once (menu 0x089F9A78, from 0x08A04DD0), and so does the
// port before it confirms: without it, the sound went on for good in the
// start menu, one more each time a run was saved.
constexpr std::uint32_t kResultsUpdate = 0x089F9C08u;        // (object)
constexpr std::uint32_t kResultsUpdateFromResults = 0x08A04B18u;
constexpr std::uint32_t kEndCounts = 0x089F9A78u;            // (object)
constexpr std::uint32_t kResultsState = 11u;
constexpr std::uint32_t kConfirmed = 0x1u, kFadeDone = 0x4u, kSaving = 0x2000u;  // board flags
constexpr std::uint32_t kSoundObject = 0x089D6C30u;
constexpr std::uint32_t kFadeFrames = 0x088D4C5Cu;   // () -> frames
constexpr std::uint32_t kMusicFade = 0x0889F264u;    // (sound object, frames)
constexpr std::uint32_t kScreenFade = 0x08873D34u;   // f12 frames, (3, at the end, 0, 1, 2)
constexpr std::uint32_t kScreenFadeColour = 0x08873DB0u;  // (&rgba floats, 2)
constexpr std::uint32_t kFadeEnd = 0x089FE5D8u;      // menu: sets the board's flags bit 4

void confirm_results(Guest *g, std::uint32_t w) {
    const std::uint32_t frames = g_call1(g, kFadeFrames, 0u);
    g_call2(g, kMusicFade, g_ld32(g, kSoundObject), frames);
    g_st32(g, w + kBoardFlags, (g_ld32(g, w + kBoardFlags) | kConfirmed) & ~kFadeDone);
    const std::uint32_t fade = g_call1(g, kFadeFrames, 0u);
    GuestRegs regs{};
    regs.f[0] = static_cast<float>(static_cast<std::int32_t>(fade));
    regs.a[0] = 3u;
    regs.a[1] = kFadeEnd;
    regs.a[2] = 0u;
    regs.a[3] = 1u;
    regs.a[4] = 2u;
    g->call(g, kScreenFade, &regs);
    const std::uint32_t colour = g_push(g, 16u);
    for (std::uint32_t i = 0; i < 4u; ++i) g_stf(g, colour + 4u * i, 255.0f);
    g_call2(g, kScreenFadeColour, colour, 2u);
    g_pop(g, 16u);
}

// menu 0x089F9C08 (object): the results' update.
void run_results_update(Guest *g, const decomp::CallState &in, GuestRegs &) {
    GuestRegs regs = arguments_of(in);
    decomp::call_original(g, kResultsUpdate, regs);
    State &s = state();
    if (!s.saving || s.results_confirmed || in.gpr[31] != kResultsUpdateFromResults) return;
    const std::uint32_t w = work(g);
    if (w == 0u || g_ld32(g, w + kBoardState) != kResultsState) return;
    if ((g_ld32(g, w + kBoardFlags) & (kConfirmed | kSaving)) != 0u) return;
    s.results_confirmed = true;
    g_call1(g, kEndCounts, in.gpr[4]);  // calls this update again, from elsewhere
    confirm_results(g, w);
    if (s.trace)
        std::cout << "[labyrinth] the results confirmed for the run being saved; count sounds playing: "
                  << count_sounds(g, w) << std::endl;
}

// Without local versus: the three shared main functions, the original each
// time with the row's part.
void run_cursor(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    GuestRegs regs = arguments_of(in);
    regs.a[3] = dialog_last_row(g, in.gpr[4], in.gpr[31], in.gpr[7]);
    decomp::call_original(g, kCursor, regs);
    out.v0 = regs.v0;
}

void run_free_parts(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    dialog_parts_released(g, in.gpr[5], in.gpr[6]);
    GuestRegs regs = arguments_of(in);
    decomp::call_original(g, kFreeParts, regs);
    out.v0 = regs.v0;
}

void run_menu_sound(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    GuestRegs regs = arguments_of(in);
    regs.a[0] = dialog_sound(g, in.gpr[31], in.gpr[4]);
    decomp::call_original(g, kMenuSound, regs);
    out.v0 = regs.v0;
}

// ---- Research tools -----------------------------------------------------------

std::string summary(Guest *g) {
    std::ostringstream out;
    out << "mode block:";
    for (std::uint32_t i = 0; i < 0x18u; i += 4u) out << ' ' << hex(g_ld32(g, kModeBlock + i));
    const std::uint32_t w = work(g);
    out << "\nobject " << hex(g_ld32(g, kSingleton)) << " work " << hex(w);
    if (w != 0u)
        out << " board state " << hex(g_ld32(g, w + kBoardState)) << " flags " << hex(g_ld32(g, w + kBoardFlags));
    out << "\nsave root " << hex(root(g)) << " section " << hex(root(g) + kSection) << "\nboard buffer "
        << hex(g_ld32(g, kModeBlock + 0x10u)) << '\n';
    return out.str();
}

void dump(Guest *g, const std::string &name) {
    State &s = state();
    if (s.dump_dir.empty()) return;
    std::error_code ec;
    fs::create_directories(s.dump_dir, ec);
    const fs::path base = s.dump_dir / name;
    {
        std::ofstream ram(base.string() + ".ram", std::ios::binary);
        ram.write(reinterpret_cast<const char *>(g->ram), static_cast<std::streamsize>(g->ram_size));
    }
    const std::string text = summary(g);
    std::ofstream(base.string() + ".txt") << text;
    std::cout << "[labyrinth] dump " << name << "\n" << text << std::flush;
}

std::string next_name(const char *what) {
    char text[64];
    std::snprintf(text, sizeof text, "auto-%02d-%s", state().dumps++, what);
    return text;
}

// menu 0x089EF05C: the Labyrinth's entry mode, traced.
void run_set_mode(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    std::cout << "[labyrinth] entry mode " << in.gpr[5] << " param " << static_cast<std::int32_t>(in.gpr[6])
              << " from " << hex(in.gpr[31]) << std::endl;
    GuestRegs regs = arguments_of(in);
    decomp::call_original(g, kSetMode, regs);
    out.v0 = regs.v0;
    out.v1 = regs.v1;
    dump(g, next_name(("mode" + std::to_string(in.gpr[5])).c_str()));
}

// main 0x088CB054, from the Labyrinth leaving the board: traced.
void run_after_leave(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    GuestRegs regs = arguments_of(in);
    decomp::call_original(g, kAfterLeave, regs);
    out.v0 = regs.v0;
    out.v1 = regs.v1;
    if (in.gpr[31] != kLeaveBoard) return;
    std::cout << "[labyrinth] left the board" << std::endl;
    dump(g, next_name("leave"));
}

// The board's state word and every byte of the board block that changed
// since the board last asked for the pad.
void watch_board(Guest *g, std::uint32_t caller) {
    static std::uint32_t last_state = 0xFFFFFFFFu;
    static std::vector<std::uint8_t> last_board;
    if (caller < kCodeStart || caller >= kCodeEnd) return;
    const std::uint32_t w = work(g);
    if (w == 0u) return;
    const std::uint32_t board_state = g_ld32(g, w + kBoardState);
    if (board_state != last_state) {
        std::cout << "[labyrinth] board state " << static_cast<std::int32_t>(last_state) << " -> " << board_state
                  << " flags " << hex(g_ld32(g, w + kBoardFlags)) << std::endl;
        last_state = board_state;
    }
    const std::vector<std::uint8_t> board = read(g, w + kBoard, rules::kBoardSize);
    if (last_board.size() == board.size() && last_board != board) {
        std::ostringstream out;
        out << "[labyrinth] board:";
        int shown = 0;
        for (std::size_t i = 0; i < board.size() && shown < 24; ++i) {
            if (board[i] == last_board[i]) continue;
            char t[32];
            std::snprintf(t, sizeof t, " +%03zX %02X>%02X", i, last_board[i], board[i]);
            out << t;
            ++shown;
        }
        std::cout << out.str() << std::endl;
    }
    last_board = board;
}

// main 0x088729A0, the logical pad, asked for every frame: the board watched,
// and pokes and dumps on request.
void run_logical_pad(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    GuestRegs regs = arguments_of(in);
    decomp::call_original(g, kLogicalPad, regs);
    out.v0 = regs.v0;
    watch_board(g, in.gpr[31]);
    State &s = state();
    if (s.dump_dir.empty()) return;
    const Clock::time_point now = Clock::now();
    if (now - s.last_check < std::chrono::milliseconds(200)) return;
    s.last_check = now;
    std::error_code ec;
    const fs::path poke = s.dump_dir / "poke.req";
    if (fs::exists(poke, ec)) {
        // OFFSET VALUE: a board block word. @ADDRESS VALUE [WIDTH]: guest
        // memory, WIDTH 1, 2 or 4 bytes (4 if left out).
        std::ifstream lines(poke);
        std::string line;
        const std::uint32_t w = work(g);
        while (std::getline(lines, line)) {
            std::istringstream fields(line);
            std::string offset, value;
            int width = 4;
            if (!(fields >> offset >> value)) continue;
            fields >> width;
            const bool absolute = offset[0] == '@';
            const std::uint32_t at = static_cast<std::uint32_t>(std::stoul(offset.substr(absolute ? 1u : 0u), nullptr, 16));
            const std::uint32_t v = static_cast<std::uint32_t>(std::stoul(value, nullptr, 16));
            if (absolute && in_ram(g, at, 4u)) {
                if (width == 1) g_st8(g, at, static_cast<std::uint8_t>(v));
                else if (width == 2) g_st16(g, at, static_cast<std::uint16_t>(v));
                else g_st32(g, at, v);
                std::cout << "[labyrinth] poke " << hex(at) << " = " << hex(v) << " (" << width << ")" << std::endl;
            } else if (!absolute && w != 0u && at + 4u <= rules::kBoardSize) {
                g_st32(g, w + kBoard + at, v);
                std::cout << "[labyrinth] poke board +" << hex(at) << " = " << hex(v) << std::endl;
            }
        }
        lines.close();
        fs::remove(poke, ec);
    }
    const fs::path request = s.dump_dir / "dump.req";
    if (!fs::exists(request, ec)) return;
    std::string name;
    std::getline(std::ifstream(request), name);
    fs::remove(request, ec);
    while (!name.empty() && (name.back() == '\r' || name.back() == ' ')) name.pop_back();
    if (name.empty()) name = next_name("request");
    dump(g, name);
}

// ---- Install -------------------------------------------------------------------

struct Install {
    Install() {
        State &s = state();
        s.enabled = !flag("D012_NO_LABYRINTH_SAVE");
        s.test_save_on_exit = s.enabled && flag("D012_TEST_LABYRINTH_SAVE_ON_EXIT");
        s.trace = flag("D012_TRACE_LABYRINTH");
        if (const char *dir = std::getenv("D012_LABYRINTH_DUMP_DIR"); dir != nullptr && *dir != '\0') {
            s.dump_dir = dir;
            s.trace = true;
        }
        std::vector<decomp::Override> overrides;
        if (s.enabled) {
            overrides.push_back({kEndRun, "labyrinth_end_run", decomp::Module::Main, decomp::Returns::Integer, &run_end_run});
            overrides.push_back({kStartCharacterSelect, "labyrinth_start_character_select", decomp::Module::MenuOverlay,
                                 decomp::Returns::Integer, &run_start_character_select});
            overrides.push_back({kHighlight, "labyrinth_dialog_highlight", decomp::Module::MenuOverlay,
                                 decomp::Returns::Nothing, &run_highlight});
            overrides.push_back({kPlaceHand, "labyrinth_dialog_place_hand", decomp::Module::MenuOverlay,
                                 decomp::Returns::Nothing, &run_place_hand});
            overrides.push_back({kResultsUpdate, "labyrinth_results_update", decomp::Module::MenuOverlay,
                                 decomp::Returns::Nothing, &run_results_update});
            // The local versus rows override these and call the row's part
            // from them (d012_versus_menu.cpp).
            if (!versus::enabled()) {
                overrides.push_back({kCursor, "labyrinth_cursor", decomp::Module::Main, decomp::Returns::Integer, &run_cursor});
                overrides.push_back({kFreeParts, "labyrinth_free_parts", decomp::Module::Main, decomp::Returns::Integer,
                                     &run_free_parts});
                overrides.push_back({kMenuSound, "labyrinth_menu_sound", decomp::Module::Main, decomp::Returns::Integer,
                                     &run_menu_sound});            }
        }
        if (s.trace) {
            overrides.push_back({kSetMode, "labyrinth_set_mode", decomp::Module::MenuOverlay, decomp::Returns::Integer64,
                                 &run_set_mode});
            overrides.push_back({kAfterLeave, "labyrinth_after_leave", decomp::Module::Main, decomp::Returns::Integer64,
                                 &run_after_leave});
            overrides.push_back({kLogicalPad, "labyrinth_logical_pad", decomp::Module::Main, decomp::Returns::Integer,
                                 &run_logical_pad});
        }
        static std::vector<decomp::Override> kept;
        kept = std::move(overrides);
        decomp::add_overrides(kept.data(), kept.size(), !kept.empty());
        if (!s.enabled) std::cout << "[labyrinth] D012_NO_LABYRINTH_SAVE: runs are not saved" << std::endl;
        if (s.trace)
            std::cout << "[labyrinth] tracing" << (s.dump_dir.empty() ? "" : ", dumps in " + s.dump_dir.string())
                      << std::endl;
    }
} install;

} // namespace

bool enabled() { return state().enabled; }

std::uint32_t dialog_last_row(Guest *g, std::uint32_t cursor, std::uint32_t caller, std::uint32_t last) {
    if (!state().enabled || caller != kCursorFromDialog) return last;
    const std::uint32_t w = dialog_work(g);
    if (w == 0u || cursor != w + kDialogCursor) return last;
    make_row(g, w);
    return row_made(g, w) ? kRow : last;
}

void dialog_parts_released(Guest *g, std::uint32_t parts, std::uint32_t table) {
    if (table != kDialogPartsTable) return;
    const std::uint32_t w = work(g);
    if (w == 0u || parts != w + kParts || g_ld32(g, parts + 4u * kRowPlate) == 0u) return;
    for (const std::uint32_t id : {kRowPlate, kRowGlow}) {
        const std::uint32_t part = g_ld32(g, parts + 4u * id);
        if (part != 0u) g_call1(g, kPartFree, part);
        g_st32(g, parts + 4u * id, 0u);
    }
    for (std::uint32_t i = 0; i < 2u; ++i) {
        const std::uint32_t text = g_ld32(g, kRowTexts + 4u * i);
        if (text != 0u) g_call1(g, kTextFree, text);
        g_st32(g, kRowTexts + 4u * i, 0u);
    }
}

std::uint32_t dialog_sound(Guest *g, std::uint32_t caller, std::uint32_t sound) {
    if (caller != kSoundFromDialog) return sound;
    const std::uint32_t w = dialog_work(g);
    if (!row_made(g, w) || g_ld32(g, w + kDialogCursor + 4u) != kRow) return sound;
    // The dialog reads the row back after the sound: the exit without a tent.
    g_st32(g, w + kDialogCursor + 4u, 1u);
    save_on_exit(g);
    return 1u;  // the sound of the other ways out
}

void install(portablekit::HleRegistrar &hle) {
    if (!state().enabled) return;
    // sceDisplayWaitVblankStartCB and sceDisplayWaitVblankStart.
    for (const std::uint32_t nid : {0x46F186C3u, 0x984C27E7u}) {
        const portablekit::HleFunction previous = hle.bound_function("sceDisplay", nid);
        if (!previous) continue;
        hle.bind("sceDisplay", nid, [previous](psprecomp::Runtime &rt, psprecomp::AllegrexContext &ctx) {
            before_vblank_wait(rt, ctx);
            previous(rt, ctx);
        });
    }
}

void save_on_exit(Guest *g) {
    State &s = state();
    s.saving = true;
    s.results_confirmed = false;
    remember_pp(g, s);
    std::cout << "[labyrinth] saving the run on the way out" << std::endl;
}

} // namespace d012::labyrinth
