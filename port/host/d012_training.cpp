// Training mode (docs/port/training-mode.md).
//
// The mode (section 7.3 step 1): Training is a Quick Battle (1-on-1) chosen
// from its Battle Mode row (d012_versus_menu.cpp). Here: its switch and its
// flag, and the endless battle.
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
// instead (knockout()). A forfeit still ends the battle: the game's pause
// menu is the way out until the Training menu (7.3 step 2).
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

struct State {
    bool chosen = false;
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

void update(psprecomp::GuestMemory &m, std::uint32_t buffer) {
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
        previous(rt, ctx);
        update(rt.memory(), buffer);
    });
}

} // namespace d012::training
