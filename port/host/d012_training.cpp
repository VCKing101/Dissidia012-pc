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
#include "d012_discord_rules.hpp"
#include "d012_hud_scale.hpp"
#include "d012_training_rules.hpp"
#include "d012_input.hpp"
#include "d012_manikin_rules.hpp"
#include "d012_package_index.hpp"
#include "d012_versus.hpp"
#include "patched_edition.hpp"
#include "fonts/game_font.hpp"
#include "hle/hle_common.hpp"
#include "portablekit/hle_extension.hpp"
#include "install/user_data.hpp"
#include "snapshot.hpp"
#include "psprecomp/runtime.hpp"

#if defined(PORTABLEKIT_HAS_RENDERER)
#include "d012_button_prompts.hpp"
#include "gpu/vulkan_renderer.hpp"
#include "imgui.h"
#include "input/bindings.hpp"
#include "input/played_bindings.hpp"
#include "settings/settings.hpp"
#include "ui/layer.hpp"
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
#include <map>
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

// The guest's 64 MiB (d012_profile.cpp). The game's own blocks are in the
// first 32, but a disc mod that asks for 64 (Emendatus) has its stack, the
// pad buffer with it, near the top: with 32 here Training never saw a press
// in its pause there (14 December, run em2).
bool ram(std::uint32_t a) { return a >= 0x08800000u && a < 0x0C000000u; }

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

// The ways out of a fight: Exit Training, Change fighters, and Battle
// Setup's Apply and Reload (steps 17 and 18: the battle started again from
// the start, with the fighters, assists, stage, rules and Judgment chosen).
enum class Leave { None, Exit, Change, Reload };

// The battle music's player, as the snapshot's load sees it (see keep_music).
struct Music {
    bool playing = false;
    std::uint32_t player = 0;  // its ATRAC player in the sound library
    std::int32_t id = -1;      // its ATRAC id
    std::uint32_t file = 0;    // the stream's open file
    bool reading = false;      // a read of the stream is on
};
// The pause's pages: its tabs (L and R), the attack picker the Moves tab
// opens, and the assist and fighter pages the Battle Setup tab opens.
enum class Page { Pause, Setup, Opponent, Gauges, Display, Moves, Picker, Assists, Fighters };
constexpr int kTabCount = 6;

using Units = std::vector<std::uint16_t>;

// The pause's rows as the port draws them (step 12): a run of a row's text,
// in UTF-8, at `size` of the rows' text size, dimmer or not.
struct Run {
    std::string text;
    float size = 1.0f;
    bool dim = false;
    bool accent = false;  // an attack's effect, in the colour the game shows it in
    bool yellow = false;  // a Battle Setup choice not yet applied
};
using Runs = std::vector<Run>;
// An attack's description as the Customize screen's Abilities page shows it
// (menu 0x08AD1924), drawn under the rows (step 13): for an HP attack that
// branches from a Bravery attack "Branching from" that one, then the
// description's lines.
struct Info {
    std::vector<Runs> lines;
};
// A row: its id and help message (the game's list's, for its help line and
// its choice) and its text: a name alone, centred, or a name at the left and
// one value at the right (a setting) or two in columns (Gauges, Moves).
struct PanelRow {
    std::int32_t id = 0, help = 0;
    Runs name;
    Runs values[2];
    int value_count = 0;
    bool across = false;  // its one value across the value columns, above the titles (the Moves tab's form)
    bool now = false;     // marked "now": the attack in the slot, the form in use
    bool closed[2] = {false, false};  // a branch cell with nothing to choose (Moves: the attack has none of that type)
    std::shared_ptr<const Info> info[2];  // its attacks' descriptions (Moves: by column; the picker: [0])
};

// A fighter's attack slots in its build: a row of 0x1E bytes for each of its
// three forms (the first 12 the attacks), 0x5A bytes in all (see the move list).
constexpr std::size_t kFormRows = 0x5Au;

// One fighter's attacks in this fight: as its build had them when the fight
// began, and as Training last set them.
struct Attacks {
    std::array<std::uint8_t, kFormRows> build{}, chosen{};
    bool known = false;    // the build read at the fight's start
    bool changed = false;  // Training's differ from the build
};

// Apply and Reload: the assist chosen for a side (none: side -1), as its
// set-up is to have it (write_assist).
struct AssistWant {
    int side = -1;
    std::uint8_t character = 0xFFu, look = 0xFFu;
    std::uint16_t object = 0xFFFFu;
};

// Battle Setup (step 18): a battle's choices, as the fight has them or as the
// tab has them chosen. Stage: a stage table index (0 Random); Judgment: 0 to
// 3, 4 Random; rules: a rules list entry (0 None), -1 the fight's own rules
// when they are none of the list's.
struct Setup {
    std::uint8_t fighter[2] = {0u, 0u}, look[2] = {1u, 1u};
    std::uint8_t assist[2] = {0xFFu, 0xFFu}, assist_look[2] = {1u, 1u};
    int stage = 0, judgment = 0, rules = 0;
    std::string own_rules;  // the fight's rules' name, when they are none of the list's
};

// The battle set-up screen's lists (note_setup): its stage, Judgment and
// rules entries, and the rules records (for entries 1 and up).
struct SetupLists {
    bool known = false;
    std::vector<std::uint8_t> stages, judgments, rules;
    std::vector<std::array<std::uint8_t, d012::training_setup::kRulesRecord>> records;
};

// A fighter the fighter page offers: the save's unlocked ones (main
// 0x088D5AC8), with the looks it has (bit n: look n).
struct FighterChoice {
    std::uint8_t character = 0u;
    std::uint16_t looks = 2u;
};

struct State {
    bool chosen = false;
    // The Training menu and the way out of a fight.
    Leave leave = Leave::None;
    // The pause's page, and whether the port is filling its list again.
    Page page = Page::Pause;
    bool rebuilding = false;
    // Since the list was last filled again: Cross, Circle or Start not yet
    // let go for two reads (the list answers a press a read late: run nt1,
    // Circle let go at a read the list still backed out at), and the reads
    // they have been let go.
    bool pause_held = false;
    unsigned unheld_reads = 0;
    // The row each tab was left on (-1: its first), the box's column on
    // Gauges (0 you, 1 the opponent) and Moves (0 Bravery, 1 HP), and whose
    // attacks Moves shows (0 yours, 1 the opponent's).
    std::int32_t tab_row[kTabCount] = {-1, -1, -1, -1, -1, -1};
    int column = 0;
    int move_side = 0;
    // The picker: the slot it fills (0 to 11; for a branch, its Bravery
    // slot, 0 to 5), the keys it offers (empty first), and the one in the
    // slot now. For a branch (step 14) its type (ta::kBravery, ta::kHp; -1
    // for one of the 12 slots) and the attack it follows (for the heading);
    // and the row the picker goes back to.
    int pick_slot = 0;
    int pick_type = -1;
    std::string pick_from;
    std::int32_t pick_back = 0;
    std::vector<std::uint8_t> picks;
    // The Moves tab's form shown (-1: the one in use), the one fill_page
    // showed, and the row fill_page puts the cursor on (by id; -1 none).
    int move_form = -1;
    int shown_form = 0;
    std::int32_t want_row = -1;
    std::string pick_form;  // the picker's form, in its heading ("" for a fighter without forms)
    // The attacks' descriptions made so far, by ability id.
    std::map<std::uint32_t, std::shared_ptr<const Info>> infos;
    // The page's texts by message id (the helps, and the one row's label the
    // game's list holds), made as the page is filled.
    std::vector<std::pair<std::int32_t, Units>> texts;
    // The page's rows (fill_page), the chosen one and the first shown.
    std::vector<PanelRow> rows;
    int cursor = 0, first = 0;
    // The game's Return to Game help (the pause's own first row's).
    std::int32_t return_help = -1;
    // The pause's buttons held at the last read; those pressed and the
    // cursor's steps (up and down, again while held) not yet taken
    // (panel_input), and the reads up or down has been held.
    std::uint32_t pad_held = 0;
    std::uint32_t panel_pressed = 0;
    int panel_steps = 0;
    unsigned hold_reads = 0;
    // The list's state at the last read, the reads it has had it, and
    // whether its opening (3) came from shut (0), not from a fill again.
    std::uint32_t list_state = 0;
    unsigned state_reads = 0;
    bool fresh_open = false;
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
    // Aerial recovery: the dummy flying from a Bravery attack's knock-away
    // last read, the reads to wait before its taps (kNoRecovery: none this
    // time) and the reads since they began.
    bool flying = false;
    std::uint32_t recover_wait = 0, recover_reads = 0;
    // Chase (step 19): a chase on at the last read, and both fighters'
    // motions then (for the log); the dodge waiting for its read (step 23)
    // and the reads to wait.
    bool chase = false;
    std::int32_t chase_you = -1, chase_dummy = -1;
    bool chase_pending = false;
    unsigned chase_wait = 0;
    // Each fighter's attacks (0 you, 1 the opponent).
    Attacks attacks[2];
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
    // The saved state (Save state, Load state; step 16): a snapshot of the
    // fight as the pause shut after Save state, and its music then; Save
    // state chosen, waiting for the pause to shut; the save asked, and reads
    // it waited for the music's read; Load state chosen. The notice over the
    // fight ("State saved") and reads it has left.
    std::shared_ptr<const portablekit::snapshot::State> state_shot;
    Music state_music;
    bool state_pending = false, want_state_save = false, want_state_load = false;
    unsigned state_waits = 0;
    std::string notice;
    unsigned notice_reads = 0;
    // Battle Setup (steps 17 and 18): the choices as this fight has them and
    // as the tab has them (known: read since the fight began); the set-up
    // screen's lists. The assist and fighter pages: whose they change (0
    // yours, 1 the opponent's), each row's look, and the tab's row they go
    // back to; the assist page leaves that side's fighter off its list.
    Setup fight, draft;
    bool draft_known = false;
    SetupLists lists;
    int setup_side = 0;
    int assist_fighter = -1;
    std::array<std::uint8_t, d012::training_assists::kRows> assist_costumes{};
    std::array<std::uint16_t, d012::training_assists::kRows> assist_looks{};  // each row's looks, a mask
    std::int32_t setup_back = 0;
    std::vector<FighterChoice> fighters;
    std::vector<std::uint8_t> fighter_looks;
    // Apply and Reload: reads since the old battle ended (0: not yet), the
    // attacks changed on Moves kept through the new start, each side's assist
    // to write until the new fight, and the opponent's look for its build.
    unsigned next_reads = 0;
    bool keep_attacks = false;
    AssistWant want[2];
    int want_look = -1;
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
// The saved state belongs to its fight: it goes with the fight's snapshot.
void drop_state(State &t) {
    if (t.state_shot) std::printf("[training] the saved state dropped\n");
    t.state_shot.reset();
    t.state_pending = t.want_state_save = t.want_state_load = false;
    t.state_waits = 0u;
}

void watch_start(const psprecomp::GuestMemory &m, State &t, std::uint32_t one, std::uint32_t two, int phase) {
    if (!active() || !ram(one) || !ram(two)) {
        if (t.start || t.intro) std::printf("[training] the fight's snapshot dropped\n");
        t.intro = false;
        t.start.reset();
        t.want_start = false;
        drop_state(t);
        return;
    }
    const std::int32_t a = motion(m, one), b = motion(m, two);
    if (a == kIntroPose || b == kIntroPose) {
        if (t.start) std::printf("[training] a new fight: its snapshot will be saved again\n");
        t.intro = true;
        t.start.reset();
        drop_state(t);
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
constexpr std::uint32_t kDpadUp = 0x0010u, kDpadRight = 0x0020u, kDpadDown = 0x0040u, kDpadLeft = 0x0080u;
constexpr std::uint32_t kTriangle = 0x1000u, kSquare = 0x8000u, kL = 0x0100u, kR = 0x0200u, kStart = 0x0008u;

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
// The list's state: 4 while it is open and waiting for a choice (3 as it
// opens: run pt1; 5 as it closes, then 0: run dt3).
constexpr std::uint32_t kListState = 0x10u, kListOpen = 4u;
constexpr std::uint32_t kPauseApBand = 0xB0u;  // on FIELD
// The game's rows: their ids.
constexpr std::int32_t kRowReturn = 0, kRowRetry = 1, kRowForfeit = 2;
// The pause's answer that ends the battle for the way out (below, run_end_battle).
constexpr std::uint32_t kLeaveEvent = 13u;

// ---- Training's settings (docs/port/training-mode.md 3.3, 3.4), kept in settings.ini ----

enum class Control { Dummy, Cpu, Controller2 };
enum class Stance { Stand, Jump };
enum class Defence { None, Block, Dodge, BlockAfterHit, DodgeAfterHit, Random };
enum class Recovery { Off, RightAway, Random };
enum class Chase { None, Perfect, Random };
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
enum class PauseSize { Small, Medium, Large, Original };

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
    Recovery recovery = Recovery::Off;
    Chase chase = Chase::None;
    Strength strength = Strength::Average;
    CpuType type = CpuType::Random;
    Gauges gauges[2];  // yours, the opponent's
    Start start = Start::Normal;
    Inputs inputs = Inputs::You;
    Damage damage = Damage::On;
    PauseSize pause_size = PauseSize::Medium;
};

constexpr const char *kControlNames[] = {"Dummy", "CPU", "Controller 2"};
constexpr const char *kControlKeys[] = {"dummy", "cpu", "controller2"};
constexpr const char *kControlHelps[] = {"A dummy that does only what this tab says.", "The game's CPU fights you.",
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
constexpr const char *kRecoveryNames[] = {"Off", "Right away", "Random"};
constexpr const char *kRecoveryKeys[] = {"off", "right_away", "random"};
constexpr const char *kRecoveryHelps[] = {"The dummy does not recover when knocked away.",
                                          "The dummy recovers in the air as soon as it can.",
                                          "The dummy recovers at a random time, or not at all."};
constexpr const char *kChaseNames[] = {"None", "Perfect", "Random"};
constexpr const char *kChaseKeys[] = {"none", "perfect", "random"};
constexpr const char *kChaseHelps[] = {"In a chase, the dummy never dodges.",
                                       "In a chase, the dummy dodges each attack at the right time.",
                                       "In a chase, the dummy dodges with random timing, so some attacks land."};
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
constexpr const char *kPauseSizeNames[] = {"Small", "Medium", "Large", "Original"};
constexpr const char *kPauseSizeKeys[] = {"small", "medium", "large", "original"};
constexpr const char *kPauseSizeHelps[] = {"The pause menu at 60% of the game's size.",
                                           "The pause menu at 70% of the game's size.",
                                           "The pause menu at 85% of the game's size.",
                                           "The pause menu at the game's own size."};
// The pause's size, by PauseSize (step 11).
constexpr float kPauseScales[] = {0.6f, 0.7f, 0.85f, 1.0f};

// ---- Training's rows in the pause, on tabs ------------------------------------
//
// Training's rows (ids from 0x80) and their help (from 0x9F) are past the
// messages the battle's lists use (0 to 0x5F), and are made only for the
// pause's own list: a label asked for one of its rows, a help asked for a
// help one of its rows has. A page is the same list, cleared and filled
// again while the pause stays open (battle 0x08B1EBE8 called again, as the
// game does after the forfeit question's NO). The pages are tabs, which L and
// R go between (their names drawn by the port where the page heading was):
// Pause is the game's Return to Game and Retry with Change fighters and Exit
// Training after them; Opponent, Gauges and Display hold the settings, each
// row its name and its value; Moves holds each fighter's attacks, and opens
// the attack picker. Circle and Start close the pause on any tab, as on the
// game's own (the picker goes back to Moves).
constexpr std::int32_t kRowChange = 0x80, kRowExit = 0x81;
// Save state and Load state (step 16), under Retry; Load state's help while
// nothing is saved.
constexpr std::int32_t kRowSaveState = 0x8A, kRowLoadState = 0x8B, kHelpNoState = 0xAC;
constexpr std::int32_t kRowControl = 0x83, kRowStance = 0x84, kRowDefence = 0x85, kRowStrength = 0x86, kRowType = 0x87;
constexpr std::int32_t kRowDefaults = 0x88, kRowRecovery = 0x89;
constexpr std::int32_t kRowChase = 0x94;  // step 19
constexpr std::int32_t kRowHp = 0x8D, kRowMaxHp = 0x8E, kRowBravery = 0x8F, kRowEx = 0x90, kRowAssist = 0x91;
constexpr std::int32_t kRowRefill = 0x92, kRowStart = 0x93;
constexpr std::int32_t kRowInputs = 0x96, kRowDamage = 0x97, kRowPauseSize = 0x98;
// The Moves tab's rows (one for each command: on the ground and in the air,
// the stick neutral, up and down) and their helps (one for each attack slot:
// the Bravery attacks', then the HP attacks'); the picker's rows (one for
// each attack it offers, 256 at most) and their helps.
// A help is shown again only when the chosen row's help message changes, so
// each help Training shows has its own number: a move's by form, side, column
// and row (0x500 to 0x547), a pick's by its place among all the picks (from
// 0x200). A fighter with forms (Lightning's paradigms, step 13) has a row for
// the form shown first, its help by side and form (0x168 to 0x16E).
constexpr std::int32_t kFirstMove = 0x100, kLastMove = 0x105, kFirstMoveHelp = 0x500;
constexpr std::int32_t kFirstPick = 0x400, kLastPick = 0x4FF, kFirstPickHelp = 0x200;
constexpr std::int32_t kRowForm = 0x99, kFirstFormHelp = 0x168;
// Under a Bravery attack that has branches (step 14), a row for them: its
// Bravery branch in the Bravery column, its HP branch in the HP column; their
// helps by form, side, column and row (0x548 to 0x58F).
constexpr std::int32_t kFirstBranch = 0x110, kLastBranch = 0x115, kFirstBranchHelp = 0x548;
constexpr std::int32_t kHelpRetry = 0x9F;
constexpr std::int32_t kHelpOf = 0x20;  // a row's own help is its id + 0x20
// Battle Setup (steps 17 and 18): the tab's rows; the help all its rows and
// its pages' rows share (in yellow), and the one when this battle cannot be
// set up again; the assist page's rows (None, then each assist) and the
// fighter page's (by character).
constexpr std::int32_t kRowSetupFighter = 0x700, kRowSetupAssist = 0x701, kRowSetupOpponent = 0x702;
constexpr std::int32_t kRowSetupTheirAssist = 0x703, kRowSetupStage = 0x704, kRowSetupRules = 0x705;
constexpr std::int32_t kRowSetupJudgment = 0x706, kRowApply = 0x707, kRowSetupReset = 0x708;
constexpr std::int32_t kHelpSetup = 0x710, kHelpSetupFixed = 0x711;
constexpr std::int32_t kFirstAssist = 0x600, kFirstFighter = 0x720, kLastFighter = 0x742;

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
    // Its helps 0x164 to 0x166, after Pause size's (step 15).
    D012_OPTION(kRowRecovery, "Aerial recovery", "training.recovery", Recovery, 0x164, false),
    // Its helps 0x170 to 0x172, after the forms' (step 19).
    D012_OPTION(kRowChase, "Chase", "training.chase", Chase, 0x170, false),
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
    // Its helps 0x160 to 0x163, past the Defence ones' (from 0xC5) and before
    // the Moves tab's form's (0x168).
    D012_OPTION(kRowPauseSize, "Pause size", "training.pause_size", PauseSize, 0x160, false),
};
#undef D012_OPTION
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
    case kRowRecovery: return static_cast<int>(s.recovery);
    case kRowChase: return static_cast<int>(s.chase);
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
    case kRowPauseSize: return static_cast<int>(s.pause_size);
    default: return 0;
    }
}

