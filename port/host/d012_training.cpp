// Training mode (docs/port/training-mode.md).
//
// The mode (section 7.3 steps 1 and 2): Training is a Quick Battle (1-on-1)
// chosen from its Battle Mode row (d012_versus_menu.cpp). Here: its switch
// and its flag, the endless battle, and Training's rows in the game's own
// pause with the way out of a fight (the game's Forfeit, pressed for the
// player).
//
// The endless battle. The hit that knocks a fighter out decides it there and
// then: both fighters stop taking input or AI (fighter +0x380 gets bit 1) and,
// a frame later, the battle update asks the winner decision (battle
// 0x08B09D88) to start the final blow. Giving the HP back at the next pad read
// is too late (run t1: the battle still ended), and skipping only the winner
// decision leaves both fighters standing for good (run t2). So, as the
// feature set has it for HP on Normal (3.4), a knockout resets the fight: a
// snapshot of the battle is saved as the fight starts (the first pad read
// where both fighters have left the intro's pose, motion 1110 at +0x180, for
// another one), and the winner decision in a Training battle loads it
// instead (knockout()). A forfeit still ends the battle: it is the Training
// menu's way out (Change fighters, Exit Training).
//
// The checks of section 7.2, for working on the mode:
//
//   D012_TRACE_TRAINING=1  logs both fighters at each game pad read in a
//       battle, whenever a traced field changes (positions alone every 15
//       reads): positions at +0x80 and +0x30, facing, the status block, the
//       state record, the status bytes +0x190.., the flag words +0x380..,
//       motion ids at +0x540 and +0x180, the attack record, the hit mask,
//       the AI mode and the battle's phase.
//   D012_TRAINING_RESET_TEST=N  saves a snapshot N reads after the fight
//       starts (phase 0 with both fighters) and loads it back at each press
//       of Select, logging how long each took: Reset by snapshot with the
//       picture and sound on.
//   D012_TRAINING_CMD=FILE  test commands, one per line, read from FILE (then
//       deleted) every 10 reads (the fighters' ones in a battle only): place D (player 1 D units from
//       player 2, on its side), swap (positions and facings), save, load,
//       brave1|brave2 N (+0x14 short), ex1|ex2 F, assist1|assist2 F (floats),
//       dmg1|dmg2 N, find16|find32 N and findf F (addresses in user RAM that
//       hold N, at most 48), peek ADDR (8 words), peekf ADDR (8 floats),
//       poke ADDR HEX and pokef ADDR FLOAT (a word), orp PTR MASK (the word PTR
//       points to gets MASK's bits; e.g. orp 089D726C 400000, the save's flag
//       for four Battle Mode rows).
#include "d012_training.hpp"

#include "d012_combo_moves.hpp"
#include "d012_decomp_harness.hpp"
#include "d012_input.hpp"
#include "d012_versus.hpp"
#include "hle/hle_common.hpp"
#include "portablekit/hle_extension.hpp"
#include "install/user_data.hpp"
#include "snapshot.hpp"
#include "psprecomp/runtime.hpp"

#if defined(PORTABLEKIT_HAS_RENDERER)
#include "d012_button_prompts.hpp"
#include "imgui.h"
#include "input/bindings.hpp"
#include "ui/ui.hpp"
#endif

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace d012::training {
namespace {

using Clock = std::chrono::steady_clock;
namespace ext = portablekit::hle_extension;

constexpr std::uint32_t kSceCtrlReadBufferPositive = 0x1F803938u;
// FIELD: the battle manager; +0x38 player 1's fighter, +0x3C player 2's,
// +0x4C the mode (4 Quick Battle).
constexpr std::uint32_t kBattleManager = 0x089D6A10u;
// *(battle 0x08B0CF20) + 8: the phase (0 fighting, 1-3 the final blow, ...).
constexpr std::uint32_t kFlow = 0x08B0CF20u;
constexpr std::uint32_t kSelect = 0x0001u;
// battle 0x08B09D88 (flow, won, forfeit, menu, ...): the winner decision.
constexpr std::uint32_t kWinnerDecision = 0x08B09D88u;
// A fighter's motion id (s16 at +0x180): 1110 the battle intro's pose.
constexpr std::uint32_t kMotion = 0x180u;
constexpr std::int32_t kIntroPose = 1110;

bool ram(std::uint32_t a) { return a >= 0x08800000u && a < 0x0A000000u; }

bool env_on(const char *name) {
    const char *v = std::getenv(name);
    return v != nullptr && *v != '\0' && std::strcmp(v, "0") != 0;
}

bool tracing() {
    static const bool on = env_on("D012_TRACE_TRAINING");
    return on;
}

unsigned reset_test_reads() {
    static const unsigned n = [] {
        const char *v = std::getenv("D012_TRAINING_RESET_TEST");
        return v != nullptr ? static_cast<unsigned>(std::strtoul(v, nullptr, 10)) : 0u;
    }();
    return n;
}

float as_float(std::uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, sizeof f);
    return f;
}

std::uint32_t as_bits(float f) {
    std::uint32_t bits;
    std::memcpy(&bits, &f, sizeof bits);
    return bits;
}

enum class Leave { None, Exit, Change };

// The battle music's player, as the snapshot's load sees it (see keep_music).
struct Music {
    bool playing = false;
    std::uint32_t player = 0;  // its ATRAC player in the sound library
    std::int32_t id = -1;      // its ATRAC id
    std::uint32_t file = 0;    // the stream's open file
    bool reading = false;      // a read of the stream is on
};
enum class Page { Top, Opponent, Cpu, Gauges, YourGauges, TheirGauges, Display, Moves, MoveList, Leave };

struct State {
    bool chosen = false;
    // The Training menu and the way out of a fight.
    Leave leave = Leave::None;
    // The pause's page, and whether the port is filling its list again.
    Page page = Page::Top;
    bool rebuilding = false;
    // Since the list was last filled again: Cross or Circle not yet let go,
    // and the row it opened on.
    bool pause_held = false;
    std::int32_t pause_row = 0;
    // The opponent: raw pad 1 fed (and with what, for the input display), the
    // player's last motion, the dummy's press.
    bool fed = false;
    std::uint32_t fed_buttons = 0;
    std::uint8_t fed_lx = 0x80u, fed_ly = 0x80u;
    std::int32_t player_motion = -1;
    std::uint32_t press = 0;
    unsigned press_reads = 0, jump_reads = 0, jump_wait = 0, calm_reads = 0;
    bool dummy_hit = false;
    std::uint32_t rng = 0x2545F491u;
    // The move list page shown: its rows' labels and help (UTF-16), and which
    // (0 your Bravery attacks, 1 your HP attacks, 2 and 3 the opponent's).
    std::vector<std::vector<std::uint16_t>> move_labels, move_helps;
    int move_page = 0;
    // The CPU's type the game picked for this fight (-1 until it starts).
    std::int32_t own_type = -1;
    // The gauges: reads with no hit's reaction, a set-once ask, each
    // fighter's build's maximum HP and whether Training wrote another, the
    // Assist gauge held from draining (-1 none).
    unsigned quiet_reads = 0;
    bool gauges_once = false;
    std::int32_t own_max[2] = {-1, -1};
    bool max_written[2] = {false, false};
    float assist_held[2] = {-1.0f, -1.0f};
    unsigned leave_reads = 0;  // reads since the way out was chosen
    // The fight's start, for the reset after a knockout.
    bool intro = false;  // the intro's pose seen in this fight
    std::shared_ptr<const portablekit::snapshot::State> start;
    bool want_start = false;
    // The music at the fight's start, and reads the save waited for its read.
    Music start_music;
    unsigned start_waits = 0;
    bool want_load_start = false;
    unsigned knockouts = 0;
    std::uint64_t reads = 0;
    std::uint64_t fight_reads = 0;  // reads since this fight's phase 0 began
    std::string last;               // the last traced line without positions
    std::uint64_t last_print = 0;
    std::uint32_t last_buttons = 0;
    // Select held at the last read, for a press of it (Reset), and reads
    // left of the camera's recentre Training presses after a swap.
    bool select_held = false;
    unsigned recentre_reads = 0;
    // Buttons held through a new start of the fight, kept from the game until
    // they are let go: player 1's, and Controller 2's.
    std::uint32_t held_through[2] = {0u, 0u};
    // The reset test.
    std::shared_ptr<const portablekit::snapshot::State> saved;
    bool want_save = false;
    bool want_restore = false;
    unsigned restores = 0;
};

State &state() {
    static State s;
    return s;
}

// One fighter's traced fields: `stable` changes only with the fighter's
// state, `moving` every frame it moves.
void describe(const psprecomp::GuestMemory &m, std::uint32_t f, std::string &stable, std::string &moving) {
    char text[512];
    const std::uint32_t s = m.load32(f + 0x52Cu);
    if (ram(s)) {
        std::snprintf(text, sizeof text, " lv %d dmg %d max %d w10 %08X brave %d/%d ex %.0f assist %.0f w20 %08X %08X %08X %08X",
                      static_cast<int>(m.load32(s)), static_cast<int>(m.load32(s + 0x08u)),
                      static_cast<int>(m.load32(s + 0x0Cu)), m.load32(s + 0x10u),
                      static_cast<int>(static_cast<std::int16_t>(m.load16(s + 0x14u))),
                      static_cast<int>(static_cast<std::int16_t>(m.load16(s + 0x16u))), as_float(m.load32(s + 0x18u)),
                      as_float(m.load32(s + 0x1Cu)), m.load32(s + 0x20u), m.load32(s + 0x24u), m.load32(s + 0x28u),
                      m.load32(s + 0x2Cu));
        stable += text;
    }
    const std::uint32_t rec = m.load32(f + 0x3A4u);
    const std::uint32_t ai = m.load32(f + 0x5C4u);
    std::snprintf(text, sizeof text, " st %d b190", ram(rec) ? static_cast<int>(m.load32(rec)) : -1);
    stable += text;
    for (std::uint32_t i = 0; i < 12u; ++i) {
        std::snprintf(text, sizeof text, "%s%02X", i % 4u == 0u ? " " : "", m.load8(f + 0x190u + i));
        stable += text;
    }
    std::snprintf(text, sizeof text,
                  " f380 %08X %08X %08X mo540 %d mo180 %d atk %08X hits %08X b5B0 %08X ai %d %d %d r12B4 %02X",
                  m.load32(f + 0x380u), m.load32(f + 0x384u), m.load32(f + 0x388u),
                  static_cast<int>(static_cast<std::int16_t>(m.load16(f + 0x540u))),
                  static_cast<int>(static_cast<std::int16_t>(m.load16(f + 0x180u))), m.load32(f + 0x101Cu),
                  m.load32(f + 0x6D8u), m.load32(f + 0x5B0u), ram(ai) ? static_cast<int>(m.load32(ai + 0x54u)) : -1,
                  ram(ai) ? static_cast<int>(m.load32(ai + 0x30u)) : -1, ram(ai) ? static_cast<int>(m.load32(ai + 0x34u)) : -1,
                  m.load8(f + 0x12B4u));
    stable += text;
    std::snprintf(text, sizeof text, " p80 %.1f %.1f %.1f p30 %.1f %.1f %.1f face %.2f %.2f %.2f yaw %.2f",
                  as_float(m.load32(f + 0x80u)), as_float(m.load32(f + 0x84u)), as_float(m.load32(f + 0x88u)),
                  as_float(m.load32(f + 0x30u)), as_float(m.load32(f + 0x34u)), as_float(m.load32(f + 0x38u)),
                  as_float(m.load32(f + 0x90u)), as_float(m.load32(f + 0x94u)), as_float(m.load32(f + 0x98u)),
                  as_float(m.load32(f + 0x9Cu)));
    moving += text;
}

void find(const psprecomp::GuestMemory &m, const std::string &kind, const std::string &text) {
    std::vector<std::uint32_t> hits;
    const std::uint32_t step = kind == "find16" ? 2u : 4u;
    const std::uint32_t want32 = kind == "findf" ? as_bits(std::stof(text))
                                                 : static_cast<std::uint32_t>(std::stol(text));
    for (std::uint32_t a = 0x08800000u; a < 0x0A000000u && hits.size() < 48u; a += step) {
        const bool hit = step == 2u ? m.load16(a) == (want32 & 0xFFFFu) : m.load32(a) == want32;
        if (hit) hits.push_back(a);
    }
    std::printf("[training] %s %s:", kind.c_str(), text.c_str());
    for (const std::uint32_t a : hits) std::printf(" %08X", a);
    std::printf("%s\n", hits.size() >= 48u ? " ..." : "");
}

void command(psprecomp::GuestMemory &m, State &t, std::uint32_t one, std::uint32_t two, const std::string &line) {
    std::istringstream in(line);
    std::string op;
    in >> op;
    const auto stat = [&](std::uint32_t f) { return m.load32(f + 0x52Cu); };
    const auto fighter = [&]() { return op.back() == '2' ? two : one; };
    const bool fighters = ram(one) && ram(two);
    if (op == "orp") {
        std::string pointer, mask;
        in >> pointer >> mask;
        const std::uint32_t at = m.load32(static_cast<std::uint32_t>(std::stoul(pointer, nullptr, 16)));
        if (ram(at)) m.store32(at, m.load32(at) | static_cast<std::uint32_t>(std::stoul(mask, nullptr, 16)));
    } else if (op == "peek") {
        std::string v;
        in >> v;
        const std::uint32_t a = static_cast<std::uint32_t>(std::stoul(v, nullptr, 16));
        std::printf("[training] peek %08X:", a);
        for (std::uint32_t k = 0; k < 8u; ++k) std::printf(" %08X", ram(a + 4u * k) ? m.load32(a + 4u * k) : 0u);
        std::printf("\n");
    } else if (op == "poke" || op == "pokef") {
        std::string where, value;
        in >> where >> value;
        const std::uint32_t a = static_cast<std::uint32_t>(std::stoul(where, nullptr, 16));
        if (ram(a))
            m.store32(a, op == "pokef" ? as_bits(std::stof(value)) : static_cast<std::uint32_t>(std::stoul(value, nullptr, 16)));
    } else if (op == "peekf") {
        std::string v;
        in >> v;
        const std::uint32_t a = static_cast<std::uint32_t>(std::stoul(v, nullptr, 16));
        std::printf("[training] peekf %08X:", a);
        for (std::uint32_t k = 0; k < 8u; ++k) std::printf(" %.2f", ram(a + 4u * k) ? as_float(m.load32(a + 4u * k)) : 0.0f);
        std::printf("\n");
    } else if (op == "find16" || op == "find32" || op == "findf") {
        std::string v;
        in >> v;
        find(m, op, v);
    } else if (!fighters) {
        std::printf("[training] '%s' needs a battle\n", line.c_str());
        return;
    } else if (op == "place") {
        float d = 3.0f;
        in >> d;
        float p1[3], p2[3];
        for (std::uint32_t k = 0; k < 3u; ++k) {
            p1[k] = as_float(m.load32(one + 0x80u + 4u * k));
            p2[k] = as_float(m.load32(two + 0x80u + 4u * k));
        }
        const float dx = p1[0] - p2[0], dz = p1[2] - p2[2];
        const float len = std::sqrt(dx * dx + dz * dz);
        const float ux = len > 0.01f ? dx / len : 0.0f, uz = len > 0.01f ? dz / len : 1.0f;
        m.store32(one + 0x80u, as_bits(p2[0] + ux * d));
        m.store32(one + 0x84u, as_bits(p2[1]));
        m.store32(one + 0x88u, as_bits(p2[2] + uz * d));
    } else if (op == "swap") {
        for (const std::uint32_t off : {0x80u, 0x84u, 0x88u, 0x90u, 0x94u, 0x98u, 0x9Cu}) {
            const std::uint32_t a = m.load32(one + off), b = m.load32(two + off);
            m.store32(one + off, b);
            m.store32(two + off, a);
        }
    } else if (op == "save") {
        t.want_save = true;
    } else if (op == "load") {
        if (t.saved) t.want_restore = true;
    } else if (op == "brave1" || op == "brave2") {
        int v = 0;
        in >> v;
        m.store16(stat(fighter()) + 0x14u, static_cast<std::uint16_t>(v));
    } else if (op == "ex1" || op == "ex2" || op == "assist1" || op == "assist2") {
        float v = 0.0f;
        in >> v;
        m.store32(stat(fighter()) + (op[0] == 'e' ? 0x18u : 0x1Cu), as_bits(v));
    } else if (op == "dmg1" || op == "dmg2") {
        int v = 0;
        in >> v;
        m.store32(stat(fighter()) + 0x08u, static_cast<std::uint32_t>(v));
    } else {
        std::printf("[training] unknown command '%s'\n", line.c_str());
        return;
    }
    std::printf("[training] did '%s' at read %llu\n", line.c_str(), static_cast<unsigned long long>(t.reads));
    std::fflush(stdout);
}

void commands(psprecomp::GuestMemory &m, State &t, std::uint32_t one, std::uint32_t two) {
    static const char *file = std::getenv("D012_TRAINING_CMD");
    if (file == nullptr || *file == '\0' || t.reads % 10u != 0u) return;
    std::error_code error;
    if (!std::filesystem::exists(file, error)) return;
    std::vector<std::string> lines;
    {
        std::ifstream in(file);
        for (std::string line; std::getline(in, line);) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (!line.empty()) lines.push_back(line);
        }
    }
    std::filesystem::remove(file, error);
    for (const std::string &line : lines) command(m, t, one, two, line);
}

