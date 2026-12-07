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
//       hold N, at most 48), peek ADDR (8 words), orp PTR MASK (the word PTR
//       points to gets MASK's bits; e.g. orp 089D726C 400000, the save's flag
//       for four Battle Mode rows).
#include "d012_training.hpp"

#include "d012_decomp_harness.hpp"
#include "d012_versus.hpp"
#include "hle/hle_common.hpp"
#include "install/user_data.hpp"
#include "snapshot.hpp"
#include "psprecomp/runtime.hpp"

#if defined(PORTABLEKIT_HAS_RENDERER)
#include "imgui.h"
#include "ui/ui.hpp"
#endif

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
#include <sstream>
#include <string>
#include <vector>

namespace d012::training {
namespace {

using Clock = std::chrono::steady_clock;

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

struct State {
    bool chosen = false;
    // The Training menu and the way out of a fight.
    Leave leave = Leave::None;
    unsigned leave_step = 0;   // the way out's step (kLeaveSteps)
    unsigned leave_reads = 0;  // reads in that step
    // The fight's start, for the reset after a knockout.
    bool intro = false;  // the intro's pose seen in this fight
    std::shared_ptr<const portablekit::snapshot::State> start;
    bool want_start = false;
    bool want_load_start = false;
    unsigned knockouts = 0;
    std::uint64_t reads = 0;
    std::uint64_t fight_reads = 0;  // reads since this fight's phase 0 began
    std::string last;               // the last traced line without positions
    std::uint64_t last_print = 0;
    std::uint32_t last_buttons = 0;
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
                  " f380 %08X %08X %08X mo540 %d mo180 %d atk %08X hits %08X b5B0 %08X ai %d r12B4 %02X",
                  m.load32(f + 0x380u), m.load32(f + 0x384u), m.load32(f + 0x388u),
                  static_cast<int>(static_cast<std::int16_t>(m.load16(f + 0x540u))),
                  static_cast<int>(static_cast<std::int16_t>(m.load16(f + 0x180u))), m.load32(f + 0x101Cu),
                  m.load32(f + 0x6D8u), m.load32(f + 0x5B0u), ram(ai) ? static_cast<int>(m.load32(ai + 0x54u)) : -1,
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
constexpr std::uint32_t kLeft = 0x0080u, kCircle = 0x2000u, kCross = 0x4000u;
// Phase 14: the menu after the fight ("Return to Battle Setup", "Rematch").
constexpr int kPhaseEndMenu = 14;

constexpr std::uint32_t kListAdd = 0x088D72E8u;
constexpr std::uint32_t kListFinish = 0x088D73B4u;
constexpr std::uint32_t kListSelected = 0x088D75F0u;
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

// Training's own messages: its rows' labels (ids from 0x80) and help (from
// 0x90), past the messages the battle's lists use (0 to 0x5F), only ever
// asked for by the list's label and the help line.
struct PauseMessage {
    std::int32_t id;
    const char *text;
};
constexpr std::int32_t kRowChange = 0x80, kRowExit = 0x81;
constexpr std::int32_t kHelpChange = 0x90, kHelpExit = 0x91, kHelpRetry = 0x92;
constexpr PauseMessage kPauseMessages[] = {
    {kRowChange, "Change fighters"},
    {kRowExit, "Exit Training"},
    {kHelpChange, "Leave this fight for the character select."},
    {kHelpExit, "Leave Training for the Battle Mode menu."},
    {kHelpRetry, "Start the fight again from where it began."},
};
// Training's rows after Return to Game and Retry.
struct PauseRow {
    std::int32_t id, help;
};
constexpr PauseRow kPauseRows[] = {{kRowChange, kHelpChange}, {kRowExit, kHelpExit}};
// The messages' strings, in UTF-16 below the EBOOT: 0x80 bytes each.
constexpr std::uint32_t kPauseStrings = 0x08801800u;

const PauseMessage *pause_message(std::int32_t id) {
    for (const PauseMessage &m : kPauseMessages)
        if (m.id == id) return &m;
    return nullptr;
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
bool training_pause_list(Guest *g, gaddr list) {
    if (!active()) return false;
    const gaddr field = g_ld32(g, kBattleManager);
    return ram(field) && list == field + kPauseList;
}

// The list's rows (list +0x5C): from +4, 0x44 bytes each (+0x18 the id, +0x1C
// the help), the count at +0x1E0. Until the list opens a row is only these.
constexpr std::uint32_t kListRows = 0x5Cu, kListRowSize = 0x44u, kListRowId = 0x18u, kListRowHelp = 0x1Cu;
constexpr std::uint32_t kListRowCount = 0x1E0u;
constexpr std::uint32_t kListMaxRows = 7u;

gaddr list_row(gaddr list, std::uint32_t i) { return list + kListRows + 4u + i * kListRowSize; }

// main 0x088D73B4 (list): the list finished. The pause's, in Training:
// Return to Game kept, Retry kept with help of Training's (it starts the
// fight again at once), Forfeit left out (Training's own rows leave through
// it), and Training's rows added.
void run_list_finish(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    const gaddr list = in.gpr[4];
    if (from_range(in, kPauseBuild, kPauseBuildEnd) && training_pause_list(g, list)) {
        const gaddr counter = list + kListRows + kListRowCount;
        std::uint32_t count = g_ld32(g, counter);
        if (count == 3u && g_ld32s(g, list_row(list, 0u) + kListRowId) == kRowReturn &&
            g_ld32s(g, list_row(list, 1u) + kListRowId) == kRowRetry &&
            g_ld32s(g, list_row(list, 2u) + kListRowId) == kRowForfeit) {
            count = 2u;
            g_st32(g, counter, count);
            g_st32(g, list_row(list, 1u) + kListRowHelp, static_cast<std::uint32_t>(kHelpRetry));
        }
        for (const PauseRow &r : kPauseRows)
            if (count++ < kListMaxRows)
                g_call8(g, kListAdd, list, static_cast<std::uint32_t>(r.id), static_cast<std::uint32_t>(r.help), 0u,
                        0u, 0u, 0u, 0u);
    }
    GuestRegs regs = regs_of(in);
    decomp::call_original(g, kListFinish, regs);
    out.v0 = regs.v0;
}

// main 0x088CCD50 (band): a band shown. Not the pause's AP Chance band in a
// Training battle, which gives no AP.
void run_band_show(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    const gaddr field = active() ? g_ld32(g, kBattleManager) : 0u;
    if (tracing())
        std::printf("[training] band shown: %08X (the pause's %08X) from %08X\n", in.gpr[4],
                    ram(field) ? field + kPauseApBand : 0u, in.gpr[31]);
    if (ram(field) && in.gpr[4] == field + kPauseApBand) {
        out.v0 = 0u;
        return;
    }
    GuestRegs regs = regs_of(in);
    decomp::call_original(g, kBandShow, regs);
    out.v0 = regs.v0;
}

void write_utf16(Guest *g, gaddr at, const char *text) {
    for (std::uint32_t i = 0;; ++i) {
        g_st16(g, at + 2u * i, static_cast<std::uint8_t>(text[i]));
        if (text[i] == '\0') break;
    }
}

// main 0x0887A3C8 (descriptor, message file, message): a message's text. For
// a list row's label or the help line, in a Training battle, Training's own
// messages are texts the port makes from its strings, owned by the descriptor
// as one made from a message is (+4 the text, +8 0: not the message cache's).
void run_label(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    const gaddr descriptor = in.gpr[4];
    const bool asker = from_range(in, kRowLabel, kRowLabelEnd) || from_range(in, kHelpLine, kHelpLineEnd);
    const PauseMessage *message =
        asker && active() ? pause_message(static_cast<std::int32_t>(in.gpr[6])) : nullptr;
    if (message == nullptr) {
        GuestRegs regs = regs_of(in);
        decomp::call_original(g, kLabelLookup, regs);
        out.v0 = regs.v0;
        return;
    }
    const gaddr string = kPauseStrings + static_cast<std::uint32_t>(message - kPauseMessages) * 0x80u;
    write_utf16(g, string, message->text);
    const gaddr text = g_call8(g, kTextCreate, g_ld32(g, kTextSystem), 0u, string, 0xFFFFFFFFu, 0u, 0u, 0u, 0u);
    if (text != 0u) g_call1(g, kTextSetUp, text);
    g_st8(g, descriptor, 1u);
    g_st32(g, descriptor + 4u, text);
    g_st8(g, descriptor + 8u, 0u);
    out.v0 = text != 0u ? 0u : 0xFFFFFFFEu;
}

// main 0x088D75F0 (list): the chosen row's id, for the pause's answer
// (battle 0x08B1F538). In Training: Retry starts the fight again and answers
// as Return to Game; Change fighters and Exit Training answer as Forfeit.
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
        t.leave_step = 0u;
        t.leave_reads = 0u;
        out.v0 = static_cast<std::uint32_t>(kRowForfeit);
        std::printf("[training] pause: %s\n", id == kRowExit ? "Exit Training" : "Change fighters");
    }
    std::fflush(stdout);
}

// The way out: the game's own, pressed on player 1's pad, from the forfeit
// question the pause has just opened ("Forfeit this battle?", NO lit): left
// and Cross (YES) end the fight; the menu after it starts on "Return to
// Battle Setup"; back on the setup screen goes to the opponent's pick, back
// again to player 1's, back again to Battle Mode (7.2). Each step presses its
// buttons for a few reads, then waits for the game to get where the step
// leads (at least `reads` reads, at most kStepTimeout). The menus' steps press
// again every second while they wait: the menu after the fight takes input
// only once it is in place, some time after its phase begins (run t8). Their
// presses do nothing once the game is where they lead, and the game's place
// is checked before each press.
enum class Until { Reads, Fallen, EndMenu, Setup, OpponentPick, PlayerPick, NoRoom };
struct LeaveStep {
    std::uint32_t press;
    Until until;
    unsigned reads;
    bool again;
};
constexpr unsigned kPressReads = 3u;
constexpr unsigned kAgainReads = 60u;
constexpr unsigned kStepTimeout = 1800u;  // 30 s: the battle's outro and the loading after it
constexpr LeaveStep kLeaveSteps[] = {
    {0u, Until::Reads, 30u, false},              {kLeft, Until::Reads, 12u, false},
    {kCross, Until::Fallen, 0u, false},          {0u, Until::EndMenu, 30u, false},
    {kCross, Until::Setup, 30u, true},           {kCircle, Until::OpponentPick, 20u, true},
    {kCircle, Until::PlayerPick, 20u, true},     {kCircle, Until::NoRoom, 0u, true},
};
constexpr unsigned kLeaveStepCount = sizeof kLeaveSteps / sizeof kLeaveSteps[0];
// Change fighters stops at player 1's pick, before the last step.
constexpr unsigned kChangeSteps = kLeaveStepCount - 1u;

const char *leave_name(Leave leave) { return leave == Leave::Exit ? "Exit Training" : "Change fighters"; }

bool step_reached(Until until, int phase, bool fighters, int room) {
    switch (until) {
    case Until::Reads: return true;
    case Until::Fallen: return phase >= 1 || !fighters;
    case Until::EndMenu: return phase == kPhaseEndMenu;
    case Until::Setup: return !fighters && room >= 12 && room <= 15;
    case Until::OpponentPick: return room >= 8 && room <= 11;
    case Until::PlayerPick: return room >= 4 && room <= 7;
    case Until::NoRoom: return room < 0;
    }
    return false;
}

// One read of the way out: the buttons it presses (the player's own are held
// back meanwhile), and the next step once the game is there.
void leave_read(psprecomp::GuestMemory &m, State &t, std::uint32_t buffer, std::uint32_t count, int phase,
                bool fighters) {
    const LeaveStep &step = kLeaveSteps[t.leave_step];
    const int room = versus::room_state(m);
    const unsigned settle = kPressReads + step.reads;
    const bool waited = t.leave_reads >= settle;
    const bool there = waited && step_reached(step.until, phase, fighters, room);
    bool pressing = t.leave_reads < kPressReads;
    if (step.again && waited && !there) pressing = (t.leave_reads - settle) % kAgainReads < kPressReads;
    const std::uint32_t press = pressing ? step.press : 0u;
    if (ram(buffer))
        for (std::uint32_t i = 0; i < count; ++i) {
            m.store32(buffer + i * kSample + 4u, press);
            m.store8(buffer + i * kSample + 8u, 0x80u);
            m.store8(buffer + i * kSample + 9u, 0x80u);
        }
    ++t.leave_reads;
    if (there) {
        ++t.leave_step;
        t.leave_reads = 0u;
        const unsigned last = t.leave == Leave::Exit ? kLeaveStepCount : kChangeSteps;
        if (t.leave_step >= last) {
            std::printf("[training] %s: done (room state %d)\n", leave_name(t.leave), room);
            t.leave = Leave::None;
        }
    } else if (t.leave_reads > kPressReads + step.reads + kStepTimeout) {
        std::printf("[training] %s: stopped at step %u (phase %d, room state %d); the player has the pad again\n",
                    leave_name(t.leave), t.leave_step, phase, room);
        t.leave = Leave::None;
    }
    std::fflush(stdout);
}

#if defined(PORTABLEKIT_HAS_RENDERER)
// The cover over the game's own menus while the way out presses them.
bool cover_visible() { return state().leave != Leave::None; }

void cover_draw() {
    namespace ui = portablekit::ui;
    const ui::GamePicture p = ui::game_picture();
    ImDrawList *draw = ImGui::GetForegroundDrawList();
    draw->AddRectFilled({p.left, p.top}, {p.left + p.width, p.top + p.height}, IM_COL32(8, 8, 24, 250));
    const char *text = state().leave == Leave::Exit ? "Leaving Training..." : "Back to the character select...";
    ImFont *font = ui::game_text_font();
    const float size = 16.0f * p.height / 272.0f;
    const ImVec2 extent = font->CalcTextSizeA(size, 10000.0f, 0.0f, text);
    draw->AddText(font, size, {p.left + (p.width - extent.x) * 0.5f, p.top + (p.height - extent.y) * 0.5f},
                  IM_COL32(235, 235, 250, 255), text);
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
    commands(m, t, one, two);
    watch_start(m, t, one, two, phase);
    if (t.leave != Leave::None) leave_read(m, t, buffer, count, phase, ram(one) && ram(two));

    if (!tracing() || !ram(one) || !ram(two)) return;
    std::string stable, moving;
    char head[128];
    std::snprintf(head, sizeof head, " ph %d mode %d pad %08X", phase, static_cast<int>(m.load32(field + 0x4Cu)),
                  buttons);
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

void set_chosen(bool chosen) {
    State &s = state();
    if (s.chosen != chosen) std::printf("[training] %s\n", chosen ? "Training chosen" : "Training off");
    std::fflush(stdout);
    s.chosen = chosen;
}

bool knockout() {
    State &t = state();
    if (!active() || !t.start) return false;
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
            t.want_start = false;
            t.start = portablekit::snapshot::save(rt);
        } else if (load) {
            portablekit::snapshot::restore(rt, *t.start);
        }
        t.want_load_start = false;
        std::printf("[training] the fight's snapshot %s at read %llu in %.2f ms\n", load ? "loaded" : "saved",
                    static_cast<unsigned long long>(t.reads),
                    std::chrono::duration<double, std::milli>(Clock::now() - began).count());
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

void trace_list_status(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    GuestRegs regs = pause_args(in);
    decomp::call_original(g, 0x088D75D4u, regs);
    out.v0 = regs.v0;
    if (regs.v0 != 0u)
        std::printf("[pause-trace] status: list %08X -> %d (from %08X)\n", in.gpr[4], static_cast<int>(regs.v0),
                    in.gpr[31]);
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
            {0x088D75D4u, "trace_list_status", Module::Main, Returns::Integer, &trace_list_status},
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
        };
        decomp::add_overrides(overrides, sizeof overrides / sizeof overrides[0], true);
    }
} pause_hooks;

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
    if (enabled()) portablekit::ui::add_game_overlay(&cover_visible, &cover_draw);
#endif
}

} // namespace d012::training