void set_value(Settings &s, std::int32_t row, int side, int v) {
    Gauges &g = s.gauges[side & 1];
    switch (row) {
    case kRowControl: s.control = static_cast<Control>(v); break;
    case kRowStance: s.stance = static_cast<Stance>(v); break;
    case kRowDefence: s.defence = static_cast<Defence>(v); break;
    case kRowRecovery: s.recovery = static_cast<Recovery>(v); break;
    case kRowChase: s.chase = static_cast<Chase>(v); break;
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
    case kRowPauseSize: s.pause_size = static_cast<PauseSize>(v); break;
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
        // The Chase row's keys before 17 December: No dodge and Dodge.
        if (const auto f = entries.find("training.chase"); f != entries.end()) {
            if (f->second == "no_dodge") s.chase = Chase::None;
            if (f->second == "dodge") s.chase = Chase::Perfect;
        }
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

// The tabs' rows. Those that do not fit the pause's places scroll (step 12).
// Pause's go after the game's Return to Game and Retry.
constexpr std::int32_t kPauseRows[] = {kRowSaveState, kRowLoadState, kRowChange, kRowExit};
constexpr std::int32_t kOpponentRows[] = {kRowControl, kRowStance, kRowDefence, kRowRecovery, kRowChase,
                                          kRowStrength, kRowType, kRowStart, kRowDefaults};
constexpr std::int32_t kGaugesRows[] = {kRowHp, kRowMaxHp, kRowBravery, kRowEx, kRowAssist, kRowRefill};
constexpr std::int32_t kDisplayRows[] = {kRowInputs, kRowDamage, kRowPauseSize, kRowDefaults};
constexpr std::int32_t kMovesRows[] = {kFirstMove,     kFirstMove + 1, kFirstMove + 2,
                                       kFirstMove + 3, kFirstMove + 4, kLastMove};
constexpr std::int32_t kSetupRows[] = {kRowSetupFighter, kRowSetupAssist, kRowSetupOpponent, kRowSetupTheirAssist,
                                       kRowSetupStage,   kRowSetupRules,  kRowSetupJudgment, kRowApply,
                                       kRowSetupReset};
constexpr const char *kTabNames[kTabCount] = {"Pause", "Battle Setup", "Opponent", "Gauges", "Display", "Moves"};

// The tab a page is on (the picker is Moves', the assist and fighter pages
// Battle Setup's).
int tab_of(Page page) {
    if (page == Page::Picker) return static_cast<int>(Page::Moves);
    if (page == Page::Assists || page == Page::Fighters) return static_cast<int>(Page::Setup);
    return static_cast<int>(page);
}

// The rows of a tab of settings or attacks (the Pause tab's and the picker's
// are made in fill_page).
std::span<const std::int32_t> page_rows(Page page) {
    switch (page) {
    case Page::Opponent: return kOpponentRows;
    case Page::Gauges: return kGaugesRows;
    case Page::Display: return kDisplayRows;
    case Page::Moves: return kMovesRows;
    default: return {};
    }
}

// Whether a page has column titles over its rows.
bool titled(Page page) { return page == Page::Gauges || page == Page::Moves; }

// The fighter a setting's value is for: on Gauges, the box's column.
int value_side(Page page) { return page == Page::Gauges ? state().column : 0; }

// The text of one of Training's messages with a fixed text, or none.
std::optional<std::string> pause_text(std::int32_t id) {
    if (const Option *o = option_of_help(id)) return std::string(o->helps[id - o->help]);
    switch (id) {
    case kRowChange: return "Change fighters";
    case kRowExit: return "Exit Training";
    case kRowDefaults: return "Restore defaults";
    case kRowSaveState: return "Save state";
    case kRowLoadState: return "Load state";
    case kRowSaveState + kHelpOf: return "Keep the fight as it is now. Saving again replaces it.";
    case kRowLoadState + kHelpOf: return "Go back to the state you saved.";
    case kHelpNoState: return "No state saved yet. Choose Save state first.";
    case kHelpRetry: return "Start the fight again. Select does the same.";
    case kRowChange + kHelpOf: return "Leave this fight for the character select.";
    case kRowExit + kHelpOf: return "Leave Training for the Battle Mode menu.";
    case kRowSetupFighter: return "Your fighter";
    case kRowSetupAssist: return "Your assist";
    case kRowSetupOpponent: return "Opponent";
    case kRowSetupTheirAssist: return "Opponent's assist";
    case kRowSetupStage: return "Stage";
    case kRowSetupRules: return "Rules";
    case kRowSetupJudgment: return "Judgment";
    case kRowApply: return "Apply and Reload";
    case kRowSetupReset: return "Reset to Current";
    case kHelpSetupFixed: return "This battle cannot be set up again.";
    case kRowDefaults + kHelpOf: return "Set this tab back as it first was.";
    default: break;
    }
    return std::nullopt;
}

// The help of attack slot `slot` (0 to 11) of the Moves tab's fighter and
// form, and of the form's row.
std::int32_t move_help(const State &t, int slot) {
    return kFirstMoveHelp + (t.shown_form & 3) * 24 + (t.move_side & 1) * 12 + slot;
}

std::int32_t form_help(const State &t) { return kFirstFormHelp + (t.move_side & 1) * 4 + (t.shown_form & 3); }

// The help of the branch of type `type` (0 Bravery, 1 HP) under Moves row
// `line` (0 to 5).
std::int32_t branch_help(const State &t, int type, int line) {
    return kFirstBranchHelp + (t.shown_form & 3) * 24 + (t.move_side & 1) * 12 + (type & 1) * 6 + line;
}

// A row's help message.
std::int32_t help_of(std::int32_t row, Page page) {
    const State &t = state();
    if (row >= kFirstMove && row <= kLastMove) return move_help(t, (t.column & 1) * 6 + (row - kFirstMove));
    if (row == kRowForm) return form_help(t);
    if (row >= kFirstBranch && row <= kLastBranch) return branch_help(t, t.column & 1, row - kFirstBranch);
    if (row >= kFirstPick && row <= kLastPick) return kFirstPickHelp + (row - kFirstPick);
    if ((row >= kFirstAssist && row < kFirstAssist + d012::training_assists::kRows) ||
        (row >= kFirstFighter && row <= kLastFighter) || (row >= kRowSetupFighter && row <= kRowSetupReset))
        return kHelpSetup;
    if (const Option *o = option_of_row(row)) return o->help + value_of(settings(), row, value_side(page));
    return row + kHelpOf;
}

// A text's string is made just before the game makes the text from it (main
// 0x0887D868 reads it then and keeps nothing of it), so one place serves
// them all: in UTF-16 below the EBOOT, between the lobby's string (to
// 0x08802100) and main's Labyrinth rows (0x08803800).
constexpr std::uint32_t kTextString = 0x08802100u, kTextRoom = 0x800u;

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

// main 0x088D73F4 (list, n): the list's rows start at its place n.
constexpr std::uint32_t kListFirstPlace = 0x088D73F4u;

void fill_page(Guest *g, State &t);
int page_places(Page page);
int view_first_of(const State &t);

// main 0x088D73B4 (list): the list finished. The pause's, in Training (step
// 12): the port draws the page's rows (fill_page, display_draw) and the game's
// list holds one row, the chosen one's id and help, hidden (run_pause_layer):
// it shows that row's help, and Cross and Circle answer through it as on the
// game's own list. A pause the game opens starts on the Pause tab, its first
// row, which keeps the help the game gave Return to Game.
void run_list_finish(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    const gaddr list = in.gpr[4];
    if (from_range(in, kPauseBuild, kPauseBuildEnd) && training_pause_list(g, list)) {
        State &t = state();
        const gaddr counter = list + kListRows + kListRowCount;
        if (!t.rebuilding) {
            t.page = Page::Pause;
            t.cursor = t.first = 0;
            t.move_form = -1;
            if (g_ld32(g, counter) >= 1u && g_ld32s(g, list_row(list, 0u) + kListRowId) == kRowReturn)
                t.return_help = g_ld32s(g, list_row(list, 0u) + kListRowHelp);
        }
        fill_page(g, t);
        t.first = view_first_of(t);
        g_st32(g, counter, 0u);
        if (!t.rows.empty()) {
            const PanelRow &r = t.rows[static_cast<std::size_t>(t.cursor)];
            g_call8(g, kListAdd, list, static_cast<std::uint32_t>(r.id), static_cast<std::uint32_t>(r.help), 0u, 0u,
                    0u, 0u, 0u);
        }
        g_call2(g, kListFirstPlace, list, 0u);
        // The rows past the one, still drawn from the page before (the list's
        // clear only counts them out): their text and bar let go, as the
        // row's update does once the list is shut (main 0x088D8BF0).
        for (std::uint32_t i = 1u; i < kListMaxRows; ++i) {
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

// The chosen row put in the game's list's one row: its id (what Cross
// chooses) and help (what the help line shows; it asks again as it changes).
void set_carrier(Guest *g, gaddr list, const PanelRow &r) {
    if (g_ld32(g, list + kListRows + kListRowCount) == 0u) return;
    g_st32(g, list_row(list, 0u) + kListRowId, static_cast<std::uint32_t>(r.id));
    g_st32(g, list_row(list, 0u) + kListRowHelp, static_cast<std::uint32_t>(r.help));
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

// ---- The move list (7.3 steps 7 and 9) ----------------------------------------------
//
// A fighter's attacks, as the Abilities screen shows them. The per-player
// battle setup block (0x09AFB8A0 + side * 0x1060) holds the player's sets; as
// the fight starts each fighter is given a copy of its own (fighter +0x30C),
// and the battle reads that copy whenever it picks an attack (battle
// 0x08AB7F40 marks the combos of the equipped abilities through main
// 0x088CBDFC, asked again each time): a key written there is the attack at the
// next press, any of the character's (run eq1, 9 December: Jecht's never
// equipped block and Jecht Beam, its name banner and effect as in a battle).
// The set in use is the copy +0x10 + copy[0x773] * 0xC6; its character is its
// byte +0xB6; its first 0x5A bytes are a row of 0x1E for each form (battle
// 0x08ACF234 gives the form in use: fighter +0xD5C a table of 0x20-byte
// records, +0xD60 the index, 0 when the record's +0x1C is set), the row's
// first 12 bytes the attacks (one byte each, the ability's key; its id is the
// character << 8 | key; 0xFF empty), then three for each Bravery slot, its
// attack's branches (step 14: main 0x088B7AB8 reads them, 0x088BCD34 writes an
// attack and its branches from a build in system.bin eqaa). Slots 0 to 5 are the Bravery attacks, 6
// to 11 the HP attacks, each three on the ground and three in the air (the
// stick neutral, up, down), as on the Abilities screen (it draws the ground's
// up and down as toward the opponent and away from it). The game's ability
// table (system.bin ablt, a mod's rows included) is *0x089D7294, sorted by id,
// its count at *0x089D7290 +8; main 0x088B1D9C finds a record (0x28 bytes):
// +0x02 its name's message, +0x04 its description's (step 13), +0x06 the
// Bravery attack a branch follows (-1 none), +0x0C its command, +0x16
// Bravery (0) or HP (1), +0x17 ground (0), air (1) or either (0xFF), +0x1E the
// forms it is in (d012_training_rules.hpp). Its name is the game's own: main
// 0x0887AFBC (messages, id, 0) on the ability names the game keeps at
// 0x09B49108 (main_lang.bin ability.bin) gives the string: in a plain table
// (USA) or an OFF4 one, the text after its length in bytes (a u16 or a u32
// before it) with no end of its own; from a UTF-8 one, a copy ended by 0. The
// command is drawn with the game's button symbols (text code 0x1E and an icon:
// 0x2F01 circle, 0x3001 square), which follow the Button prompts setting, and
// its arrows (U+2191, U+2193).
//
// Training changes the copy alone, never the block or the save. The fight's
// snapshot holds the copy as the fight began, so each load puts the build back:
// Training keeps what it set (State::attacks) and writes it again after a load
// (after_dispatch), until the fight is left.
constexpr std::uint32_t kSetupSets = 0x10u, kSetupSetIndex = 0x773u, kSetSize = 0xC6u, kSetCharacter = 0xB6u;
constexpr std::uint32_t kFighterSetup = 0x30Cu;
// The sets lie between +0x10 and the index byte (+0x773): nine at most.
constexpr std::int32_t kMostSets = static_cast<std::int32_t>((kSetupSetIndex - kSetupSets) / kSetSize);
constexpr std::uint32_t kFormTable = 0xD5Cu, kFormIndex = 0xD60u, kFormRecordSize = 0x20u, kFormRecordOff = 0x1Cu;
constexpr std::uint32_t kFormRowSize = 0x1Eu;
constexpr std::uint32_t kAbilityHeader = 0x089D7290u, kAbilityTable = 0x089D7294u, kAbilitySize = 0x28u;
constexpr std::uint32_t kAbilityHelp = 0x04u, kAbilityLink = 0x06u, kAbilityForms = 0x1Eu;
constexpr std::uint32_t kAbilityRecord = 0x088B1D9Cu;  // (id) -> record, 0 when none
constexpr std::uint32_t kMessageString = 0x0887AFBCu;  // (messages, id, 0) -> UTF-16
constexpr std::uint32_t kAbilityNames = 0x09B49108u;
constexpr std::uint16_t kTextIcon = 0x001Eu, kIconCircle = 0x2F01u, kIconSquare = 0x3001u;
// The most of a name read (they end at a 0 well before it).
constexpr std::uint32_t kNameUnits = 64u;
constexpr std::uint32_t kTableOff4 = 0x3446464Fu, kTableUtf8 = 0x38465455u;  // "OFF4", "UTF8"

namespace ta = d012::training_attacks;

// `side`'s fighter (0 you, 1 the opponent) and the set its copy uses, 0 when
// there is none.
gaddr fighter_of(Guest *g, int side) {
    const gaddr field = g_ld32(g, kBattleManager);
    const gaddr fighter = ram(field) ? g_ld32(g, field + 0x38u + 4u * static_cast<std::uint32_t>(side & 1)) : 0u;
    return ram(fighter) ? fighter : 0u;
}

gaddr set_of(Guest *g, gaddr fighter) {
    const gaddr copy = fighter != 0u ? g_ld32(g, fighter + kFighterSetup) : 0u;
    if (!ram(copy)) return 0u;
    const std::int32_t index = g_ld8s(g, copy + kSetupSetIndex);
    return index >= 0 && index < kMostSets ? copy + kSetupSets + static_cast<std::uint32_t>(index) * kSetSize : 0u;
}

std::uint32_t set_of(const psprecomp::GuestMemory &m, std::uint32_t fighter) {
    const std::uint32_t copy = ram(fighter) ? m.load32(fighter + kFighterSetup) : 0u;
    if (!ram(copy)) return 0u;
    const std::int32_t index = static_cast<std::int8_t>(m.load8(copy + kSetupSetIndex));
    return index >= 0 && index < kMostSets ? copy + kSetupSets + static_cast<std::uint32_t>(index) * kSetSize : 0u;
}

// The form in use (battle 0x08ACF234): 0 for a fighter with one.
std::uint32_t form_of(Guest *g, gaddr fighter) {
    const gaddr table = g_ld32(g, fighter + kFormTable);
    if (!ram(table)) return 0u;
    const std::int32_t index = g_ld8s(g, fighter + kFormIndex);
    if (index < 0 || index > 2) return 0u;
    return g_ld8(g, table + static_cast<std::uint32_t>(index) * kFormRecordSize + kFormRecordOff) == 0u
               ? static_cast<std::uint32_t>(index)
               : 0u;
}

// The attack row of the form in use, 0 when there is none.
gaddr attack_row(Guest *g, gaddr fighter) {
    const gaddr set = set_of(g, fighter);
    return set != 0u ? set + form_of(g, fighter) * kFormRowSize : 0u;
}

// The character's abilities in the game's table.
std::vector<ta::Ability> abilities_of(Guest *g, std::uint32_t character) {
    std::vector<ta::Ability> out;
    const gaddr header = g_ld32(g, kAbilityHeader), table = g_ld32(g, kAbilityTable);
    if (!ram(header) || !ram(table)) return out;
    const std::uint32_t count = std::min(g_ld32(g, header + 8u), 4096u);
    for (std::uint32_t i = 0; i < count; ++i) {
        const gaddr record = table + i * kAbilitySize;
        const std::uint32_t id = static_cast<std::uint16_t>(g_ld16s(g, record));
        if ((id >> 8) != character) continue;
        // A branch: the key of the attack it follows (never empty).
        const std::int32_t link = g_ld16s(g, record + kAbilityLink);
        const std::uint8_t from =
            link == -1 ? ta::kEmpty : static_cast<std::uint8_t>(std::min<std::uint32_t>(link & 0xFFu, 0xFEu));
        out.push_back({static_cast<std::uint8_t>(id & 0xFFu), g_ld8(g, record + 0x16u), g_ld8(g, record + 0x17u),
                       g_ld8(g, record + kAbilityForms), from});
    }
    return out;
}

void add_ascii(Units &u, std::string_view text) {
    for (const char c : text) u.push_back(static_cast<std::uint8_t>(c));
}

// A text with a code at its end that is missing its arguments cut back to
// before the code. Such a code would take the string's end (0) as its argument
// and the game would go on reading what is after it (run pt8: a picker row
// showed the end of an older help line).
void whole_codes(Units &u) {
    for (std::size_t i = 0; i < u.size();) {
        const std::uint16_t c = u[i];
        const std::size_t args = c == 0x10u ? 2u : (c == 0x11u || c == 0x15u || c == kTextIcon || c == 0x1Fu) ? 1u : 0u;
        if (i + args >= u.size() && args > 0u) {
            u.resize(i);
            return;
        }
        i += 1u + args;
    }
}

// An ability's name, the game's own.
Units ability_name(Guest *g, gaddr record) {
    Units name;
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
    whole_codes(name);
    return name;
}

std::string ascii_of(const Units &u) {
    std::string s;
    for (const std::uint16_t c : u) s += c >= 0x20u && c < 0x7Fu ? static_cast<char>(c) : '?';
    return s;
}

// A fighter's attacks as Training reads them: its character, how many forms
// its attacks are set for (d012_training_rules.hpp), the form in use, the
// form shown (`form`, or the one in use when -1) and its attack row, and
// whether there is one.
struct Moves {
    gaddr fighter = 0u, row = 0u;
    std::uint32_t character = 0u;
    std::uint32_t form = 0u, now = 0u;
    int forms = 1;
    bool ok = false;
};

Moves moves_of(Guest *g, int side, int form = -1);

Moves moves_of(Guest *g, int side, int form) {
    Moves m;
    m.fighter = fighter_of(g, side);
    const gaddr set = set_of(g, m.fighter);
    if (set == 0u) return m;
    m.character = g_ld8(g, set + kSetCharacter);
    m.forms = ta::form_count(abilities_of(g, m.character));
    m.now = std::min<std::uint32_t>(form_of(g, m.fighter), static_cast<std::uint32_t>(m.forms - 1));
    m.form = form >= 0 && form < m.forms ? static_cast<std::uint32_t>(form) : m.now;
    m.row = set + m.form * kFormRowSize;
    m.ok = true;
    return m;
}

// The name of the character's attack `key`: the game's own, or "Empty".
Units attack_name(Guest *g, std::uint32_t character, std::uint8_t key) {
    Units name;
    if (key == ta::kEmpty) {
        add_ascii(name, "Empty");
        return name;
    }
    const gaddr record = g_call1(g, kAbilityRecord, character << 8 | key);
    if (ram(record)) return ability_name(g, record);
    add_ascii(name, "Unknown attack");
    return name;
}

// Slot `slot`'s command (0 to 11: the Bravery attacks, then the HP attacks;
// each on the ground, then in the air, the stick neutral, up and down) in
// words, as the Abilities screen's help line has it.
Units command_help(int slot) {
    static constexpr const char *kSticks[] = {"neutral", "up", "down"};
    Units u;
    add_ascii(u, slot % 6 < 3 ? "on the ground, " : "in the air, ");
    u.push_back(kTextIcon);
    u.push_back(slot >= 6 ? kIconSquare : kIconCircle);
    add_ascii(u, std::string(" with the stick ") + kSticks[slot % 3] + ".");
    return u;
}

// Training's attacks for `side`, from its fighter's set as it is now.
void keep_attacks(Guest *g, State &t, int side, gaddr set) {
    Attacks &a = t.attacks[side & 1];
    for (std::size_t i = 0; i < kFormRows; ++i) a.chosen[i] = g_ld8(g, set + static_cast<std::uint32_t>(i));
    a.changed = a.chosen != a.build;
}

// The branch slots of Bravery slot `slot` (0 to 5) in a form's row.
constexpr std::uint32_t kRowBranches = 0x0Cu;

ta::Branches read_branches(Guest *g, gaddr row, int slot) {
    ta::Branches b = ta::kNoBranches;
    for (int k = 0; k < ta::kBranchSlots; ++k)
        b[static_cast<std::size_t>(k)] = g_ld8(g, row + kRowBranches + static_cast<std::uint32_t>(slot * 3 + k));
    return b;
}

void write_branches(Guest *g, gaddr row, int slot, const ta::Branches &b) {
    for (int k = 0; k < ta::kBranchSlots; ++k)
        g_st8(g, row + kRowBranches + static_cast<std::uint32_t>(slot * 3 + k), b[static_cast<std::size_t>(k)]);
}

// An attack's name as plain text, for a heading.
std::string name_text(Guest *g, std::uint32_t character, std::uint8_t key);

// The picker for slot `slot` (0 to 11) of the Moves tab's fighter: empty,
// then the character's abilities that fit it, in the game's order; or, for
// `type` 0 or 1 (step 14), the Bravery or HP branches of the attack in
// Bravery slot `slot`. The row it opens on (the one in the slot), or -1 when
// there is nothing to pick from.
std::int32_t open_picker(Guest *g, State &t, int slot, int type) {
    const Moves m = moves_of(g, t.move_side, t.move_form);
    if (!m.ok || !t.attacks[t.move_side & 1].known) {
        std::printf("[training] attacks: side %d not changed (no build read for this fight)\n", t.move_side);
        return -1;
    }
    const std::vector<ta::Ability> abilities = abilities_of(g, m.character);
    const std::uint8_t in_slot = g_ld8(g, m.row + static_cast<std::uint32_t>(slot));
    std::uint8_t now = in_slot;
    if (type < 0) {
        t.picks = ta::choices(slot, abilities, static_cast<int>(m.form));
    } else {
        std::vector<std::uint8_t> picks = ta::branch_choices(in_slot, type, abilities, static_cast<int>(m.form));
        if (slot < 0 || slot >= 6 || picks.size() <= 1u) return -1;  // nothing follows the attack
        t.picks = std::move(picks);
        now = ta::branches_of(read_branches(g, m.row, slot), in_slot, abilities)[static_cast<std::size_t>(type & 1)];
        t.pick_from = name_text(g, m.character, in_slot);
    }
    t.pick_slot = slot;
    t.pick_type = type;
    int at = 0;
    if (t.picks.size() > static_cast<std::size_t>(kLastPick - kFirstPick + 1))
        t.picks.resize(static_cast<std::size_t>(kLastPick - kFirstPick + 1));
    for (std::size_t i = 0; i < t.picks.size(); ++i)
        if (t.picks[i] == now) at = static_cast<int>(i);
    std::printf("[training] attacks: picker for side %d form %u slot %d%s, %zu choices, %02X now\n", t.move_side,
                m.form, slot, type < 0 ? "" : type == ta::kHp ? " HP branch" : " Bravery branch", t.picks.size(), now);
    return at;
}

// Pick `index` of the picker put in its slot. An attack put in a Bravery slot
// comes with its branches, the first of each type (step 14: the whole combo,
// as once they are learnt); a branch goes in its attack's branch slots,
// Bravery first, as the game's builds have them.
void equip_pick(Guest *g, State &t, std::size_t index) {
    const Moves m = moves_of(g, t.move_side, t.move_form);
    if (!m.ok || index >= t.picks.size()) return;
    const std::vector<ta::Ability> abilities = abilities_of(g, m.character);
    const std::uint32_t at = m.row + static_cast<std::uint32_t>(t.pick_slot);
    const std::uint8_t now = g_ld8(g, at), next = t.picks[index];
    if (t.pick_type >= 0) {
        std::array<std::uint8_t, 2> two = ta::branches_of(read_branches(g, m.row, t.pick_slot), now, abilities);
        const std::uint8_t was = two[static_cast<std::size_t>(t.pick_type & 1)];
        if (next == was) return;
        two[static_cast<std::size_t>(t.pick_type & 1)] = next;
        write_branches(g, m.row, t.pick_slot, ta::branch_slots(two[0], two[1]));
        keep_attacks(g, t, t.move_side, set_of(g, m.fighter));
        std::printf("[training] attacks: side %d form %u slot %d %s branch %02X -> %02X\n", t.move_side, m.form,
                    t.pick_slot, t.pick_type == ta::kHp ? "HP" : "Bravery", was, next);
        return;
    }
    if (next == now) return;
    g_st8(g, at, next);
    if (t.pick_slot < 6) {
        const ta::Branches b = ta::first_branches(next, abilities, static_cast<int>(m.form));
        write_branches(g, m.row, t.pick_slot, b);
        std::printf("[training] attacks: side %d form %u slot %d branches %02X %02X %02X\n", t.move_side, m.form,
                    t.pick_slot, b[0], b[1], b[2]);
    }
    keep_attacks(g, t, t.move_side, set_of(g, m.fighter));
    std::printf("[training] attacks: side %d form %u slot %d %02X -> %02X\n", t.move_side, m.form, t.pick_slot,
                now, next);
}

// Default moveset: both fighters' attacks as the fight began.
void restore_attacks(Guest *g, State &t) {
    for (int side = 0; side < 2; ++side) {
        Attacks &a = t.attacks[side];
        const gaddr set = set_of(g, fighter_of(g, side));
        if (!a.known || set == 0u) continue;
        for (std::size_t i = 0; i < kFormRows; ++i) g_st8(g, set + static_cast<std::uint32_t>(i), a.build[i]);
        a.chosen = a.build;
        a.changed = false;
    }
    std::printf("[training] attacks: both fighters' builds put back\n");
}

// As the fight's snapshot is saved (its start): each fighter's build, Training's
// own dropped. After a load: Training's written again over the build the load
// put back.
void read_builds(psprecomp::GuestMemory &m, State &t, std::uint32_t one, std::uint32_t two) {
    for (int side = 0; side < 2; ++side) {
        Attacks &a = t.attacks[side];
        const std::uint32_t set = set_of(m, side == 0 ? one : two);
        a = Attacks{};
        if (set == 0u) continue;
        for (std::size_t i = 0; i < kFormRows; ++i) a.build[i] = m.load8(set + static_cast<std::uint32_t>(i));
        a.chosen = a.build;
        a.known = true;
    }
}

void write_chosen(psprecomp::GuestMemory &m, const State &t, std::uint32_t one, std::uint32_t two) {
    for (int side = 0; side < 2; ++side) {
        const Attacks &a = t.attacks[side];
        const std::uint32_t set = set_of(m, side == 0 ? one : two);
        if (!a.known || !a.changed || set == 0u) continue;
        for (std::size_t i = 0; i < kFormRows; ++i) m.store8(set + static_cast<std::uint32_t>(i), a.chosen[i]);
        std::printf("[training] attacks: side %d's written again after the load\n", side);
    }
}

// Change assist: the attacks Training had set before the battle started again
// written over the new fight's (the same build, the request's), and kept for
// its Retry.
void keep_attacks(psprecomp::GuestMemory &m, State &t, const Attacks (&before)[2], std::uint32_t one,
                  std::uint32_t two) {
    t.keep_attacks = false;
    for (int side = 0; side < 2; ++side) {
        Attacks &a = t.attacks[side];
        const Attacks &was = before[side];
        if (!a.known || !was.known || !was.changed || a.build != was.build) continue;
        a.chosen = was.chosen;
        a.changed = true;
        const std::uint32_t set = set_of(m, side == 0 ? one : two);
        for (std::size_t i = 0; set != 0u && i < kFormRows; ++i)
            m.store8(set + static_cast<std::uint32_t>(i), a.chosen[i]);
        std::printf("[training] attacks: side %d's kept through Change assist\n", side);
    }
}

// ---- Battle Setup (7.3 steps 17 and 18) -------------------------------------------
//
// A fight's fighters and assists come from the battle request the character
// room made (*0x089D8508: for each side 0xEA8 bytes, entries of 0x2E8, the
// one in use at +0x2A05 + side * 0xD, main 0x0891D064 and 0x0891D5E8; an
// entry's +0x68 its source, +0x78 its arguments). Run ac2: the opponent's
// assist written into the entry side 0's byte names did not take. Quick
// Battle's player is source 4 and its CPU source 5, both with the arguments
// character, look, assist and the assist's look (0xFF: none), which main
// 0x088FAA4C and 0x088FA2AC (from main 0x0891CFC4) make the side's set-up
// with (0x09AFB8A0 + side * 0x1060: +0xF3E the assist's object, +0x1058 to
// +0x105B the fighter, its look, the assist and its look) as the battle
// starts from the menu. The set-up screen adds the rest (runs bs2 to bs4, 13
// December; written at Enter Battle only): the stage at +0x1D98 (u16, a
// stage table id; Random is chosen then), the Judgment at +0x1D9A (u16, 0
// None to 3 Double Judgment; Random chosen then), the rules record at +0x1DAC
// (0x154 bytes, a copy of the screen's) and each side's summary at +0x27E4 +
// side * 0x68 (+4 the character, +5 its level, +7 its look). The game's own
// Retry (main 0x0888A434) keeps the fighters and assists it has loaded (FIELD
// +0x68; main 0x0888C4C8 skips the objects at 0x0888C760), and a set-up
// written in the fight is made again from the request. Main 0x0888A578
// starts the battle again from the start (FIELD +0x48 = 7, exit slot 2 main
// 0x0888A544: main 0x0888B8FC with no retry): the request is read again,
// everything is loaded again, and the VS screen and Opponent Info come first,
// each waiting for Next (the player presses it). Run as1 (11 December):
// Jecht's entry given Cloud's assist so, the VS screen showed it, FIELD
// +0x7F0 held 995 (P_SEV100_1P_A) and L + Circle called it in. The Battle
// Setup tab's Apply and Reload writes the choices into the request and leaves
// the fight that way (the leave event, then main 0x0888A578 for main
// 0x0888A688: run_end_battle), and the new fight's start keeps the attacks
// changed on Moves of a fighter that stays (after_dispatch). The save is not
// written: the character room makes a new request.
constexpr std::uint32_t kBattleRequest = 0x089D8508u;
constexpr std::uint32_t kRequestSide = 0xEA8u, kRequestEntry = 0x2E8u, kRequestEntries = 5u;
constexpr std::uint32_t kRequestInUse = 0x2A05u, kRequestInUseSide = 0xDu;
constexpr std::uint32_t kEntrySource = 0x68u, kEntryArgs = 0x78u;
constexpr std::uint32_t kArgCharacter = 0u, kArgLook = 1u, kArgAssist = 2u, kArgAssistLook = 3u;
constexpr std::uint32_t kRequestStage = 0x1D98u, kRequestJudgment = 0x1D9Au, kRequestRules = 0x1DACu;
constexpr std::uint32_t kRequestSummary = 0x27E4u, kSummarySize = 0x68u;
constexpr std::uint32_t kSummaryCharacter = 4u, kSummaryLevel = 5u, kSummaryLook = 7u;
constexpr std::uint8_t kSourceCharacter = 4u, kSourceCpu = 5u;
constexpr std::uint32_t kSideSetups = 0x09AFB8A0u, kSideSetupSize = 0x1060u;
constexpr std::uint32_t kSetupCharacter = 0x1058u, kSetupLook = 0x1059u, kSetupAssist = 0x105Au, kSetupAssistLook = 0x105Bu;
constexpr std::uint32_t kSetupObject = 0xF3Au, kSetupAssistObject = 0xF3Eu;
constexpr std::uint32_t kRecordAssist = 0xB8u;    // in the set-up's set (record)
constexpr std::uint32_t kObjectOf = 0x088FB934u;  // (character, look, assist) -> object id
// An object's objentry row (main 0x088470B8, a binary search; 0 none): +6 its
// character, +7 its costume. The look a fighter or assist has on screen is
// its object's costume: the set-ups' look bytes keep the one asked for (run
// bs6: the CPU's Lightning had look 4, which this disc has not, and object
// P_GST130_2P, the other colour the game gives a mirror match's second
// fighter; its Vaan assist likewise P_GST120_2P_A with look 1).
constexpr std::uint32_t kObjectRow = 0x088470B8u, kRowCharacter = 6u, kRowCostume = 7u;
constexpr std::uint32_t kCostumeRow = 0x088470DCu;  // (character, look, assist flag) -> its row, 0 none
constexpr std::uint32_t kModelThere = 0x08844BC4u;  // (object id) -> whether its model file is there
constexpr std::uint32_t kFullRestart = 0x0888A578u;
// The stage table (main 0x089D6F54, 12-byte records {id, index, unlock
// flag}, by stage entry), and the save's character records and their level
// (main 0x088CB164 (records, character) -> record, 0x088CBAD0 (record) ->
// level), as d012_versus_menu.cpp reads them.
constexpr std::uint32_t kStageTable = 0x089D6F54u, kStageRecord = 12u;
constexpr std::uint32_t kSaveData = 0x089D712Cu, kSaveRecords = 0xF58u;
constexpr std::uint32_t kRecordOf = 0x088CB164u, kLevelOf = 0x088CBAD0u;
// The save's unlocked fighters (main 0x088D5AC8 (entries, most, with Chaos,
// with Aerith) -> count of {s32 character, u16 new, u16 looks}).
constexpr std::uint32_t kUnlocked = 0x088D5AC8u, kUnlockedEntry = 8u, kUnlockedLooks = 6u, kMostFighters = 35u;

namespace tas = d012::training_assists;
namespace tsu = d012::training_setup;

std::uint32_t next_random(State &t);
int page_places(Page page);

std::uint16_t ld16(Guest *g, gaddr a) { return static_cast<std::uint16_t>(g_ld16s(g, a)); }

// The arguments of `side`'s entry in the battle request when it can be set
// up again (source 4 or 5, for the character fighting), else 0.
gaddr side_args(Guest *g, int side) {
    const gaddr request = g_ld32(g, kBattleRequest);
    if (!ram(request)) return 0u;
    const std::uint32_t s = static_cast<std::uint32_t>(side & 1);
    const std::uint8_t character = g_ld8(g, kSideSetups + s * kSideSetupSize + kSetupCharacter);
    const std::uint32_t in_use = g_ld8(g, request + kRequestInUse + s * kRequestInUseSide);
    for (const std::uint32_t index : {in_use, 0u}) {
        if (index >= kRequestEntries) continue;
        const gaddr entry = request + s * kRequestSide + index * kRequestEntry;
        const std::uint8_t source = g_ld8(g, entry + kEntrySource);
        if ((source == kSourceCharacter || source == kSourceCpu) && g_ld8(g, entry + kEntryArgs + kArgCharacter) == character)
            return entry + kEntryArgs;
    }
    return 0u;
}

// Whether this battle can be set up again: both sides' entries there.
bool can_set_up(Guest *g) { return side_args(g, 0) != 0u && side_args(g, 1) != 0u; }

struct AssistNow {
    std::uint8_t character = tas::kNone;
    int look = 1;
};

// The costume of object `object` when it is one of `character`'s, else -1.
int object_look(Guest *g, std::uint16_t object, int character) {
    if (object == 0xFFFFu) return -1;
    const gaddr row = g_call1(g, kObjectRow, object);
    if (!ram(row) || g_ld8(g, row + kRowCharacter) != character) return -1;
    return g_ld8(g, row + kRowCostume);
}

// `side`'s assist in this fight: the character its set-up has, in its
// object's look.
AssistNow assist_now(Guest *g, int side) {
    const gaddr setup = kSideSetups + static_cast<std::uint32_t>(side & 1) * kSideSetupSize;
    AssistNow a;
    const std::int32_t character = g_ld8s(g, setup + kSetupAssist);
    if (tas::row_of(character) > 0) {
        a.character = static_cast<std::uint8_t>(character);
        const int look = object_look(g, ld16(g, setup + kSetupAssistObject), character);
        a.look = tas::costume_of(look >= 0 ? look : g_ld8s(g, setup + kSetupAssistLook));
    }
    return a;
}

// `side`'s fighter, and its look (its object's).
int side_fighter(Guest *g, int side) {
    return g_ld8(g, kSideSetups + static_cast<std::uint32_t>(side & 1) * kSideSetupSize + kSetupCharacter);
}

int side_look(Guest *g, int side) {
    const gaddr setup = kSideSetups + static_cast<std::uint32_t>(side & 1) * kSideSetupSize;
    const int look = object_look(g, ld16(g, setup + kSetupObject), side_fighter(g, side));
    return look >= 0 ? look : g_ld8(g, setup + kSetupLook);
}

// The assist row (its place in tas::kCharacters, 0 for None) of the chosen
// row of the page, -1 when it is not one. The side's own fighter is left off
// the list, so the place on the page is not the assist row.
int assist_row_at(const State &t) {
    if (t.cursor < 0 || t.cursor >= static_cast<int>(t.rows.size())) return -1;
    const std::int32_t id = t.rows[static_cast<std::size_t>(t.cursor)].id;
    return id >= kFirstAssist && id < kFirstAssist + tas::kRows ? id - kFirstAssist : -1;
}

std::string assist_name(std::uint8_t character) {
    const char *name = character == tas::kNone ? nullptr : d012::discord_rules::character_name(character);
    return name != nullptr ? name : "None";
}

std::string fighter_name(int character) {
    const char *name = d012::discord_rules::character_name(character);
    return name != nullptr ? name : "Fighter " + std::to_string(character);
}

// The assist chosen written into its side's set-up, as the builders write it
// (main 0x088FA410 to 0x088FA440): the set's +0xB8/+0xB9, the assist's object
// (main 0x088FB934 with the assist flag; 0xFFFF none) and +0x105A/+0x105B.
// Player 1's set-up is made again from the request as the battle starts
// again; the CPU's is made without its assist (runs ac4 to ac6: the request's
// entry had the new one, the set-up none four reads after the teardown), and
// 0xFF in player 1's entry is its set's own assist, so this is written at
// each read until the new fight. True when it changed something.
bool write_assist(psprecomp::GuestMemory &m, const AssistWant &w) {
    if (w.side < 0) return false;
    const std::uint32_t setup = kSideSetups + static_cast<std::uint32_t>(w.side) * kSideSetupSize;
    bool changed = false;
    const auto put8 = [&](std::uint32_t at, std::uint8_t v) {
        if (m.load8(at) != v) {
            m.store8(at, v);
            changed = true;
        }
    };
    const std::int32_t index = static_cast<std::int8_t>(m.load8(setup + kSetupSetIndex));
    if (index >= 0 && index < kMostSets) {
        const std::uint32_t set = setup + kSetupSets + static_cast<std::uint32_t>(index) * kSetSize;
        put8(set + kRecordAssist, w.character);
        put8(set + kRecordAssist + 1u, w.look);
    }
    if (m.load16(setup + kSetupAssistObject) != w.object) {
        m.store16(setup + kSetupAssistObject, w.object);
        changed = true;
    }
    put8(setup + kSetupAssist, w.character);
    put8(setup + kSetupAssistLook, w.look);
    return changed;
}

// An assist and its look, for the tab's value and the log.
std::string assist_label(std::uint8_t character, int look) {
    return assist_name(character) + (character != tas::kNone && look != 1 ? " (" + tsu::look_name(tas::costume_of(look)) + ")" : "");
}

std::string assist_label(const AssistNow &a) { return assist_label(a.character, a.look); }

// A fighter and its look, likewise.
std::string fighter_label(int character, int look) {
    return fighter_name(character) + (look != 1 ? " (" + tsu::look_name(look) + ")" : "");
}

// The look the assist page shows on its row `row`.
int row_look(const State &t, int row) {
    return tas::character_of(row) == tas::kNone ? 1 : tas::costume_of(t.assist_costumes[static_cast<std::size_t>(row)]);
}

// The stage table's id of stage entry `index`, and the entry of stage `id`
// (0, Random, when none has it).
std::uint32_t stage_id(Guest *g, int index) { return g_ld32(g, kStageTable + static_cast<std::uint32_t>(index) * kStageRecord); }

int stage_index(Guest *g, std::uint32_t id) {
    for (int i = 1; i < tsu::kStages; ++i)
        if (stage_id(g, i) == id) return i;
    return tsu::kRandomStage;
}

// The rules record of rules entry `entry` (0 None), or none.
std::optional<std::array<std::uint8_t, tsu::kRulesRecord>> rules_record(const State &t, int entry) {
    if (entry == 0) return tsu::none_record();
    if (entry > 0 && static_cast<std::size_t>(entry) <= t.lists.records.size())
        return t.lists.records[static_cast<std::size_t>(entry - 1)];
    return std::nullopt;
}

// Rules entry `entry`'s name (-1: the fight's own, none of the list's).
std::string rules_label(const State &t, int entry) {
    if (entry < 0) return t.fight.own_rules.empty() ? "This battle's" : t.fight.own_rules;
    if (entry == 0) return "None";
    const auto record = rules_record(t, entry);
    const std::string name = record ? tsu::rules_name(*record) : "";
    return name.empty() ? "No Name" : name;
}

// The fight's choices: its fighters and assists from their set-ups, the rest
// from the battle request.
Setup read_fight(Guest *g, const State &t) {
    Setup s;
    for (int side = 0; side < 2; ++side) {
        s.fighter[side] = static_cast<std::uint8_t>(side_fighter(g, side));
        s.look[side] = static_cast<std::uint8_t>(side_look(g, side));
        const AssistNow a = assist_now(g, side);
        s.assist[side] = a.character;
        s.assist_look[side] = static_cast<std::uint8_t>(a.look);
    }
    const gaddr request = g_ld32(g, kBattleRequest);
    if (!ram(request)) return s;
    s.stage = stage_index(g, ld16(g, request + kRequestStage));
    s.judgment = std::min<int>(ld16(g, request + kRequestJudgment), 3);
    std::array<std::uint8_t, tsu::kRulesRecord> record{};
    for (std::size_t i = 0; i < record.size(); ++i) record[i] = g_ld8(g, request + kRequestRules + static_cast<std::uint32_t>(i));
    s.rules = -1;
    if (tsu::same_rules(record, tsu::none_record())) s.rules = 0;
    for (const std::uint8_t entry : t.lists.rules)
        if (const auto r = rules_record(t, entry); entry > 0 && r && tsu::same_rules(record, *r)) s.rules = entry;
    if (s.rules < 0) s.own_rules = tsu::rules_name(record);
    return s;
}

// The tab's choices as the fight has them (at its first showing in a fight,
// and Reset to Current).
void load_draft(Guest *g, State &t) {
    t.fight = read_fight(g, t);
    t.draft = t.fight;
    t.draft_known = true;
    std::printf("[training] Battle Setup: %s and %s, %s and %s; %s, %s, %s\n", fighter_label(t.fight.fighter[0], t.fight.look[0]).c_str(),
                assist_label(t.fight.assist[0], t.fight.assist_look[0]).c_str(),
                fighter_label(t.fight.fighter[1], t.fight.look[1]).c_str(),
                assist_label(t.fight.assist[1], t.fight.assist_look[1]).c_str(), tsu::stage_name(t.fight.stage).c_str(),
                rules_label(t, t.fight.rules).c_str(), tsu::judgment_name(t.fight.judgment).c_str());
}

// The save's unlocked fighters, each with its looks, for the fighter page;
// a fight's own fighters too, should the list not have them.
void read_fighters(Guest *g, State &t) {
    t.fighters.clear();
    // Aerith (33) is the release disc's assist only, so she stays off the
    // page there. Emendatus makes her a fighter: its hook at the end of this
    // list (0x088D5CB8) adds her, as on its Player Select, and while a disc
    // mod plays she is kept (15 December: run st1 had 31 fighters and no
    // Aerith, st3 32). Chaos (23) stays off: a battle with him stops the game
    // under Emendatus (disc-mods.md), and the list leaves him out anyway.
    const bool mod = portablekit::patched::active();
    const std::uint32_t count =
        std::min(g_call4(g, kUnlocked, kTextString, kMostFighters, 0u, 0u), kMostFighters);
    for (std::uint32_t i = 0; i < count; ++i) {
        const gaddr entry = kTextString + i * kUnlockedEntry;
        const std::int32_t character = g_ld32s(g, entry);
        if (character <= 0 || character > 34 || character == 23 || (character == 33 && !mod)) continue;
        FighterChoice c;
        c.character = static_cast<std::uint8_t>(character);
        c.looks = ld16(g, entry + kUnlockedLooks);
        if (c.looks == 0u) c.looks = 2u;
        t.fighters.push_back(c);
    }
    for (int side = 0; side < 2; ++side) {
        const std::uint8_t own = t.fight.fighter[side];
        if (own == 0u || std::any_of(t.fighters.begin(), t.fighters.end(), [&](const FighterChoice &c) { return c.character == own; }))
            continue;
        FighterChoice c;
        c.character = own;
        c.looks = static_cast<std::uint16_t>(2u | 1u << (t.fight.look[side] & 15u));
        t.fighters.push_back(c);
    }
    std::sort(t.fighters.begin(), t.fighters.end(),
              [](const FighterChoice &a, const FighterChoice &b) { return a.character < b.character; });
    if (tracing()) {
        std::string line;
        for (const FighterChoice &c : t.fighters) line += " " + std::to_string(c.character) + ":" + std::to_string(c.looks);
        std::printf("[training] Battle Setup: fighters and looks%s\n", line.c_str());
    }
}

// The fighter page for `side` (0 yours, 1 the opponent), on the tab's
// fighter, back to row `back`.
void open_fighters(Guest *g, State &t, int side, std::int32_t back) {
    read_fighters(g, t);
    t.setup_side = side & 1;
    t.setup_back = back;
    t.fighter_looks.assign(t.fighters.size(), 1u);
    int place = 0;
    for (std::size_t i = 0; i < t.fighters.size(); ++i) {
        const FighterChoice &c = t.fighters[i];
        std::uint8_t look = (c.looks & 2u) != 0u ? 1u : static_cast<std::uint8_t>(tsu::step_look(1, c.looks, 1));
        if (c.character == t.draft.fighter[t.setup_side]) {
            look = t.draft.look[t.setup_side];
            place = static_cast<int>(i);
        }
        t.fighter_looks[i] = look;
    }
    t.page = Page::Fighters;
    t.cursor = place;
    t.first = d012::training_panel::view_first(place, std::max(0, place - 3), static_cast<int>(t.fighters.size()),
                                               page_places(Page::Fighters));
    std::printf("[training] Battle Setup: fighter page for side %d, %zu fighters\n", t.setup_side, t.fighters.size());
}

// The fighter page's row `i` chosen: that fighter in the look shown, and no
// assist for it should its assist be the same character.
void choose_fighter(State &t, std::size_t i) {
    if (i >= t.fighters.size()) return;
    const int side = t.setup_side & 1;
    t.draft.fighter[side] = t.fighters[i].character;
    t.draft.look[side] = t.fighter_looks[i];
    if (t.draft.assist[side] == t.draft.fighter[side]) {
        t.draft.assist[side] = tas::kNone;
        t.draft.assist_look[side] = 1u;
    }
    std::printf("[training] Battle Setup: side %d's fighter %s\n", side,
                fighter_label(t.draft.fighter[side], t.draft.look[side]).c_str());
}

// The looks assist `character` has: the disc's three, and each downloaded
// one with an assist row and its model there, as the character select checks
// a fighter's (main 0x088470DC, a row of the object table with that
// character, look and the assist flag; 0x08844BC4, its model file there).
std::uint16_t assist_looks(Guest *g, std::uint8_t character) {
    std::uint16_t mask = tas::kDiscLooks;
    for (int look = tas::kCostumes + 1; look <= tas::kMostCostume; ++look) {
        const gaddr row = g_call3(g, kCostumeRow, character, static_cast<std::uint32_t>(look), 1u);
        if (ram(row) && g_call1(g, kModelThere, ld16(g, row)) != 0u) mask = static_cast<std::uint16_t>(mask | 1u << look);
    }
    return mask;
}

// The assist page for `side` (0 yours, 1 the opponent's), on the tab's
// assist, back to row `back`. The side's fighter chosen is not on it.
void open_assists(Guest *g, State &t, int side, std::int32_t back) {
    t.setup_side = side & 1;
    t.setup_back = back;
    t.assist_fighter = t.draft.fighter[t.setup_side];
    t.assist_costumes.fill(1u);
    t.assist_looks.fill(static_cast<std::uint16_t>(tas::kDiscLooks));
    for (int i = 1; i < tas::kRows; ++i) t.assist_looks[static_cast<std::size_t>(i)] = assist_looks(g, tas::character_of(i));
    int row = tas::row_of(t.draft.assist[t.setup_side]);
    if (!tas::listed(row, t.assist_fighter)) row = 0;
    if (row > 0) t.assist_costumes[static_cast<std::size_t>(row)] = static_cast<std::uint8_t>(tas::costume_of(t.draft.assist_look[t.setup_side]));
    // Its place on the page: one up when the fighter's row, left off, is above it.
    const int own = tas::row_of(t.assist_fighter);
    const int place = row - (own > 0 && own < row ? 1 : 0);
    t.page = Page::Assists;
    t.cursor = place;
    t.first = d012::training_panel::view_first(place, std::max(0, place - 3), tas::listed_rows(t.assist_fighter),
                                               page_places(Page::Assists));
    std::printf("[training] Battle Setup: assist page for side %d\n", t.setup_side);
}

// Row `row` of the assist page chosen.
void choose_assist(State &t, int row) {
    const int side = t.setup_side & 1;
    t.draft.assist[side] = tas::character_of(row);
    t.draft.assist_look[side] = static_cast<std::uint8_t>(row_look(t, row));
    std::printf("[training] Battle Setup: side %d's assist %s\n", side,
                assist_label(t.draft.assist[side], t.draft.assist_look[side]).c_str());
}

// Stage, Rules or Judgment `by` on through the set-up screen's list.
bool step_setup(State &t, std::int32_t id, int by) {
    const auto step = [&](const std::vector<std::uint8_t> &list, int &value) {
        if (list.size() < 2u) return false;
        value = tsu::step_entry(list, value, by);
        return true;
    };
    switch (id) {
    case kRowSetupStage: return step(t.lists.stages, t.draft.stage);
    case kRowSetupRules: return step(t.lists.rules, t.draft.rules);
    case kRowSetupJudgment: return step(t.lists.judgments, t.draft.judgment);
    default: return false;
    }
}

// The tab's choices written into the battle request for the battle's new
// start (Apply and Reload); false when they cannot be. Random (stage,
// Judgment) is chosen here, as Enter Battle chooses it.
bool apply_setup(Guest *g, State &t) {
    const gaddr request = g_ld32(g, kBattleRequest);
    const gaddr args[2] = {side_args(g, 0), side_args(g, 1)};
    if (!ram(request) || args[0] == 0u || args[1] == 0u) return false;
    const Setup &d = t.draft;
    const gaddr save = g_ld32(g, kSaveData);
    for (int side = 0; side < 2; ++side) {
        const gaddr a = args[side];
        g_st8(g, a + kArgCharacter, d.fighter[side]);
        g_st8(g, a + kArgLook, d.look[side]);
        g_st8(g, a + kArgAssist, d.assist[side]);
        if (d.assist[side] != tas::kNone) g_st8(g, a + kArgAssistLook, d.assist_look[side]);
        const gaddr summary = request + kRequestSummary + static_cast<std::uint32_t>(side) * kSummarySize;
        g_st8(g, summary + kSummaryCharacter, d.fighter[side]);
        g_st8(g, summary + kSummaryLook, d.look[side]);
        if (ram(save)) {
            const gaddr record = g_call2(g, kRecordOf, save + kSaveRecords, d.fighter[side]);
            const std::uint32_t level = ram(record) ? g_call1(g, kLevelOf, record) : 0u;
            if (level >= 1u && level <= 100u) g_st8(g, summary + kSummaryLevel, static_cast<std::uint8_t>(level));
        }
        AssistWant &w = t.want[side];
        w.side = side;
        w.character = d.assist[side];
        w.look = d.assist[side] == tas::kNone ? 0xFFu : d.assist_look[side];
        w.object = d.assist[side] == tas::kNone ? 0xFFFFu
                                                : static_cast<std::uint16_t>(g_call3(g, kObjectOf, d.assist[side], d.assist_look[side], 1u));
    }
    t.want_look = d.look[1];
    int stage = d.stage;
    if (stage == tsu::kRandomStage) {
        std::vector<std::uint8_t> stages;
        for (const std::uint8_t s : t.lists.stages)
            if (s != tsu::kRandomStage) stages.push_back(s);
        stage = stages.empty() ? t.fight.stage : stages[next_random(t) % stages.size()];
    }
    if (stage != tsu::kRandomStage) g_st16(g, request + kRequestStage, static_cast<std::uint16_t>(stage_id(g, stage)));
    const int judgment = d.judgment == tsu::kRandomJudgment ? 1 + static_cast<int>(next_random(t) % 3u) : d.judgment;
    g_st16(g, request + kRequestJudgment, static_cast<std::uint16_t>(judgment));
    if (const auto record = rules_record(t, d.rules))
        for (std::size_t i = 0; i < record->size(); ++i)
            g_st8(g, request + kRequestRules + static_cast<std::uint32_t>(i), (*record)[i]);
    std::printf("[training] Apply and Reload: %s and %s, %s and %s; %s, %s, %s\n", fighter_label(d.fighter[0], d.look[0]).c_str(),
                assist_label(d.assist[0], d.assist_look[0]).c_str(), fighter_label(d.fighter[1], d.look[1]).c_str(),
                assist_label(d.assist[1], d.assist_look[1]).c_str(), tsu::stage_name(stage).c_str(),
                rules_label(t, d.rules).c_str(), tsu::judgment_name(judgment).c_str());
    return true;
}

// ---- The pause's rows as the port draws them (step 12) ----------------------------
//
// The game's codes in a message's text (UTF-16): 0x10 a colour (two
// arguments), 0x11 a size (one, in percent), 0x1B the colour back, 0x15 an
// image and 0x1F a mark (one each), and kTextIcon a button's picture (one).
constexpr std::uint16_t kCodeColour = 0x0010u, kCodeSize = 0x0011u, kCodeMark = 0x001Fu;
constexpr std::uint16_t kCodeImage = 0x0015u;

// A text with its size codes taken out. The game puts a button's picture
// after a size change too far right, over the next word (run pt8), so the help
// lines, which name an attack and then show a button, have the name at one
// size.
Units without_sizes(const Units &u) {
    Units out;
    for (std::size_t i = 0; i < u.size(); ++i) {
        const std::uint16_t c = u[i];
        if (c == kCodeSize) {
            ++i;
            continue;
        }
        out.push_back(c);
        const std::size_t args = c == kCodeColour ? 2u : (c == kTextIcon || c == kCodeImage || c == kCodeMark) ? 1u : 0u;
        for (std::size_t k = 0; k < args && i + 1 < u.size(); ++k) out.push_back(u[++i]);
    }
    return out;
}

Units units_of(std::string_view text) {
    Units u;
    add_ascii(u, text);
    return u;
}

void add_utf8(std::string &out, std::uint32_t c) {
    if (c < 0x80u) {
        out += static_cast<char>(c);
    } else if (c < 0x800u) {
        out += static_cast<char>(0xC0u | (c >> 6));
        out += static_cast<char>(0x80u | (c & 0x3Fu));
    } else if (c < 0x10000u) {
        out += static_cast<char>(0xE0u | (c >> 12));
        out += static_cast<char>(0x80u | ((c >> 6) & 0x3Fu));
        out += static_cast<char>(0x80u | (c & 0x3Fu));
    } else {
        out += static_cast<char>(0xF0u | (c >> 18));
        out += static_cast<char>(0x80u | ((c >> 12) & 0x3Fu));
        out += static_cast<char>(0x80u | ((c >> 6) & 0x3Fu));
        out += static_cast<char>(0x80u | (c & 0x3Fu));
    }
}

// A message's text as runs: a size code starts a run (an attack's "(ground)"
// is smaller); colours and pictures are left out.
Runs text_runs(const Units &u, bool dim = false) {
    Runs out;
    Run run{std::string(), 1.0f, dim};
    for (std::size_t i = 0; i < u.size(); ++i) {
        std::uint32_t c = u[i];
        if (c == kCodeSize && i + 1 < u.size()) {
            if (!run.text.empty()) out.push_back(run);
            run.text.clear();
            const float size = static_cast<float>(u[++i]) / 100.0f;
            run.size = size > 0.2f && size < 3.0f ? size : 1.0f;
            continue;
        }
        if (c == kCodeColour) {
            i += 2;
            continue;
        }
        if (c == kTextIcon || c == kCodeImage || c == kCodeMark) {
            ++i;
            continue;
        }
        if (c < 0x20u) continue;
        if (c >= 0xD800u && c < 0xDC00u && i + 1 < u.size() && u[i + 1] >= 0xDC00u && u[i + 1] < 0xE000u)
            c = 0x10000u + ((c - 0xD800u) << 10) + (u[++i] - 0xDC00u);
        add_utf8(run.text, c);
    }
    if (!run.text.empty()) out.push_back(run);
    return out;
}

Runs plain(std::string_view text, bool dim = false) { return {Run{std::string(text), 1.0f, dim}}; }

std::string name_text(Guest *g, std::uint32_t character, std::uint8_t key) {
    std::string out;
    for (const Run &r : text_runs(without_sizes(attack_name(g, character, key)))) out += r.text;
    return out;
}

// ---- The attacks' descriptions and the forms' names (step 13) ----------------------
//
// The Customize screen's Abilities page shows an attack's description (menu
// 0x08AD1924): message ablt +0x04 of the first table of text/<language>/
// mess_pk_customize_ability_0.bin, after "Branching from" and the name of the
// ability ablt +0x06 names when there is one (message 61 of the first table of
// mess_pk_customize_resident_0.bin, code 0x13 its place for the name). That
// table also names the forms (79 Dark Knight, 80 Paladin, 81 Normal, 82 EX
// Mode, 168 Commando, 169 Ravager, 170 Medic). The menu loads both files; a
// battle has neither, so Training reads them from the disc's PACKAGE.BIN once,
// when a pause first opens, in the game's language: the code main 0x08867924
// gives, ((char **)0x089D5ED0)[*(int *)0x089D5ECC], "EN" on the USA disc, or
// English when the disc has no such file in it. The disc's own file is read:
// a mod's replacement of it is not.
constexpr std::uint32_t kLanguageIndex = 0x089D5ECCu, kLanguageCodes = 0x089D5ED0u;
constexpr std::size_t kBranchingFrom = 61u;
constexpr std::uint16_t kCodeColourEnd = 0x001Bu, kCodeArgument = 0x0013u, kLineBreak = 0x000Au;
constexpr const char *kPackageInfo = "disc0:/PSP_GAME/USRDIR/DATA/PACKAGE_INFO.BIN";
constexpr const char *kPackage = "disc0:/PSP_GAME/USRDIR/DATA/PACKAGE.BIN";

struct GameTexts {
    bool read = false;
    std::string language;
    std::vector<std::u16string> help, resident;
};

GameTexts &game_texts() {
    static GameTexts t;
    return t;
}

std::string language_code(Guest *g) {
    const std::uint32_t index = g_ld32(g, kLanguageIndex);
    const gaddr code = index < 8u ? g_ld32(g, kLanguageCodes + 4u * index) : 0u;
    std::string out;
    for (std::uint32_t i = 0; ram(code) && i < 2u; ++i) {
        const char c = static_cast<char>(g_ld8(g, code + i));
        if (c < 'A' || c > 'Z') return "EN";
        out += c;
    }
    return out.size() == 2u ? out : "EN";
}

// The first message table of the text pack at `path` in the disc's package,
// or none.
std::vector<std::u16string> disc_table(const d012::package_index::Index &index, std::string path) {
    namespace pix = d012::package_index;
    for (char &c : path)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    const std::uint32_t crc = pix::path_crc(path);
    const auto entry = std::lower_bound(index.entries.begin(), index.entries.end(), crc,
                                        [](const pix::Entry &e, std::uint32_t wanted) { return e.crc < wanted; });
    if (entry == index.entries.end() || entry->crc != crc) return {};
    std::vector<std::uint8_t> bytes(entry->size);
    if (portablekit::read_guest_file(kPackage, std::uint64_t(entry->sector) * pix::kSector, bytes.data(), bytes.size()) !=
        static_cast<std::int64_t>(bytes.size()))
        return {};
    const auto tables = d012::manikin::pack_tables(bytes);
    if (tables.empty()) return {};
    const auto [at, size] = tables.front();
    if (at > bytes.size() || size > bytes.size() - at) return {};
    return d012::manikin::table_strings(std::span<const std::uint8_t>(bytes).subspan(at, size));
}

const GameTexts &read_game_texts(Guest *g) {
    GameTexts &t = game_texts();
    if (t.read) return t;
    t.read = true;
    const std::string language = language_code(g);
    std::vector<std::uint8_t> info(1u << 20u);
    const std::int64_t got = portablekit::read_guest_file(kPackageInfo, 0u, info.data(), info.size());
    info.resize(got > 0 ? static_cast<std::size_t>(got) : 0u);
    std::string error;
    const auto index = d012::package_index::parse(info, error);
    if (index) {
        for (const std::string &code : {language, std::string("EN")}) {
            t.help = disc_table(*index, "text/" + code + "/mess_pk_customize_ability_0.bin");
            t.resident = disc_table(*index, "text/" + code + "/mess_pk_customize_resident_0.bin");
            t.language = code;
            if (!t.help.empty()) break;
        }
    }
    std::printf("[training] attack texts (%s, the game's %s): %zu descriptions, %zu menu texts%s\n",
                t.language.c_str(), language.c_str(), t.help.size(), t.resident.size(),
                index ? "" : (" (PACKAGE_INFO.BIN: " + error + ")").c_str());
    return t;
}

Units units_of(const std::u16string &text) {
    Units u;
    for (const char16_t c : text) {
        if (c == u'\0') break;
        u.push_back(static_cast<std::uint16_t>(c));
    }
    return u;
}

// The forms' names, by character (Cecil, Gabranth, Lightning): the resident
// table's, or English when it was not read; "Form 2" and so on for another.
struct FormNames {
    std::uint32_t character;
    const char *label;
    std::size_t message[ta::kMostForms];
    const char *english[ta::kMostForms];
};
constexpr FormNames kFormNames[] = {
    {0x07u, "Job", {79u, 80u, 0u}, {"Dark Knight", "Paladin", nullptr}},
    {0x16u, "Mode", {81u, 82u, 0u}, {"Normal", "EX Mode", nullptr}},
    {0x1Fu, "Paradigm", {168u, 169u, 170u}, {"Commando", "Ravager", "Medic"}},
};

const FormNames *form_names(std::uint32_t character) {
    for (const FormNames &f : kFormNames)
        if (f.character == character) return &f;
    return nullptr;
}

const char *form_label(std::uint32_t character) {
    const FormNames *f = form_names(character);
    return f != nullptr ? f->label : "Form";
}

Units form_name(Guest *g, std::uint32_t character, std::uint32_t form) {
    const FormNames *f = form_names(character);
    if (f != nullptr && form < static_cast<std::uint32_t>(ta::kMostForms) && f->english[form] != nullptr) {
        const GameTexts &texts = read_game_texts(g);
        const std::size_t at = f->message[form];
        if (at < texts.resident.size() && !units_of(texts.resident[at]).empty()) return units_of(texts.resident[at]);
        return units_of(f->english[form]);
    }
    return units_of("Form " + std::to_string(form + 1u));
}

// A description's text as lines of runs: a line break starts a line; a colour
// code starts the game's colour for an attack's effects ("Additional Effect:
// wall rush", purple on the game's light box: run cz1) and 0x1B ends it; a
// size code starts a run of that size; a button's picture and the other codes
// are left out (no attack's description has one).
std::vector<Runs> info_lines(const Units &u) {
    std::vector<Runs> lines(1);
    Run run;
    const auto flush = [&] {
        if (!run.text.empty()) lines.back().push_back(run);
        run.text.clear();
    };
    for (std::size_t i = 0; i < u.size(); ++i) {
        std::uint32_t c = u[i];
        if (c == 0u) break;
        if (c == kLineBreak) {
            flush();
            lines.emplace_back();
        } else if (c == kCodeColour) {
            flush();
            run.accent = true;
            i += 2;
        } else if (c == kCodeColourEnd) {
            flush();
            run.accent = false;
        } else if (c == kCodeSize && i + 1 < u.size()) {
            flush();
            const float size = static_cast<float>(u[++i]) / 100.0f;
            run.size = size > 0.2f && size < 3.0f ? size : 1.0f;
        } else if (c == kTextIcon || c == kCodeImage || c == kCodeMark) {
            ++i;
        } else if (c >= 0x20u) {
            if (c >= 0xD800u && c < 0xDC00u && i + 1 < u.size() && u[i + 1] >= 0xDC00u && u[i + 1] < 0xE000u)
                c = 0x10000u + ((c - 0xD800u) << 10) + (u[++i] - 0xDC00u);
            add_utf8(run.text, c);
        }
    }
    flush();
    while (!lines.empty() && lines.back().empty()) lines.pop_back();
    return lines;
}

// The description of the character's attack `key`, none for Empty.
std::shared_ptr<const Info> attack_info(Guest *g, State &t, std::uint32_t character, std::uint8_t key) {
    if (key == ta::kEmpty) return nullptr;
    const std::uint32_t id = character << 8 | key;
    if (const auto found = t.infos.find(id); found != t.infos.end()) return found->second;
    const GameTexts &texts = read_game_texts(g);
    auto info = std::make_shared<Info>();
    const gaddr record = g_call1(g, kAbilityRecord, id);
    if (ram(record)) {
        const std::int32_t help = g_ld16s(g, record + kAbilityHelp), link = g_ld16s(g, record + kAbilityLink);
        Units text;
        const gaddr from = link != -1 ? g_call1(g, kAbilityRecord, static_cast<std::uint32_t>(link) & 0xFFFFu) : 0u;
        if (ram(from) && kBranchingFrom < texts.resident.size()) {
            for (const std::uint16_t c : units_of(texts.resident[kBranchingFrom])) {
                if (c != kCodeArgument) {
                    text.push_back(c);
                    continue;
                }
                const Units name = without_sizes(ability_name(g, from));
                text.insert(text.end(), name.begin(), name.end());
            }
            text.push_back(kLineBreak);
        }
        if (help >= 0 && static_cast<std::size_t>(help) < texts.help.size()) {
            const Units lines = units_of(texts.help[static_cast<std::size_t>(help)]);
            text.insert(text.end(), lines.begin(), lines.end());
        }
        info->lines = info_lines(text);
    }
    t.infos.emplace(id, info);
    return info;
}

// ---- An assist's attacks (the box under the assist page) ---------------------------
//
// An assist fights with one of the game's own builds (main 0x08888424 to
// 0x08888448): its assist.bin record's u16 at +4 names a record of the builds
// table (*0x089D73B0's +4: a count at +4, records of 0x5E bytes from +8, the
// u16 id at +0; main 0x088BC798 finds one), which main 0x088BC17C copies into
// the assist's set. A build has the character at +2 and three form rows of
// 0x1E bytes from +4: the six Bravery attacks 4 bytes each (the key, then its
// branch), then the six HP attacks a byte each. An assist has the neutral
// ones: Bravery and HP, on the ground and in the air. Cecil's, Gabranth's and
// Lightning's are in a later form's row (run ac7: all 31 builds read, and
// Squall's set as the assist's fighter had it).
constexpr std::uint32_t kAssistBin = 0x089D72FCu, kAssistBinTable = 0x18u, kAssistBinSize = 0x68u;
constexpr std::uint32_t kAssistBinBuild = 0x04u;
constexpr std::uint32_t kBuilds = 0x089D73B0u, kBuildsTable = 0x04u, kBuildSize = 0x5Eu, kBuildRows = 0x04u;

struct AssistAttack {
    std::uint8_t key = ta::kEmpty, then = ta::kEmpty;  // the attack and its branch
};

// The assist's attacks: Bravery on the ground and in the air, then HP.
std::array<AssistAttack, 4> assist_attacks(Guest *g, std::uint8_t character) {
    std::array<AssistAttack, 4> out{};
    const gaddr bin = g_ld32(g, kAssistBin);
    const gaddr table = ram(bin) ? g_ld32(g, bin + kAssistBinTable) : 0u;
    if (!ram(table)) return out;
    std::int32_t id = -1;
    const std::uint32_t assists = std::min(g_ld32(g, table + 4u), 64u);
    for (std::uint32_t i = 0; i < assists && id < 0; ++i) {
        const gaddr record = table + 8u + i * kAssistBinSize;
        if (g_ld32(g, record) == character)
            id = static_cast<std::uint16_t>(g_ld16s(g, record + kAssistBinBuild));
    }
    const gaddr header = g_ld32(g, kBuilds);
    const gaddr builds = ram(header) ? g_ld32(g, header + kBuildsTable) : 0u;
    if (id < 0 || !ram(builds)) return out;
    gaddr build = 0u;
    const std::uint32_t count = std::min(g_ld32(g, builds + 4u), 4096u);
    for (std::uint32_t i = 0; i < count && build == 0u; ++i) {
        const gaddr record = builds + 8u + i * kBuildSize;
        if (static_cast<std::uint16_t>(g_ld16s(g, record)) == static_cast<std::uint32_t>(id)) build = record;
    }
    if (build == 0u || g_ld8(g, build + 2u) != character) return out;
    static constexpr std::uint32_t kAt[4] = {0x00u, 0x0Cu, 0x18u, 0x1Bu};  // in a form row
    for (std::size_t k = 0; k < out.size(); ++k) {
        for (std::uint32_t form = 0; form < 3u && out[k].key == ta::kEmpty; ++form) {
            const gaddr at = build + kBuildRows + form * kFormRowSize + kAt[k];
            out[k].key = g_ld8(g, at);
            if (out[k].key != ta::kEmpty && k < 2u) out[k].then = g_ld8(g, at + 1u);
        }
    }
    return out;
}

// The box's lines for an assist: each attack by where it is used.
std::shared_ptr<const Info> assist_info(Guest *g, State &t, std::uint8_t character) {
    if (character == tas::kNone) return nullptr;
    const std::uint32_t id = 0x01000000u | character;  // apart from the attacks' (character << 8 | key)
    if (const auto found = t.infos.find(id); found != t.infos.end()) return found->second;
    static constexpr const char *kWhere[4] = {"Bravery on the ground: ", "Bravery in the air: ", "HP on the ground: ",
                                              "HP in the air: "};
    auto info = std::make_shared<Info>();
    const std::array<AssistAttack, 4> attacks = assist_attacks(g, character);
    for (std::size_t k = 0; k < attacks.size(); ++k) {
        if (attacks[k].key == ta::kEmpty) continue;
        // The names as the game draws them: its "(ground)" smaller.
        Runs line{Run{kWhere[k], 1.0f, true}};
        for (const Run &r : text_runs(attack_name(g, character, attacks[k].key))) line.push_back(r);
        if (attacks[k].then != ta::kEmpty) {
            line.push_back(Run{", then "});
            for (const Run &r : text_runs(attack_name(g, character, attacks[k].then))) line.push_back(r);
        }
        info->lines.push_back(line);
    }
    t.infos.emplace(id, info);
    return info;
}

// A gauge's name and values in the Gauges tab's narrow columns.
const char *gauge_label(const Option &o) {
    switch (o.row) {
    case kRowEx: return "EX";
    case kRowAssist: return "Assist";
    default: return o.label;
    }
}

const char *column_value(const Option &o, int v) {
    static constexpr const char *kRefills[] = {"Right away", "Combo end", "On reset"};
    if (o.row == kRowRefill && v >= 0 && v < 3) return kRefills[v];
    if (o.row == kRowAssist && v == 4) return "No drain";
    return o.names[v];
}

// The command of a Moves row: the stick's up and down under their neutral.
Runs command_label(int line) {
    static constexpr const char *kLabels[] = {"Ground", "  \u2191", "  \u2193", "Air", "  \u2191", "  \u2193"};
    return plain(kLabels[line % 6]);
}

void set_text(State &t, std::int32_t id, Units text) { t.texts.emplace_back(id, std::move(text)); }

void set_text(State &t, std::int32_t id, std::string_view text) { set_text(t, id, units_of(text)); }

// The help of Battle Setup and its pages, in yellow: the game's colour code,
// its argument's bytes red, green and blue (and one it does not read).
Units setup_notice() {
    Units text = {kCodeColour, 0xE6FFu, 0x0032u};
    add_ascii(text, "Changes are not applied until you choose Apply and Reload.");
    return text;
}

// The page's rows and its texts (the helps, and the label the game's list's
// one row needs, never shown).
void fill_page(Guest *g, State &t) {
    t.texts.clear();
    t.rows.clear();
    const Settings &s = settings();
    const auto row = [&](std::int32_t id, std::int32_t help, Runs name) -> PanelRow & {
        PanelRow r;
        r.id = id;
        r.help = help;
        r.name = std::move(name);
        t.rows.push_back(std::move(r));
        if (id >= kRowChange) set_text(t, id, " ");
        return t.rows.back();
    };
    switch (t.page) {
    case Page::Pause:
        row(kRowReturn, t.return_help, plain("Return to Game"));
        row(kRowRetry, kHelpRetry, plain("Retry"));
        set_text(t, kHelpRetry, *pause_text(kHelpRetry));
        for (const std::int32_t id : kPauseRows) {
            // Load state dim, without Cross, while nothing is saved.
            const bool nothing_saved = id == kRowLoadState && !t.state_shot;
            const std::int32_t help = nothing_saved ? kHelpNoState : id + kHelpOf;
            PanelRow &r = row(id, help, plain(*pause_text(id), nothing_saved));
            r.closed[0] = nothing_saved;
            set_text(t, help, *pause_text(help));
        }
        break;
    case Page::Setup: {
        // Each choice's name and its value (yellow while it is not the
        // fight's), then Apply and Reload and Reset to Current; all dim when
        // this battle cannot be set up again. Stage, Rules and Judgment go
        // through the set-up screen's lists (dim with fewer than two).
        if (!t.draft_known) load_draft(g, t);
        const bool fixed = !can_set_up(g);
        const std::int32_t help = fixed ? kHelpSetupFixed : kHelpSetup;
        set_text(t, kHelpSetup, setup_notice());
        set_text(t, kHelpSetupFixed, *pause_text(kHelpSetupFixed));
        const Setup &d = t.draft, &f = t.fight;
        const auto value_row = [&](std::int32_t id, const std::string &value, bool changed, bool closed) {
            PanelRow &r = row(id, help, plain(*pause_text(id), fixed));
            r.values[0] = plain(value, fixed || closed);
            r.values[0].front().yellow = changed && !fixed;
            r.value_count = 1;
            r.closed[0] = fixed || closed;
        };
        for (int side = 0; side < 2; ++side) {
            value_row(side == 0 ? kRowSetupFighter : kRowSetupOpponent, fighter_label(d.fighter[side], d.look[side]),
                      d.fighter[side] != f.fighter[side] || d.look[side] != f.look[side], false);
            value_row(side == 0 ? kRowSetupAssist : kRowSetupTheirAssist, assist_label(d.assist[side], d.assist_look[side]),
                      d.assist[side] != f.assist[side] ||
                          (d.assist[side] != tas::kNone && d.assist_look[side] != f.assist_look[side]),
                      false);
        }
        value_row(kRowSetupStage, tsu::stage_name(d.stage), d.stage != f.stage, t.lists.stages.size() < 2u);
        value_row(kRowSetupRules, rules_label(t, d.rules), d.rules != f.rules, t.lists.rules.size() < 2u);
        value_row(kRowSetupJudgment, tsu::judgment_name(d.judgment), d.judgment != f.judgment, t.lists.judgments.size() < 2u);
        for (const std::int32_t id : {kRowApply, kRowSetupReset}) {
            PanelRow &r = row(id, help, plain(*pause_text(id), fixed));
            r.closed[0] = fixed;
        }
        break;
    }
    case Page::Opponent:
    case Page::Display:
        // Each row a setting's name at the left and its value at the right.
        for (const std::int32_t id : page_rows(t.page)) {
            if (const Option *o = option_of_row(id)) {
                const int v = value_of(s, id, 0);
                PanelRow &r = row(id, o->help + v, plain(o->label));
                r.values[0] = plain(o->names[v]);
                r.value_count = 1;
                set_text(t, o->help + v, o->helps[v]);
            } else {
                row(id, id + kHelpOf, plain(*pause_text(id)));
                set_text(t, id + kHelpOf, *pause_text(id + kHelpOf));
            }
        }
        break;
    case Page::Gauges:
        // Each row a gauge's name, then its value for you and for the
        // opponent, under the titles "You" and "Opponent".
        for (const std::int32_t id : kGaugesRows) {
            const Option &o = *option_of_row(id);
            const int v = value_of(s, id, t.column);
            PanelRow &r = row(id, o.help + v, plain(gauge_label(o)));
            r.values[0] = plain(column_value(o, value_of(s, id, 0)));
            r.values[1] = plain(column_value(o, value_of(s, id, 1)));
            r.value_count = 2;
            set_text(t, o.help + v, o.helps[v]);
        }
        break;
    case Page::Moves: {
        // For a fighter with forms (Lightning's paradigms) the form shown
        // first, above the titles; then each command, its Bravery attack and
        // its HP attack in that form.
        const Moves m = moves_of(g, t.move_side, t.move_form);
        t.shown_form = static_cast<int>(m.form);
        if (m.ok && m.forms > 1) {
            const std::int32_t help = form_help(t);
            const Units name = form_name(g, m.character, m.form);
            PanelRow &r = row(kRowForm, help, plain(form_label(m.character)));
            r.values[0] = text_runs(name);
            r.value_count = 1;
            r.across = true;
            r.now = m.form == m.now;
            Units text = units_of("The attacks used in ");
            const Units bare = without_sizes(name);
            text.insert(text.end(), bare.begin(), bare.end());
            add_ascii(text, r.now ? ", the one in use now." : ".");
            set_text(t, help, std::move(text));
        }
        std::uint8_t keys[12];
        for (int slot = 0; slot < 12; ++slot) {
            keys[slot] = m.ok ? g_ld8(g, m.row + static_cast<std::uint32_t>(slot)) : ta::kEmpty;
            Units help = without_sizes(attack_name(g, m.character, keys[slot]));
            add_ascii(help, ": ");
            const Units command = command_help(slot);
            help.insert(help.end(), command.begin(), command.end());
            set_text(t, move_help(t, slot), std::move(help));
        }
        const std::vector<ta::Ability> abilities = m.ok ? abilities_of(g, m.character) : std::vector<ta::Ability>{};
        const int form = static_cast<int>(m.form);
        for (int line = 0; line < 6; ++line) {
            PanelRow &r = row(kFirstMove + line, help_of(kFirstMove + line, Page::Moves), command_label(line));
            r.values[0] = text_runs(attack_name(g, m.character, keys[line]), keys[line] == ta::kEmpty);
            r.values[1] = text_runs(attack_name(g, m.character, keys[line + 6]), keys[line + 6] == ta::kEmpty);
            r.value_count = 2;
            r.info[0] = attack_info(g, t, m.character, keys[line]);
            r.info[1] = attack_info(g, t, m.character, keys[line + 6]);
            // Its Bravery attack's branches, when it has any (step 14).
            const std::uint8_t opener = keys[line];
            if (!ta::has_branches(opener, abilities, form)) continue;
            const std::array<std::uint8_t, 2> two = ta::branches_of(read_branches(g, m.row, line), opener, abilities);
            const Units from = without_sizes(attack_name(g, m.character, opener));
            PanelRow &b = row(kFirstBranch + line, help_of(kFirstBranch + line, Page::Moves), plain("    Branch", true));
            b.value_count = 2;
            for (int type = 0; type < 2; ++type) {
                const std::uint8_t key = two[static_cast<std::size_t>(type)];
                Units help;
                if (ta::branch_choices(opener, type, abilities, form).size() > 1u) {
                    b.values[type] = text_runs(attack_name(g, m.character, key), key == ta::kEmpty);
                    b.info[type] = attack_info(g, t, m.character, key);
                    help = without_sizes(attack_name(g, m.character, key));
                    add_ascii(help, type == ta::kHp ? ": HP branch of " : ": Bravery branch of ");
                    help.insert(help.end(), from.begin(), from.end());
                    add_ascii(help, ".");
                } else {
                    b.values[type] = plain("-", true);
                    b.closed[type] = true;
                    help = from;
                    add_ascii(help, type == ta::kHp ? " has no HP branch." : " has no Bravery branch.");
                }
                set_text(t, branch_help(t, type, line), std::move(help));
            }
        }
        break;
    }
    case Page::Picker: {
        // The attacks that fit the slot in the form shown, empty first.
        const Moves m = moves_of(g, t.move_side, t.move_form);
        const std::uint8_t in_slot = m.ok ? g_ld8(g, m.row + static_cast<std::uint32_t>(t.pick_slot)) : ta::kEmpty;
        std::uint8_t now = in_slot;
        Units from;
        if (m.ok && t.pick_type >= 0) {
            now = ta::branches_of(read_branches(g, m.row, t.pick_slot), in_slot,
                                  abilities_of(g, m.character))[static_cast<std::size_t>(t.pick_type & 1)];
            from = without_sizes(attack_name(g, m.character, in_slot));
        }
        t.pick_form.clear();
        if (m.ok && m.forms > 1)
            for (const Run &r : text_runs(without_sizes(form_name(g, m.character, m.form)))) t.pick_form += r.text;
        for (std::size_t i = 0; i < t.picks.size(); ++i) {
            const std::int32_t at = static_cast<std::int32_t>(i);
            PanelRow &r = row(kFirstPick + at, kFirstPickHelp + at, text_runs(attack_name(g, m.character, t.picks[i])));
            r.now = t.picks[i] == now;
            r.info[0] = attack_info(g, t, m.character, t.picks[i]);
            Units help;
            if (t.pick_type >= 0) {
                help = units_of(t.pick_type == ta::kHp ? "HP branch of " : "Bravery branch of ");
                help.insert(help.end(), from.begin(), from.end());
                add_ascii(help, ".");
            } else {
                help = units_of(t.pick_slot >= 6 ? "HP attack " : "Bravery attack ");
                const Units command = command_help(t.pick_slot);
                help.insert(help.end(), command.begin(), command.end());
            }
            if (t.picks[i] == now) add_ascii(help, " Equipped now.");
            set_text(t, kFirstPickHelp + at, std::move(help));
        }
        break;
    }
    case Page::Assists: {
        // None, then each assist with the look it would have, but the side's
        // fighter chosen (the game's Customize menu does not offer it); the
        // fight's assist marked.
        set_text(t, kHelpSetup, setup_notice());
        const AssistNow now = assist_now(g, t.setup_side);
        for (int i = 0; i < tas::kRows; ++i) {
            if (!tas::listed(i, t.assist_fighter)) continue;
            const std::uint8_t character = tas::character_of(i);
            PanelRow &r = row(kFirstAssist + i, kHelpSetup, plain(assist_name(character)));
            if (character != tas::kNone) {
                r.values[0] = plain(tsu::look_name(row_look(t, i)));
                r.value_count = 1;
            }
            r.now = character == now.character;
            r.info[0] = assist_info(g, t, character);
        }
        break;
    }
    case Page::Fighters: {
        // The save's unlocked fighters, each with the look it would have; the
        // fight's fighter marked.
        set_text(t, kHelpSetup, setup_notice());
        const int side = t.setup_side & 1;
        for (std::size_t i = 0; i < t.fighters.size(); ++i) {
            const FighterChoice &c = t.fighters[i];
            PanelRow &r = row(kFirstFighter + c.character, kHelpSetup, plain(fighter_name(c.character)));
            r.values[0] = plain(tsu::look_name(t.fighter_looks[i]));
            r.value_count = 1;
            r.now = c.character == t.fight.fighter[side];
        }
        break;
    }
    }
    if (t.want_row >= 0) {
        for (std::size_t i = 0; i < t.rows.size(); ++i)
            if (t.rows[i].id == t.want_row) t.cursor = static_cast<int>(i);
        t.want_row = -1;
    }
    if (t.cursor >= static_cast<int>(t.rows.size())) t.cursor = std::max(0, static_cast<int>(t.rows.size()) - 1);
    if (t.cursor < 0) t.cursor = 0;
}

// The Moves tab's form `by` on, going round.
void step_form(Guest *g, State &t, int by) {
    const Moves m = moves_of(g, t.move_side, t.move_form);
    if (!m.ok || m.forms <= 1) return;
    t.move_form = (static_cast<int>(m.form) + by % m.forms + m.forms) % m.forms;
}

const Units *text_of(const State &t, std::int32_t id) {
    for (const auto &[at, text] : t.texts)
        if (at == id) return &text;
    return nullptr;
}

void write_units(Guest *g, gaddr at, const Units &text, std::uint32_t room) {
    std::uint32_t i = 0;
    for (; i < text.size() && 2u * (i + 1u) < room; ++i) g_st16(g, at + 2u * i, text[i]);
    g_st16(g, at + 2u * i, 0u);
}

// Whether a message is asked for the pause's own list: a row's label (its
// descriptor is the row's +8), or a help one of its rows has.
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

// The text system's two heaps (main 0x089D6998 the manager): +0x0C the font
// library's (0x2EC00 bytes; about 155 KB of it free in a battle, run pt7) and
// +0x14 the text buffers' (0x19000; about 69 KB free). A heap has its start,
// end and bytes in use at +0, +4, +8. A text's buffer is allocated
// (0x0887D7B8) from the heap at +0x14, which is kept in the block it is freed
// through; and it is freed two Update passes after the text is released. So a
// page filled again holds its texts twice for two frames, and the Moves grid's
// six rows (448 px, 5.8 KB each) and help then need more than the text heap
// has left: 0x0887D7B8 got no block and wrote through it (run pt6). Training's
// texts are made from the font library's heap whenever the text heap runs
// short, and not made at all (the row then shows no text) when both are.
constexpr std::uint32_t kFontHeap = 0x0Cu, kTextHeap = 0x14u;
// Room the game keeps in the text heap for its own texts while the pause is
// open, and the room a text of Training's needs (a 768 px line is 9.75 KB).
constexpr std::uint32_t kGameTextRoom = 0x8000u, kOneTextRoom = 0x4000u;

std::uint32_t heap_free(Guest *g, gaddr heap) {
    if (!ram(heap)) return 0u;
    const std::uint32_t start = g_ld32(g, heap), end = g_ld32(g, heap + 4u), used = g_ld32(g, heap + 8u);
    return end > start && end - start > used ? end - start - used : 0u;
}

// main 0x0887A3C8 (descriptor, message file, message): a message's text. For
// the pause's list in a Training battle, Training's own messages (the page's
// texts, fill_texts) are texts the port makes, owned by the descriptor as one
// made from a message is (+4 the text, +8 0: not the message cache's).
void run_label(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    const gaddr descriptor = in.gpr[4];
    const std::int32_t id = static_cast<std::int32_t>(in.gpr[6]);
    const Units *mine = id >= kRowChange ? text_of(state(), id) : nullptr;
    if (mine == nullptr || !asked_for_pause(g, in, id)) {
        GuestRegs regs = regs_of(in);
        decomp::call_original(g, kLabelLookup, regs);
        out.v0 = regs.v0;
        return;
    }
    const gaddr mgr = g_ld32(g, kTextSystem);
    const gaddr text_heap = g_ld32(g, mgr + kTextHeap);
    gaddr heap = text_heap;
    if (heap_free(g, heap) < kGameTextRoom + kOneTextRoom) heap = g_ld32(g, mgr + kFontHeap);
    gaddr text = 0u;
    if (heap_free(g, heap) >= kOneTextRoom) {
        write_units(g, kTextString, *mine, kTextRoom);
        g_st32(g, mgr + kTextHeap, heap);
        text = g_call8(g, kTextCreate, mgr, 0u, kTextString, 0xFFFFFFFFu, 0u, 0u, 0u, 0u);
        g_st32(g, mgr + kTextHeap, text_heap);
        if (text != 0u) g_call1(g, kTextSetUp, text);
    }
    if (tracing() && heap != text_heap)
        std::printf("[training] text %X from the %s (%u bytes free)\n", static_cast<unsigned>(id),
                    text != 0u ? "font heap" : "font heap: none made", heap_free(g, heap));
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
constexpr std::uint32_t kMenuSound = 0x088D3508u;  // (0 the cursor, 1 chosen, 2 back)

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

// Restore defaults: the page's settings as they first were.
void restore_defaults(Page page) {
    Settings &s = settings();
    const Settings defaults;
    switch (page) {
    case Page::Gauges:
        s.gauges[0] = defaults.gauges[0];
        s.gauges[1] = defaults.gauges[1];
        break;
    case Page::Display:
        s.inputs = defaults.inputs;
        s.damage = defaults.damage;
        s.pause_size = defaults.pause_size;
        break;
    default:
        s.control = defaults.control;
        s.stance = defaults.stance;
        s.defence = defaults.defence;
        s.recovery = defaults.recovery;
        s.chase = defaults.chase;  // (14 December, run ft2: step 19 had left it out)
        s.strength = defaults.strength;
        s.type = defaults.type;
        s.start = defaults.start;
        break;
    }
}

// The Display tab's Pause size.
float pause_scale() { return kPauseScales[static_cast<int>(settings().pause_size) & 3]; }

// The pause as the port lays it out (step 12), in the PSP's pixels, at the
// Pause size `s`: PAUSED (the game's, moved: run_pause_layer) at the top, a
// rule under it, the tabs, on Moves for a fighter with forms the form's row
// (step 13), the column titles on Gauges and Moves, then as many rows as fit
// above the help band (the game's, drawn at `s` about the screen's foot), on
// Moves and the picker with room under them for the chosen attack's
// description. `places` counts the form's row.
struct PanelLayout {
    float s = 1.0f;
    float paused = 0.0f, rule = 0.0f, tabs = 0.0f, head = 0.0f, titles = 0.0f, rows = 0.0f;
    float row_height = 0.0f, pitch = 0.0f, width = 0.0f, text = 0.0f;
    float info_height = 0.0f;  // 0: no description
    bool has_head = false;
    int places = 0;
};
// The description: kInfoLines lines at most ("Branching from" and three, the
// most an attack's has: system.bin and mess_pk_customize_ability_0.bin of
// the USA disc), each kInfoPitch apart, the text kInfoText high.
constexpr int kInfoLines = 4;
constexpr float kInfoText = 8.0f, kInfoPitch = 9.5f, kInfoPad = 3.5f, kInfoGap = 4.0f;
// Where the game draws PAUSED (the middle of its letters, 40 to 58: runs zm3,
// nt2) and the help band's top, at the game's own size.
constexpr float kPausedMiddle = 49.0f, kPausedHalf = 9.5f, kBandTop = 218.0f;

PanelLayout panel_layout(float s, bool titles, bool head = false, bool info = false) {
    PanelLayout l;
    l.s = s;
    l.paused = 8.0f + kPausedHalf * s;
    l.rule = l.paused + (kPausedHalf + 2.0f) * s;
    l.tabs = l.rule + 3.0f + 7.0f * s;
    l.row_height = 13.0f * s;
    l.pitch = 14.5f * s;
    l.width = 270.0f * s;
    l.text = 9.0f * s;
    l.head = l.tabs + 7.5f * s + 4.0f;
    l.has_head = head;
    l.titles = l.head + (head ? l.pitch : 0.0f);
    l.rows = l.titles + (titles ? 12.0f * s : 0.0f);
    l.info_height = info ? (2.0f * kInfoPad + kInfoLines * kInfoPitch) * s : 0.0f;
    const float bottom = 272.0f - (272.0f - kBandTop) * s - 6.0f - (info ? l.info_height + kInfoGap * s : 0.0f);
    l.places = std::clamp(static_cast<int>((bottom - l.rows + l.pitch - l.row_height) / l.pitch), 3, 16) + (head ? 1 : 0);
    return l;
}

// Whether a page shows a description under its rows (an attack's, an assist's attacks).
bool described(Page page) { return page == Page::Moves || page == Page::Picker || page == Page::Assists; }

bool headed(const State &t, Page page) {
    return page == Page::Moves && !t.rows.empty() && t.rows.front().id == kRowForm;
}

int page_places(Page page) {
    return panel_layout(pause_scale(), titled(page), headed(state(), page), described(page)).places;
}

// The first row shown with the cursor in view; the form's row stays above
// the rest (step 14: branch rows can take a page with one past its places).
int view_first_of(const State &t) {
    return d012::training_panel::view_first_under(t.cursor, t.first, static_cast<int>(t.rows.size()),
                                                  page_places(t.page), headed(t, t.page) ? 1 : 0);
}

// The row a tab opens on: the one it was left on, else its first.
int tab_first(const State &t, Page page) {
    const std::int32_t kept = t.tab_row[tab_of(page)];
    for (std::size_t i = 0; i < t.rows.size(); ++i)
        if (t.rows[i].id == kept) return static_cast<int>(i);
    return 0;
}

// The pause's own buttons taken (pause_buttons gathers them; this runs as the
// pause asks its list for an answer, once a frame): L and R go between the
// tabs; up and down move the cursor (again while held), going round at the
// ends; left and right change a setting's value (Opponent, Display) or move
// the box (Gauges, Moves), or the form shown on the Moves tab's form row;
// Square is the value before (Gauges) or the other fighter (Moves); Triangle
// restores the tab's defaults (Moves: Default moveset). The page is filled
// again where it changed and the game's list's one row follows the cursor.
void panel_input(Guest *g, gaddr list, State &t) {
    namespace tp = d012::training_panel;
    const std::uint32_t pressed = t.panel_pressed;
    const int steps = t.panel_steps;
    t.panel_pressed = 0u;
    t.panel_steps = 0;
    if (t.rows.empty() || (pressed == 0u && steps == 0)) return;
    Settings &s = settings();
    const std::int32_t id = t.rows[static_cast<std::size_t>(t.cursor)].id;
    const bool picker = t.page == Page::Picker || t.page == Page::Assists || t.page == Page::Fighters;
    const bool grid = t.page == Page::Gauges || t.page == Page::Moves;
    const bool settings_tab = t.page == Page::Opponent || t.page == Page::Display;
    const int side = (pressed & kDpadLeft) != 0u ? -1 : (pressed & kDpadRight) != 0u ? 1 : 0;
    bool refill = false, changed = false;
    int sound = -1;
    const auto step_value = [&](const Option &o, int who, int by) {
        set_value(s, o.row, who, (value_of(s, o.row, who) + by + o.count) % o.count);
        changed = refill = true;
    };
    if ((pressed & (kL | kR)) != 0u && !picker) {
        t.tab_row[tab_of(t.page)] = id;
        t.page = static_cast<Page>((tab_of(t.page) + ((pressed & kL) != 0u ? -1 : 1) + kTabCount) % kTabCount);
        t.move_form = -1;
        fill_page(g, t);
        t.cursor = tab_first(t, t.page);
        t.first = 0;
        sound = 0;
    } else if ((pressed & kTriangle) != 0u && (settings_tab || grid)) {
        if (t.page == Page::Moves) {
            restore_attacks(g, t);
        } else {
            restore_defaults(t.page);
            changed = true;
        }
        refill = true;
        sound = 1;
    } else if ((pressed & kSquare) != 0u && grid && (t.page == Page::Moves || option_of_row(id) != nullptr)) {
        if (t.page == Page::Moves) {
            t.move_side ^= 1;
            t.move_form = -1;
            t.want_row = id;
            refill = true;
        } else {
            step_value(*option_of_row(id), t.column, -1);
        }
        sound = 0;
    } else if (side != 0 && settings_tab && option_of_row(id) != nullptr) {
        step_value(*option_of_row(id), 0, side);
        sound = 0;
    } else if (side != 0 && t.page == Page::Setup && can_set_up(g) && step_setup(t, id, side)) {
        // Battle Setup: left and right, the stage, rules or Judgment.
        refill = true;
        sound = 0;
    } else if (side != 0 && t.page == Page::Fighters && t.cursor < static_cast<int>(t.fighters.size())) {
        // The fighter page: left and right, the row's look.
        const std::size_t i = static_cast<std::size_t>(t.cursor);
        const std::uint8_t look = static_cast<std::uint8_t>(tsu::step_look(t.fighter_looks[i], t.fighters[i].looks, side));
        refill = look != t.fighter_looks[i];
        t.fighter_looks[i] = look;
        sound = refill ? 0 : -1;
    } else if (side != 0 && t.page == Page::Assists && tas::character_of(assist_row_at(t)) != tas::kNone) {
        // The assist page: left and right, the row's look.
        const std::size_t r = static_cast<std::size_t>(assist_row_at(t));
        std::uint8_t &look = t.assist_costumes[r];
        look = static_cast<std::uint8_t>(tsu::step_look(look, t.assist_looks[r], side));
        refill = true;
        sound = 0;
    } else if (side != 0 && t.page == Page::Moves && id == kRowForm) {
        step_form(g, t, side);
        refill = true;
        sound = 0;
    } else if (side != 0 && grid && id != kRowForm && t.column != (side < 0 ? 0 : 1)) {
        t.column = side < 0 ? 0 : 1;
        refill = true;
        sound = 0;
    } else if (steps != 0) {
        t.cursor = tp::step_cursor(t.cursor, steps, static_cast<int>(t.rows.size()));
        sound = 0;
    }
    if (changed) {
        save_settings();
        print_settings(s);
        gauges_changed(t);
    }
    if (refill) fill_page(g, t);
    if (t.rows.empty()) return;
    t.first = view_first_of(t);
    set_carrier(g, list, t.rows[static_cast<std::size_t>(t.cursor)]);
    if (sound >= 0) g_call1(g, kMenuSound, static_cast<std::uint32_t>(sound));
    if (tracing())
        std::printf("[training] pause: page %d row %d of %zu (first %d)\n", static_cast<int>(t.page), t.cursor,
                    t.rows.size(), t.first);
}

// main 0x088D75D4 (list): the list's status, for the pause's answer (battle
// 0x08B1F538). In Training, while nothing is chosen, the pause's own buttons
// are taken (panel_input). Cross on a setting's row (its next value), a
// Moves row (the picker), a picker's row (the attack) or Restore defaults is
// taken here, the list filled again, and the pause told nothing happened.
// Backing out closes the pause, but from the picker goes back to Moves.
void run_status(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    namespace tp = d012::training_panel;
    GuestRegs regs = regs_of(in);
    decomp::call_original(g, kListStatus, regs);
    out.v0 = regs.v0;
    const gaddr list = in.gpr[4];
    if (!from_range(in, kPauseChoice, kPauseChoiceEnd) || !training_pause_list(g, list)) return;
    State &t = state();
    const std::int32_t status = static_cast<std::int32_t>(regs.v0);
    if (status == 0) {
        // Before the fight's start is kept (its intro, which Emendatus makes
        // long), the pause is drawn as the game's, its one row Return to
        // Game (pause_zoomed): Training's cursor stays there, or Cross would
        // answer a row not shown (run ft1, 14 December: Down then Cross
        // started the battle again from the VS screen).
        if (t.start == nullptr) {
            t.panel_pressed = 0u;
            t.panel_steps = 0;
            return;
        }
        panel_input(g, list, t);
        return;
    }
    t.panel_pressed = 0u;
    t.panel_steps = 0;
    if (tracing())
        std::printf("[training] pause status %d at read %llu (page %d, held %d)\n", status,
                    static_cast<unsigned long long>(t.reads), static_cast<int>(t.page), t.pause_held ? 1 : 0);
    // A list filled again takes a back button still held from the press
    // that filled it as a new one (run g1: one press went two pages back).
    // Until Cross, Circle and Start (and the menu keys) are let go, the list is filled again
    // instead (Start backs out as Circle does: run mv3, one press of it went
    // two pages back).
    if ((status == 1 || status == 2) && t.pause_held) {
        if (tracing()) std::printf("[training] pause: a held press (status %d) not taken\n", status);
        const std::int32_t row = t.rows.empty() ? kRowReturn : t.rows[static_cast<std::size_t>(t.cursor)].id;
        if (rebuild(g, list, row)) out.v0 = 0u;
        return;
    }
    if (status == 2) {
        if (t.page == Page::Assists || t.page == Page::Fighters) {
            t.page = Page::Setup;
            t.want_row = t.setup_back;
            g_call1(g, kMenuSound, 2u);
            if (rebuild(g, list, t.setup_back)) out.v0 = 0u;
            return;
        }
        if (t.page != Page::Picker) return;  // the pause closes
        t.page = Page::Moves;
        t.want_row = t.pick_back;
        g_call1(g, kMenuSound, 2u);
        if (rebuild(g, list, t.pick_back)) out.v0 = 0u;
        return;
    }
    if (status != 1) return;
    const std::int32_t id = static_cast<std::int32_t>(g_call1(g, kListSelected, list));
    Settings &s = settings();
    bool changed = false;
    if (const Option *o = option_of_row(id)) {
        set_value(s, o->row, value_side(t.page), (value_of(s, o->row, value_side(t.page)) + 1) % o->count);
        changed = true;
    } else if ((id >= kFirstMove && id <= kLastMove) || (id >= kFirstBranch && id <= kLastBranch)) {
        const bool branch = id >= kFirstBranch;
        const std::int32_t pick = branch ? open_picker(g, t, id - kFirstBranch, t.column & 1)
                                         : open_picker(g, t, (t.column & 1) * 6 + (id - kFirstMove), -1);
        if (pick >= 0) {
            t.pick_back = id;
            t.page = Page::Picker;
            t.cursor = pick;
            t.first = tp::view_first(pick, std::max(0, pick - 3), static_cast<int>(t.picks.size()),
                                     page_places(Page::Picker));
        }
    } else if (id >= kFirstPick && id <= kLastPick) {
        equip_pick(g, t, static_cast<std::size_t>(id - kFirstPick));
        t.page = Page::Moves;
        t.want_row = t.pick_back;
        t.first = 0;
    } else if (id == kRowForm) {
        step_form(g, t, 1);
    } else if (id == kRowDefaults) {
        restore_defaults(t.page);
        changed = true;
    } else if (id == kRowLoadState && !t.state_shot) {
        if (rebuild(g, list, id)) out.v0 = 0u;  // nothing saved: Cross does nothing
        return;
    } else if (id >= kRowSetupFighter && id <= kRowSetupReset && (id == kRowApply || !can_set_up(g))) {
        if (id == kRowApply && can_set_up(g)) return;  // the way out (run_selected)
        if (rebuild(g, list, id)) out.v0 = 0u;  // cannot be set up again: Cross does nothing
        return;
    } else if (id == kRowSetupFighter || id == kRowSetupOpponent) {
        open_fighters(g, t, id == kRowSetupFighter ? 0 : 1, id);
    } else if (id == kRowSetupAssist || id == kRowSetupTheirAssist) {
        open_assists(g, t, id == kRowSetupAssist ? 0 : 1, id);
    } else if (id == kRowSetupStage || id == kRowSetupRules || id == kRowSetupJudgment) {
        if (!step_setup(t, id, 1)) {
            if (rebuild(g, list, id)) out.v0 = 0u;  // one choice only: Cross does nothing
            return;
        }
    } else if (id == kRowSetupReset) {
        load_draft(g, t);
    } else if ((id >= kFirstAssist && id < kFirstAssist + tas::kRows) || (id >= kFirstFighter && id <= kLastFighter)) {
        // The choice kept for Apply and Reload, and back to the tab.
        if (id >= kFirstFighter) {
            for (std::size_t i = 0; i < t.fighters.size(); ++i)
                if (t.fighters[i].character == id - kFirstFighter) choose_fighter(t, i);
        } else {
            choose_assist(t, id - kFirstAssist);
        }
        t.page = Page::Setup;
        t.want_row = t.setup_back;
    } else {
        return;  // the game's rows, Training's that leave and the state's: run_selected
    }
    if (changed) {
        save_settings();
        print_settings(s);
        gauges_changed(t);
    }
    g_call1(g, kMenuSound, 1u);
    // Should the list not fill again, the pause closes (backed out) rather
    // than wait on a choice for good.
    if (rebuild(g, list, id)) {
        out.v0 = 0u;
    } else {
        t.page = Page::Pause;
        out.v0 = 2u;
    }
    std::fflush(stdout);
}

// main 0x088D75F0 (list): the chosen row's id, for the pause's answer
// (battle 0x08B1F538). In Training: Retry starts the fight again and answers
// as Return to Game, as Save state and Load state do (the save waits for the
// pause to shut, so the state is the fight's, not the pause's; the load is
// Retry's with the saved state); Change fighters and Exit Training answer
// with the leave event (below).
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
    } else if (id == kRowSaveState && t.start) {
        t.state_pending = true;
        out.v0 = static_cast<std::uint32_t>(kRowReturn);
        std::printf("[training] pause: Save state, once the pause shuts\n");
    } else if (id == kRowLoadState) {
        t.want_state_load = t.state_shot != nullptr;
        out.v0 = static_cast<std::uint32_t>(kRowReturn);
        std::printf("[training] pause: Load state%s\n", t.state_shot ? "" : " (nothing saved)");
    } else if (id == kRowChange || id == kRowExit) {
        t.leave = id == kRowExit ? Leave::Exit : Leave::Change;
        t.leave_reads = 0u;
        t.want_load_start = false;
        t.keep_attacks = false;
        out.v0 = kLeaveEvent;
        std::printf("[training] pause: %s\n", id == kRowExit ? "Exit Training" : "Change fighters");
    } else if (id == kRowApply) {
        if (apply_setup(g, t)) {
            t.leave = Leave::Reload;
            t.leave_reads = t.next_reads = 0u;
            t.want_load_start = false;
            t.keep_attacks = true;
            out.v0 = kLeaveEvent;
        } else {
            std::printf("[training] Apply and Reload: this battle cannot be set up again\n");
            out.v0 = static_cast<std::uint32_t>(kRowReturn);
        }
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

const char *leave_name(Leave leave) {
    return leave == Leave::Exit ? "Exit Training" : leave == Leave::Reload ? "Apply and Reload" : "Change fighters";
}

// The pause drawn for large screens (steps 11 and 12). The game draws its
// pause, all but the dimmed fight behind it, in one call: main
// 0x088CEE0C(screen), the second layer of the battle's 2D screen (traced,
// runs dt1 to dt3: PAUSED, the bars, the cursor, the rows' and the help
// line's texts, from the list's opening, state 3, to the end of its closing,
// state 5; the first layer, 0x088CED50, has the HUD's tip). Port markers in
// the display list either side of that call have the renderer draw it as
// Training lays the pause out (VulkanRenderer::set_interface_zoom,
// panel_layout): PAUSED at the Pause size and moved to the top, the help band
// at the Pause size along the screen's foot, and all between them (the
// list's one row, its bar, label and cursor) not drawn: the port draws the
// rows (display_draw).
constexpr std::uint32_t kPauseLayerDraw = 0x088CEE0Cu;
// main 0x088D9E48 (node, z): a layout node's texts drawn, with the pictures
// in them (the help line's buttons).
constexpr std::uint32_t kNodeTextsDraw = 0x088D9E48u;
constexpr std::uint32_t kGuContext = 0x09AF6830u;  // libGu's current list: the write cursor at +8
// GE NOPs carrying port markers: VulkanRenderer::kMarkerZoomBegin, kMarkerZoomEnd,
// kMarkerZoomAcrossBegin, kMarkerZoomAcrossEnd. The help band keeps the
// screen's width and is made lower; the help line on it is made smaller
// across too, as its texts are drawn between the across markers.
constexpr std::uint32_t kMarkerZoomBegin = 0x00A50003u, kMarkerZoomEnd = 0x00A50004u;
constexpr std::uint32_t kMarkerZoomAcrossBegin = 0x00A50005u, kMarkerZoomAcrossEnd = 0x00A50006u;
// PAUSED is drawn smaller about its middle (kPausedMiddle) and moved; a draw
// whose middle is from the help band's top (kBandTop) down keeps the
// screen's foot; one whose middle is from kHideFrom (under PAUSED) to the
// band is not drawn.
constexpr float kZoomAnchorX = 240.0f, kBandAnchorY = 272.0f, kHideFrom = 62.0f;


void emit_marker(Guest *g, std::uint32_t word) {
    const std::uint32_t context = g_ld32(g, kGuContext);
    const std::uint32_t cursor = g_ld32(g, context + 8u);
    g_st32(g, cursor, word);
    g_st32(g, context + 8u, cursor + 4u);
}

// The game's pointing hand on the port's rows (step 13; the owner, 10
// December: the game's own, so a texture pack's hand follows). Main
// 0x088D7CB0(hand) places the list's hand (list +0x244, its part at +4, the
// part's place at +0x10 and +0x14) by the chosen row's place each frame, from
// the game's table (an override of it is not called: run hp2). For the pause's draw (run_pause_layer) Training puts the
// hand kHandDrop lower, under the list's one row (at its first place), where
// nothing else of the pause is, and back after; the renderer draws what is
// drawn there (the pin's box) at the port's chosen row, its fingertip at the
// row's left edge. D012_TRAINING_HAND_PROBE=1: nothing hidden or pinned, and
// the hand's place printed (for the numbers below).
constexpr std::uint32_t kListHand = 0x244u, kHandPart = 0x4u;
constexpr std::uint32_t kPartX = 0x10u, kPartY = 0x14u;
constexpr float kHandDrop = 100.0f;
// From the part's place (125, 85 on the pause's list) to the drawn hand's
// fingertip and middle, and the pin's box about them, in the game's pixels
// (run hp4: the hand 22 wide and 11.5 tall, 12 left of the place and 3
// lower); the hand on the port's rows as tall as kHandOfRow of a row.
constexpr float kHandTipX = -12.0f, kHandMiddleY = 3.0f;
constexpr float kHandBoxLeft = 40.0f, kHandBoxRight = 20.0f, kHandBoxHalf = 16.0f;
constexpr float kHandHeight = 11.5f, kHandOfRow = 0.95f;

bool hand_probe() {
    static const bool on = env_on("D012_TRAINING_HAND_PROBE");
    return on;
}

// The hand over the port's rows (step 21; the owner, 13 December): the
// renderer leaves the pinned hand out of the frame (InterfaceZoom::
// pin_by_profile) and hands over its texture, the part of it drawn and its
// place, which draw_hand draws after the rows, so it lies over them and under
// nothing else of the pause. D012_TRAINING_HAND_IN_FRAME=1 draws it in the
// game's frame as before, under the rows.
bool hand_in_frame() {
    static const bool on = env_on("D012_TRAINING_HAND_IN_FRAME");
    return on;
}

// Where the port wants the game's hand: its fingertip at the chosen row's
// left edge, at the Pause size `s` (none when the row is not shown).
struct HandPin {
    bool shown = false;
    float x = 0.0f, y = 0.0f;  // the fingertip, in the PSP's pixels
    float scale = 1.0f;
};

HandPin hand_pin(const State &t, float s) {
    HandPin pin;
    if (t.rows.empty() || t.cursor < 0 || t.cursor >= static_cast<int>(t.rows.size())) return pin;
    const bool head = headed(t, t.page);
    const PanelLayout l = panel_layout(s, titled(t.page), head, described(t.page));
    const int start = std::max(t.first, head ? 1 : 0);
    const int last = std::min(static_cast<int>(t.rows.size()), start + l.places - (head ? 1 : 0));
    float top = 0.0f;
    if (head && t.cursor == 0) {
        top = l.head;
    } else if (t.cursor >= start && t.cursor < last) {
        top = l.rows + static_cast<float>(t.cursor - start) * l.pitch;
    } else {
        return pin;
    }
    pin.shown = true;
    // The game's hand is drawn under the port's rows: its fingertip at the
    // row's left edge, all of it seen.
    pin.x = 240.0f - l.width * 0.5f + 0.5f * s;
    pin.y = top + l.row_height * 0.5f;
    pin.scale = l.row_height * kHandOfRow / kHandHeight;
    return pin;
}

// The game's hand's place as the game put it last (its part's), before the drop.
struct HandPlace {
    bool known = false;
    float x = 0.0f, y = 0.0f;
};

HandPlace &hand_place() {
    static HandPlace h;
    return h;
}

void set_renderer_zoom(float scale, const HandPin &pin) {
#if defined(PORTABLEKIT_HAS_RENDERER)
    portablekit::ui::Layer &layer = portablekit::ui::Layer::get();
    if (!layer.attached()) return;
    portablekit::gpu::VulkanRenderer::InterfaceZoom zoom{};
    zoom.scale = scale;
    zoom.anchor_x = kZoomAnchorX;
    zoom.anchor_y = kPausedMiddle;
    zoom.shift_y = panel_layout(scale, false).paused - kPausedMiddle;
    zoom.lower_from = kBandTop;
    zoom.lower_anchor_y = kBandAnchorY;
    zoom.lower_keeps_width = true;
    if (!hand_probe()) {
        zoom.hide_from = kHideFrom;
        zoom.hide_to = kBandTop;
    }
    const HandPlace &h = hand_place();
    if (pin.shown && h.known && !hand_probe()) {
        const float tip_x = h.x + kHandTipX, middle_y = h.y + kHandDrop + kHandMiddleY;
        zoom.pin = true;
        zoom.pin_left = tip_x - kHandBoxLeft;
        zoom.pin_right = tip_x + kHandBoxRight;
        zoom.pin_top = middle_y - kHandBoxHalf;
        zoom.pin_bottom = middle_y + kHandBoxHalf;
        zoom.pin_from_x = tip_x;
        zoom.pin_from_y = middle_y;
        zoom.pin_to_x = pin.x;
        zoom.pin_to_y = pin.y;
        zoom.pin_scale = pin.scale;
        zoom.pin_by_profile = !hand_in_frame();
    }
    static portablekit::gpu::VulkanRenderer::InterfaceZoom told{};
    static bool any = false;
    if (any && std::memcmp(&told, &zoom, sizeof zoom) == 0) return;
    layer.renderer().set_interface_zoom(zoom);
    told = zoom;
    any = true;
#else
    (void)scale;
    (void)pin;
#endif
}

// Whether the pause is drawn as Training lays it out now: Training's fight,
// the pause list not shut.
bool pause_zoomed(Guest *g) {
    if (!active() || state().start == nullptr) return false;
    const gaddr field = g_ld32(g, kBattleManager);
    return ram(field) && g_ld32(g, field + kPauseList + kListState) != 0u;
}

bool &in_zoomed_layer() {
    static bool in = false;
    return in;
}

void run_pause_layer(Guest *g, const decomp::CallState &in, GuestRegs &) {
    const bool zoom = pause_zoomed(g);
    gaddr hand = 0u;
    float hand_y = 0.0f;
    if (zoom) {
        // The game's hand, put lower for this draw (above).
        const gaddr list = pause_list(g);
        hand = list != 0u ? g_ld32(g, list + kListHand + kHandPart) : 0u;
        HandPlace &h = hand_place();
        if (ram(hand)) {
            const float x = as_float(g_ld32(g, hand + kPartX));
            hand_y = as_float(g_ld32(g, hand + kPartY));
            if (hand_probe() && (!h.known || x != h.x || hand_y != h.y))
                std::printf("[training] hand probe: part %08X at %.2f, %.2f (scale %.3f, %.3f)\n", hand, x, hand_y,
                            as_float(g_ld32(g, hand + 0x18u)), as_float(g_ld32(g, hand + 0x1Cu)));
            h = {true, x, hand_y};
            g_st32(g, hand + kPartY, as_bits(hand_y + kHandDrop));
        } else {
            h.known = false;
            hand = 0u;
        }
        set_renderer_zoom(pause_scale(), hand_pin(state(), pause_scale()));
        emit_marker(g, kMarkerZoomBegin);
    }
    in_zoomed_layer() = zoom;
    GuestRegs regs = regs_of(in);
    hud_scale::second_list(g, true, zoom);
    decomp::call_original(g, kPauseLayerDraw, regs);
    hud_scale::second_list(g, false, zoom);
    in_zoomed_layer() = false;
    if (zoom) emit_marker(g, kMarkerZoomEnd);
    if (hand != 0u) g_st32(g, hand + kPartY, as_bits(hand_y));
}

// main 0x088CED50(screen), the battle 2D screen's first layer: the HUD (the
// portraits, gauges, timer and lock-on ring; docs/port/local-versus.md) and
// the battle guide's lines at the top left ("An HP attack can win it!"). Under
// Training's pause the guide's lines are where its tabs are, so for this draw
// each line's sprite is moved off the screen and put back after, as the hand
// is (run_pause_layer), and its text is not drawn (run_node_texts: the
// sprite-list renderer, return 0x088D2930, draws a line's text for its sprite
// node, at the place it had; run pz4); the rest of the HUD is drawn as under
// the game's own pause. Until 13 December the whole layer was left out there, and the HUD
// with it (the owner, after 0.10.1). The guide: the HUD (FIELD +0x7A4)
// +0xA8C, the player's half at +0x124 + 0x1C, its lines from +0x810 (+0 the
// next, +0x10 its sprite, the sprite's place at +0x10 and +0x14), as
// d012_jecht_timing.cpp reads them.
constexpr std::uint32_t kTipLayerDraw = 0x088CED50u;
constexpr std::uint32_t kFieldHud = 0x7A4u, kHudGuideHalf = 0xA8Cu + 0x124u + 0x1Cu;
constexpr std::uint32_t kGuideLines = 0x810u, kLineSprite = 0x10u;
constexpr std::size_t kMostGuideLines = 16u;
constexpr float kGuideAway = -1000.0f;  // a y above the screen

// The guide's line sprites moved away for the first layer's draw now (none
// outside it).
struct GuideAway {
    std::array<std::pair<gaddr, std::uint32_t>, kMostGuideLines> moved{};  // each sprite and its y
    std::size_t count = 0;
};

GuideAway &guide_away() {
    static GuideAway a;
    return a;
}

void run_tip_layer(Guest *g, const decomp::CallState &in, GuestRegs &) {
    GuideAway &away = guide_away();
    auto &moved = away.moved;
    std::size_t count = 0;
    if (pause_zoomed(g)) {
        const gaddr field = g_ld32(g, kBattleManager);
        const gaddr hud = ram(field) ? g_ld32(g, field + kFieldHud) : 0u;
        gaddr line = ram(hud) ? g_ld32(g, hud + kHudGuideHalf + kGuideLines) : 0u;
        for (std::size_t n = 0; ram(line) && n < 2u * kMostGuideLines && count < moved.size(); line = g_ld32(g, line), ++n) {
            const gaddr sprite = g_ld32(g, line + kLineSprite);
            if (!ram(sprite)) continue;
            moved[count++] = {sprite, g_ld32(g, sprite + kPartY)};
            g_st32(g, sprite + kPartY, as_bits(kGuideAway));
        }
    }
    GuestRegs regs = regs_of(in);
    away.count = count;
    hud_scale::hud_layer(g, true);
    decomp::call_original(g, kTipLayerDraw, regs);
    hud_scale::hud_layer(g, false);
    away.count = 0;
    for (std::size_t i = count; i-- > 0;) g_st32(g, moved[i].first + kPartY, moved[i].second);
}

void run_node_texts(Guest *g, const decomp::CallState &in, GuestRegs &) {
    // A guide line's text under Training's pause (run_tip_layer).
    const GuideAway &away = guide_away();
    for (std::size_t i = 0; i < away.count; ++i)
        if (in.gpr[4] == away.moved[i].first) return;
    const bool across = in_zoomed_layer();
    if (across) emit_marker(g, kMarkerZoomAcrossBegin);
    hud_scale::node_texts(g, in.gpr[4], true);
    GuestRegs regs = regs_of(in);
    decomp::call_original(g, kNodeTextsDraw, regs);
    hud_scale::node_texts(g, in.gpr[4], false);
    if (across) emit_marker(g, kMarkerZoomAcrossEnd);
}

void run_end_battle(Guest *g, const decomp::CallState &in, GuestRegs &) {
    const State &t = state();
    if (active() && t.leave == Leave::Change) {
        g_call1(g, kEndToRoom, 0u);
        std::printf("[training] Change fighters: the battle ends for player 1's pick\n");
    } else if (active() && t.leave == Leave::Reload) {
        // Not main 0x0888A688: its first call (main 0x0891BA74) is the
        // character room's, done with the request.
        g_call1(g, kFullRestart, 0u);
        std::printf("[training] Apply and Reload: the battle starts again from the start\n");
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

// A read while the way out is on: it ends with the fighters (Apply and
// Reload: with the new fight's intro, watch_start; the fighters are there on
// the VS screen already, run ac1, which waits for the player's Next as long
// as it takes; or with Training left).
void leave_read(State &t, bool fighters) {
    if (t.leave == Leave::Reload && t.next_reads != 0u) {
        if (t.intro || t.start || !active()) {
            std::printf("[training] Apply and Reload: %s after %u reads\n", active() ? "the new fight is there" : "Training left",
                        t.next_reads);
            t.leave = Leave::None;
            t.next_reads = 0u;
        } else {
            ++t.next_reads;
        }
    } else if (!fighters) {
        std::printf("[training] %s: the battle is over\n", leave_name(t.leave));
        if (t.leave == Leave::Reload) {
            t.next_reads = 1u;
        } else {
            t.leave = Leave::None;
        }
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
//     it has stood for a second. Aerial recovery (step 15): Cross, tapped
//     while a Bravery attack's knock-away flies the dummy (motion 701; 751,
//     the same from behind). The game takes a tap from the flight's start
//     (the next read, in the runs) and plays the recovery, motion 300;
//     untouched, the flight ends in a fall (101) or at a wall (702, a wall
//     rush), 15 to 30 reads in. An HP attack's knock-away (704, 754) takes no
//     button. Random: one knock-away in three none, else the taps wait 0 to
//     23 reads (a wall may come first);
//   - in a chase (step 19: either fighter in a chase motion, 800 to 899,
//     docs/research/battle-moveset.md), only Chase presses for the dummy:
//     Cross, its dodge there ("When attacked, dodge with Cross!"), held for
//     three reads at a time set by each chase attack of the player's (step
//     23, chase_press_read): Perfect, the right time for a Bravery or an HP
//     attack; Random, that one time in two, else too early or too late;
//     None, never. Aerial recovery's taps and Defence wait for the chase to
//     end: Cross pressed while it flies in a chase would dodge. The owner's
//     chases (logs owner-chase-1 and -2): the chaser 800 in pursuit, a chase
//     attack 810 to 812, back to 800, 801 at its end; the one chased 700
//     (knocked) and 701 (flying), 704 at the last hit, 822 when it dodges.
constexpr std::uint32_t kRawPad1 = 0x08C15BF0u;
constexpr std::uint32_t kRawButtons = 0x44u, kRawStick = 0x48u, kRawMode = 0x50u;
constexpr std::uint32_t kFighterAi = 0x5C4u, kAiMode = 0x54u;
constexpr std::int32_t kMotionIdle = 1, kMotionAttack = 10000, kMotionHitFirst = 500, kMotionHitLast = 799;
constexpr unsigned kDefencePressReads = 3u;
constexpr unsigned kJumpPressReads = 3u, kJumpWaitReads = 20u;
constexpr unsigned kCalmReads = 60u;
constexpr std::int32_t kMotionFlying = 701, kMotionFlyingBehind = 751, kMotionRecovered = 300;
constexpr std::uint32_t kRecoverTapReads = 3u, kRecoverSpread = 24u, kNoRecovery = 0xFFFFFFFFu;
constexpr std::int32_t kMotionChaseFirst = 800, kMotionChaseLast = 899;
constexpr std::int32_t kMotionPursuit = 800, kMotionChaseEnd = 801;
constexpr std::int32_t kMotionChaseHp = 813, kMotionCounterChaseHp = 821;
constexpr unsigned kChasePressReads = 3u;
// When the dummy dodges a chase attack, in reads from the read its motion
// began (step 23). Every fighter's chase attacks are timed alike (each main
// moveset's motion table and tracks, 17 December): the Bravery ones (810 to
// 812, 815, 816 and 820, the counter chase's) hit at motion frames 24 to 28
// (22 to 28 for one of Bartz's), reads 12 to 14; the HP ones (813,
// CHASE_ABILITY, and 821, the counter chase's) wind up to frames 56 to 60,
// reads 28 to 30. A Bravery attack is dodged at once (the owner's chases:
// the dodge, 822, the next read, and the attack did not land); an HP attack
// 16 reads in, the same time before its hit.
constexpr unsigned kChasePerfectBravery = 0u, kChasePerfectHp = 16u;

bool chasing(std::int32_t motion) { return motion >= kMotionChaseFirst && motion <= kMotionChaseLast; }

// A chase attack: a chase motion but pursuit and the chase's end.
bool chase_attack(std::int32_t motion) {
    return chasing(motion) && motion != kMotionPursuit && motion != kMotionChaseEnd;
}

bool hp_chase_attack(std::int32_t motion) { return motion == kMotionChaseHp || motion == kMotionCounterChaseHp; }

std::uint32_t next_random(State &t) {
    t.rng ^= t.rng << 13;
    t.rng ^= t.rng >> 17;
    t.rng ^= t.rng << 5;
    return t.rng;
}

// The read of a chase attack the dummy dodges at: Perfect's, or for Random
// one time in two a wrong one: after a Bravery attack's hit (reads 15 to
// 20), well before an HP attack's (0 to 9) or after it (31 to 35).
unsigned chase_press_read(State &t, const Settings &s, bool hp) {
    const unsigned perfect = hp ? kChasePerfectHp : kChasePerfectBravery;
    if (s.chase == Chase::Perfect || next_random(t) % 2u == 0u) return perfect;
    if (!hp) return 15u + next_random(t) % 6u;
    return next_random(t) % 2u == 0u ? next_random(t) % 10u : 31u + next_random(t) % 5u;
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
    const bool chase = chasing(player) || chasing(dummy);
    if (chase != t.chase) {
        std::printf("[training] chase %s (you %d, the dummy %d)\n", chase ? "on" : "over", player, dummy);
        t.chase = chase;
        t.press_reads = 0u;
        t.jump_reads = 0u;
        t.chase_pending = false;
    }
    if (chase) {
        const bool chase_hit = chase_attack(player) && player != t.chase_you;
        if (tracing() && (player != t.chase_you || dummy != t.chase_dummy))
            std::printf("[training] chase: you %d, the dummy %d\n", player, dummy);
        t.chase_you = player;
        t.chase_dummy = dummy;
        t.flying = false;
        if (chase_hit) {
            const bool hp = hp_chase_attack(player);
            t.press_reads = 0u;
            t.chase_pending = s.chase != Chase::None;
            if (t.chase_pending) {
                t.chase_wait = chase_press_read(t, s, hp);
                std::printf("[training] chase: your %s attack %d, the dummy dodges %u reads in\n", hp ? "HP" : "Bravery",
                            player, t.chase_wait);
            } else {
                std::printf("[training] chase: your %s attack %d, the dummy does not dodge\n", hp ? "HP" : "Bravery",
                            player);
            }
        }
        if (t.chase_pending) {
            if (t.chase_wait == 0u) {
                t.chase_pending = false;
                t.press_reads = kChasePressReads;
            } else {
                --t.chase_wait;
            }
        }
        if (t.press_reads != 0u) {
            --t.press_reads;
            return kCross;
        }
        return 0u;
    }
    t.chase_you = t.chase_dummy = -1;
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
    const bool flying = dummy == kMotionFlying || dummy == kMotionFlyingBehind;
    if (t.flying && dummy == kMotionRecovered) std::printf("[training] the dummy recovered in the air\n");
    if (flying && !t.flying && s.recovery != Recovery::Off) {
        t.recover_reads = 0u;
        t.recover_wait = 0u;
        if (s.recovery == Recovery::Random)
            t.recover_wait = next_random(t) % 3u == 0u ? kNoRecovery : next_random(t) % kRecoverSpread;
        if (t.recover_wait == kNoRecovery)
            std::printf("[training] knocked away: no recovery this time\n");
        else
            std::printf("[training] knocked away: Cross from %u reads in\n", t.recover_wait);
    }
    t.flying = flying;
    if (flying && s.recovery != Recovery::Off && t.recover_wait != kNoRecovery) {
        if (t.recover_wait != 0u) {
            --t.recover_wait;
        } else {
            const bool down = (t.recover_reads++ / kRecoverTapReads) % 2u == 0u;
            return down ? kCross : 0u;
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
// pause's list, FIELD +0x230, has its state at +0x10: 4 open, 0 shut, the
// others on the way between). In a Training fight Select is taken out of
// player 1's samples, so it no longer recentres the camera; R3 still does
// (d012_camera.cpp adds Select for it, before this read sees the samples).
// Start: Swapped puts each fighter in the other's place at each start of the
// fight, the first included: their positions (+0x80..+0x88) and facings
// (+0x90..+0x9C) exchanged; the game turns both to face each other (7.2).
// The camera follows its fighter there but stays off to one side (run s5),
// so Training then presses the game's recentre (Select) as R3 does.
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
// With the R2 a disc mod reads, which no other game's pad holds.
constexpr std::uint32_t kShownButtons =
    kTriangle | kCircle | kCross | kSquare | kL | kR | combo_moves::kDevkitR2;
// Held through a new start of the fight or a loaded state, and taken out
// until let go: the buttons shown and the move keys' own bits, but not R2,
// which makes no attack by itself: held on, the next one is still its.
constexpr std::uint32_t kHeldThroughButtons =
    (kShownButtons & ~combo_moves::kDevkitR2) | combo_moves::kOwnBits;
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

// The parts of Training's pause the port draws, while its list is open: the
// tabs under PAUSED (the picker's heading in their place), the column
// titles in the list's first place, the box on the chosen column, a line of
// button prompts in the help band, and the picker's scroll bar and its
// equipped attack's mark. Places are the PSP's pixels; a list place is a
// bar's (the first at the top).
// A column title over the rows (Gauges, Moves): over the names (0) or a
// value's column (1, 2), a button drawn before it or none.
struct Title {
    int column = 0;
    std::string text;
    std::uint32_t button = 0u;
};
struct Prompt {
    std::uint32_t button = 0u;  // 0: left and right
    std::string text;
};
struct PauseView {
    bool open = false;
    float alpha = 1.0f;  // fading in as the pause opens, out as it closes
    float scale = 1.0f;  // the Pause size
    int tab = 0;         // -1: the picker, with its heading
    std::string heading;
    std::uint32_t heading_button = 0u;
    std::vector<Title> titles;
    std::vector<Prompt> prompts;
    std::vector<PanelRow> rows;
    int cursor = 0, first = 0, places = 0;
    int column = -1;      // the box's column on Gauges and Moves (0, 1), or none
    int marked = -1;      // the row marked "now": the picker's attack in the slot, the form in use
    bool arrows = false;  // left and right by the chosen row's value
    bool no_arrows = false;  // but not on the chosen row (the Opponent tab's Assist), the room kept
    bool head = false;    // the first row is the Moves tab's form, drawn above the titles
    bool info = false;    // room for an attack's description under the rows
    std::shared_ptr<const Info> about;  // the chosen attack's, if any
};

// What the overlay draws, copied for the frame that draws it.
struct Shown {
    bool visible = false;
    PauseView pause;
    Inputs inputs = Inputs::You;
    bool damage = true;
    bool assist = false;  // you have an assist
    std::vector<InputLine> lines[2];
    bool has_hit = false, hit_hp = false;
    std::int32_t hit = 0;
    bool has_combo = false, combo_live = false, has_best = false;
    Combo combo, best;
    std::string notice;  // "State saved", for a moment
    float notice_alpha = 0.0f;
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

// The parts of the pause the port draws, while its list is not shut.
PauseView pause_view(const psprecomp::GuestMemory &m, const State &t) {
    PauseView v;
    const std::uint32_t field = m.load32(kBattleManager);
    if (!ram(field)) return v;
    const std::uint32_t list_state = m.load32(field + kPauseList + kListState);
    if (list_state == 0u || t.rows.empty()) return v;
    v.open = true;
    const float faded = std::min(1.0f, static_cast<float>(t.state_reads + 1u) / 5.0f);
    if (list_state == 3u && t.fresh_open) v.alpha = faded;
    if (list_state == 5u) v.alpha = 1.0f - faded;
    v.scale = pause_scale();
    v.tab = t.page == Page::Picker || t.page == Page::Assists || t.page == Page::Fighters ? -1 : tab_of(t.page);
    v.rows = t.rows;
    v.cursor = t.cursor;
    v.first = t.first;
    v.places = page_places(t.page);
    switch (t.page) {
    case Page::Pause:
        v.prompts = {{kCross, "Choose"}, {kCircle, "Close"}};
        if (t.rows[static_cast<std::size_t>(t.cursor)].closed[0]) v.prompts.erase(v.prompts.begin());
        break;
    case Page::Setup: {
        // Stage, Rules and Judgment change with left and right; the others
        // open a page or do what they say with Cross.
        const PanelRow &chosen = t.rows[static_cast<std::size_t>(t.cursor)];
        const bool value = chosen.id == kRowSetupStage || chosen.id == kRowSetupRules || chosen.id == kRowSetupJudgment;
        v.prompts = {{value ? 0u : kCross, value ? "Change" : "Choose"}, {kCircle, "Close"}};
        if (chosen.closed[0]) v.prompts.erase(v.prompts.begin());
        v.arrows = true;
        v.no_arrows = !value || chosen.closed[0];
        break;
    }
    case Page::Opponent:
    case Page::Display:
        v.prompts = {{0u, "Change"}, {kTriangle, "Restore defaults"}, {kCircle, "Close"}};
        v.arrows = true;
        break;
    case Page::Gauges:
        v.prompts = {{kCross, "Next value"}, {kSquare, "Value before"}, {kTriangle, "Restore defaults"}, {kCircle, "Close"}};
        v.titles = {{1, "You"}, {2, "Opponent"}};
        v.column = t.column & 1;
        break;
    case Page::Moves: {
        const PanelRow &chosen = t.rows[static_cast<std::size_t>(t.cursor)];
        std::string change = "Choose an attack";
        if (chosen.id == kRowForm && !chosen.name.empty()) {
            change = "Change " + chosen.name.front().text;
            for (std::size_t i = 7u; i < change.size(); ++i)
                if (change[i] >= 'A' && change[i] <= 'Z') change[i] = static_cast<char>(change[i] - 'A' + 'a');
        }
        v.prompts = {{chosen.id == kRowForm ? 0u : kCross, change},
                     {kSquare, t.move_side == 0 ? "Opponent's attacks" : "Your attacks"},
                     {kTriangle, "Default moveset"},
                     {kCircle, "Close"}};
        if (chosen.closed[t.column & 1]) v.prompts.erase(v.prompts.begin());  // a branch cell with nothing to choose
        v.titles = {{0, t.move_side == 0 ? "You" : "Opponent"}, {1, "Bravery", kCircle}, {2, "HP", kSquare}};
        v.column = t.column & 1;
        v.head = headed(t, t.page);
        v.about = chosen.info[t.column & 1];
        break;
    }
    case Page::Picker: {
        static constexpr const char *kSticks[] = {"", " ↑", " ↓"};
        v.heading = std::string(t.move_side == 0 ? "Your attacks > " : "Opponent's attacks > ") +
                    (t.pick_form.empty() ? "" : t.pick_form + " > ") + (t.pick_slot % 6 < 3 ? "Ground" : "Air") +
                    kSticks[t.pick_slot % 3];
        v.heading_button = t.pick_slot >= 6 ? kSquare : kCircle;
        if (t.pick_type >= 0) {
            v.heading += " > " + t.pick_from + " > " + (t.pick_type == ta::kHp ? "HP branch" : "Bravery branch");
            v.heading_button = t.pick_type == ta::kHp ? kSquare : kCircle;
        }
        v.prompts = {{kCross, "Equip"}, {kCircle, "Back"}};
        v.about = t.rows[static_cast<std::size_t>(t.cursor)].info[0];
        break;
    }
    case Page::Fighters:
        v.heading = t.setup_side == 0 ? "Your fighter" : "Opponent";
        v.prompts = {{kCross, "Choose"}, {0u, "Look"}, {kCircle, "Back"}};
        v.arrows = true;
        break;
    case Page::Assists:
        v.heading = t.setup_side == 0 ? "Your assist" : "Opponent's assist";
        v.prompts = {{kCross, "Choose"}, {0u, "Look"}, {kCircle, "Back"}};
        if (tas::character_of(assist_row_at(t)) == tas::kNone) v.prompts.erase(v.prompts.begin() + 1);
        v.arrows = true;
        v.about = t.rows[static_cast<std::size_t>(t.cursor)].info[0];
        break;
    }
    v.info = described(t.page);
    for (std::size_t i = 0; i < v.rows.size() && v.marked < 0; ++i)
        if (v.rows[i].now) v.marked = static_cast<int>(i);
    return v;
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
    if (live && pause_open) next.pause = pause_view(m, t);
    if (live && !pause_open && t.notice_reads != 0u) {
        next.notice = t.notice;
        next.notice_alpha = std::min(1.0f, static_cast<float>(t.notice_reads) / 20.0f);
    }
    next.visible = live && (s.inputs != Inputs::Off || s.damage == Damage::On || next.pause.open || !next.notice.empty());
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
// The pause's parts the port draws (step 12, panel_layout): the tabs' and
// titles' text sizes at the game's size; the prompts under the help line, in
// its band. The rows after Dissidia NT's menus: dark bars with a thin edge,
// the chosen one blue, a pointing hand at its left end.
constexpr float kTabsMiddle = 67.5f, kTabSize = 9.5f;
constexpr float kTitleSize = 8.5f;
constexpr float kPromptsMiddle = 259.0f, kPromptSize = 7.5f;
constexpr ImU32 kTitleColour = IM_COL32(236, 214, 150, 255);
constexpr ImU32 kTabColour = IM_COL32(52, 58, 196, 240), kTabEdge = IM_COL32(150, 165, 255, 255);
constexpr ImU32 kRowFill = IM_COL32(6, 9, 26, 205), kRowEdge = IM_COL32(100, 110, 165, 200);
constexpr ImU32 kChosenTop = IM_COL32(72, 134, 238, 250), kChosenBottom = IM_COL32(20, 48, 152, 250);
constexpr ImU32 kChosenEdge = IM_COL32(165, 205, 255, 255), kChosenShine = IM_COL32(190, 220, 255, 110);
constexpr ImU32 kDimText = IM_COL32(140, 146, 172, 255);
// An attack's effect in its description: the game's purple (129, 2, 129 on
// its light box: run cz1), made light for the pause's dark box.
constexpr ImU32 kAccentText = IM_COL32(232, 160, 255, 255);
constexpr ImU32 kRuleColour = IM_COL32(170, 160, 230, 230);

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
    if (button == combo_moves::kDevkitR2) {
        // No prompt picture has R2: where the player has it, by name.
        if (p.style == pki::PromptStyle::Psp) return {"R2"};
        if (p.style == pki::PromptStyle::Keyboard) {
            const pki::Binding b = pki::played_bindings(
                portablekit::settings::current().bindings)[static_cast<std::size_t>(pki::Action::R2)][0];
            return {b == pki::kNone ? std::string("R2") : pki::name(b)};
        }
        const pki::PadButton pad = p.extras[static_cast<std::size_t>(pki::PromptExtra::R2)];
        return {pad == pki::PadButton::None ? std::string("R2") : prompt_button_name(p, pad)};
    }
    const pki::PromptKey prompt = button == kL          ? pki::PromptKey::L
                                  : button == kR        ? pki::PromptKey::R
                                  : button == kTriangle ? pki::PromptKey::Triangle
                                  : button == kCircle   ? pki::PromptKey::Circle
                                  : button == kCross    ? pki::PromptKey::Cross
                                                        : pki::PromptKey::Square;
    const pki::PadButton on = p.pad[static_cast<std::size_t>(prompt)];
    pki::FaceButton where{};
    const bool face = pki::face_of(on, where);
    const bool pad_style = p.style != pki::PromptStyle::Psp && p.style != pki::PromptStyle::Keyboard;
    if (button == kL || button == kR) {
        if (p.style == pki::PromptStyle::Keyboard) return {key(prompt)};
        if (!pad_style) return {button == kL ? "L" : "R"};
        if (!face) return {prompt_button_name(p, on)};
    } else if (pad_style && !face) {
        // Moved off the face buttons (Controls > Gamepad buttons): its name.
        return {prompt_button_name(p, on)};
    }
    if (!face) where = button == kTriangle ? p.triangle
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
    case pki::PromptStyle::Keyboard: return {key(prompt)};
    case pki::PromptStyle::PlayStation:
        // The shape of the button it is on.
        return {"", where == pki::FaceButton::South  ? Shape::Cross
                    : where == pki::FaceButton::East ? Shape::Circle
                    : where == pki::FaceButton::West ? Shape::Square
                                                     : Shape::Triangle};
    default:
        return {"", button == kTriangle ? Shape::Triangle
                    : button == kCircle ? Shape::Circle
                    : button == kCross  ? Shape::Cross
                                        : Shape::Square};
    }
}

constexpr std::uint32_t kButtonOrder[] = {combo_moves::kDevkitR2, kL, kR, kSquare, kTriangle, kCross, kCircle};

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

// A notice over the fight, at the top in the middle ("State saved"), fading
// out over its last reads.
constexpr float kNoticeTop = 44.0f, kNoticeSize = 12.0f;

void draw_notice(const Canvas &c, const std::string &text, float alpha) {
    const int from = c.draw->VtxBuffer.Size;
    const float size = kNoticeSize * c.sy, w = text_width(c, size, text);
    const float x = c.x(240.0f) - w * 0.5f, top = c.y(kNoticeTop), pad = 5.0f * c.sx;
    c.draw->AddRectFilled(ImVec2(x - pad, top - 1.5f * c.sy), ImVec2(x + w + pad, top + size + 1.5f * c.sy),
                          IM_COL32(10, 12, 24, 170), size * 0.25f);
    edged_text(c, x, top, size, kWhite, text);
    for (int i = from; i < c.draw->VtxBuffer.Size; ++i) {
        ImU32 &col = c.draw->VtxBuffer[i].col;
        const std::uint32_t a = (col >> IM_COL32_A_SHIFT) & 0xFFu;
        col = (col & ~IM_COL32_A_MASK) |
              (static_cast<ImU32>(std::lround(static_cast<float>(a) * std::clamp(alpha, 0.0f, 1.0f))) << IM_COL32_A_SHIFT);
    }
}

// Left and right, as a prompt: two arrows in a button's box.
float sides_width(float h) { return h * 1.5f; }

void draw_sides(const Canvas &c, float x, float top, float h) {
    const float w = sides_width(h);
    c.draw->AddRectFilled(ImVec2(x, top), ImVec2(x + w, top + h), IM_COL32(70, 72, 90, 235), h * 0.22f);
    c.draw->AddRect(ImVec2(x, top), ImVec2(x + w, top + h), IM_COL32(220, 222, 235, 255), h * 0.22f, 0,
                    std::max(1.0f, 0.3f * c.sy));
    const float mid = top + h * 0.5f, r = h * 0.24f;
    const float l = x + w * 0.3f, rr = x + w * 0.7f;
    c.draw->AddTriangleFilled(ImVec2(l - r, mid), ImVec2(l + r * 0.7f, mid - r), ImVec2(l + r * 0.7f, mid + r), kWhite);
    c.draw->AddTriangleFilled(ImVec2(rr + r, mid), ImVec2(rr - r * 0.7f, mid + r), ImVec2(rr - r * 0.7f, mid - r), kWhite);
}

// Text with a button before it, centred on x.
void button_text(const Canvas &c, float x, float middle, float size, ImU32 colour, std::uint32_t button,
                 const std::string &text) {
    const float h = size * 1.05f, gap = 2.0f * c.sx;
    const Face f = button != 0u ? face_of(button) : Face{};
    const float bw = button != 0u ? button_width(c, h, f) + gap : 0.0f;
    const float w = bw + text_width(c, size, text);
    float left = x - w * 0.5f;
    if (button != 0u) draw_button(c, left, middle - h * 0.5f, h, f);
    edged_text(c, left + bw, middle - size * 0.5f, size, colour, text);
}

// The tabs, L and R either side; or the picker's heading in their place.
void draw_tabs(const Canvas &c, const PauseView &v) {
    const float size = kTabSize * c.sy, middle = c.y(kTabsMiddle);
    const float pad = 4.0f * c.sx, gap = 8.0f * c.sx;
    if (v.tab < 0) {
        const float h = size * 1.05f;
        const float bw = v.heading_button != 0u ? 2.0f * c.sx + button_width(c, h, face_of(v.heading_button)) : 0.0f;
        const float w = text_width(c, size, v.heading) + bw;
        c.draw->AddRectFilled(ImVec2(c.x(240.0f) - w * 0.5f - pad, middle - size * 0.6f),
                              ImVec2(c.x(240.0f) + w * 0.5f + pad, middle + size * 0.6f), kBand, size * 0.25f);
        const float left = c.x(240.0f) - w * 0.5f;
        edged_text(c, left, middle - size * 0.5f, size, kWhite, v.heading);
        if (v.heading_button != 0u)
            draw_button(c, left + w - button_width(c, h, face_of(v.heading_button)), middle - h * 0.5f, h,
                        face_of(v.heading_button));
        return;
    }
    float total = 0.0f;
    float widths[kTabCount];
    for (int i = 0; i < kTabCount; ++i) {
        widths[i] = text_width(c, size, kTabNames[i]);
        total += widths[i] + (i > 0 ? gap : 0.0f);
    }
    const float h = size * 1.05f;
    const Face l = face_of(kL), r = face_of(kR);
    const float lw = button_width(c, h, l), rw = button_width(c, h, r);
    float x = c.x(240.0f) - total * 0.5f;
    c.draw->AddRectFilled(ImVec2(x - lw - 2.0f * gap, middle - size * 0.75f),
                          ImVec2(x + total + rw + 2.0f * gap, middle + size * 0.75f), kBand, size * 0.3f);
    draw_button(c, x - gap - lw, middle - h * 0.5f, h, l);
    draw_button(c, x + total + gap, middle - h * 0.5f, h, r);
    for (int i = 0; i < kTabCount; ++i) {
        if (i == v.tab) {
            const ImVec2 a(x - pad, middle - size * 0.62f), b(x + widths[i] + pad, middle + size * 0.62f);
            c.draw->AddRectFilled(a, b, kTabColour, size * 0.3f);
            c.draw->AddRect(a, b, kTabEdge, size * 0.3f, 0, std::max(1.0f, 0.35f * c.sy));
        }
        edged_text(c, x, middle - size * 0.5f, size, i == v.tab ? kWhite : kGrey, kTabNames[i]);
        x += widths[i] + gap;
    }
}

// A row's runs: their width, and drawn from x with their middle at `middle`
// (a smaller run on the same baseline).
float runs_width(const Canvas &c, float size, const Runs &runs) {
    float w = 0.0f;
    for (const Run &r : runs) w += text_width(c, size * r.size, r.text);
    return w;
}

void draw_runs(const Canvas &c, float x, float middle, float size, const Runs &runs, ImU32 colour) {
    for (const Run &r : runs) {
        const float rs = size * r.size;
        const float top = middle - size * 0.5f + (size - rs) * 0.78f;
        c.draw->AddText(c.font, rs, ImVec2(x, top), r.dim ? kDimText : r.accent ? kAccentText : r.yellow ? kYellow : colour,
                      r.text.c_str());
        x += text_width(c, rs, r.text);
    }
}

// Runs cut back to `room` wide, "..." at their end.
Runs fit_runs(const Canvas &c, float size, Runs runs, float room) {
    if (runs_width(c, size, runs) <= room) return runs;
    const float dots = text_width(c, size, "...");
    while (!runs.empty()) {
        std::string &text = runs.back().text;
        if (text.empty()) {
            runs.pop_back();
            continue;
        }
        std::size_t n = text.size() - 1u;
        while (n > 0u && (static_cast<unsigned char>(text[n]) & 0xC0u) == 0x80u) --n;
        text.resize(n);
        if (runs_width(c, size, runs) + dots <= room) break;
    }
    while (!runs.empty() && !runs.back().text.empty() && runs.back().text.back() == ' ') runs.back().text.pop_back();
    runs.push_back(Run{"...", runs.empty() ? 1.0f : runs.back().size, runs.empty() ? false : runs.back().dim});
    return runs;
}

// Where a page's columns go across its rows, in the window's pixels: the
// names' left edge, each value column's centre and width, and the text size
// (made smaller, to 0.8, when the page is too wide; past that its values are
// cut back).
struct Columns {
    float names = 0.0f, names_width = 0.0f;
    float centre[2] = {0.0f, 0.0f}, width[2] = {0.0f, 0.0f};
    float size = 0.0f;
    int values = 0;
};

Columns columns_of(const Canvas &c, const PauseView &v, const PanelLayout &l) {
    Columns k;
    const float left = c.x(240.0f - l.width * 0.5f), right = c.x(240.0f + l.width * 0.5f);
    const float pad = 12.0f * l.s * c.sx, gap = 10.0f * l.s * c.sx;
    k.size = l.text * c.sy;
    k.names = left + pad;
    for (const PanelRow &r : v.rows) {
        if (r.value_count == 0) continue;
        k.names_width = std::max(k.names_width, runs_width(c, k.size, r.name));
        if (r.across) continue;
        k.values = std::max(k.values, r.value_count);
        for (int i = 0; i < r.value_count && i < 2; ++i)
            k.width[i] = std::max(k.width[i], runs_width(c, k.size, r.values[i]));
    }
    if (k.values == 0) return k;
    // Settings: the value's right edge, room left for its arrows.
    const float arrows = v.arrows ? 6.0f * l.s * c.sx : 0.0f;
    const float inner = right - pad - arrows - k.names;
    float need = k.names_width + gap + k.width[0] + (k.values > 1 ? gap + k.width[1] : 0.0f);
    if (need > inner) {
        const float f = std::max(0.8f, inner / need);
        k.size *= f;
        k.names_width *= f;
        k.width[0] *= f;
        k.width[1] *= f;
        need *= f;
        if (need > inner) {
            const float room = (inner - k.names_width - gap * static_cast<float>(k.values)) / static_cast<float>(k.values);
            for (int i = 0; i < k.values; ++i) k.width[i] = std::min(k.width[i], room);
        }
    }
    const float end = right - pad - arrows;
    if (k.values == 1) {
        k.centre[0] = end - k.width[0] * 0.5f;
    } else {
        k.centre[1] = end - k.width[1] * 0.5f;
        k.centre[0] = end - k.width[1] - gap - k.width[0] * 0.5f;
    }
    return k;
}

// The rule under PAUSED: bright in the middle, fading to either end.
void draw_rule(const Canvas &c, const PanelLayout &l) {
    const float y = c.y(l.rule), h = std::max(1.0f, 0.5f * l.s * c.sy);
    const float mid = c.x(240.0f), half = 95.0f * l.s * c.sx;
    const ImU32 clear = kRuleColour & ~IM_COL32_A_MASK;
    c.draw->AddRectFilledMultiColor(ImVec2(mid - half, y), ImVec2(mid, y + h), clear, kRuleColour, kRuleColour, clear);
    c.draw->AddRectFilledMultiColor(ImVec2(mid, y), ImVec2(mid + half, y + h), kRuleColour, clear, clear, kRuleColour);
}

// The column titles over the rows: gold, over a thin rule.
void draw_titles(const Canvas &c, const PauseView &v, const PanelLayout &l, const Columns &k) {
    const float middle = c.y(l.titles + 6.0f * l.s), size = kTitleSize * l.s * c.sy;
    for (const Title &t : v.titles) {
        const float x = t.column == 0 ? k.names + k.names_width * 0.5f : k.centre[(t.column - 1) & 1];
        button_text(c, x, middle, size, kTitleColour, t.button, t.text);
        const float w = text_width(c, size, t.text) + (t.button != 0u ? size * 1.3f : 0.0f);
        const float y = middle + size * 0.62f;
        c.draw->AddLine(ImVec2(x - w * 0.5f - 2.0f * c.sx * l.s, y), ImVec2(x + w * 0.5f + 2.0f * c.sx * l.s, y),
                        IM_COL32(236, 214, 150, 190), std::max(1.0f, 0.4f * l.s * c.sy));
    }
}

// Left and right either side of a setting's value on the chosen row.
void draw_arrows(const Canvas &c, float left, float right, float middle, float a) {
    c.draw->AddTriangleFilled(ImVec2(left - a * 2.3f, middle), ImVec2(left - a * 1.0f, middle - a),
                              ImVec2(left - a * 1.0f, middle + a), kWhite);
    c.draw->AddTriangleFilled(ImVec2(right + a * 2.3f, middle), ImVec2(right + a * 1.0f, middle + a),
                              ImVec2(right + a * 1.0f, middle - a), kWhite);
}

// The rows a view shows: from `start` to `last`, the form's row (0) above them
// when it has one.
struct RowSpan {
    int start = 0, last = 0;
};

RowSpan shown_rows(const PauseView &v) {
    const int count = static_cast<int>(v.rows.size());
    const int start = std::max(v.first, v.head ? 1 : 0);
    return {start, std::min(count, start + v.places - (v.head ? 1 : 0))};
}

// A shown row's top, in the PSP's pixels.
float row_top(const PauseView &v, const PanelLayout &l, const RowSpan &span, int i) {
    return v.head && i == 0 ? l.head : l.rows + static_cast<float>(i - span.start) * l.pitch;
}

// The rows shown (the game draws the hand: the pin, above), the "now" mark
// and the picker's scroll bar.
void draw_rows(const Canvas &c, const PauseView &v, const PanelLayout &l, const Columns &k) {
    const float left = c.x(240.0f - l.width * 0.5f), right = c.x(240.0f + l.width * 0.5f);
    const float edge = std::max(1.0f, 0.35f * l.s * c.sy);
    const int count = static_cast<int>(v.rows.size());
    const RowSpan span = shown_rows(v);
    const int last = span.last;
    for (int i = v.head ? 0 : span.start; i < last; i = i == 0 && v.head ? span.start : i + 1) {
        const PanelRow &r = v.rows[static_cast<std::size_t>(i)];
        const bool chosen = i == v.cursor;
        const float top = c.y(row_top(v, l, span, i));
        const float bottom = top + l.row_height * c.sy, middle = (top + bottom) * 0.5f;
        const ImVec2 a(left, top), b(right, bottom);
        float named = -1.0f;  // where a row with values has its name end, for the "now" mark
        if (chosen) {
            c.draw->AddRectFilledMultiColor(a, b, kChosenTop, kChosenTop, kChosenBottom, kChosenBottom);
            c.draw->AddLine(ImVec2(left + edge, top + edge * 1.5f), ImVec2(right - edge, top + edge * 1.5f), kChosenShine,
                            edge);
            c.draw->AddRect(a, b, kChosenEdge, 0.0f, 0, edge);
        } else {
            c.draw->AddRectFilled(a, b, kRowFill);
            c.draw->AddRect(a, b, kRowEdge, 0.0f, 0, edge);
        }
        if (r.across && k.values > 0) {
            // The form: its name across the value columns, left and right by it.
            const float from = k.centre[0] - k.width[0] * 0.5f, to = k.centre[k.values - 1] + k.width[k.values - 1] * 0.5f;
            draw_runs(c, k.names, middle, k.size, r.name, kWhite);
            const Runs value = fit_runs(c, k.size, r.values[0], to - from);
            const float width = runs_width(c, k.size, value), x = (from + to - width) * 0.5f;
            draw_runs(c, x, middle, k.size, value, kWhite);
            if (chosen) draw_arrows(c, x, x + width, middle, 2.0f * l.s * c.sy);
        } else if (r.value_count == 0 || k.values == 0) {
            const float w = runs_width(c, k.size, r.name);
            draw_runs(c, (left + right - w) * 0.5f, middle, k.size, r.name, kWhite);
        } else {
            const Runs name = fit_runs(c, k.size, r.name, k.centre[0] - k.width[0] * 0.5f - k.names);
            draw_runs(c, k.names, middle, k.size, name, kWhite);
            named = k.names + runs_width(c, k.size, name);
            for (int col = 0; col < r.value_count && col < 2; ++col) {
                const Runs value = fit_runs(c, k.size, r.values[col], k.width[col]);
                const float w = runs_width(c, k.size, value);
                const float x = k.values == 1 ? k.centre[0] + k.width[0] * 0.5f - w : k.centre[col] - w * 0.5f;
                if (chosen && v.column == col) {
                    const float pad = 4.0f * l.s * c.sx, in = 1.5f * l.s * c.sy;
                    const ImVec2 ba(k.centre[col] - k.width[col] * 0.5f - pad, top + in);
                    const ImVec2 bb(k.centre[col] + k.width[col] * 0.5f + pad, bottom - in);
                    c.draw->AddRectFilled(ba, bb, IM_COL32(255, 255, 255, 50), 2.0f * l.s * c.sy);
                    c.draw->AddRect(ba, bb, IM_COL32(255, 255, 255, 210), 2.0f * l.s * c.sy, 0, edge);
                }
                draw_runs(c, x, middle, k.size, value, kWhite);
                if (chosen && v.arrows && !v.no_arrows) draw_arrows(c, x, x + w, middle, 2.0f * l.s * c.sy);
            }
        }
        if (i == v.marked) {
            const float size = 6.5f * l.s * c.sy;
            const std::string now = "now";
            const float w = text_width(c, size, now) + 4.0f * l.s * c.sx;
            // At the right, or after the name where the row has values (the
            // assist page: the look and its arrows are at the right).
            const float at = named >= 0.0f ? named + 5.0f * l.s * c.sx + w : right - 6.0f * l.s * c.sx;
            c.draw->AddRectFilled(ImVec2(at - w, middle - size * 0.62f), ImVec2(at, middle + size * 0.62f),
                                  IM_COL32(236, 190, 80, 235), size * 0.4f);
            c.draw->AddText(c.font, size, ImVec2(at - w + 2.0f * l.s * c.sx, middle - size * 0.5f),
                            IM_COL32(70, 45, 10, 255), now.c_str());
        }
    }
    // The scroll bar, and arrows where there are more rows (beside the rows
    // under the form's row, when there is one).
    const int fixed = v.head ? 1 : 0, listed = count - fixed, places = v.places - fixed;
    if (listed <= places) return;
    const float x = right + 6.0f * l.s * c.sx, top = c.y(l.rows);
    const float bottom = c.y(l.rows + static_cast<float>(places - 1) * l.pitch + l.row_height);
    const float half = 1.5f * l.s * c.sx;
    c.draw->AddRectFilled(ImVec2(x - half, top), ImVec2(x + half, bottom), IM_COL32(10, 10, 30, 170), half);
    const float t0 = top + (bottom - top) * static_cast<float>(span.start - fixed) / static_cast<float>(listed);
    const float t1 = top + (bottom - top) * static_cast<float>(last - fixed) / static_cast<float>(listed);
    c.draw->AddRectFilled(ImVec2(x - half, t0), ImVec2(x + half, t1), IM_COL32(120, 150, 255, 255), half);
    const float a = 3.0f * l.s * c.sx, up = 5.0f * l.s * c.sy, gap = 1.5f * l.s * c.sy;
    if (span.start > fixed)
        c.draw->AddTriangleFilled(ImVec2(x, top - up - gap), ImVec2(x + a, top - gap), ImVec2(x - a, top - gap), kWhite);
    if (last < count)
        c.draw->AddTriangleFilled(ImVec2(x, bottom + up + gap), ImVec2(x - a, bottom + gap), ImVec2(x + a, bottom + gap),
                                  kWhite);
}

// The chosen attack's description (step 13), in a box under the rows shown:
// its lines from the left, an effect in the game's colour for one. The box
// stays while the chosen row has none (Empty, the form's row).
void draw_info(const Canvas &c, const PauseView &v, const PanelLayout &l) {
    const RowSpan span = shown_rows(v);
    const float left = c.x(240.0f - l.width * 0.5f), right = c.x(240.0f + l.width * 0.5f);
    const float edge = std::max(1.0f, 0.35f * l.s * c.sy);
    const int end = std::max(span.start, span.last - 1);
    const float under = row_top(v, l, span, end) + (span.last > span.start ? l.row_height : 0.0f);
    const float top = c.y(under + kInfoGap * l.s), bottom = top + l.info_height * c.sy;
    c.draw->AddRectFilled(ImVec2(left, top), ImVec2(right, bottom), kRowFill, 3.0f * l.s * c.sy);
    c.draw->AddRect(ImVec2(left, top), ImVec2(right, bottom), kRowEdge, 3.0f * l.s * c.sy, 0, edge);
    if (!v.about) return;
    const float size = kInfoText * l.s * c.sy, x = left + 10.0f * l.s * c.sx, room = right - 8.0f * l.s * c.sx - x;
    float middle = top + (kInfoPad + kInfoPitch * 0.5f) * l.s * c.sy;
    for (std::size_t i = 0; i < v.about->lines.size() && i < static_cast<std::size_t>(kInfoLines); ++i) {
        // A line too long is made smaller, to 0.8 (an assist's attack and
        // its branch: Prishe's), and past that cut back.
        const float wide = runs_width(c, size, v.about->lines[i]);
        const float fit = wide > room ? std::max(0.8f * size, size * room / wide) : size;
        draw_runs(c, x, middle, fit, fit_runs(c, fit, v.about->lines[i], room), kWhite);
        middle += kInfoPitch * l.s * c.sy;
    }
}

// The button prompts, one line in the help band.
void draw_prompts(const Canvas &c, const std::vector<Prompt> &prompts) {
    const float size = kPromptSize * c.sy, h = size * 1.05f;
    const float gap = 2.0f * c.sx, apart = 10.0f * c.sx;
    float total = 0.0f;
    for (const Prompt &p : prompts) {
        const float bw = p.button != 0u ? button_width(c, h, face_of(p.button)) : sides_width(h);
        total += bw + gap + text_width(c, size, p.text) + (total > 0.0f ? apart : 0.0f);
    }
    float x = c.x(240.0f) - total * 0.5f;
    const float middle = c.y(kPromptsMiddle);
    for (const Prompt &p : prompts) {
        if (p.button != 0u) {
            const Face f = face_of(p.button);
            draw_button(c, x, middle - h * 0.5f, h, f);
            x += button_width(c, h, f) + gap;
        } else {
            draw_sides(c, x, middle - h * 0.5f, h);
            x += sides_width(h) + gap;
        }
        edged_text(c, x, middle - size * 0.5f, size, kWhite, p.text);
        x += text_width(c, size, p.text) + apart;
    }
}

// The canvas a part of the pause is drawn on at the Pause size `s`: what is
// drawn at (x, y) in the game's pixels at its own size goes to (x, place)
// when y is `from`, sizes at `s`. The help band's prompts are drawn about
// the screen's foot (from = place = kBandAnchorY), as the game's band is.
Canvas pause_canvas(const Canvas &c, float s, float from, float place) {
    Canvas z = c;
    z.sx = c.sx * s;
    z.sy = c.sy * s;
    z.picture.left = c.x(kZoomAnchorX) - kZoomAnchorX * z.sx;
    z.picture.top = c.y(place) - from * z.sy;
    return z;
}

// The game's hand, as the renderer left it out of the frame (hand_in_frame):
// its texture's part at the place the pin gave it. The pin's box also takes
// bits of the game's list frame, 3 pixels a side (run ph2), drawn under the
// rows before and now not at all: only a part at least kHandLeast across is
// the hand (22).
constexpr float kHandLeast = 8.0f;

void draw_hand(const Canvas &c) {
    portablekit::ui::Layer &layer = portablekit::ui::Layer::get();
    if (hand_in_frame() || !layer.attached()) return;
    for (const portablekit::gpu::VulkanRenderer::PinnedPart &part : layer.renderer().pinned_parts())
        if (std::fabs(part.right - part.left) >= kHandLeast)
            c.draw->AddImage(ImTextureRef(static_cast<ImTextureID>(part.texture)), {c.x(part.left), c.y(part.top)},
                             {c.x(part.right), c.y(part.bottom)}, {part.u0, part.v0}, {part.u1, part.v1}, part.color);
}

void draw_pause(const Canvas &whole, const PauseView &v) {
    ImDrawList *draw = whole.draw;
    const int from = draw->VtxBuffer.Size;
    const PanelLayout l = panel_layout(v.scale, !v.titles.empty(), v.head, v.info);
    draw_rule(whole, l);
    draw_tabs(pause_canvas(whole, v.scale, kTabsMiddle, l.tabs), v);
    const Columns k = columns_of(whole, v, l);
    if (!v.titles.empty()) draw_titles(whole, v, l, k);
    draw_rows(whole, v, l, k);
    draw_hand(whole);
    if (v.info) draw_info(whole, v, l);
    draw_prompts(pause_canvas(whole, v.scale, kBandAnchorY, kBandAnchorY), v.prompts);
    // Faded as the pause opens and closes.
    if (v.alpha < 0.999f)
        for (int i = from; i < draw->VtxBuffer.Size; ++i) {
            ImU32 &col = draw->VtxBuffer[i].col;
            const std::uint32_t a = (col >> IM_COL32_A_SHIFT) & 0xFFu;
            col = (col & ~IM_COL32_A_MASK) |
                  (static_cast<ImU32>(std::lround(static_cast<float>(a) * std::max(0.0f, v.alpha))) << IM_COL32_A_SHIFT);
        }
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
    if (s.pause.open) draw_pause(c, s.pause);
    float right_top = kInputsTop;
    if (s.damage) right_top = std::max(right_top, draw_damage(c, s) + 4.0f);
    if (s.inputs == Inputs::You || s.inputs == Inputs::Both) draw_inputs(c, s.lines[0], false, kInputsTop);
    if (s.inputs == Inputs::Opponent || s.inputs == Inputs::Both) draw_inputs(c, s.lines[1], true, right_top);
    if (!s.notice.empty()) draw_notice(c, s.notice, s.notice_alpha);
}
#endif

// The pause's own buttons, while Training's pause is not shut (its list's
// state not 0), the D-pad's and the stick's directions alike: all but Cross,
// Circle and Start are taken out of the samples, so the game's list (one row,
// run_list_finish) never moves; those pressed while it is open, and up or
// down again while held, are kept for panel_input. None is taken while Cross
// or Circle is held, or Menu confirm or Menu back (d012_combo_moves.hpp).
// Up or down held moves the cursor again after kRepeatWait reads, then each
// kRepeatEvery.
constexpr unsigned kRepeatWait = 12u, kRepeatEvery = 4u;

void pause_buttons(psprecomp::GuestMemory &m, State &t, std::uint32_t buffer, std::uint32_t count,
                   std::uint32_t buttons, std::uint32_t list_state) {
    constexpr std::uint32_t kTaken = kL | kR | kSquare | kTriangle | kDpadUp | kDpadDown | kDpadLeft | kDpadRight;
    std::uint32_t held = 0u;
    for (std::uint32_t i = 0; i < count; ++i) {
        const std::uint32_t at = buffer + i * kSample;
        const std::uint32_t b = m.load32(at + 4u);
        const std::uint8_t lx = m.load8(at + 8u), ly = m.load8(at + 9u);
        held |= b & kTaken;
        if (lx < 0x40u) held |= kDpadLeft;
        if (lx > 0xC0u) held |= kDpadRight;
        if (ly < 0x40u) held |= kDpadUp;
        if (ly > 0xC0u) held |= kDpadDown;
        if (list_state != 0u) {
            m.store32(at + 4u, b & ~kTaken);
            m.store8(at + 8u, 0x80u);
            m.store8(at + 9u, 0x80u);
        }
    }
    const std::uint32_t pressed = held & ~t.pad_held;
    t.pad_held = held;
    const std::uint32_t vertical = held & (kDpadUp | kDpadDown);
    t.hold_reads = vertical == kDpadUp || vertical == kDpadDown ? t.hold_reads + 1u : 0u;
    if (list_state != kListOpen || (buttons & (kCross | kCircle | combo_moves::kMenuBits)) != 0u) return;
    t.panel_pressed |= pressed & (kL | kR | kSquare | kTriangle | kDpadLeft | kDpadRight);
    const bool again = t.hold_reads > kRepeatWait && (t.hold_reads - kRepeatWait) % kRepeatEvery == 0u;
    if (t.hold_reads != 0u && ((pressed & vertical) != 0u || again)) t.panel_steps += vertical == kDpadUp ? -1 : 1;
}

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
    std::uint32_t any = 0u;
    for (std::uint32_t i = 0; ram(buffer) && i < count; ++i) any |= m.load32(buffer + i * kSample + 4u);
    t.unheld_reads = (any & (kCross | kCircle | kStart | combo_moves::kMenuBits)) == 0u ? t.unheld_reads + 1u : 0u;
    if (t.unheld_reads >= 2u) t.pause_held = false;
    const std::uint32_t list_state = active() && ram(field) ? m.load32(field + kPauseList + kListState) : 0u;
    if (list_state != t.list_state) {
        if (list_state == 3u) t.fresh_open = t.list_state == 0u;
        t.list_state = list_state;
        t.state_reads = 0u;
    } else {
        ++t.state_reads;
    }
    if (active() && ram(buffer) && ram(field)) {
        pause_buttons(m, t, buffer, count, buttons, list_state);
    } else {
        t.pad_held = 0u;
        t.hold_reads = 0u;
    }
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
    for (const AssistWant &w : t.want)
        if (t.leave == Leave::Reload && write_assist(m, w))
            std::printf("[training] Apply and Reload: side %d's assist written again at read %llu (%u after)\n", w.side,
                        static_cast<unsigned long long>(t.reads), t.next_reads);
    if (t.leave == Leave::None) {
        t.want[0].side = t.want[1].side = -1;
        t.want_look = -1;
    }
    if (enabled()) {
        const bool live = active() && ram(one) && ram(two) && t.start != nullptr && phase == 0 && t.leave == Leave::None;
        const bool shut = live && pause_shut(m, field);
        if (shut && t.state_pending) {
            t.state_pending = false;
            t.want_state_save = true;
        }
        if (shut && t.notice_reads != 0u) --t.notice_reads;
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
bool keep_music(const psprecomp::GuestMemory &m, const Music &then) {
    if (!keep_music_on()) return false;
    const Music now = music_of(m);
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
void music_after_load(psprecomp::GuestMemory &m, const Music &then) {
    m.store8(then.player + kPlayerReading, 0u);
    m.store32(then.player + kPlayerNextOffset, 0xFFFFFFFFu);
    std::printf("[training] the music plays on through the load (ATRAC id %d)\n", then.id);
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

namespace {

constexpr unsigned kNoticeReads = 90u;  // 1.5 s

// Save state: the fight as it is (once no read of the music is on, as for the
// fight's start). Load state: Retry's load with the saved state, without what
// is the fight's start alone: the gauges keep the saved state's (not set as
// on a start) and the sides stay where they were.
void save_or_load_state(psprecomp::Runtime &rt, State &t) {
    psprecomp::GuestMemory &m = rt.memory();
    const auto began = Clock::now();
    const bool load = t.want_state_load && t.state_shot;
    if (t.want_state_save) {
        const Music music = music_of(m);
        if (music.reading && t.state_waits < kStartWaits) {
            ++t.state_waits;
            return;
        }
        t.state_waits = 0u;
        t.state_music = music;
        t.state_shot = portablekit::snapshot::save(rt);
        t.notice = "State saved";
        t.notice_reads = kNoticeReads;
    } else if (load) {
        const bool kept = keep_music(m, t.state_music);
        portablekit::snapshot::restore(rt, *t.state_shot);
        if (kept) music_after_load(m, t.state_music);
        const std::uint32_t field = m.load32(kBattleManager);
        const std::uint32_t one = ram(field) ? m.load32(field + 0x38u) : 0u;
        const std::uint32_t two = ram(field) ? m.load32(field + 0x3Cu) : 0u;
        write_chosen(m, t, one, two);
        t.quiet_reads = 0u;
        t.assist_held[0] = t.assist_held[1] = -1.0f;
        t.max_written[0] = t.max_written[1] = true;
        t.held_through[0] = t.held_through[1] = kHeldThroughButtons;
        t.notice_reads = 0u;
        display_reset();
    }
    const bool saved = t.want_state_save;
    t.want_state_save = t.want_state_load = false;
    if (!saved && !load) return;
    std::printf("[training] the saved state %s at read %llu in %.2f ms\n", saved ? "saved" : "loaded",
                static_cast<unsigned long long>(t.reads),
                std::chrono::duration<double, std::milli>(Clock::now() - began).count());
    std::fflush(stdout);
}

} // namespace

// The battle set-up screen (menu overlay; +0x710 each row's index, +0x716
// each row's count, +0x721 + k * 0x40 each row's list of u8 entries: k 0 the
// stage, 4 the Judgment, 5 the rules; +0x8A4 + (entry - 1) * 0x154 the rules
// records; runs bs3 and bs4, 13 December): its lists kept for Battle Setup.
void note_setup(Guest *g, std::uint32_t setup) {
    if (!enabled()) return;
    constexpr std::uint32_t kCounts = 0x716u, kLists = 0x721u, kListStride = 0x40u, kRecords = 0x8A4u;
    constexpr std::uint32_t kMostRecords = 32u;
    SetupLists l;
    l.known = true;
    const auto list = [&](std::uint32_t row) {
        std::vector<std::uint8_t> out;
        const std::uint32_t count = std::min<std::uint32_t>(g_ld8(g, setup + kCounts + row), kListStride);
        for (std::uint32_t i = 0; i < count; ++i) out.push_back(g_ld8(g, setup + kLists + row * kListStride + i));
        return out;
    };
    l.stages = list(0u);
    l.judgments = list(4u);
    l.rules = list(5u);
    l.stages.erase(std::remove_if(l.stages.begin(), l.stages.end(), [](std::uint8_t e) { return e >= tsu::kStages; }),
                   l.stages.end());
    l.judgments.erase(std::remove_if(l.judgments.begin(), l.judgments.end(), [](std::uint8_t e) { return e > tsu::kRandomJudgment; }),
                      l.judgments.end());
    std::uint32_t records = 0u;
    for (const std::uint8_t e : l.rules) records = std::max<std::uint32_t>(records, e);
    records = std::min(records, kMostRecords);
    l.rules.erase(std::remove_if(l.rules.begin(), l.rules.end(), [&](std::uint8_t e) { return e > records; }), l.rules.end());
    for (std::uint32_t r = 0; r < records; ++r) {
        std::array<std::uint8_t, tsu::kRulesRecord> record{};
        for (std::size_t i = 0; i < record.size(); ++i)
            record[i] = g_ld8(g, setup + kRecords + r * static_cast<std::uint32_t>(tsu::kRulesRecord) + static_cast<std::uint32_t>(i));
        l.records.push_back(record);
    }
    State &t = state();
    const bool same = t.lists.known && t.lists.stages == l.stages && t.lists.judgments == l.judgments &&
                      t.lists.rules == l.rules && t.lists.records == l.records;
    t.lists = std::move(l);
    if (same) return;
    std::string rules;
    for (const std::uint8_t e : t.lists.rules) rules += (rules.empty() ? "" : ", ") + rules_label(t, e);
    std::printf("[training] Battle Setup: the set-up screen has %zu stages, %zu Judgments, rules %s\n", t.lists.stages.size(),
                t.lists.judgments.size(), rules.c_str());
    std::fflush(stdout);
}

int opponent_look() {
    const State &t = state();
    if (!active() || t.leave != Leave::Reload) return -1;
    // Both the same fighter in the same look: the record's, so the game's
    // own rule gives the opponent another colour (main 0x088FB434).
    if (t.draft.fighter[0] == t.draft.fighter[1] && t.draft.look[0] == t.want_look) return -1;
    return t.want_look;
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
            t.draft_known = false;  // Battle Setup reads the new fight's choices
        } else if (load) {
            const bool kept = keep_music(rt.memory(), t.start_music);
            portablekit::snapshot::restore(rt, *t.start);
            if (kept) music_after_load(rt.memory(), t.start_music);
        }
        // The fighters' builds as the fight begins, or Training's attacks
        // over the build a load put back.
        {
            psprecomp::GuestMemory &m = rt.memory();
            const std::uint32_t field = m.load32(kBattleManager);
            const std::uint32_t one = ram(field) ? m.load32(field + 0x38u) : 0u;
            const std::uint32_t two = ram(field) ? m.load32(field + 0x3Cu) : 0u;
            if (load) {
                write_chosen(m, t, one, two);
            } else if (t.start) {
                const Attacks before[2] = {t.attacks[0], t.attacks[1]};
                read_builds(m, t, one, two);
                if (t.keep_attacks) keep_attacks(m, t, before, one, two);
            }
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
            t.held_through[0] = t.held_through[1] = kHeldThroughButtons;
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
    if (t.want_state_save || t.want_state_load) {
        save_or_load_state(rt, t);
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
            {kPauseLayerDraw, "training_pause_zoom", Module::Main, Returns::Nothing, &run_pause_layer},
            {kTipLayerDraw, "training_pause_tip", Module::Main, Returns::Nothing, &run_tip_layer},
            {kNodeTextsDraw, "training_pause_zoom_texts", Module::Main, Returns::Nothing, &run_node_texts},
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
        const std::uint32_t from = ctx.gpr[31];
        previous(rt, ctx);
        static const bool trace_ctrl = env_on("D012_TRAINING_TRACE_CTRL");
        if (trace_ctrl) {
            static std::uint64_t calls = 0u;
            const std::uint32_t b = ram(buffer) ? rt.memory().load32(buffer + 4u) : 0u;
            if (b != 0u || ++calls % 60u == 0u)
                std::printf("[training] ctrl read from %08X buffer %08X count %u buttons %08X\n", from, buffer, count, b);
        }
        update(rt.memory(), buffer, count);
    });
#if defined(PORTABLEKIT_HAS_RENDERER)
    if (enabled()) {
        portablekit::ui::add_game_overlay(&display_visible, &display_draw);
    }
#endif
}

} // namespace d012::training