std::int32_t motion(const psprecomp::GuestMemory &m, std::uint32_t fighter) {
    return static_cast<std::int16_t>(m.load16(fighter + kMotion));
}

// The fight's start, for the reset after a knockout: the intro's pose marks a
// new fight (a battle's first, or a rematch's), and the first read where both
// fighters have left it saves the snapshot.
void watch_start(const psprecomp::GuestMemory &m, State &t, std::uint32_t one, std::uint32_t two, int phase) {
    if (!active() || !ram(one) || !ram(two)) {
        if (t.start || t.intro) std::printf("[training] the fight's snapshot dropped\n");
        t.intro = false;
        t.start.reset();
        t.want_start = false;
        return;
    }
    const std::int32_t a = motion(m, one), b = motion(m, two);
    if (a == kIntroPose || b == kIntroPose) {
        if (t.start) std::printf("[training] a new fight: its snapshot will be saved again\n");
        t.intro = true;
        t.start.reset();
        return;
    }
    if (t.intro && !t.start && !t.want_start && phase == 0 && a >= 0 && b >= 0) {
        t.want_start = true;
        t.intro = false;
        // The CPU's type as the game picked it (the AI's +0x30, below), for
        // CPU type Random.
        const std::uint32_t ai = m.load32(two + 0x5C4u);
        t.own_type = ram(ai) ? static_cast<std::int32_t>(m.load32(ai + 0x30u)) : -1;
        // Each fighter's maximum HP from its build, for Max HP Normal.
        for (int side = 0; side < 2; ++side) {
            const std::uint32_t status = m.load32((side == 0 ? one : two) + 0x52Cu);
            t.own_max[side] = ram(status) ? static_cast<std::int32_t>(m.load32(status + 0x0Cu)) : -1;
            t.max_written[side] = false;
        }
    }
}

// ---- Training's rows in the game's pause, and the way out (7.3 step 2) --------
//
// The battle's pause (Start: PAUSED, Return to Game, Retry, Forfeit) is the
// game's list widget (main 0x088D7xxx) on the battle manager: the pause at
// FIELD +0x200, its list at +0x230. Battle 0x08B1EBE8 (pause, pad, row)
// clears the list, adds the rows the battle's mode has (main 0x088D72E8:
// list, row id, help message, two callbacks, a flag; seven rows at most),
// finishes it (main 0x088D73B4) and opens it on `row`. A row's label is the
// message of its id, its help the message given (main 0x088D8FD0 makes the
// label through main 0x0887A3C8). Battle 0x08B1F538 answers a choice: it asks
// the list's status (main 0x088D75D4: 1 chosen, 2 backed out) and the chosen
// id (main 0x088D75F0), and acts on it: 0 back to the fight, 2 the forfeit
// question, any id it does not know a retry.
//
// In a Training battle (docs/port/training-mode.md 7.3 step 2):
//   - the list is given Training's rows as it is finished: Return to Game,
//     Retry, then Training's own (ids from 0x80), whose labels and help are
//     texts the port makes from its own strings (run_label);
//   - Retry starts the fight again from its snapshot, at once, and closes the
//     pause; Change fighters and Exit Training answer as Forfeit does (the
//     game's question), and the way out goes on from there (run_selected).

// The PSP's buttons in a pad sample (16 bytes each from the buffer: +4 the
// buttons, +8 and +9 the stick).
constexpr std::uint32_t kSample = 16u;
constexpr std::uint32_t kCircle = 0x2000u, kCross = 0x4000u;

constexpr std::uint32_t kListAdd = 0x088D72E8u;
constexpr std::uint32_t kListFinish = 0x088D73B4u;
constexpr std::uint32_t kListSelected = 0x088D75F0u;
constexpr std::uint32_t kListStatus = 0x088D75D4u;
constexpr std::uint32_t kLabelLookup = 0x0887A3C8u;
constexpr std::uint32_t kTextCreate = 0x0887D868u;  // (text system, 0, UTF-16, -1, 0, 0, 0, 0) -> text
constexpr std::uint32_t kTextSetUp = 0x0887BA04u;
constexpr std::uint32_t kTextSystem = 0x089D6998u;
constexpr std::uint32_t kPauseBuild = 0x08B1EBE8u, kPauseBuildEnd = 0x08B1EBE8u + 2384u;
constexpr std::uint32_t kPauseChoice = 0x08B1F538u, kPauseChoiceEnd = 0x08B1F538u + 972u;
// Who asks for a list row's texts: main 0x088D8FD0 its label, main 0x088CD754
// the help line its help.
constexpr std::uint32_t kRowLabel = 0x088D8FD0u, kRowLabelEnd = 0x088D8FD0u + 368u;
constexpr std::uint32_t kHelpLine = 0x088CD754u, kHelpLineEnd = 0x088CD754u + 564u;
// main 0x088CCD50 (band): a band shown; the pause's AP Chance band is the one
// at FIELD +0xB0 (run p6: shown from battle 0x08B1DED8).
constexpr std::uint32_t kBandShow = 0x088CCD50u;
constexpr std::uint32_t kPauseList = 0x230u;  // on FIELD
constexpr std::uint32_t kPauseApBand = 0xB0u;  // on FIELD
// The game's rows: their ids.
constexpr std::int32_t kRowReturn = 0, kRowRetry = 1, kRowForfeit = 2;
// The pause's answer that ends the battle for the way out (below, run_end_battle).
constexpr std::uint32_t kLeaveEvent = 13u;

// ---- Training's settings (docs/port/training-mode.md 3.3, 3.4), kept in settings.ini ----

enum class Control { Dummy, Cpu, Controller2 };
enum class Stance { Stand, Jump };
enum class Defence { None, Block, Dodge, BlockAfterHit, DodgeAfterHit, Random };
enum class Strength { Minimal, VeryLow, Low, Average, High, VeryHigh, Maximum };
enum class CpuType { Random, Tactician, Valiant, Survivor, Cautious, Calm, Extreme, Conservative, Vicious };
// The gauges, for each fighter (3.4).
enum class Hp { Normal, Refill, Infinite };
enum class Refill { RightAway, ComboEnds, OnReset };
// Where the fighters start (3.6).
enum class Start { Normal, Swapped };
// What is drawn over the fight (3.5).
enum class Inputs { Off, You, Opponent, Both };
enum class Damage { On, Off };

struct Gauges {
    Hp hp = Hp::Normal;
    int max_hp = 0;   // kMaxHpValues
    int bravery = 0;  // kBraveryValues
    int ex = 0;       // Normal, Full, Empty
    int assist = 0;   // Normal, Level 1, Full, Empty, Does not drain
    Refill refill = Refill::RightAway;
};
constexpr int kExFull = 1, kExEmpty = 2;
constexpr int kAssistLevel1 = 1, kAssistFull = 2, kAssistEmpty = 3, kAssistNoDrain = 4;

struct Settings {
    Control control = Control::Dummy;
    Stance stance = Stance::Stand;
    Defence defence = Defence::None;
    Strength strength = Strength::Average;
    CpuType type = CpuType::Random;
    Gauges gauges[2];  // yours, the opponent's
    Start start = Start::Normal;
    Inputs inputs = Inputs::You;
    Damage damage = Damage::On;
};

constexpr const char *kControlNames[] = {"Dummy", "CPU", "Controller 2"};
constexpr const char *kControlKeys[] = {"dummy", "cpu", "controller2"};
constexpr const char *kControlHelps[] = {"A dummy that does only what this page says.", "The game's CPU fights you.",
                                         "A second controller plays the opponent."};
constexpr const char *kStanceNames[] = {"Stand", "Jump"};
constexpr const char *kStanceKeys[] = {"stand", "jump"};
constexpr const char *kStanceHelps[] = {"The dummy stays where it is.", "The dummy jumps again each time it lands."};
constexpr const char *kDefenceNames[] = {"None", "Block", "Dodge", "Block after a hit", "Dodge after a hit", "Random"};
constexpr const char *kDefenceKeys[] = {"none", "block", "dodge", "block_after_hit", "dodge_after_hit", "random"};
constexpr const char *kDefenceHelps[] = {"The dummy lets your attacks land.",
                                         "The dummy blocks your attacks.",
                                         "The dummy dodges your attacks.",
                                         "The dummy blocks once one of your hits lands.",
                                         "The dummy dodges once one of your hits lands.",
                                         "The dummy blocks, dodges or does nothing."};
constexpr const char *kStrengthNames[] = {"Minimal", "Very Low", "Low", "Average", "High", "Very High", "Maximum"};
constexpr const char *kStrengthKeys[] = {"minimal", "very_low", "low", "average", "high", "very_high", "maximum"};
constexpr const char *kStrengthHelps[] = {"The CPU plays at its weakest.", "The CPU plays very weakly.",
                                          "The CPU plays weakly.",         "The CPU plays as it usually does.",
                                          "The CPU plays well.",           "The CPU plays very well.",
                                          "The CPU plays at its best."};
// The set-up's TYPE (CPU) names, in its order.
constexpr const char *kTypeNames[] = {"Random", "Tactician", "Valiant",      "Survivor", "Cautious",
                                      "Calm",   "Extreme",   "Conservative", "Vicious"};
constexpr const char *kTypeKeys[] = {"random", "tactician", "valiant",      "survivor", "cautious",
                                     "calm",   "extreme",   "conservative", "vicious"};
constexpr const char *kTypeHelps[] = {"The CPU's type is the one the game picked.",
                                      "The CPU fights as the Tactician type.",
                                      "The CPU fights as the Valiant type.",
                                      "The CPU fights as the Survivor type.",
                                      "The CPU fights as the Cautious type.",
                                      "The CPU fights as the Calm type.",
                                      "The CPU fights as the Extreme type.",
                                      "The CPU fights as the Conservative type.",
                                      "The CPU fights as the Vicious type."};
constexpr const char *kHpNames[] = {"Normal", "Refill", "Infinite"};
constexpr const char *kHpKeys[] = {"normal", "refill", "infinite"};
constexpr const char *kHpHelps[] = {"HP as in a battle. A knockout fills it again.",
                                    "HP fills again at the refill time and never reaches 0.", "HP stays full."};
constexpr const char *kMaxHpNames[] = {"Normal", "1,000", "3,000", "5,000", "9,999"};
constexpr const char *kMaxHpKeys[] = {"normal", "1000", "3000", "5000", "9999"};
constexpr const char *kMaxHpHelps[] = {"The maximum HP of the fighter's build.", "The maximum HP is 1,000.",
                                       "The maximum HP is 3,000.", "The maximum HP is 5,000.",
                                       "The maximum HP is 9,999."};
constexpr std::int32_t kMaxHpValues[] = {0, 1000, 3000, 5000, 9999};
constexpr const char *kBraveryNames[] = {"Normal", "0", "100", "500", "1,000", "2,000", "5,000", "9,999"};
constexpr const char *kBraveryKeys[] = {"normal", "0", "100", "500", "1000", "2000", "5000", "9999"};
constexpr const char *kBraveryHelps[] = {"Bravery as in a battle.",
                                         "Bravery is set to 0 at the refill time.",
                                         "Bravery is set to 100 at the refill time.",
                                         "Bravery is set to 500 at the refill time.",
                                         "Bravery is set to 1,000 at the refill time.",
                                         "Bravery is set to 2,000 at the refill time.",
                                         "Bravery is set to 5,000 at the refill time.",
                                         "Bravery is set to 9,999 at the refill time."};
constexpr std::int32_t kBraveryValues[] = {-1, 0, 100, 500, 1000, 2000, 5000, 9999};
constexpr const char *kExNames[] = {"Normal", "Full", "Empty"};
constexpr const char *kExKeys[] = {"normal", "full", "empty"};
constexpr const char *kExHelps[] = {"The EX gauge as in a battle.", "The EX gauge fills at the refill time.",
                                    "The EX gauge empties at the refill time."};
constexpr const char *kAssistNames[] = {"Normal", "Level 1", "Full", "Empty", "Does not drain"};
constexpr const char *kAssistKeys[] = {"normal", "level1", "full", "empty", "no_drain"};
constexpr const char *kAssistHelps[] = {"The Assist gauge as in a battle.",
                                        "The Assist gauge is set to one level at the refill time.",
                                        "The Assist gauge fills at the refill time.",
                                        "The Assist gauge empties at the refill time.",
                                        "The Assist gauge does not drain over time."};
constexpr const char *kRefillNames[] = {"Right away", "When the combo ends", "Only on reset"};
constexpr const char *kRefillKeys[] = {"right_away", "combo_ends", "on_reset"};
constexpr const char *kRefillHelps[] = {"The gauges are set again at once.",
                                        "The gauges are set again once a combo ends.",
                                        "The gauges are set only when the fight starts again."};
constexpr const char *kStartNames[] = {"Normal", "Swapped"};
constexpr const char *kStartKeys[] = {"normal", "swapped"};
constexpr const char *kStartHelps[] = {"The fighters start where the stage puts them.",
                                       "The fighters start in each other's places."};
constexpr const char *kInputsNames[] = {"Off", "You", "Opponent", "Both"};
constexpr const char *kInputsKeys[] = {"off", "you", "opponent", "both"};
constexpr const char *kInputsHelps[] = {"No input display.", "Your inputs, on the left.",
                                        "The opponent's inputs, on the right (not the CPU's).",
                                        "Your inputs on the left, the opponent's on the right."};
constexpr const char *kDamageNames[] = {"On", "Off"};
constexpr const char *kDamageKeys[] = {"on", "off"};
constexpr const char *kDamageHelps[] = {"Your hits' Bravery and HP damage, at the top right.", "No damage info."};

// ---- Training's rows in the pause, on pages ------------------------------------
//
// Training's rows (ids from 0x80) and their help (from 0x9F) are past the
// messages the battle's lists use (0 to 0x5F), and are made only for the
// pause's own list: a label asked for one of its rows, a help asked for a
// help one of its rows has. A page is the same list, cleared and filled
// again while the pause stays open (battle 0x08B1EBE8 called again, as the
// game does after the forfeit question's NO): the Top page is the game's
// Return to Game and Retry with Training's rows after them; the other pages
// are Training's alone, with Back. A row's text follows its setting's value.
constexpr std::int32_t kRowChange = 0x80, kRowExit = 0x81, kRowOpponent = 0x82;
constexpr std::int32_t kRowControl = 0x83, kRowStance = 0x84, kRowDefence = 0x85, kRowStrength = 0x86, kRowType = 0x87;
constexpr std::int32_t kRowDefaults = 0x88, kRowBack = 0x89;
constexpr std::int32_t kRowGauges = 0x8A, kRowYourGauges = 0x8B, kRowTheirGauges = 0x8C;
constexpr std::int32_t kRowHp = 0x8D, kRowMaxHp = 0x8E, kRowBravery = 0x8F, kRowEx = 0x90, kRowAssist = 0x91;
constexpr std::int32_t kRowRefill = 0x92, kRowStart = 0x93;
constexpr std::int32_t kRowDisplay = 0x94, kRowLeave = 0x95, kRowInputs = 0x96, kRowDamage = 0x97;
constexpr std::int32_t kRowCpu = 0x98, kRowMoves = 0x99;
constexpr std::int32_t kRowMyBravery = 0x9A, kRowMyHp = 0x9B, kRowTheirBravery = 0x9C, kRowTheirHp = 0x9D;
constexpr std::int32_t kFirstRow = 0x80, kLastRow = 0x9D;
// A move list page's rows (one for each equipped attack, six at most) and
// their help.
constexpr std::int32_t kFirstMove = 0x100, kLastMove = 0x105, kFirstMoveHelp = 0x110, kLastMoveHelp = 0x115;
constexpr std::int32_t kHelpRetry = 0x9F;
constexpr std::int32_t kHelpOf = 0x20;  // a page row's help is its id + 0x20 (0xA0 to 0xBD)

// A setting's row. Its help has an id for each value (from `help`, all past
// the rows' own), as the help line asks again only when the id changes. A
// gauge's is set for the fighter of its page, kept in settings.ini as
// training.gauges.you.KEY and training.gauges.opponent.KEY.
struct Option {
    std::int32_t row;
    const char *label;
    const char *key;
    const char *const *names;
    const char *const *keys;
    const char *const *helps;
    int count;
    std::int32_t help;
    bool gauge;
};

#define D012_OPTION(row, label, key, list, help, gauge)                                                              \
    Option {                                                                                                         \
        row, label, key, k##list##Names, k##list##Keys, k##list##Helps,                                              \
            static_cast<int>(sizeof k##list##Names / sizeof k##list##Names[0]), help, gauge                         \
    }
constexpr Option kOptions[] = {
    D012_OPTION(kRowControl, "Opponent", "training.opponent", Control, 0xC0, false),
    D012_OPTION(kRowStance, "Stance", "training.stance", Stance, 0xC3, false),
    D012_OPTION(kRowDefence, "Defence", "training.defence", Defence, 0xC5, false),
    D012_OPTION(kRowStrength, "CPU strength", "training.cpu_strength", Strength, 0xCB, false),
    D012_OPTION(kRowType, "CPU type", "training.cpu_type", Type, 0xD2, false),
    D012_OPTION(kRowHp, "HP", "hp", Hp, 0xDB, true),
    D012_OPTION(kRowMaxHp, "Max HP", "max_hp", MaxHp, 0xDE, true),
    D012_OPTION(kRowBravery, "Bravery", "bravery", Bravery, 0xE3, true),
    D012_OPTION(kRowEx, "EX gauge", "ex", Ex, 0xEB, true),
    D012_OPTION(kRowAssist, "Assist gauge", "assist", Assist, 0xEE, true),
    D012_OPTION(kRowRefill, "Refill", "refill", Refill, 0xF3, true),
    D012_OPTION(kRowStart, "Start", "training.start", Start, 0xF6, false),
    D012_OPTION(kRowInputs, "Input display", "training.input_display", Inputs, 0xF8, false),
    D012_OPTION(kRowDamage, "Damage info", "training.damage_info", Damage, 0xFC, false),
};
#undef D012_OPTION
constexpr std::int32_t kLastHelp = 0xFD;
constexpr const char *kGaugeKeys[] = {"training.gauges.you.", "training.gauges.opponent."};

const Option *option_of_row(std::int32_t row) {
    for (const Option &o : kOptions)
        if (o.row == row) return &o;
    return nullptr;
}

const Option *option_of_help(std::int32_t help) {
    for (const Option &o : kOptions)
        if (help >= o.help && help < o.help + o.count) return &o;
    return nullptr;
}

// A setting's value, for side 0 (you) or 1 (the opponent) on a gauge's.
int value_of(const Settings &s, std::int32_t row, int side) {
    const Gauges &g = s.gauges[side & 1];
    switch (row) {
    case kRowControl: return static_cast<int>(s.control);
    case kRowStance: return static_cast<int>(s.stance);
    case kRowDefence: return static_cast<int>(s.defence);
    case kRowStrength: return static_cast<int>(s.strength);
    case kRowType: return static_cast<int>(s.type);
    case kRowHp: return static_cast<int>(g.hp);
    case kRowMaxHp: return g.max_hp;
    case kRowBravery: return g.bravery;
    case kRowEx: return g.ex;
    case kRowAssist: return g.assist;
    case kRowRefill: return static_cast<int>(g.refill);
    case kRowStart: return static_cast<int>(s.start);
    case kRowInputs: return static_cast<int>(s.inputs);
    case kRowDamage: return static_cast<int>(s.damage);
    default: return 0;
    }
}

void set_value(Settings &s, std::int32_t row, int side, int v) {
    Gauges &g = s.gauges[side & 1];
    switch (row) {
    case kRowControl: s.control = static_cast<Control>(v); break;
    case kRowStance: s.stance = static_cast<Stance>(v); break;
    case kRowDefence: s.defence = static_cast<Defence>(v); break;
    case kRowStrength: s.strength = static_cast<Strength>(v); break;
    case kRowType: s.type = static_cast<CpuType>(v); break;
    case kRowHp: g.hp = static_cast<Hp>(v); break;
    case kRowMaxHp: g.max_hp = v; break;
    case kRowBravery: g.bravery = v; break;
    case kRowEx: g.ex = v; break;
    case kRowAssist: g.assist = v; break;
    case kRowRefill: g.refill = static_cast<Refill>(v); break;
    case kRowStart: s.start = static_cast<Start>(v); break;
    case kRowInputs: s.inputs = static_cast<Inputs>(v); break;
    case kRowDamage: s.damage = static_cast<Damage>(v); break;
    default: break;
    }
}

std::string key_of(const Option &o, int side) { return o.gauge ? std::string(kGaugeKeys[side & 1]) + o.key : o.key; }

Settings load_settings() {
    Settings s;
    try {
        const std::filesystem::path dir = portablekit::install::user_data_directory();
        if (!std::filesystem::exists(dir / portablekit::install::kSettingsFile)) return s;
        const portablekit::install::SettingsEntries entries = portablekit::install::read_settings_file(dir);
        for (const Option &o : kOptions)
            for (int side = 0; side < (o.gauge ? 2 : 1); ++side)
                if (const auto f = entries.find(key_of(o, side)); f != entries.end())
                    for (int i = 0; i < o.count; ++i)
                        if (f->second == o.keys[i]) set_value(s, o.row, side, i);
    } catch (const std::exception &e) {
        std::fprintf(stderr, "[training] settings.ini not read: %s\n", e.what());
    }
    return s;
}

Settings &settings() {
    static Settings s = load_settings();
    return s;
}

void save_settings() {
    const Settings &s = settings();
    try {
        const std::filesystem::path dir = portablekit::install::user_data_directory();
        portablekit::install::SettingsEntries entries = portablekit::install::read_settings_file(dir);
        for (const Option &o : kOptions)
            for (int side = 0; side < (o.gauge ? 2 : 1); ++side) entries[key_of(o, side)] = o.keys[value_of(s, o.row, side)];
        portablekit::install::write_settings_file(dir, entries);
    } catch (const std::exception &e) {
        std::fprintf(stderr, "[training] settings.ini not written: %s\n", e.what());
    }
}

// The pages: their rows (seven at most, as the list takes), the page Back
// goes to, and the row it lands on there.
constexpr std::int32_t kTopRows[] = {kRowOpponent, kRowGauges, kRowDisplay, kRowMoves, kRowLeave};
constexpr std::int32_t kOpponentRows[] = {kRowControl, kRowStance, kRowDefence, kRowCpu, kRowStart, kRowDefaults, kRowBack};
constexpr std::int32_t kCpuRows[] = {kRowStrength, kRowType, kRowBack};
constexpr std::int32_t kMovesRows[] = {kRowMyBravery, kRowMyHp, kRowTheirBravery, kRowTheirHp, kRowBack};
constexpr std::int32_t kGaugesRows[] = {kRowYourGauges, kRowTheirGauges, kRowDefaults, kRowBack};
constexpr std::int32_t kFighterRows[] = {kRowHp, kRowMaxHp, kRowBravery, kRowEx, kRowAssist, kRowRefill, kRowBack};
constexpr std::int32_t kDisplayRows[] = {kRowInputs, kRowDamage, kRowDefaults, kRowBack};
constexpr std::int32_t kLeaveRows[] = {kRowChange, kRowExit, kRowBack};
constexpr std::size_t kMoveSlotsShown = 6u;

std::span<const std::int32_t> page_rows(Page page) {
    static std::int32_t move_rows[kMoveSlotsShown + 1];
    switch (page) {
    case Page::MoveList: {
        const std::size_t n = std::min(state().move_labels.size(), kMoveSlotsShown);
        for (std::size_t i = 0; i < n; ++i) move_rows[i] = kFirstMove + static_cast<std::int32_t>(i);
        move_rows[n] = kRowBack;
        return std::span<const std::int32_t>(move_rows, n + 1u);
    }
    case Page::Opponent: return kOpponentRows;
    case Page::Cpu: return kCpuRows;
    case Page::Moves: return kMovesRows;
    case Page::Gauges: return kGaugesRows;
    case Page::YourGauges:
    case Page::TheirGauges: return kFighterRows;
    case Page::Display: return kDisplayRows;
    case Page::Leave: return kLeaveRows;
    default: return kTopRows;
    }
}

Page parent_of(Page page, std::int32_t &row) {
    switch (page) {
    case Page::Opponent: row = kRowOpponent; return Page::Top;
    case Page::Gauges: row = kRowGauges; return Page::Top;
    case Page::YourGauges: row = kRowYourGauges; return Page::Gauges;
    case Page::TheirGauges: row = kRowTheirGauges; return Page::Gauges;
    case Page::Display: row = kRowDisplay; return Page::Top;
    case Page::Cpu: row = kRowCpu; return Page::Opponent;
    case Page::Moves: row = kRowMoves; return Page::Top;
    case Page::MoveList: row = kRowMyBravery + state().move_page; return Page::Moves;
    case Page::Leave: row = kRowLeave; return Page::Top;
    default: row = kRowOpponent; return Page::Top;
    }
}

// The fighter a gauge row is for: the page's.
int page_side(Page page) { return page == Page::TheirGauges ? 1 : 0; }

// The text of one of Training's messages, or none.
std::optional<std::string> pause_text(std::int32_t id, Page page) {
    const Settings &s = settings();
    if (const Option *o = option_of_row(id))
        return std::string(o->label) + ": " + o->names[value_of(s, id, page_side(page))];
    if (const Option *o = option_of_help(id)) return std::string(o->helps[id - o->help]);
    switch (id) {
    case kRowChange: return "Change fighters";
    case kRowExit: return "Exit Training";
    case kRowOpponent: return "Opponent";
    case kRowGauges: return "Gauges";
    case kRowYourGauges: return "Your gauges";
    case kRowTheirGauges: return "The opponent's gauges";
    case kRowDisplay: return "Display";
    case kRowLeave: return "Leave";
    case kRowCpu: return "CPU";
    case kRowMoves: return "Move list";
    case kRowMyBravery: return "Your Bravery attacks";
    case kRowMyHp: return "Your HP attacks";
    case kRowTheirBravery: return "The opponent's Bravery attacks";
    case kRowTheirHp: return "The opponent's HP attacks";
    case kRowDefaults: return "Restore defaults";
    case kRowBack: return "Back";
    case kHelpRetry: return "Start the fight again. Select does the same.";
    case kRowChange + kHelpOf: return "Leave this fight for the character select.";
    case kRowExit + kHelpOf: return "Leave Training for the Battle Mode menu.";
    case kRowOpponent + kHelpOf: return "Who plays the opponent, and what it does.";
    case kRowGauges + kHelpOf: return "HP, Bravery, EX and Assist, for each fighter.";
    case kRowYourGauges + kHelpOf: return "Your HP, Bravery, EX and Assist.";
    case kRowTheirGauges + kHelpOf: return "The opponent's HP, Bravery, EX and Assist.";
    case kRowDisplay + kHelpOf: return "The input display and damage info.";
    case kRowLeave + kHelpOf: return "Change fighters, or exit Training.";
    case kRowCpu + kHelpOf: return "The CPU's strength and type.";
    case kRowMoves + kHelpOf: return "The attacks each fighter has equipped.";
    case kRowMyBravery + kHelpOf: return "Your Bravery attacks and their commands.";
    case kRowMyHp + kHelpOf: return "Your HP attacks and their commands.";
    case kRowTheirBravery + kHelpOf: return "The opponent's Bravery attacks and their commands.";
    case kRowTheirHp + kHelpOf: return "The opponent's HP attacks and their commands.";
    case kRowDefaults + kHelpOf: return "Set this page back as it first was.";
    case kRowBack + kHelpOf: return "Back to the previous menu.";
    default: break;
    }
    return std::nullopt;
}

// A row's help message.
std::int32_t help_of(std::int32_t row, Page page) {
    if (row >= kFirstMove && row <= kLastMove) return kFirstMoveHelp + (row - kFirstMove);
    if (const Option *o = option_of_row(row)) return o->help + value_of(settings(), row, page_side(page));
    return row + kHelpOf;
}

// A message's string, in UTF-16 below the EBOOT, between the Battle Mode rows'
// tables (to 0x08801680), the lobby's string (0x08802000) and main's
// Labyrinth rows (0x08803800): a label's 0x40 bytes (30 rows from
// 0x08801800, to 0x08801F80), a help's 0x80 (one for each row's, whatever its
// value, then Retry's: 31 from 0x08802400, to 0x08803380), then the move list
// rows' (6 labels from 0x08803380, 6 helps from 0x08803500, to 0x08803800).
constexpr std::uint32_t kLabelStrings = 0x08801800u, kHelpStrings = 0x08802400u;
constexpr std::uint32_t kMoveLabelStrings = 0x08803380u, kMoveHelpStrings = 0x08803500u;

gaddr pause_string(std::int32_t id) {
    if (id >= kFirstMove && id <= kLastMove) return kMoveLabelStrings + static_cast<std::uint32_t>(id - kFirstMove) * 0x40u;
    if (id >= kFirstMoveHelp && id <= kLastMoveHelp)
        return kMoveHelpStrings + static_cast<std::uint32_t>(id - kFirstMoveHelp) * 0x80u;
    if (id >= kFirstRow && id <= kLastRow) return kLabelStrings + static_cast<std::uint32_t>(id - kFirstRow) * 0x40u;
    std::int32_t row = id - kHelpOf;
    if (const Option *o = option_of_help(id)) row = o->row;
    const std::uint32_t slot = id == kHelpRetry ? static_cast<std::uint32_t>(kLastRow - kFirstRow + 1)
                                                : static_cast<std::uint32_t>(row - kFirstRow);
    return kHelpStrings + slot * 0x80u;
}

GuestRegs regs_of(const decomp::CallState &in) {
    GuestRegs regs{};
    for (int i = 0; i < 8; ++i) regs.a[i] = in.gpr[4 + i];
    for (int i = 0; i < 4; ++i) regs.f[i] = in.fpr[12 + i];
    return regs;
}

bool from_range(const decomp::CallState &in, std::uint32_t begin, std::uint32_t end) {
    return in.gpr[31] >= begin && in.gpr[31] < end;
}

// The pause's list in a Training battle.
gaddr pause_list(Guest *g) {
    if (!active()) return 0u;
    const gaddr field = g_ld32(g, kBattleManager);
    return ram(field) ? field + kPauseList : 0u;
}

bool training_pause_list(Guest *g, gaddr list) { return list != 0u && list == pause_list(g); }

// The list's rows (list +0x5C): from +4, 0x44 bytes each (+8 the label's
// descriptor, +0x18 the id, +0x1C the help), the count at +0x1E0. Until the
// list opens a row is only these.
constexpr std::uint32_t kListRows = 0x5Cu, kListRowSize = 0x44u, kListRowId = 0x18u, kListRowHelp = 0x1Cu;
constexpr std::uint32_t kListRowLabel = 0x8u, kListRowBar = 0x4u;
// main 0x088D8A98 (row): its text let go; main 0x088DA060 (bar): a row's bar
// let go.
constexpr std::uint32_t kRowRelease = 0x088D8A98u, kBarRelease = 0x088DA060u;
constexpr std::uint32_t kListRowCount = 0x1E0u;
constexpr std::uint32_t kListMaxRows = 7u;

gaddr list_row(gaddr list, std::uint32_t i) { return list + kListRows + 4u + i * kListRowSize; }

// main 0x088D73B4 (list): the list finished. The pause's, in Training: on the
// Top page, Return to Game kept, Retry kept with help of Training's (it
// starts the fight again at once), Forfeit left out (Training's own rows
// leave through it), Training's rows added; on another page, its rows alone.
// A pause the game opens starts on the Top page.
void run_list_finish(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    const gaddr list = in.gpr[4];
    if (from_range(in, kPauseBuild, kPauseBuildEnd) && training_pause_list(g, list)) {
        State &t = state();
        if (!t.rebuilding) t.page = Page::Top;
        const gaddr counter = list + kListRows + kListRowCount;
        std::uint32_t count = g_ld32(g, counter);
        if (t.page == Page::Top) {
            if (count == 3u && g_ld32s(g, list_row(list, 0u) + kListRowId) == kRowReturn &&
                g_ld32s(g, list_row(list, 1u) + kListRowId) == kRowRetry &&
                g_ld32s(g, list_row(list, 2u) + kListRowId) == kRowForfeit) {
                count = 2u;
                g_st32(g, counter, count);
                g_st32(g, list_row(list, 1u) + kListRowHelp, static_cast<std::uint32_t>(kHelpRetry));
            }
        } else {
            count = 0u;
            g_st32(g, counter, count);
        }
        for (const std::int32_t id : page_rows(t.page))
            if (count++ < kListMaxRows)
                g_call8(g, kListAdd, list, static_cast<std::uint32_t>(id),
                        static_cast<std::uint32_t>(help_of(id, t.page)), 0u, 0u, 0u, 0u, 0u);
        // The rows past this page's, still drawn from the page before (the
        // list's clear only counts them out): their text and bar let go, as
        // the row's update does once the list is shut (main 0x088D8BF0).
        for (std::uint32_t i = std::min(count, kListMaxRows); i < kListMaxRows; ++i) {
            const gaddr row = list_row(list, i);
            const gaddr bar = g_ld32(g, row + kListRowBar);
            if (bar == 0u) continue;
            g_call1(g, kRowRelease, row);
            g_call1(g, kBarRelease, bar);
            g_st32(g, row + kListRowBar, 0u);
        }
    }
    GuestRegs regs = regs_of(in);
    decomp::call_original(g, kListFinish, regs);
    out.v0 = regs.v0;
}

// main 0x088CCD50 (band): a band shown. Not the pause's AP Chance band in a
// Training battle, which gives no AP.
void run_band_show(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    const gaddr field = active() ? g_ld32(g, kBattleManager) : 0u;
    if (ram(field) && in.gpr[4] == field + kPauseApBand) {
        out.v0 = 0u;
        return;
    }
    GuestRegs regs = regs_of(in);
    decomp::call_original(g, kBandShow, regs);
    out.v0 = regs.v0;
}

// ---- The move list (7.3 step 7) ---------------------------------------------------
//
// A fighter's equipped attacks, as the Abilities screen shows them: the per-
// player battle setup block (0x09AFB8A0 + side * 0x1060) holds the fighter's
// sets; the set in use is block +0x10 + block[0x773] * 0xC6, its first 12
// bytes the primary slots (one byte each, the ability's key; its id is the
// set's character, byte +0xB6, << 8 | key; 0xFF empty; the first form's row:
// Cecil's and Lightning's other forms are not read). Slots 0 to 5 are the
// Bravery attacks, 6 to 11 the HP attacks, each three on the ground and three
// in the air (the stick neutral, up, down), as on the Abilities screen (it
// draws the ground's up and down as toward the opponent and away from it). main 0x088B1D9C finds an ability's
// record in the game's table (system.bin ablt, 0x28 bytes): +0x02 its name's
// message, +0x0C its command, +0x16 Bravery (0) or HP (1), +0x17 ground (0) or
// air (1). Its name is the game's own: main 0x0887AFBC (messages, id, 0) on
// the ability names the game keeps at 0x09B49108 (main_lang.bin ability.bin)
// gives the string: in a plain table (USA) or an OFF4 one, the text after its
// length in bytes (a u16 or a u32 before it) with no end of its own; from a
// UTF-8 one, a copy ended by 0. The command is drawn with the game's button
// symbols (text code 0x1E and an icon: 0x2F01 circle, 0x3001 square), which
// follow the Button prompts setting, and its arrows (U+2191, U+2193).
constexpr std::uint32_t kSetupBlock = 0x09AFB8A0u, kSetupSize = 0x1060u;
constexpr std::uint32_t kSetupSets = 0x10u, kSetupSetIndex = 0x773u, kSetSize = 0xC6u, kSetCharacter = 0xB6u;
constexpr std::uint32_t kAbilityRecord = 0x088B1D9Cu;  // (id) -> record, 0 when none
constexpr std::uint32_t kMessageString = 0x0887AFBCu;  // (messages, id, 0) -> UTF-16
constexpr std::uint32_t kAbilityNames = 0x09B49108u;
constexpr std::uint16_t kTextIcon = 0x001Eu, kIconCircle = 0x2F01u, kIconSquare = 0x3001u;
constexpr std::uint32_t kNameUnits = 26u;
constexpr std::uint32_t kTableOff4 = 0x3446464Fu, kTableUtf8 = 0x38465455u;  // "OFF4", "UTF8"

using Units = std::vector<std::uint16_t>;

void add_ascii(Units &u, std::string_view text) {
    for (const char c : text) u.push_back(static_cast<std::uint8_t>(c));
}

// The label of slot `slot` (0 to 5) of the Bravery or HP attacks: its
// command, then the ability's name.
Units move_label(int slot, bool hp, const Units &name) {
    Units u;
    if (slot >= 3) add_ascii(u, "Air ");
    if (slot % 3 == 1) u.push_back(0x2191u);
    if (slot % 3 == 2) u.push_back(0x2193u);
    u.push_back(kTextIcon);
    u.push_back(hp ? kIconSquare : kIconCircle);
    u.push_back(' ');
    u.insert(u.end(), name.begin(), name.end());
    return u;
}

// Its command in words, as the Abilities screen's help line has it.
Units move_help(int slot, bool hp) {
    static constexpr const char *kSticks[] = {"neutral", "up", "down", "neutral", "up", "down"};
    Units u;
    add_ascii(u, slot < 3 ? "On the ground: " : "In the air: ");
    u.push_back(kTextIcon);
    u.push_back(hp ? kIconSquare : kIconCircle);
    add_ascii(u, std::string(" with the stick ") + kSticks[slot] + ".");
    return u;
}

std::string ascii_of(const Units &u) {
    std::string s;
    for (const std::uint16_t c : u) s += c >= 0x20u && c < 0x7Fu ? static_cast<char>(c) : '?';
    return s;
}

// The equipped attacks of `side`'s fighter (0 you, 1 the opponent), Bravery
// or HP, in slot order: the move list page's rows.
void build_moves(Guest *g, State &t, int side, bool hp) {
    t.move_labels.clear();
    t.move_helps.clear();
    const gaddr block = kSetupBlock + static_cast<std::uint32_t>(side) * kSetupSize;
    const gaddr set = block + kSetupSets + static_cast<std::uint32_t>(g_ld8(g, block + kSetupSetIndex)) * kSetSize;
    const std::uint32_t character = g_ld8(g, set + kSetCharacter);
    for (int slot = 0; slot < 12; ++slot) {
        const std::uint32_t key = g_ld8(g, set + static_cast<std::uint32_t>(slot));
        const gaddr record = key == 0xFFu ? 0u : g_call1(g, kAbilityRecord, character << 8 | key);
        Units name;
        if (ram(record)) {
            const gaddr text = g_call3(g, kMessageString, kAbilityNames, static_cast<std::uint32_t>(g_ld16s(g, record + 2u)), 0u);
            const gaddr table = g_ld32(g, kAbilityNames + 4u);
            const std::uint32_t magic = ram(table) ? g_ld32(g, table) : 0u;
            std::uint32_t units = kNameUnits;
            if (ram(text) && magic == kTableOff4) {
                units = std::min(units, g_ld32(g, text - 4u) / 2u);
            } else if (ram(text) && magic != kTableUtf8) {
                units = std::min(units, static_cast<std::uint32_t>(static_cast<std::uint16_t>(g_ld16s(g, text - 2u))) / 2u);
            }
            for (std::uint32_t i = 0; ram(text) && i < units; ++i) {
                const std::uint16_t c = static_cast<std::uint16_t>(g_ld16s(g, text + 2u * i));
                if (c == 0u) break;
                name.push_back(c);
            }
        }
        if (tracing())
            std::printf("[training] moves: side %d slot %d key %02X id %04X%s %s, type %d, phase %d, command %d\n", side,
                        slot, key, character << 8 | key, ram(record) ? "" : " (none)", ascii_of(name).c_str(),
                        ram(record) ? g_ld8(g, record + 0x16u) : -1, ram(record) ? g_ld8(g, record + 0x17u) : -1,
                        ram(record) ? g_ld16s(g, record + 0x0Cu) : -1);
        if (!ram(record) || (slot >= 6) != hp) continue;
        t.move_labels.push_back(move_label(slot % 6, hp, name));
        t.move_helps.push_back(move_help(slot % 6, hp));
    }
    std::fflush(stdout);
}

void write_utf16(Guest *g, gaddr at, const std::string &text, std::uint32_t room) {
    std::uint32_t i = 0;
    for (; i < text.size() && 2u * (i + 1u) < room; ++i) g_st16(g, at + 2u * i, static_cast<std::uint8_t>(text[i]));
    g_st16(g, at + 2u * i, 0u);
}

// Whether a message is asked for the pause's own list: a row's label (its
// descriptor is the row's +8), or a help one of its rows has.
void write_units(Guest *g, gaddr at, const Units &text, std::uint32_t room) {
    std::uint32_t i = 0;
    for (; i < text.size() && 2u * (i + 1u) < room; ++i) g_st16(g, at + 2u * i, text[i]);
    g_st16(g, at + 2u * i, 0u);
}

bool asked_for_pause(Guest *g, const decomp::CallState &in, std::int32_t id) {
    const gaddr list = pause_list(g);
    if (list == 0u) return false;
    if (from_range(in, kRowLabel, kRowLabelEnd)) {
        for (std::uint32_t i = 0; i < kListMaxRows; ++i)
            if (in.gpr[4] == list_row(list, i) + kListRowLabel) return true;
        return false;
    }
    if (!from_range(in, kHelpLine, kHelpLineEnd)) return false;
    const std::uint32_t count = std::min(g_ld32(g, list + kListRows + kListRowCount), kListMaxRows);
    for (std::uint32_t i = 0; i < count; ++i)
        if (g_ld32s(g, list_row(list, i) + kListRowHelp) == id) return true;
    return false;
}

// main 0x0887A3C8 (descriptor, message file, message): a message's text. For
// the pause's list in a Training battle, Training's own messages are texts
// the port makes from its strings, owned by the descriptor as one made from a
// message is (+4 the text, +8 0: not the message cache's).
void run_label(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    const gaddr descriptor = in.gpr[4];
    const std::int32_t id = static_cast<std::int32_t>(in.gpr[6]);
    const State &t = state();
    const bool move = (id >= kFirstMove && id <= kLastMove) || (id >= kFirstMoveHelp && id <= kLastMoveHelp);
    const bool ours = (id >= kFirstRow && id <= kLastHelp) || move;
    const std::size_t index = static_cast<std::size_t>(id >= kFirstMoveHelp ? id - kFirstMoveHelp : id - kFirstMove);
    const std::optional<std::string> message =
        ours && !move && asked_for_pause(g, in, id) ? pause_text(id, t.page) : std::nullopt;
    const bool move_text = move && t.page == Page::MoveList && index < t.move_labels.size() && asked_for_pause(g, in, id);
    if (!message && !move_text) {
        GuestRegs regs = regs_of(in);
        decomp::call_original(g, kLabelLookup, regs);
        out.v0 = regs.v0;
        return;
    }
    const gaddr string = pause_string(id);
    const std::uint32_t room = id <= kLastRow || (id >= kFirstMove && id <= kLastMove) ? 0x40u : 0x80u;
    if (move_text) {
        write_units(g, string, id >= kFirstMoveHelp ? t.move_helps[index] : t.move_labels[index], room);
    } else {
        write_utf16(g, string, *message, room);
    }
    const gaddr text = g_call8(g, kTextCreate, g_ld32(g, kTextSystem), 0u, string, 0xFFFFFFFFu, 0u, 0u, 0u, 0u);
    if (text != 0u) g_call1(g, kTextSetUp, text);
    g_st8(g, descriptor, 1u);
    g_st32(g, descriptor + 4u, text);
    g_st8(g, descriptor + 8u, 0u);
    out.v0 = text != 0u ? 0u : 0xFFFFFFFEu;
}

// The pause object: main 0x089D683C points at it (run o1: the pause's list
// FIELD +0x230 at its +0x30, the AP Chance band FIELD +0xB0 at its +0x38, its
// fighter at +0xC), on the heap.
constexpr std::uint32_t kPauseObject = 0x089D683Cu;

gaddr find_pause(Guest *g, gaddr list) {
    const gaddr pause = g_ld32(g, kPauseObject);
    return ram(pause) && g_ld32(g, pause + 0x30u) == list ? pause : 0u;
}

// The pause's list filled again for the current page, open on `row` (battle
// 0x08B1EBE8 with the pause and its fighter's pad, +0xC and its +0x5A0).
constexpr std::uint32_t kMenuSound = 0x088D3508u;  // (1 chosen, 2 back)

bool rebuild(Guest *g, gaddr list, std::int32_t row) {
    const gaddr pause = find_pause(g, list);
    const gaddr fighter = pause != 0u ? g_ld32(g, pause + 0xCu) : 0u;
    const gaddr pad = ram(fighter) ? g_ld32(g, fighter + 0x5A0u) : 0u;
    if (!ram(pad)) {
        std::printf("[training] the pause's list not filled again (pause %08X, pad %08X)\n", pause, pad);
        return false;
    }
    State &t = state();
    t.rebuilding = true;
    g_call3(g, kPauseBuild, pause, pad, static_cast<std::uint32_t>(row));
    t.rebuilding = false;
    t.pause_held = true;
    t.pause_row = row;
    return true;
}

// A change of the settings: the gauges are set once at the next read, and a
// combo's end counted again.
void gauges_changed(State &t) {
    t.gauges_once = true;
    t.quiet_reads = 0u;
}

void print_settings(const Settings &s) {
    std::string line = "[training] settings:";
    for (const Option &o : kOptions)
        for (int side = 0; side < (o.gauge ? 2 : 1); ++side)
            line += std::string(" ") + (o.gauge ? (side == 0 ? "you." : "opponent.") : "") + o.key + "=" +
                    o.keys[value_of(s, o.row, side)];
    std::printf("%s\n", line.c_str());
}

// main 0x088D75D4 (list): the list's status, for the pause's answer (battle
// 0x08B1F538). In Training a choice of a page's or a setting's row is taken
// here, the list filled again, and the pause told nothing happened; backing
// out of a page goes to the page before.
void run_status(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    GuestRegs regs = regs_of(in);
    decomp::call_original(g, kListStatus, regs);
    out.v0 = regs.v0;
    const gaddr list = in.gpr[4];
    if (!from_range(in, kPauseChoice, kPauseChoiceEnd) || !training_pause_list(g, list)) return;
    State &t = state();
    const std::int32_t status = static_cast<std::int32_t>(regs.v0);
    if (tracing() && status != 0)
        std::printf("[training] pause status %d at read %llu (page %d, held %d)\n", status,
                    static_cast<unsigned long long>(t.reads), static_cast<int>(t.page), t.pause_held ? 1 : 0);
    // A list filled again takes a back button still held from the press
    // that filled it as a new one (run g1: one press went two pages back).
    // Until Cross and Circle are let go, the list is filled again instead.
    if ((status == 1 || status == 2) && t.pause_held) {
        if (tracing()) std::printf("[training] pause: a held press (status %d) not taken\n", status);
        if (rebuild(g, list, t.pause_row)) out.v0 = 0u;
        return;
    }
    if (status == 2 && t.page != Page::Top) {
        std::int32_t row = kRowOpponent;
        t.page = parent_of(t.page, row);
        g_call1(g, kMenuSound, 2u);
        if (rebuild(g, list, row)) out.v0 = 0u;
        return;
    }
    if (status != 1) return;
    const std::int32_t id = static_cast<std::int32_t>(g_call1(g, kListSelected, list));
    Settings &s = settings();
    std::int32_t row = id;
    bool changed = false;
    if (const Option *o = option_of_row(id)) {
        const int side = page_side(t.page);
        set_value(s, id, side, (value_of(s, id, side) + 1) % o->count);
        changed = true;
    } else if (id >= kFirstMove && id <= kLastMove) {
        // A move's row does nothing (the pause would take an id it does not
        // know as Retry): the list stays on it.
    } else {
        switch (id) {
        case kRowOpponent:
            t.page = Page::Opponent;
            row = kRowControl;
            break;
        case kRowGauges:
            t.page = Page::Gauges;
            row = kRowYourGauges;
            break;
        case kRowDisplay:
            t.page = Page::Display;
            row = kRowInputs;
            break;
        case kRowCpu:
            t.page = Page::Cpu;
            row = kRowStrength;
            break;
        case kRowMoves:
            t.page = Page::Moves;
            row = kRowMyBravery;
            break;
        case kRowMyBravery:
        case kRowMyHp:
        case kRowTheirBravery:
        case kRowTheirHp:
            t.move_page = id - kRowMyBravery;
            build_moves(g, t, t.move_page / 2, t.move_page % 2 == 1);
            t.page = Page::MoveList;
            row = t.move_labels.empty() ? kRowBack : kFirstMove;
            break;
        case kRowLeave:
            t.page = Page::Leave;
            row = kRowChange;
            break;
        case kRowYourGauges:
        case kRowTheirGauges:
            t.page = id == kRowYourGauges ? Page::YourGauges : Page::TheirGauges;
            row = kRowHp;
            break;
        case kRowDefaults: {
            const Settings defaults;
            if (t.page == Page::Gauges) {
                s.gauges[0] = defaults.gauges[0];
                s.gauges[1] = defaults.gauges[1];
            } else if (t.page == Page::Display) {
                s.inputs = defaults.inputs;
                s.damage = defaults.damage;
            } else {
                s.control = defaults.control;
                s.stance = defaults.stance;
                s.defence = defaults.defence;
                s.strength = defaults.strength;
                s.type = defaults.type;
                s.start = defaults.start;
            }
            changed = true;
            break;
        }
        case kRowBack: t.page = parent_of(t.page, row); break;
        default: return;  // the game's rows, and Training's that leave: run_selected
        }
    }
    if (changed) {
        save_settings();
        print_settings(s);
        gauges_changed(t);
    }
    g_call1(g, kMenuSound, id == kRowBack ? 2u : 1u);
    // Should the list not fill again, the pause closes (backed out) rather
    // than wait on a choice for good.
    if (rebuild(g, list, row)) {
        out.v0 = 0u;
    } else {
        t.page = Page::Top;
        out.v0 = 2u;
    }
    std::fflush(stdout);
}

// main 0x088D75F0 (list): the chosen row's id, for the pause's answer
// (battle 0x08B1F538). In Training: Retry starts the fight again and answers
// as Return to Game; Change fighters and Exit Training answer with the leave
// event (below).
void run_selected(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    GuestRegs regs = regs_of(in);
    decomp::call_original(g, kListSelected, regs);
    out.v0 = regs.v0;
    if (!from_range(in, kPauseChoice, kPauseChoiceEnd) || !training_pause_list(g, in.gpr[4])) return;
    State &t = state();
    const std::int32_t id = static_cast<std::int32_t>(regs.v0);
    if (id == kRowRetry && t.start) {
        t.want_load_start = true;
        out.v0 = static_cast<std::uint32_t>(kRowReturn);
        std::printf("[training] pause: Retry starts the fight again\n");
    } else if (id == kRowChange || id == kRowExit) {
        t.leave = id == kRowExit ? Leave::Exit : Leave::Change;
        t.leave_reads = 0u;
        t.want_load_start = false;
        out.v0 = kLeaveEvent;
        std::printf("[training] pause: %s\n", id == kRowExit ? "Exit Training" : "Change fighters");
    }
    std::fflush(stdout);
}

// The way out (Leave > Change fighters, Exit Training): the game's own, in
// one step. The pause answers an id it does not know as it answers Retry: it
// fades the picture and the music out and hands the id to the battle's
// events (battle 0x08B1DEF4, then battle 0x08B1DC94 once the fade is over).
// Id 13 there calls main 0x0888A688, which tears the battle down (FIELD +0x48
// = 7) and sets exit slot 2 (the slots' callbacks at FIELD +0x744, their
// load-the-menu bytes at +0x750) to main 0x0888A664: the menu overlay comes
// back on the start menu, in Battle Mode on the Training row (menu 0x089E0BDC,
// as the character room's own Back does; the start menu clears Training's
// flag). The battle takes the slot FIELD +0x50 names (2 to 4: slot 2, set at
// its start), so Exit Training fills slots 0 and 1 the same way. Change
// fighters calls main 0x0888A5F4 instead: the same teardown, with main
// 0x0888A5B0 in all three slots, which opens Quick Battle's character room on
// player 1's pick (menu 0x08A97FA4 with the battle's mode, as Battle Mode
// opens it); Training's flag stays. Training's per-read work stops at the
// choice and the way out ends with the fighters. Main 0x0888A688 is called
// from another module (battle 0x08B1DD40), so it can be overridden.
constexpr std::uint32_t kEndBattle = 0x0888A688u, kEndToRoom = 0x0888A5F4u, kToStartMenu = 0x0888A664u;
constexpr std::uint32_t kExitSlots = 0x744u, kExitLoadsMenu = 0x750u;
// Should the game not start the way out, the pad is the player's again.
constexpr unsigned kLeaveTimeout = 300u;  // 10 s

const char *leave_name(Leave leave) { return leave == Leave::Exit ? "Exit Training" : "Change fighters"; }

void run_end_battle(Guest *g, const decomp::CallState &in, GuestRegs &) {
    const State &t = state();
    if (active() && t.leave == Leave::Change) {
        g_call1(g, kEndToRoom, 0u);
        std::printf("[training] Change fighters: the battle ends for player 1's pick\n");
    } else {
        GuestRegs regs = regs_of(in);
        decomp::call_original(g, kEndBattle, regs);
        if (active() && t.leave == Leave::Exit) {
            const gaddr field = g_ld32(g, kBattleManager);
            for (std::uint32_t slot = 0; ram(field) && slot < 2u; ++slot) {
                g_st32(g, field + kExitSlots + 4u * slot, kToStartMenu);
                g_st8(g, field + kExitLoadsMenu + slot, 1u);
            }
            std::printf("[training] Exit Training: the battle ends for Battle Mode\n");
        }
    }
    std::fflush(stdout);
}

// A read while the way out is on: it ends with the fighters.
void leave_read(State &t, bool fighters) {
    if (!fighters) {
        std::printf("[training] %s: the battle is over\n", leave_name(t.leave));
        t.leave = Leave::None;
    } else if (++t.leave_reads > kLeaveTimeout) {
        std::printf("[training] %s: the battle did not end; the pad is the player's again\n", leave_name(t.leave));
        t.leave = Leave::None;
    }
    std::fflush(stdout);
}

// ---- The opponent (7.3 step 3) --------------------------------------------------
//
// Each pad read of a Training fight (once its snapshot is saved, in phase 0):
//   - the opponent's AI mode (its AI *(fighter +0x5C4), mode at +0x54, as the
//     game's setter battle 0x08A64078 stores it): 0, the CPU's, for CPU; 1,
//     the player's, for Dummy and Controller 2. Written every read, so a reset
//     (the snapshot has the CPU's) is followed at once;
//   - for Dummy and Controller 2, the opponent's pad: raw pad 1 (0x08C15BF0:
//     +0x44 the buttons, +0x48 and +0x49 the stick, +0x50 1 to take them), as
//     Player vs Player feeds it. Controller 2: player 2's pad, without Start
//     and Select. Dummy: what its settings press;
//   - the dummy's presses: Defence, at each new attack of the player's (its
//     motion at +0x180 becomes another of 10000 and up), R for a block (a guard
//     lasts 34 frames, 7.2) or R + Cross for a dodge, for a few reads; Stance
//     Jump, Cross whenever it is standing (motion 1). "After a hit": once one
//     of the player's hits has landed (the dummy's motion 500 to 799), until
//     it has stood for a second.
constexpr std::uint32_t kRawPad1 = 0x08C15BF0u;
constexpr std::uint32_t kRawButtons = 0x44u, kRawStick = 0x48u, kRawMode = 0x50u;
constexpr std::uint32_t kFighterAi = 0x5C4u, kAiMode = 0x54u;
constexpr std::uint32_t kStart = 0x0008u, kR = 0x0200u;
constexpr std::int32_t kMotionIdle = 1, kMotionAttack = 10000, kMotionHitFirst = 500, kMotionHitLast = 799;
constexpr unsigned kDefencePressReads = 3u;
constexpr unsigned kJumpPressReads = 3u, kJumpWaitReads = 20u;
constexpr unsigned kCalmReads = 60u;

std::uint32_t next_random(State &t) {
    t.rng ^= t.rng << 13;
    t.rng ^= t.rng >> 17;
    t.rng ^= t.rng << 5;
    return t.rng;
}

std::uint32_t dummy_buttons(const psprecomp::GuestMemory &m, State &t, const Settings &s, std::uint32_t one,
                            std::uint32_t two) {
    const std::int32_t player = motion(m, one), dummy = motion(m, two);
    if (dummy >= kMotionHitFirst && dummy <= kMotionHitLast) {
        t.dummy_hit = true;
        t.calm_reads = 0u;
    } else if (dummy == kMotionIdle && t.dummy_hit && ++t.calm_reads > kCalmReads) {
        t.dummy_hit = false;
    }
    const bool attack = player >= kMotionAttack && player != t.player_motion;
    t.player_motion = player;
    if (attack && t.press_reads == 0u) {
        bool block = false, dodge = false;
        switch (s.defence) {
        case Defence::None: break;
        case Defence::Block: block = true; break;
        case Defence::Dodge: dodge = true; break;
        case Defence::BlockAfterHit: block = t.dummy_hit; break;
        case Defence::DodgeAfterHit: dodge = t.dummy_hit; break;
        case Defence::Random: {
            const std::uint32_t pick = next_random(t) % 3u;
            block = pick == 1u;
            dodge = pick == 2u;
            break;
        }
        }
        if (block || dodge) {
            t.press = block ? kR : kR | kCross;
            t.press_reads = kDefencePressReads;
        }
    }
    if (t.press_reads != 0u) {
        --t.press_reads;
        return t.press;
    }
    if (t.jump_wait != 0u) --t.jump_wait;
    if (s.stance == Stance::Jump && dummy == kMotionIdle && t.jump_reads == 0u && t.jump_wait == 0u) {
        t.jump_reads = kJumpPressReads;
        t.jump_wait = kJumpWaitReads;
    }
    if (t.jump_reads != 0u) {
        --t.jump_reads;
        return kCross;
    }
    return 0u;
}

// The CPU's strength and type: its AI's +0x34 and +0x30 (the AI's part at
// +0x24, set up once its first byte is not 0: +0x10 and +0xC there, as
// battle 0x08A64100 and 0x08A640CC store them; the field setup, main
// 0x0888BA0C, stores the side set-up's +0xF38 and +0xF36 so). Strength 0 is
// the CPU at its best, 10 at its weakest: the Quick Battle set-up's nine steps
// pick in a range of a table (*0x089D7304, 0x14 bytes a step: Minimal 10,
// Very Low 9, Low (Actions) 8-9, Low (Equipment) 8, Average 6-7, High
// (Equipment) 5, High (Actions) 3-4, Very High 1-2, Maximum 0; the steps'
// equipment and level are the set-up's alone). Training's steps take the
// play's: the strongest of a range. Type 0 to 7 is the set-up's order,
// Tactician to Vicious; Random keeps the fight's own.
constexpr std::uint32_t kAiPart = 0x24u, kAiType = 0x30u, kAiStrength = 0x34u;
constexpr std::uint32_t kStrengthValues[] = {10u, 9u, 8u, 6u, 3u, 1u, 0u};

void set_cpu(psprecomp::GuestMemory &m, const State &t, const Settings &s, std::uint32_t ai) {
    if (m.load8(ai + kAiPart) == 0u) return;
    const std::uint32_t strength = kStrengthValues[static_cast<int>(s.strength)];
    if (m.load32(ai + kAiStrength) != strength) m.store32(ai + kAiStrength, strength);
    const std::int32_t type = s.type == CpuType::Random ? t.own_type : static_cast<std::int32_t>(s.type) - 1;
    if (type >= 0 && m.load32(ai + kAiType) != static_cast<std::uint32_t>(type))
        m.store32(ai + kAiType, static_cast<std::uint32_t>(type));
}

void feed_opponent(psprecomp::GuestMemory &m, State &t, std::uint32_t one, std::uint32_t two, bool fighting) {
    const Settings &s = settings();
    if (!fighting || s.control == Control::Cpu) {
        if (t.fed) {
            m.store32(kRawPad1 + kRawButtons, 0u);
            m.store32(kRawPad1 + kRawMode, 0u);
            t.fed = false;
        }
        t.fed_buttons = 0u;
        t.fed_lx = t.fed_ly = 0x80u;
        if (fighting) {
            const std::uint32_t ai = m.load32(two + kFighterAi);
            if (ram(ai)) {
                if (m.load32(ai + kAiMode) != 0u) m.store32(ai + kAiMode, 0u);
                set_cpu(m, t, s, ai);
            }
        }
        return;
    }
    const std::uint32_t ai = m.load32(two + kFighterAi);
    if (ram(ai) && m.load32(ai + kAiMode) != 1u) m.store32(ai + kAiMode, 1u);
    std::uint32_t buttons = 0u;
    std::uint8_t lx = 0x80u, ly = 0x80u;
    if (s.control == Control::Controller2) {
        const input::Pad &p2 = input::current().player2;
        if (p2.connected) {
            buttons = p2.buttons & ~(kStart | kSelect);
            t.held_through[1] &= buttons;
            buttons &= ~t.held_through[1];
            lx = p2.lx;
            ly = p2.ly;
        }
    } else {
        buttons = dummy_buttons(m, t, s, one, two);
    }
    m.store32(kRawPad1 + kRawButtons, buttons);
    m.store8(kRawPad1 + kRawStick, lx);
    m.store8(kRawPad1 + kRawStick + 1u, ly);
    m.store32(kRawPad1 + kRawMode, 1u);
    t.fed = true;
    t.fed_buttons = buttons;
    t.fed_lx = lx;
    t.fed_ly = ly;
}

// ---- The gauges (7.3 step 4) -----------------------------------------------------
//
// Written at each pad read of the fight (once its snapshot is saved, in phase
// 0, the pause too) into each fighter's status block *(fighter +0x52C):
// +0x08 the HP damage, +0x0C the maximum HP, the short at +0x14 the Bravery,
// the floats at +0x18 the EX gauge (0 to 10,000) and +0x1C the Assist gauge
// (two levels of 5,000: battle 0x08B3418C and 0x08B341E8; only with an
// assist, fighter +0x12AC). Max HP, HP Infinite and Assist "Does not drain"
// hold at every read; the rest are set at the refill time: at once, when a
// combo ends (neither fighter in a hit's reaction, motions 500 to 999, for
// kQuietReads), or on a reset (the fight's snapshot saved or loaded). A
// change of the settings sets them all once.
constexpr std::uint32_t kStatus = 0x52Cu, kDamage = 0x08u, kMaxHp = 0x0Cu, kBraveryField = 0x14u;
constexpr std::uint32_t kExGauge = 0x18u, kAssistGauge = 0x1Cu, kHasAssist = 0x12ACu;
constexpr std::int32_t kMotionReactFirst = 500, kMotionReactLast = 999;
constexpr unsigned kQuietReads = 40u;
// A drop of the Assist gauge in one read below this is its drain; more is a
// level spent or broken.
constexpr float kAssistDrainStep = 1000.0f;

bool reacting(std::int32_t motion) { return motion >= kMotionReactFirst && motion <= kMotionReactLast; }

void apply_gauges(psprecomp::GuestMemory &m, State &t, std::uint32_t one, std::uint32_t two) {
    const Settings &s = settings();
    t.quiet_reads = reacting(motion(m, one)) || reacting(motion(m, two)) ? 0u : t.quiet_reads + 1u;
    const bool combo_ended = t.quiet_reads == kQuietReads;
    const bool once = t.gauges_once;
    t.gauges_once = false;
    for (int side = 0; side < 2; ++side) {
        const Gauges &g = s.gauges[side];
        const std::uint32_t status = m.load32((side == 0 ? one : two) + kStatus);
        if (!ram(status)) continue;
        const bool now = once || g.refill == Refill::RightAway || (g.refill == Refill::ComboEnds && combo_ended);
        // Max HP: the chosen one at every read; back to the build's once
        // the setting is Normal again.
        std::int32_t max = static_cast<std::int32_t>(m.load32(status + kMaxHp));
        if (g.max_hp != 0) {
            const std::int32_t want = kMaxHpValues[g.max_hp];
            if (max != want) m.store32(status + kMaxHp, static_cast<std::uint32_t>(want));
            max = want;
            t.max_written[side] = true;
        } else if (t.max_written[side]) {
            if (t.own_max[side] > 0) {
                m.store32(status + kMaxHp, static_cast<std::uint32_t>(t.own_max[side]));
                max = t.own_max[side];
            }
            t.max_written[side] = false;
        }
        const std::int32_t damage = static_cast<std::int32_t>(m.load32(status + kDamage));
        if (g.hp == Hp::Infinite || (g.hp == Hp::Refill && now)) {
            if (damage != 0) m.store32(status + kDamage, 0u);
        } else if (max > 0 && damage >= max && g.max_hp != 0) {
            // A lower max than the damage: Normal fills it again, as a knockout
            // does; Refill leaves 1 HP.
            m.store32(status + kDamage, g.hp == Hp::Normal ? 0u : static_cast<std::uint32_t>(max - 1));
        }
        if (g.bravery != 0 && now) {
            const auto want = static_cast<std::uint16_t>(kBraveryValues[g.bravery]);
            if (m.load16(status + kBraveryField) != want) m.store16(status + kBraveryField, want);
        }
        if (g.ex != 0 && now) m.store32(status + kExGauge, as_bits(g.ex == kExFull ? 10000.0f : 0.0f));
        if (m.load8((side == 0 ? one : two) + kHasAssist) == 0u) continue;
        const float assist = as_float(m.load32(status + kAssistGauge));
        if (g.assist == kAssistNoDrain) {
            float &held = t.assist_held[side];
            if (held < 0.0f || assist >= held || held - assist >= kAssistDrainStep) {
                held = assist;
            } else {
                m.store32(status + kAssistGauge, as_bits(held));
            }
        } else {
            t.assist_held[side] = -1.0f;
            if (g.assist != 0 && now) {
                const float want = g.assist == kAssistLevel1 ? 5000.0f : g.assist == kAssistFull ? 10000.0f : 0.0f;
                m.store32(status + kAssistGauge, as_bits(want));
            }
        }
    }
}

// Battle 0x08AF02C0 (handler, kind, {target, &attacker}, data): a hit's
// event, called through the handler's table. Kinds 0x1D (an HP attack's
// damage) and 0x0A, 0x0B (damage over time) apply HP damage through battle
// 0x08AEFF40, where damage that leaves no HP decides the knockout there and
// then (fighter +0x388), before any pad read (7.3 step 1). In Training a
// fighter is never knocked out: its maximum HP is raised for the call, so no
// hit is a knockout; after it the maximum is put back and the damage set by
// the HP setting: Normal, a hit that would have left no HP fills it again (the
// fight goes on, so a combo of HP attacks can be tried whole; it once started
// the fight again, the owner, 7 December); Refill, 1 HP at least; Infinite,
// none. The damage the hit shows and counts is the hit's own.
constexpr std::uint32_t kHitEvent = 0x08AF02C0u;
constexpr std::uint32_t kHitRoom = 0x10000000u;

// Damage info's notes of the hits on the opponent (below).
void note_hp_hit(std::int32_t dealt);
void note_event(std::uint32_t kind);

void run_hit_event(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    const std::uint32_t kind = in.gpr[5];
    gaddr status = 0u;
    std::uint32_t max = 0u;
    std::int32_t before = 0;
    int side = -1;
    Hp hp = Hp::Normal;
    if (active() && ram(in.gpr[6])) {
        const gaddr target = g_ld32(g, in.gpr[6]);
        const gaddr field = g_ld32(g, kBattleManager);
        side = !ram(field) || !ram(target) ? -1
               : target == g_ld32(g, field + 0x38u) ? 0
               : target == g_ld32(g, field + 0x3Cu) ? 1
                                                     : -1;
        if (side == 1) note_event(kind);
        if (side >= 0 && (kind == 0x1Du || kind == 0x0Au || kind == 0x0Bu)) {
            hp = settings().gauges[side].hp;
            status = g_ld32(g, target + kStatus);
            if (!ram(status)) status = 0u;
        }
        if (status != 0u) {
            before = g_ld32s(g, status + kDamage);
            max = g_ld32(g, status + kMaxHp);
            g_st32(g, status + kMaxHp, max + kHitRoom);
        }
    }
    // D012_TRACE_TRAINING: every event on a fighter, with both fighters'
    // Bravery and HP damage around it.
    gaddr trace_target = 0u, trace_other = 0u;
    std::int32_t trace_before[4] = {};
    const auto trace_read = [&](std::int32_t *v) {
        v[0] = g_ld16s(g, g_ld32(g, trace_target + kStatus) + kBraveryField);
        v[1] = g_ld32s(g, g_ld32(g, trace_target + kStatus) + kDamage);
        v[2] = g_ld16s(g, g_ld32(g, trace_other + kStatus) + kBraveryField);
        v[3] = g_ld32s(g, g_ld32(g, trace_other + kStatus) + kDamage);
    };
    if (tracing() && active() && ram(in.gpr[6])) {
        const gaddr field = g_ld32(g, kBattleManager);
        const gaddr target = g_ld32(g, in.gpr[6]);
        if (ram(field) && ram(target) && (target == g_ld32(g, field + 0x38u) || target == g_ld32(g, field + 0x3Cu))) {
            trace_target = target;
            trace_other = g_ld32(g, field + (target == g_ld32(g, field + 0x38u) ? 0x3Cu : 0x38u));
            if (ram(g_ld32(g, trace_target + kStatus)) && ram(trace_other) && ram(g_ld32(g, trace_other + kStatus))) {
                trace_read(trace_before);
            } else {
                trace_target = 0u;
            }
        }
    }
    GuestRegs regs = regs_of(in);
    decomp::call_original(g, kHitEvent, regs);
    out.v0 = regs.v0;
    if (trace_target != 0u) {
        std::int32_t after[4] = {};
        trace_read(after);
        std::printf("[training] hit event kind 0x%X on P%d: its Bravery %d->%d, HP damage %d->%d; the other's Bravery %d->%d\n",
                    kind, trace_target == g_ld32(g, g_ld32(g, kBattleManager) + 0x38u) ? 1 : 2, trace_before[0], after[0],
                    trace_before[1], after[1], trace_before[2], after[2]);
    }
    if (status == 0u) return;
    const std::int32_t damage = g_ld32s(g, status + kDamage);
    if (side == 1 && kind == 0x1Du && damage > before) note_hp_hit(damage - before);
    g_st32(g, status + kMaxHp, max);
    const bool knocked_out = damage >= static_cast<std::int32_t>(max);
    if (hp == Hp::Infinite || (hp == Hp::Normal && knocked_out)) {
        g_st32(g, status + kDamage, 0u);
    } else if (knocked_out) {
        g_st32(g, status + kDamage, max - 1u);
    }
    if (knocked_out && hp == Hp::Normal)
        std::printf("[training] P%d's HP went to 0 (damage %d of %u): filled again, the fight goes on\n", side + 1,
                    damage, max);
    else if (tracing() && hp != Hp::Normal)
        std::printf("[training] hit kind %u: damage %d of %u, %s\n", kind, damage, max,
                    hp == Hp::Infinite ? "held at 0" : "kept below the maximum");
}

// ---- Reset and Swap sides (7.3 step 5) -------------------------------------------
//
// Reset is Retry: the fight's snapshot loaded and the gauges set again. A
// press of Select does it too, during the fight with the pause shut (the
// pause's list, FIELD +0x230, has its state at +0x10: 3 open, 0 shut, the
// others on the way between). In a Training fight Select is taken out of
// player 1's samples, so it no longer recentres the camera; R3 still does
// (d012_camera.cpp adds Select for it, before this read sees the samples).
// Start: Swapped puts each fighter in the other's place at each start of the
// fight, the first included: their positions (+0x80..+0x88) and facings
// (+0x90..+0x9C) exchanged; the game turns both to face each other (7.2).
// The camera follows its fighter there but stays off to one side (run s5),
// so Training then presses the game's recentre (Select) as R3 does.
constexpr std::uint32_t kListState = 0x10u;
constexpr unsigned kRecentreReads = 4u;

bool pause_shut(const psprecomp::GuestMemory &m, std::uint32_t field) {
    return m.load32(field + kPauseList + kListState) == 0u;
}

void take_select(psprecomp::GuestMemory &m, State &t, std::uint32_t buffer, std::uint32_t count, std::uint32_t field,
                 int phase) {
    bool select = false;
    for (std::uint32_t i = 0; i < count; ++i) select = select || (m.load32(buffer + i * kSample + 4u) & kSelect) != 0u;
    const bool r3 = (input::current().player1.extra & ext::kExtraR3) != 0u;
    if (select && !r3)
        for (std::uint32_t i = 0; i < count; ++i) {
            const std::uint32_t at = buffer + i * kSample + 4u;
            m.store32(at, m.load32(at) & ~kSelect);
        }
    const bool pressed = select && !r3 && !t.select_held;
    t.select_held = select && !r3;
    if (!pressed) return;
    if (t.start == nullptr || phase != 0 || t.leave != Leave::None || !pause_shut(m, field)) {
        std::printf("[training] Select: not now (phase %d, list state %u)\n", phase,
                    m.load32(field + kPauseList + kListState));
        return;
    }
    t.want_load_start = true;
    std::printf("[training] Select: the fight starts again\n");
}

void swap_sides(psprecomp::GuestMemory &m) {
    const std::uint32_t field = m.load32(kBattleManager);
    const std::uint32_t one = ram(field) ? m.load32(field + 0x38u) : 0u;
    const std::uint32_t two = ram(field) ? m.load32(field + 0x3Cu) : 0u;
    if (!ram(one) || !ram(two)) return;
    for (const std::uint32_t off : {0x80u, 0x84u, 0x88u, 0x90u, 0x94u, 0x98u, 0x9Cu}) {
        const std::uint32_t a = m.load32(one + off), b = m.load32(two + off);
        m.store32(one + off, b);
        m.store32(two + off, a);
    }
}

// ---- On screen: the input display and damage info (7.3 step 6) --------------------
//
// Gathered at each pad read of the fight (once its snapshot is saved, in phase
// 0) with the pause shut, and drawn over the game (add_game_overlay) while
// that holds. A pad read is a battle update, 30 to a second of game time (the
// motion clock moves 2 of its 60 frames at each: d012_jecht_timing.cpp), so a
// line's time is its reads at 1000/30 ms.
//
// The input display: your column from the game's pad record
// (input::current().player1), the opponent's from what Training fed it as the
// Dummy or Controller 2 (feed_opponent); the CPU uses no pad, so its column
// stays empty. A line is a press of buttons (Start and Select left out; the
// stick alone makes none, so the list moves only as fast as the buttons do):
// the stick's direction then (8 ways or none, the d-pad with it), the buttons
// held with it, how long the press was held, and "xN" when the same press came
// again within kRepeatReads of the last one (a masher's taps make one line),
// newest on top. Gathered only with the pause shut; shown in the pause too.
//
// Damage info, for your hits on the opponent, from the hits' events
// (run_hit_event; run s10). Each Bravery hit sends the opponent kind 0x11, an
// HP hit kind 0x1D (its HP damage is made in that event), a Brave Break kind
// 0xF. The Bravery has moved before the events, so a Bravery hit's damage is
// read at the next pad read: what the opponent lost, or, once it is broken
// (it has none to lose), what you gained; the break's bonus comes later with
// no hit. The gauges are read before Training writes them, against what they
// were after its last writes. A combo is the hits until the opponent has been
// out of a hit's reaction (motions 500 to 999) for kComboGapReads; EX and
// Assist gained are rises of your gauges (10,000 full) during it. The best
// combo is the one with the most damage, Bravery and HP together.
constexpr std::uint32_t kEventBraveryHit = 0x11u, kEventHpHit = 0x1Du, kEventBraveBreak = 0x0Fu;
constexpr float kMsPerRead = 1000.0f / 30.0f;
constexpr std::size_t kInputLines = 16u;
constexpr std::uint32_t kRepeatReads = 30u;  // 1 s
constexpr unsigned kComboGapReads = 10u;
constexpr std::uint32_t kDpadUp = 0x0010u, kDpadRight = 0x0020u, kDpadDown = 0x0040u, kDpadLeft = 0x0080u;
constexpr std::uint32_t kTriangle = 0x1000u, kSquare = 0x8000u, kL = 0x0100u;
constexpr std::uint32_t kShownButtons = kTriangle | kCircle | kCross | kSquare | kL | kR;
constexpr int kStickDead = 40;  // of 128 from the stick's centre

struct InputLine {
    int dir = 5;  // as on a number pad: 8 up, 6 right, 5 none
    std::uint32_t buttons = 0;
    std::uint32_t reads = 0;  // the last press's, held
    std::uint32_t count = 1;  // presses
    std::uint32_t since = 0;  // reads since the last press
    bool held = false;
};

struct Combo {
    int hits = 0;
    std::int32_t brave = 0;
    std::int32_t hp = 0;
    bool brave_break = false;
    float ex = 0.0f;
    float assist = 0.0f;
    std::int32_t damage() const { return brave + hp; }
};

// The game thread's part.
struct Track {
    std::vector<InputLine> lines[2];  // newest first
    std::uint32_t buttons[2] = {0u, 0u};  // at the last read
    bool primed = false;
    std::int32_t brave = 0;  // the opponent's, after Training's writes
    std::int32_t my_brave = 0;
    float ex = 0.0f, assist = 0.0f;  // yours
    bool reacting = false;  // the opponent, at the last read
    bool in_combo = false;
    unsigned quiet = 0;
    // Bravery hits and a Brave Break on the opponent since the last read.
    int bravery_hits = 0;
    bool brave_break = false;
    Combo combo, best;
    bool has_combo = false, has_best = false, has_hit = false;
    bool hit_hp = false;
    std::int32_t hit = 0;
};

Track &track() {
    static Track t;
    return t;
}

// What the overlay draws, copied for the frame that draws it.
struct Shown {
    bool visible = false;
    // The pause's page, under PAUSED while it is open (none on the first page).
    std::string heading;
    Inputs inputs = Inputs::You;
    bool damage = true;
    bool assist = false;  // you have an assist
    std::vector<InputLine> lines[2];
    bool has_hit = false, hit_hp = false;
    std::int32_t hit = 0;
    bool has_combo = false, combo_live = false, has_best = false;
    Combo combo, best;
};

std::mutex &shown_lock() {
    static std::mutex m;
    return m;
}

Shown &shown() {
    static Shown s;
    return s;
}

int stick_dir(std::uint32_t buttons, std::uint8_t lx, std::uint8_t ly) {
    int x = static_cast<int>(lx) - 128, y = static_cast<int>(ly) - 128;
    if (x * x + y * y < kStickDead * kStickDead) x = y = 0;
    int h = x > 0 ? 1 : x < 0 ? -1 : 0, v = y > 0 ? -1 : y < 0 ? 1 : 0;
    if (h != 0 && v != 0) {
        // Within 22.5 degrees of an axis: that axis alone.
        const int ax = std::abs(x), ay = std::abs(y);
        if (ay * 1000 < ax * 414) v = 0;
        if (ax * 1000 < ay * 414) h = 0;
    }
    if (buttons & kDpadLeft) h = -1;
    if (buttons & kDpadRight) h = 1;
    if (buttons & kDpadUp) v = 1;
    if (buttons & kDpadDown) v = -1;
    return 5 + h + 3 * v;
}

void add_input(std::vector<InputLine> &lines, std::uint32_t &last, int dir, std::uint32_t buttons) {
    buttons &= kShownButtons;
    const std::uint32_t pressed = buttons & ~last;
    last = buttons;
    InputLine *front = lines.empty() ? nullptr : &lines.front();
    if (front != nullptr) ++front->since;
    if (pressed == 0u) {
        // The press goes on while any of its buttons is held.
        if (front != nullptr && front->held) {
            if ((buttons & front->buttons) != 0u) {
                ++front->reads;
            } else {
                front->held = false;
            }
        }
        return;
    }
    if (front != nullptr && front->dir == dir && front->buttons == buttons && front->since <= kRepeatReads) {
        ++front->count;
        front->reads = 1u;
        front->since = 0u;
        front->held = true;
        return;
    }
    lines.insert(lines.begin(), InputLine{dir, buttons, 1u, 1u, 0u, true});
    if (lines.size() > kInputLines) lines.pop_back();
}

void end_combo(Track &d) {
    if (!d.in_combo) return;
    d.in_combo = false;
    if (!d.has_best || d.combo.damage() > d.best.damage()) {
        d.best = d.combo;
        d.has_best = true;
    }
}

void start_hit(Track &d) {
    if (d.in_combo) return;
    d.combo = Combo{};
    d.in_combo = true;
    d.has_combo = true;
}

// An HP attack's damage on the opponent, from the hit's event.
void note_hp_hit(std::int32_t dealt) {
    Track &d = track();
    start_hit(d);
    d.combo.hp += dealt;
    ++d.combo.hits;
    d.quiet = 0u;
    d.has_hit = true;
    d.hit_hp = true;
    d.hit = dealt;
}

// A hit's event on the opponent (run_hit_event).
void note_event(std::uint32_t kind) {
    Track &d = track();
    if (kind == kEventBraveryHit) ++d.bravery_hits;
    if (kind == kEventBraveBreak) d.brave_break = true;
}

// The fight started again: the combo ends there, and the next read reads the
// gauges afresh.
void display_reset() {
    Track &d = track();
    end_combo(d);
    d.primed = false;
    d.bravery_hits = 0;
    d.brave_break = false;
}

// Before Training's writes: the hits since the last read.
void read_hits(const psprecomp::GuestMemory &m, std::uint32_t one, std::uint32_t two) {
    Track &d = track();
    const int hits = d.bravery_hits;
    const bool brave_break = d.brave_break;
    d.bravery_hits = 0;
    d.brave_break = false;
    const std::uint32_t mine = m.load32(one + kStatus), theirs = m.load32(two + kStatus);
    if (!d.primed || !ram(mine) || !ram(theirs)) return;
    const std::int32_t brave = static_cast<std::int16_t>(m.load16(theirs + kBraveryField));
    const std::int32_t my_brave = static_cast<std::int16_t>(m.load16(mine + kBraveryField));
    const bool reacting_now = reacting(motion(m, two));
    if (hits > 0) {
        start_hit(d);
        const std::int32_t dealt = std::max({d.brave - brave, my_brave - d.my_brave, 0});
        d.combo.brave += dealt;
        d.combo.hits += hits;
        d.has_hit = true;
        d.hit_hp = false;
        d.hit = dealt;
        d.quiet = 0u;
    }
    if (brave_break && d.in_combo) d.combo.brave_break = true;
    if (d.in_combo) {
        const float ex = as_float(m.load32(mine + kExGauge)), assist = as_float(m.load32(mine + kAssistGauge));
        if (ex > d.ex) d.combo.ex += ex - d.ex;
        if (assist > d.assist) d.combo.assist += assist - d.assist;
        if (reacting_now) {
            d.quiet = 0u;
        } else if (++d.quiet >= kComboGapReads) {
            end_combo(d);
        }
    }
    d.reacting = reacting_now;
}

// The page the pause shows, as a path from its first page.
std::string heading_of(const State &t) {
    static constexpr const char *kMoveLists[] = {"Your Bravery attacks", "Your HP attacks",
                                                 "The opponent's Bravery attacks", "The opponent's HP attacks"};
    switch (t.page) {
    case Page::Opponent: return "Opponent";
    case Page::Cpu: return "Opponent > CPU";
    case Page::Gauges: return "Gauges";
    case Page::YourGauges: return "Gauges > Your gauges";
    case Page::TheirGauges: return "Gauges > The opponent's gauges";
    case Page::Display: return "Display";
    case Page::Moves: return "Move list";
    case Page::MoveList: return std::string("Move list > ") + kMoveLists[t.move_page & 3];
    case Page::Leave: return "Leave";
    default: return std::string();
    }
}

// After Training's writes: what the next read compares with, the inputs, and
// what the overlay shows.
void read_display(const psprecomp::GuestMemory &m, const State &t, std::uint32_t one, std::uint32_t two, bool live,
                  bool pause_open) {
    Track &d = track();
    const Settings &s = settings();
    const bool gathering = live && !pause_open;
    if (live) {
        const std::uint32_t mine = m.load32(one + kStatus), theirs = m.load32(two + kStatus);
        if (ram(mine) && ram(theirs)) {
            d.brave = static_cast<std::int16_t>(m.load16(theirs + kBraveryField));
            d.my_brave = static_cast<std::int16_t>(m.load16(mine + kBraveryField));
            d.ex = as_float(m.load32(mine + kExGauge));
            d.assist = as_float(m.load32(mine + kAssistGauge));
            if (!d.primed) d.reacting = reacting(motion(m, two));
            d.primed = true;
        }
    }
    if (gathering) {
        const input::Pad &p1 = input::current().player1;
        // A move key's own bit shows as the two buttons it stands for (d012_combo_moves.hpp).
        add_input(d.lines[0], d.buttons[0], stick_dir(p1.buttons, p1.lx, p1.ly), combo_moves::as_buttons(p1.buttons));
        if (t.fed) {
            add_input(d.lines[1], d.buttons[1], stick_dir(t.fed_buttons, t.fed_lx, t.fed_ly),
                      combo_moves::as_buttons(t.fed_buttons));
        } else {
            d.lines[1].clear();
            d.buttons[1] = 0u;
        }
    }
    Shown next;
    if (live && pause_open) next.heading = heading_of(t);
    next.visible = live && (s.inputs != Inputs::Off || s.damage == Damage::On || !next.heading.empty());
    next.inputs = s.inputs;
    next.damage = s.damage == Damage::On;
    next.assist = ram(one) && m.load8(one + kHasAssist) != 0u;
    next.lines[0] = d.lines[0];
    next.lines[1] = d.lines[1];
    next.has_hit = d.has_hit;
    next.hit_hp = d.hit_hp;
    next.hit = d.hit;
    next.has_combo = d.has_combo;
    next.combo_live = d.in_combo;
    next.combo = d.combo;
    next.has_best = d.has_best;
    next.best = d.best;
    const std::lock_guard<std::mutex> hold(shown_lock());
    shown() = std::move(next);
}

Shown copy_shown() {
    const std::lock_guard<std::mutex> hold(shown_lock());
    return shown();
}


#if defined(PORTABLEKIT_HAS_RENDERER)
std::string with_commas(std::int64_t n) {
    std::string digits = std::to_string(n < 0 ? -n : n);
    for (int i = static_cast<int>(digits.size()) - 3; i > 0; i -= 3) digits.insert(static_cast<std::size_t>(i), ",");
    return n < 0 ? "-" + digits : digits;
}

constexpr ImU32 kWhite = IM_COL32(255, 255, 255, 255);
constexpr ImU32 kGrey = IM_COL32(200, 204, 215, 255);
constexpr ImU32 kYellow = IM_COL32(255, 230, 50, 255);
constexpr ImU32 kEdge = IM_COL32(40, 40, 48, 255);
constexpr ImU32 kBand = IM_COL32(10, 12, 24, 120);
// The PSP's symbols, as the Jecht lines draw them.
constexpr ImU32 kTriangleColour = IM_COL32(110, 230, 160, 255);
constexpr ImU32 kCircleColour = IM_COL32(255, 120, 130, 255);
constexpr ImU32 kCrossColour = IM_COL32(130, 175, 255, 255);
constexpr ImU32 kSquareColour = IM_COL32(255, 140, 215, 255);

// The lines' places, in the PSP's pixels.
constexpr float kInputsTop = 70.0f;
constexpr float kInputsBottom = 212.0f;
constexpr float kLineStep = 10.0f;
constexpr float kTextSize = 9.0f;
constexpr float kLeftEdge = 4.0f, kRightEdge = 476.0f;
constexpr float kDamageTop = 30.0f;
// The pause's page heading: in the space between PAUSED and the first row.
constexpr float kHeadingMiddle = 67.5f;
constexpr float kHeadingSize = 10.5f;

struct Canvas {
    ImDrawList *draw = nullptr;
    ImFont *font = nullptr;
    portablekit::ui::GamePicture picture;
    float sx = 1.0f, sy = 1.0f;
    float x(float psp) const { return picture.left + psp * sx; }
    float y(float psp) const { return picture.top + psp * sy; }
};

float text_width(const Canvas &c, float size, const std::string &s) {
    return c.font->CalcTextSizeA(size, 1.0e9f, 0.0f, s.c_str()).x;
}

// Text with the game's dark edge, as the Jecht lines have it.
void edged_text(const Canvas &c, float x, float top, float size, ImU32 colour, const std::string &s) {
    const float edge = std::max(1.0f, 0.6f * c.sy);
    for (int dx = -1; dx <= 1; ++dx)
        for (int dy = -1; dy <= 1; ++dy)
            if (dx != 0 || dy != 0)
                c.draw->AddText(c.font, size, ImVec2(x + dx * edge, top + dy * edge), kEdge, s.c_str());
    c.draw->AddText(c.font, size, ImVec2(x, top), colour, s.c_str());
}

// A button as the Button prompts setting names it: the PSP's and
// PlayStation's symbols as shapes (empty name), the others' names.
enum class Shape { None, Triangle, Circle, Cross, Square };
struct Face {
    std::string name;
    Shape shape = Shape::None;
};

Face face_of(std::uint32_t button) {
    namespace pki = portablekit::input;
    const pki::ButtonPrompts p = current_button_prompts();
    const auto key = [&](pki::PromptKey k) {
        const pki::Binding b = p.keys[static_cast<std::size_t>(k)];
        return b == pki::kNone ? std::string("?") : pki::name(b);
    };
    if (button == kL || button == kR) {
        const bool left = button == kL;
        switch (p.style) {
        case pki::PromptStyle::Keyboard: return {key(left ? pki::PromptKey::L : pki::PromptKey::R)};
        case pki::PromptStyle::Xbox:
            if (p.l_r_on_triggers) return {left ? "LT" : "RT"};
            if (p.numbered_shoulders) return {left ? "L1" : "R1"};
            return {left ? "LB" : "RB"};
        case pki::PromptStyle::PlayStation: return {p.l_r_on_triggers ? (left ? "L2" : "R2") : (left ? "L1" : "R1")};
        case pki::PromptStyle::Nintendo: return {p.l_r_on_triggers ? (left ? "ZL" : "ZR") : (left ? "L" : "R")};
        default: return {left ? "L" : "R"};
        }
    }
    const pki::FaceButton where = button == kTriangle ? p.triangle
                                  : button == kCircle ? p.circle
                                  : button == kCross  ? p.cross
                                                      : p.square;
    const auto letter = [&](const char *south, const char *east, const char *west, const char *north) {
        switch (where) {
        case pki::FaceButton::South: return std::string(south);
        case pki::FaceButton::East: return std::string(east);
        case pki::FaceButton::West: return std::string(west);
        case pki::FaceButton::North: return std::string(north);
        }
        return std::string(south);
    };
    switch (p.style) {
    case pki::PromptStyle::Xbox: return {letter("A", "B", "X", "Y")};
    case pki::PromptStyle::Nintendo: return {letter("B", "A", "Y", "X")};
    case pki::PromptStyle::Keyboard:
        return {key(button == kTriangle ? pki::PromptKey::Triangle
                    : button == kCircle ? pki::PromptKey::Circle
                    : button == kCross  ? pki::PromptKey::Cross
                                        : pki::PromptKey::Square)};
    default:
        return {"", button == kTriangle ? Shape::Triangle
                    : button == kCircle ? Shape::Circle
                    : button == kCross  ? Shape::Cross
                                        : Shape::Square};
    }
}

constexpr std::uint32_t kButtonOrder[] = {kL, kR, kSquare, kTriangle, kCross, kCircle};

float button_width(const Canvas &c, float h, const Face &f) {
    if (f.name.empty()) return h;
    return std::max(h, text_width(c, h * 0.8f, f.name) + h * 0.45f);
}

void draw_button(const Canvas &c, float x, float top, float h, const Face &f) {
    const float w = button_width(c, h, f);
    const ImVec2 a(x, top), b(x + w, top + h);
    c.draw->AddRectFilled(a, b, IM_COL32(70, 72, 90, 235), h * 0.22f);
    c.draw->AddRect(a, b, IM_COL32(220, 222, 235, 255), h * 0.22f, 0, std::max(1.0f, 0.3f * c.sy));
    const ImVec2 mid((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
    const float line = std::max(1.5f, 0.55f * c.sy);
    const float r = h * 0.27f;
    switch (f.shape) {
    case Shape::Triangle:
        c.draw->AddTriangle(ImVec2(mid.x, mid.y - r), ImVec2(mid.x + r * 1.05f, mid.y + r * 0.8f),
                            ImVec2(mid.x - r * 1.05f, mid.y + r * 0.8f), kTriangleColour, line);
        break;
    case Shape::Circle: c.draw->AddCircle(mid, r, kCircleColour, 20, line); break;
    case Shape::Cross:
        c.draw->AddLine(ImVec2(mid.x - r, mid.y - r), ImVec2(mid.x + r, mid.y + r), kCrossColour, line);
        c.draw->AddLine(ImVec2(mid.x - r, mid.y + r), ImVec2(mid.x + r, mid.y - r), kCrossColour, line);
        break;
    case Shape::Square:
        c.draw->AddRect(ImVec2(mid.x - r * 0.9f, mid.y - r * 0.9f), ImVec2(mid.x + r * 0.9f, mid.y + r * 0.9f),
                        kSquareColour, 0.0f, 0, line);
        break;
    case Shape::None: {
        const float size = h * 0.8f;
        c.draw->AddText(c.font, size, ImVec2(mid.x - text_width(c, size, f.name) * 0.5f, top + h * 0.1f), kWhite,
                        f.name.c_str());
        break;
    }
    }
}

// The stick's direction: an arrow, or nothing for none.
void draw_dir(const Canvas &c, float x, float top, float h, int dir) {
    const ImVec2 mid(x + h * 0.5f, top + h * 0.5f);
    if (dir == 5) return;  // the stick neutral: no arrow
    const int col = (dir - 1) % 3, row = (dir - 1) / 3;  // 1 2 3 the bottom row
    float vx = static_cast<float>(col - 1), vy = static_cast<float>(1 - row);
    const float len = std::sqrt(vx * vx + vy * vy);
    vx /= len;
    vy /= len;
    const float reach = h * 0.42f;
    const ImVec2 tip(mid.x + vx * reach, mid.y + vy * reach), tail(mid.x - vx * reach, mid.y - vy * reach);
    const ImVec2 base(tip.x - vx * h * 0.34f, tip.y - vy * h * 0.34f);
    c.draw->AddLine(tail, base, kWhite, std::max(1.5f, h * 0.14f));
    c.draw->AddTriangleFilled(tip, ImVec2(base.x - vy * h * 0.24f, base.y + vx * h * 0.24f),
                              ImVec2(base.x + vy * h * 0.24f, base.y - vx * h * 0.24f), kWhite);
}

// One column of the input display, at the left edge or right-aligned at the
// right one, from `top` down to kInputsBottom.
void draw_inputs(const Canvas &c, const std::vector<InputLine> &lines, bool right, float top) {
    const float h = kTextSize * 0.95f * c.sy;
    const float size = kTextSize * c.sy;
    const float gap = 1.5f * c.sx;
    const std::size_t room = static_cast<std::size_t>(std::max(0.0f, (kInputsBottom - top) / kLineStep));
    for (std::size_t i = 0; i < lines.size() && i < room; ++i) {
        const InputLine &l = lines[i];
        std::vector<Face> faces;
        for (const std::uint32_t b : kButtonOrder)
            if (l.buttons & b) faces.push_back(face_of(b));
        const std::string ms = with_commas(std::lround(static_cast<float>(l.reads) * kMsPerRead));
        const std::string times = l.count > 1u ? "x" + std::to_string(l.count) : std::string();
        float width = h + gap;
        for (const Face &f : faces) width += button_width(c, h, f) + gap;
        if (!times.empty()) width += gap + text_width(c, size, times);
        width += gap + text_width(c, size, ms);
        const float line_top = c.y(top + static_cast<float>(i) * kLineStep);
        float x = right ? c.x(kRightEdge) - width : c.x(kLeftEdge);
        const float pad = 1.5f * c.sx;
        c.draw->AddRectFilled(ImVec2(x - pad, line_top - 0.5f * c.sy), ImVec2(x + width + pad, line_top + h + 0.5f * c.sy),
                              kBand, h * 0.2f);
        draw_dir(c, x, line_top, h, l.dir);
        x += h + gap;
        for (const Face &f : faces) {
            draw_button(c, x, line_top, h, f);
            x += button_width(c, h, f) + gap;
        }
        if (!times.empty()) {
            edged_text(c, x + gap, line_top - 0.05f * h, size, kYellow, times);
            x += gap + text_width(c, size, times);
        }
        edged_text(c, x + gap, line_top - 0.05f * h, size, i == 0 ? kWhite : kGrey, ms);
    }
}

std::string combo_text(const Combo &k) {
    std::string s = std::to_string(k.hits) + (k.hits == 1 ? " hit" : " hits");
    if (k.brave > 0) s += ", " + with_commas(k.brave) + " Bravery";
    if (k.hp > 0) s += ", " + with_commas(k.hp) + " HP";
    return s;
}

std::string percent(float gauge) { return std::to_string(static_cast<int>(std::lround(gauge / 100.0f))) + "%"; }

// Damage info's lines, right-aligned under the level at the top right; where
// they end.
float draw_damage(const Canvas &c, const Shown &s) {
    struct Line {
        std::string text;
        std::string extra;  // in yellow after it
    };
    std::vector<Line> lines;
    if (s.has_hit) lines.push_back({"Last hit: " + with_commas(s.hit) + (s.hit_hp ? " HP" : " Bravery"), ""});
    if (s.has_combo) {
        lines.push_back({"Combo: " + combo_text(s.combo), s.combo.brave_break ? "  Brave Break" : ""});
        // EX and Assist gained, when the combo gained any.
        const bool ex = s.combo.ex >= 50.0f, assist = s.assist && s.combo.assist >= 50.0f;
        if (ex || assist) {
            std::string gained = ex ? "EX +" + percent(s.combo.ex) : "";
            if (assist) gained += (ex ? ", Assist +" : "Assist +") + percent(s.combo.assist);
            lines.push_back({gained, ""});
        }
    }
    if (s.has_best) lines.push_back({"Best combo: " + combo_text(s.best), ""});
    const float size = kTextSize * c.sy;
    float top = kDamageTop;
    for (const Line &l : lines) {
        const float w = text_width(c, size, l.text), we = l.extra.empty() ? 0.0f : text_width(c, size, l.extra);
        const float x = c.x(kRightEdge) - w - we;
        const float pad = 1.5f * c.sx;
        c.draw->AddRectFilled(ImVec2(x - pad, c.y(top) - 0.5f * c.sy), ImVec2(c.x(kRightEdge) + pad, c.y(top) + size),
                              kBand, size * 0.2f);
        edged_text(c, x, c.y(top), size, kWhite, l.text);
        if (!l.extra.empty()) edged_text(c, x + w, c.y(top), size, kYellow, l.extra);
        top += kLineStep;
    }
    return top;
}

void draw_heading(const Canvas &c, const std::string &heading) {
    const float size = kHeadingSize * c.sy;
    const float w = text_width(c, size, heading);
    const float x = c.x(240.0f) - w * 0.5f, top = c.y(kHeadingMiddle) - size * 0.5f;
    const float pad = 4.0f * c.sx;
    c.draw->AddRectFilled(ImVec2(x - pad, top - 0.5f * c.sy), ImVec2(x + w + pad, top + size + 0.5f * c.sy), kBand,
                          size * 0.25f);
    edged_text(c, x, top, size, kWhite, heading);
}

bool display_visible() { return copy_shown().visible; }

void display_draw() {
    const Shown s = copy_shown();
    if (!s.visible) return;
    Canvas c;
    c.draw = ImGui::GetForegroundDrawList();
    c.font = portablekit::ui::game_text_font();
    c.picture = portablekit::ui::game_picture();
    c.sx = c.picture.width / 480.0f;
    c.sy = c.picture.height / 272.0f;
    if (!s.heading.empty()) draw_heading(c, s.heading);
    float right_top = kInputsTop;
    if (s.damage) right_top = std::max(right_top, draw_damage(c, s) + 4.0f);
    if (s.inputs == Inputs::You || s.inputs == Inputs::Both) draw_inputs(c, s.lines[0], false, kInputsTop);
    if (s.inputs == Inputs::Opponent || s.inputs == Inputs::Both) draw_inputs(c, s.lines[1], true, right_top);
}
#endif

void update(psprecomp::GuestMemory &m, std::uint32_t buffer, std::uint32_t count) {
    State &t = state();
    ++t.reads;
    const std::uint32_t field = m.load32(kBattleManager);
    const std::uint32_t one = ram(field) ? m.load32(field + 0x38u) : 0u;
    const std::uint32_t two = ram(field) ? m.load32(field + 0x3Cu) : 0u;
    const std::uint32_t flow = m.load32(kFlow);
    const int phase = ram(flow) ? static_cast<int>(m.load32(flow + 8u)) : -1;
    const bool fighting = ram(one) && ram(two) && phase == 0;
    t.fight_reads = fighting ? t.fight_reads + 1u : 0u;
    const std::uint32_t buttons = ram(buffer) ? m.load32(buffer + 4u) : 0u;

    if (const unsigned n = reset_test_reads(); n != 0u && ram(one) && ram(two)) {
        if (!t.saved && fighting && t.fight_reads == n) {
            t.want_save = true;
        } else if (t.saved && (buttons & kSelect) != 0u && (t.last_buttons & kSelect) == 0u) {
            t.want_restore = true;
        }
    }
    t.last_buttons = buttons;
    if ((buttons & (kCross | kCircle)) == 0u) t.pause_held = false;
    if (active() && ram(one) && ram(two) && ram(buffer)) {
        // A new start of the fight loads the game's own record of the buttons
        // held then (none), so a button still held from the press that
        // started it again (Cross on Retry) would count as a new press: a
        // jump at the fight's first read (run s5). Held buttons are taken out
        // of player 1's samples until they are let go.
        if (t.held_through[0] != 0u) {
            std::uint32_t now = 0u;
            for (std::uint32_t i = 0; i < count; ++i) now |= m.load32(buffer + i * kSample + 4u);
            t.held_through[0] &= now;
            for (std::uint32_t i = 0; i < count; ++i) {
                const std::uint32_t at = buffer + i * kSample + 4u;
                m.store32(at, m.load32(at) & ~t.held_through[0]);
            }
        }
        take_select(m, t, buffer, count, field, phase);
        if (t.recentre_reads != 0u) {
            --t.recentre_reads;
            for (std::uint32_t i = 0; i < count; ++i) {
                const std::uint32_t at = buffer + i * kSample + 4u;
                m.store32(at, m.load32(at) | kSelect);
            }
        }
    } else {
        t.select_held = false;
        t.recentre_reads = 0u;
        t.held_through[0] = t.held_through[1] = 0u;
    }
    commands(m, t, one, two);
    watch_start(m, t, one, two, phase);
    if (t.leave != Leave::None) leave_read(t, ram(one) && ram(two));
    if (enabled()) {
        const bool live = active() && ram(one) && ram(two) && t.start != nullptr && phase == 0 && t.leave == Leave::None;
        if (live) read_hits(m, one, two);
        feed_opponent(m, t, one, two, live);
        if (live) apply_gauges(m, t, one, two);
        read_display(m, t, one, two, live, live && !pause_shut(m, field));
    }

    if (!tracing() || !ram(one) || !ram(two)) return;
    std::string stable, moving;
    char head[128];
    std::snprintf(head, sizeof head, " ph %d mode %d pad %08X pl %u", phase, static_cast<int>(m.load32(field + 0x4Cu)),
                  buttons, m.load32(field + kPauseList + kListState));
    stable += head;
    stable += " | P1";
    describe(m, one, stable, moving);
    stable += " | P2";
    moving += " |";
    describe(m, two, stable, moving);
    if (stable == t.last && t.reads < t.last_print + 15u) return;
    t.last = stable;
    t.last_print = t.reads;
    std::printf("[training] r %llu%s ||%s\n", static_cast<unsigned long long>(t.reads), stable.c_str(),
                moving.c_str());
    std::fflush(stdout);
}

// ---- The music through a new start of the fight --------------------------------
//
// The battle music is an ATRAC stream. Main 0x088A0098 runs its stream manager
// (state at 0x089D6C50, 4 playing; the slot at 0x089D6C40, -1 none; the open
// file at 0x089D6C3C). The sound library, *0x089DA420, has four players (+0x08
// to +0x14); the music's is the one whose +0x00 is the slot: +0x04 its ATRAC
// id, +0x40 a read of the stream on, +0x44 the file offset of the next data.
// When its buffer runs low the mixer (a thread, main 0x08991D60) names it at
// the library's +0x8FC; the manager asks the ATRAC context where the next data
// is (main 0x08992780: sceAtracGetStreamDataInfo), seeks when +0x44 is not that
// offset, reads, and adds it (main 0x08990680: sceAtracAddStreamData, +0x44
// moved on, +0x40 and +0x8FC cleared).
//
// Loading the fight's snapshot put all of it back: the music started again
// from where it was when the fight began (the owner, 7 December). Now, when
// the same track plays as at the fight's start, the load leaves its ATRAC
// context as it is (PortableKit's keep_atrac_through_restore): the decoder
// and its stream data go on from where the music is. The player's state in
// guest memory comes back as at the fight's start, so its +0x44 is set to no
// offset: its next read seeks to where the kept context wants it. A read on at
// the fight's start would add its data to the kept context once loaded, so
// the start's snapshot waits a read or two until none is on. What the player
// had decoded but not yet played at the start (its buffer, a few frames)
// plays once more after the load. D012_TRAINING_KEEP_MUSIC=0: the music
// starts again with the fight, as before.
constexpr std::uint32_t kMusicSlot = 0x089D6C40u, kMusicFile = 0x089D6C3Cu, kMusicState = 0x089D6C50u;
constexpr std::uint32_t kMusicPlaying = 4u;
constexpr std::uint32_t kSoundLibrary = 0x089DA420u, kLibraryPlayers = 0x08u, kLibraryWaiting = 0x8FCu;
constexpr std::uint32_t kPlayerAtrac = 0x04u, kPlayerReading = 0x40u, kPlayerNextOffset = 0x44u;
constexpr unsigned kStartWaits = 30u;

bool keep_music_on() {
    static const bool on = [] {
        const char *v = std::getenv("D012_TRAINING_KEEP_MUSIC");
        return v == nullptr || std::strcmp(v, "0") != 0;
    }();
    return on;
}

Music music_of(const psprecomp::GuestMemory &m) {
    Music out;
    const std::int32_t slot = static_cast<std::int32_t>(m.load32(kMusicSlot));
    const std::uint32_t library = m.load32(kSoundLibrary);
    if (slot == -1 || !ram(library)) return out;
    for (std::uint32_t k = 0; k < 4u; ++k) {
        const std::uint32_t player = m.load32(library + kLibraryPlayers + 4u * k);
        if (ram(player) && static_cast<std::int32_t>(m.load32(player)) == slot) {
            out.player = player;
            break;
        }
    }
    if (out.player == 0u) return out;
    out.playing = m.load32(kMusicState) == kMusicPlaying;
    out.id = static_cast<std::int32_t>(m.load32(out.player + kPlayerAtrac));
    out.file = m.load32(kMusicFile);
    out.reading = m.load32(library + kLibraryWaiting) == out.player && m.load8(out.player + kPlayerReading) != 0u;
    return out;
}

// Before the load: whether the music plays on through it (its context then
// kept by the restore).
bool keep_music(const psprecomp::GuestMemory &m, const State &t) {
    if (!keep_music_on()) return false;
    const Music now = music_of(m);
    const Music &then = t.start_music;
    const char *why = !now.playing                                                              ? "no music plays"
                      : !then.playing                                                           ? "none at the fight's start"
                      : now.id != then.id || now.player != then.player || now.file != then.file ? "another track"
                      : then.reading ? "a read of it was on at the fight's start"
                                     : nullptr;
    if (why != nullptr) {
        std::printf("[training] the music starts again with the fight (%s)\n", why);
        return false;
    }
    ext::keep_atrac_through_restore(now.id);
    return true;
}

// After the load: the player's next read seeks to where its kept context is.
void music_after_load(psprecomp::GuestMemory &m, const State &t) {
    m.store8(t.start_music.player + kPlayerReading, 0u);
    m.store32(t.start_music.player + kPlayerNextOffset, 0xFFFFFFFFu);
    std::printf("[training] the music plays on through the load (ATRAC id %d)\n", t.start_music.id);
}

constexpr const char *kTrainingKey = "game.training";

} // namespace

bool enabled() {
    static const bool value = [] {
        if (const char *text = std::getenv("D012_TRAINING"); text != nullptr && *text != '\0')
            return std::strcmp(text, "0") != 0;
        // settings.ini's game.training, which PortableKit's own settings leave
        // alone (they rewrite only their keys). On when it is not there.
        try {
            const std::filesystem::path dir = portablekit::install::user_data_directory();
            if (!std::filesystem::exists(dir / portablekit::install::kSettingsFile)) return true;
            const portablekit::install::SettingsEntries entries = portablekit::install::read_settings_file(dir);
            const auto found = entries.find(kTrainingKey);
            if (found == entries.end()) return true;
            const std::string &text = found->second;
            if (text == "0" || text == "off" || text == "false") {
                std::printf("[training] Training off (settings.ini %s=%s)\n", kTrainingKey, text.c_str());
                return false;
            }
        } catch (const std::exception &e) {
            std::fprintf(stderr, "[training] settings.ini not read for %s: %s\n", kTrainingKey, e.what());
        }
        return true;
    }();
    return value;
}

bool active() { return enabled() && state().chosen; }

bool wants_second_pad() { return active() && settings().control == Control::Controller2; }

void set_chosen(bool chosen) {
    State &s = state();
    if (s.chosen != chosen) std::printf("[training] %s\n", chosen ? "Training chosen" : "Training off");
    std::fflush(stdout);
    s.chosen = chosen;
}

bool knockout() {
    State &t = state();
    if (!active() || !t.start || t.leave != Leave::None) return false;
    t.want_load_start = true;
    std::printf("[training] knockout %u: the fight starts again\n", ++t.knockouts);
    std::fflush(stdout);
    return true;
}

void after_dispatch(psprecomp::Runtime &rt) {
    State &t = state();
    if (t.want_start || t.want_load_start) {
        const auto began = Clock::now();
        const bool load = t.want_load_start && t.start;
        if (t.want_start) {
            const Music music = music_of(rt.memory());
            if (music.reading && t.start_waits < kStartWaits) {
                ++t.start_waits;  // the music's read is on: the next dispatch
                return;
            }
            t.want_start = false;
            t.start_waits = 0u;
            t.start_music = music;
            t.start = portablekit::snapshot::save(rt);
        } else if (load) {
            const bool kept = keep_music(rt.memory(), t);
            portablekit::snapshot::restore(rt, *t.start);
            if (kept) music_after_load(rt.memory(), t);
        }
        t.want_load_start = false;
        // The gauges set once on the fight's start, and the held Assist and
        // the maximum HP taken again from what the snapshot has.
        t.gauges_once = true;
        t.quiet_reads = 0u;
        t.assist_held[0] = t.assist_held[1] = -1.0f;
        display_reset();
        if (load) {
            t.max_written[0] = t.max_written[1] = true;
            t.held_through[0] = t.held_through[1] = kShownButtons;
        }
        const bool swapped = settings().start == Start::Swapped && t.start != nullptr;
        if (swapped) {
            swap_sides(rt.memory());
            t.recentre_reads = kRecentreReads;
        }
        std::printf("[training] the fight's snapshot %s at read %llu in %.2f ms%s\n", load ? "loaded" : "saved",
                    static_cast<unsigned long long>(t.reads),
                    std::chrono::duration<double, std::milli>(Clock::now() - began).count(),
                    swapped ? ", the sides swapped" : "");
        std::fflush(stdout);
        return;
    }
    if (!t.want_save && !t.want_restore) return;
    const auto began = Clock::now();
    if (t.want_save) {
        t.want_save = false;
        t.saved = portablekit::snapshot::save(rt);
        std::printf("[training] reset test: saved at read %llu in %.2f ms\n", static_cast<unsigned long long>(t.reads),
                    std::chrono::duration<double, std::milli>(Clock::now() - began).count());
    } else {
        t.want_restore = false;
        portablekit::snapshot::restore(rt, *t.saved);
        std::printf("[training] reset test: load %u at read %llu in %.2f ms\n", ++t.restores,
                    static_cast<unsigned long long>(t.reads),
                    std::chrono::duration<double, std::milli>(Clock::now() - began).count());
    }
    std::fflush(stdout);
}

namespace {

// The winner decision, when local versus is off (with it on, the split view's
// override of the same function asks knockout(): d012_split_view.cpp).
void run_winner_decision(Guest *g, const decomp::CallState &in, GuestRegs &) {
    if ((in.gpr[6] & 0xFFu) == 0u && knockout()) return;
    GuestRegs regs{};
    for (int i = 0; i < 8; ++i) regs.a[i] = in.gpr[4 + i];
    for (int i = 0; i < 4; ++i) regs.f[i] = in.fpr[12 + i];
    decomp::call_original(g, kWinnerDecision, regs);
}

// D012_TRACE_PAUSE=1: the game's list widget (main 0x088D7xxx), which the
// battle's pause menu is made of: each row added, each list opened, cleared
// and answered, with the caller. For hooking Training's rows into the pause.
GuestRegs pause_args(const decomp::CallState &in) {
    GuestRegs regs{};
    for (int i = 0; i < 8; ++i) regs.a[i] = in.gpr[4 + i];
    for (int i = 0; i < 4; ++i) regs.f[i] = in.fpr[12 + i];
    return regs;
}

void trace_list_add(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    GuestRegs regs = pause_args(in);
    decomp::call_original(g, 0x088D72E8u, regs);
    out.v0 = regs.v0;
    std::printf("[pause-trace] add row: list %08X id %d help %d a3 %08X a4 %08X flag %u -> %d (from %08X)\n", in.gpr[4],
                static_cast<int>(in.gpr[5]), static_cast<int>(in.gpr[6]), in.gpr[7], in.gpr[8], in.gpr[9] & 0xFFu,
                static_cast<int>(regs.v0), in.gpr[31]);
    std::fflush(stdout);
}

void trace_list_clear(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    GuestRegs regs = pause_args(in);
    decomp::call_original(g, 0x088D727Cu, regs);
    out.v0 = regs.v0;
    std::printf("[pause-trace] clear: list %08X (from %08X)\n", in.gpr[4], in.gpr[31]);
    std::fflush(stdout);
}

void trace_list_open(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    GuestRegs regs = pause_args(in);
    decomp::call_original(g, 0x088D743Cu, regs);
    out.v0 = regs.v0;
    std::printf("[pause-trace] open: list %08X pad %08X index %d a3 %u a4 %u -> %d (from %08X)\n", in.gpr[4], in.gpr[5],
                static_cast<int>(in.gpr[6]), in.gpr[7], in.gpr[8] & 0xFFu, static_cast<int>(regs.v0), in.gpr[31]);
    std::fflush(stdout);
}

struct PauseTrace {
    PauseTrace() {
        if (!env_on("D012_TRACE_PAUSE")) return;
        using decomp::Module;
        using decomp::Returns;
        static const decomp::Override overrides[] = {
            {0x088D72E8u, "trace_list_add", Module::Main, Returns::Integer, &trace_list_add},
            {0x088D727Cu, "trace_list_clear", Module::Main, Returns::Integer, &trace_list_clear},
            {0x088D743Cu, "trace_list_open", Module::Main, Returns::Integer, &trace_list_open},
        };
        decomp::add_overrides(overrides, sizeof overrides / sizeof overrides[0], true);
    }
} pause_trace;

struct PauseHooks {
    PauseHooks() {
        if (!enabled()) return;
        using decomp::Module;
        using decomp::Returns;
        static const decomp::Override overrides[] = {
            {kListFinish, "training_pause_rows", Module::Main, Returns::Integer, &run_list_finish},
            {kLabelLookup, "training_pause_label", Module::Main, Returns::Integer, &run_label},
            {kBandShow, "training_pause_band", Module::Main, Returns::Integer, &run_band_show},
            {kListSelected, "training_pause_choice", Module::Main, Returns::Integer, &run_selected},
            {kListStatus, "training_pause_status", Module::Main, Returns::Integer, &run_status},
            {kEndBattle, "training_end_battle", Module::Main, Returns::Nothing, &run_end_battle},
        };
        decomp::add_overrides(overrides, sizeof overrides / sizeof overrides[0], true);
    }
} pause_hooks;

struct GaugeHooks {
    GaugeHooks() {
        if (!enabled()) return;
        static const decomp::Override overrides[] = {
            {kHitEvent, "training_hit_event", decomp::Module::BattleOverlay, decomp::Returns::Nothing, &run_hit_event},
        };
        decomp::add_overrides(overrides, sizeof overrides / sizeof overrides[0], true);
    }
} gauge_hooks;

struct Install {
    Install() {
        if (!enabled() || versus::enabled()) return;
        static const decomp::Override overrides[] = {
            {kWinnerDecision, "training_winner_decision", decomp::Module::BattleOverlay, decomp::Returns::Nothing,
             &run_winner_decision},
        };
        decomp::add_overrides(overrides, sizeof overrides / sizeof overrides[0], true);
    }
} install_overrides;

} // namespace

void install(portablekit::HleRegistrar &hle) {
    static bool installed = false;
    if (installed) return;
    installed = true;
    if (!enabled() && !tracing() && reset_test_reads() == 0u) return;
    const portablekit::HleFunction previous = hle.bound_function("sceCtrl", kSceCtrlReadBufferPositive);
    if (!previous) {
        std::fprintf(stderr, "[training] sceCtrlReadBufferPositive is not bound; no Training\n");
        return;
    }
    std::printf("[training] Training %s; trace %s, reset test %u\n", enabled() ? "built in" : "off",
                tracing() ? "on" : "off", reset_test_reads());
    hle.bind("sceCtrl", kSceCtrlReadBufferPositive, [previous](psprecomp::Runtime &rt, psprecomp::AllegrexContext &ctx) {
        const std::uint32_t buffer = ctx.gpr[4];
        const std::uint32_t count = ctx.gpr[5] < 1u ? 1u : (ctx.gpr[5] > 64u ? 64u : ctx.gpr[5]);
        previous(rt, ctx);
        update(rt.memory(), buffer, count);
    });
#if defined(PORTABLEKIT_HAS_RENDERER)
    if (enabled()) {
        portablekit::ui::add_game_overlay(&display_visible, &display_draw);
    }
#endif
}

} // namespace d012::training
