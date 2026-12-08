// Battle videos (d012_battle_video.hpp). MIT licence; see port/README.md.

#include "d012_battle_video.hpp"

#include "d012_decomp_harness.hpp"
#include "d012_dialogs.hpp"
#include "d012_discord_rules.hpp"
#include "d012_input.hpp"
#include "d012_training.hpp"

#include "../decomp/pad_types.h"
#include "../decomp/replay_types.h"

#include "install/user_data.hpp"
#include "movie/video_recorder.hpp"

#if defined(PORTABLEKIT_HAS_RENDERER)
#include "imgui.h"
#include "ui/save_screen.hpp"
#include "ui/ui.hpp"
#include "ui/widgets.hpp"
#endif

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <exception>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <optional>

namespace d012::battle_video {
namespace {

namespace decomp = d012::decomp;
using portablekit::movie::VideoRecorder;
using portablekit::movie::VideoSize;
using Clock = std::chrono::steady_clock;

// --- The setting -----------------------------------------------------------

constexpr const char *kRecordKey = "game.record_battles";

// Video > Record battles, as settings.ini keeps it.
enum Choice : int { kOff, k720, k1080, kAsDrawn, kChoiceCount };
constexpr const char *kChoiceText[kChoiceCount] = {"off", "720", "1080", "drawn"};
constexpr const char *kChoiceLabel[kChoiceCount] = {"Off", "720p", "1080p", "As drawn"};

// D012_RECORD_BATTLES, or null when the row decides.
const char *forced() {
    static const char *const text = [] {
        const char *value = std::getenv("D012_RECORD_BATTLES");
        return value != nullptr && *value != '\0' ? value : nullptr;
    }();
    return text;
}

std::optional<VideoSize> forced_size() {
    const char *text = forced();
    if (text == nullptr || std::strcmp(text, "0") == 0 || std::strcmp(text, "off") == 0) return std::nullopt;
    if (std::strcmp(text, "360") == 0) return VideoSize::Small;
    if (std::strcmp(text, "1080") == 0) return VideoSize::Large;
    if (std::strcmp(text, "drawn") == 0) return VideoSize::AsDrawn;
    return VideoSize::Medium;
}

const char *forced_label() {
    const std::optional<VideoSize> size = forced_size();
    if (!size) return "Off";
    switch (*size) {
    case VideoSize::Small: return "360p";
    case VideoSize::Large: return "1080p";
    case VideoSize::AsDrawn: return "As drawn";
    default: return "720p";
    }
}

std::atomic<int> &choice() {
    static std::atomic<int> value{[] {
        // settings.ini's game.record_battles, which PortableKit's own settings
        // leave alone (they rewrite only their keys). Off when it is missing.
        try {
            const std::filesystem::path dir = portablekit::install::user_data_directory();
            if (!std::filesystem::exists(dir / portablekit::install::kSettingsFile)) return int{kOff};
            const portablekit::install::SettingsEntries entries = portablekit::install::read_settings_file(dir);
            if (const auto found = entries.find(kRecordKey); found != entries.end())
                for (int i = 0; i < kChoiceCount; ++i)
                    if (found->second == kChoiceText[i]) return i;
        } catch (const std::exception &e) {
            std::cerr << "[battle video] settings.ini not read for " << kRecordKey << ": " << e.what() << "\n";
        }
        return int{kOff};
    }()};
    return value;
}

void save_choice(int value) {
    choice().store(value);
    try {
        const std::filesystem::path dir = portablekit::install::user_data_directory();
        portablekit::install::SettingsEntries entries = portablekit::install::read_settings_file(dir);
        entries[kRecordKey] = kChoiceText[value];
        portablekit::install::write_settings_file(dir, entries);
    } catch (const std::exception &e) {
        std::cerr << "[battle video] settings.ini not written for " << kRecordKey << ": " << e.what() << "\n";
    }
}

// The size the next fight is recorded at; none: not recorded.
std::optional<VideoSize> wanted_size() {
    if (forced() != nullptr) return forced_size();
    switch (choice().load(std::memory_order_relaxed)) {
    case k720: return VideoSize::Medium;
    case k1080: return VideoSize::Large;
    case kAsDrawn: return VideoSize::AsDrawn;
    default: return std::nullopt;
    }
}

std::filesystem::path videos_folder() { return portablekit::install::user_data_directory() / "videos"; }

// --- The battle --------------------------------------------------------------

// The battle overlay is loaded: the first two words of battle 0x08B2F2E4, as
// d012_discord.cpp and d012_versus.cpp tell it. Without it, FIELD's pointer
// and the replay object may be another overlay's memory.
constexpr gaddr kBattleCode = 0x08B2F2E4u;
// The ending (battle 0x08B07324, called through a state table at battle
// 0x08B0D020): once, as the results come up. It sets the Save Replay item's
// state (battle 0x08B05040, with Save Battle Replays On), works out the
// rewards and lists them.
constexpr gaddr kEnding = 0x08B07324u;
// Each side's set-up, and its character ID (docs/research/roster-and-save.md
// 1.1), as d012_discord.cpp reads them; FIELD +0x54 is the player's side.
constexpr gaddr kSideSetups = 0x09AFB8A0u;
constexpr std::uint32_t kSideSetupSize = 0x1060u;
constexpr std::uint32_t kSideCharacter = 0x1058u;
constexpr std::uint32_t kFieldPlayerSide = 0x54u;
// Square, in the game's pad read (SceCtrlButtons).
constexpr std::uint32_t kSquare = 0x8000u;

bool in_ram(Guest *g, gaddr address, std::uint32_t length) {
    const std::uint32_t offset = (address & 0x1FFFFFFFu) - GUEST_RAM_BASE;
    return address != 0u && offset < g->ram_size && g->ram_size - offset >= length;
}

// A live battle: its phase (FIELD +0x48; the replay task runs in 2 to 4) and
// its replay's state (0 start, 1 recording, 3 stopped). None: no battle, or a
// saved replay playing (FIELD mode 9).
struct Battle {
    int phase = -1;
    int state = -1;
};

std::optional<Battle> live_battle(Guest *g) {
    if (!in_ram(g, kBattleCode, 8u) || g_ld32(g, kBattleCode) != 0x27BDFFF0u ||
        g_ld32(g, kBattleCode + 4u) != 0x2CA60006u)
        return std::nullopt;
    if (!in_ram(g, G_BATTLE, 4u)) return std::nullopt;
    const gaddr field = g_ld32(g, G_BATTLE);
    if (!in_ram(g, field, FIELD_REPLAY + 4u)) return std::nullopt;
    if (g_ld32s(g, field + FIELD_MODE) == FIELD_MODE_REPLAY) return std::nullopt;
    const gaddr replay = g_ld32(g, field + FIELD_REPLAY);
    if (!in_ram(g, replay, REPLAY_STATE + 4u)) return std::nullopt;
    return Battle{g_ld32s(g, field + FIELD_PHASE), g_ld32s(g, replay + REPLAY_STATE)};
}

// "Lightning vs Vaan": the player's fighter first.
std::string fighters(Guest *g) {
    std::uint32_t player = 0u;
    const gaddr field = in_ram(g, G_BATTLE, 4u) ? g_ld32(g, G_BATTLE) : 0u;
    if (in_ram(g, field, kFieldPlayerSide + 4u)) player = g_ld32(g, field + kFieldPlayerSide);
    if (player > 1u) player = 0u;
    const auto name = [&](std::uint32_t side) -> const char * {
        const gaddr at = kSideSetups + side * kSideSetupSize + kSideCharacter;
        if (!in_ram(g, at, 1u)) return nullptr;
        return discord_rules::character_name(static_cast<std::int8_t>(g_ld8(g, at)));
    };
    const char *first = name(player);
    const char *second = name(1u - player);
    if (first != nullptr && second != nullptr) return std::string(first) + " vs " + second;
    if (first != nullptr) return first;
    return "Battle";
}

// The game thread's view (the overrides, the pad read and poll all run on it).
Battle g_last{};
Clock::time_point g_ended_at{};  // the final blow, once seen
bool g_this_battle = false;      // the recording held is this battle's
std::string g_title = "Battle";  // fighters(), at the fight's start
int g_offer = -1;                // the ending's Save Replay item: -1 not set, 0 offered, 1 shown unavailable
std::uint32_t g_buttons = 0u;    // the last frame's player 1 buttons

bool tracing() {
    static const bool on = [] {
        const char *text = std::getenv("D012_TRACE_BATTLE_VIDEO");
        return text != nullptr && *text != '\0' && std::strcmp(text, "0") != 0;
    }();
    return on;
}

// How long after the final blow the recording goes on (D012_RECORD_TAIL_MS
// for tests).
Clock::duration tail_after_ko() {
    static const long ms = [] {
        const char *text = std::getenv("D012_RECORD_TAIL_MS");
        return text != nullptr && *text != '\0' ? std::atol(text) : 15000L;
    }();
    return std::chrono::milliseconds(ms);
}

// --- The prompt ------------------------------------------------------------

// "Save Video" over the results where the game offers no Save Replay, and
// "Video Saved" once one is kept. Drawn by the interface's thread.
struct Prompt {
    bool up = false;     // "Save Video" offered
    float top = 0.0f;    // the plate's top, in the PSP screen's pixels
    Clock::time_point since{};
    bool saved = false;  // "Video Saved" shown
    Clock::time_point saved_at{};  // its first frame drawn; none before
};
std::mutex g_prompt_lock;
Prompt g_prompt;
std::atomic<bool> g_prompt_up{false};  // g_prompt.up, read without the lock by the pad read

// A press made as the prompt appears (the fight's last square, say) does not count.
constexpr auto kArmAfter = std::chrono::milliseconds(300);
constexpr auto kFadeIn = std::chrono::milliseconds(250);
constexpr auto kSavedFor = std::chrono::milliseconds(2500);
constexpr auto kFadeOut = std::chrono::milliseconds(400);

void take_down_prompt() {
    if (!g_prompt_up.exchange(false)) return;
    const std::lock_guard<std::mutex> hold(g_prompt_lock);
    g_prompt.up = false;
}

std::string video_name() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char stamp[32];
    std::strftime(stamp, sizeof stamp, "%Y-%m-%d %H-%M-%S", &local);
    return g_title + " " + stamp + ".mp4";
}

// Where the plates go, in the PSP screen's pixels. The game's Save Replay
// item: a plate from the left edge, y 249 to 268. Ours takes its place, or
// sits over it while the game shows it unavailable. After a replay's save the
// game shows "Replay Saved" in the same plate at y 200, over the end menu's
// band: "Video Saved" then sits over that.
constexpr float kPlateTop = 249.0f;
constexpr float kPlateHeight = 19.0f;
constexpr float kAboveBy = 21.0f;
constexpr float kReplaySavedTop = 200.0f;

// Keeps the recording held as the fighters' and the time's video, and shows
// "Video Saved" with its plate's top at `top`.
bool keep(const char *why, float top) {
    VideoRecorder &recorder = VideoRecorder::instance();
    if (!g_this_battle || !recorder.holding()) return false;
    const std::string name = video_name();
    if (!recorder.finish(videos_folder() / std::filesystem::path(std::u8string(name.begin(), name.end()))))
        return false;
    g_this_battle = false;
    std::cout << "[battle video] " << why << ": keeping the battle as " << name << std::endl;
    g_prompt_up.store(false);
    const std::lock_guard<std::mutex> hold(g_prompt_lock);
    g_prompt.up = false;
    g_prompt.saved = true;
    g_prompt.saved_at = {};
    g_prompt.top = top;
    return true;
}

// The results are up (the ending has run): "Save Video" unless the game
// offers its own Save Replay, which keeps both.
void results_up() {
    const int offer = g_offer;
    if (!g_this_battle || !VideoRecorder::instance().holding()) return;
    if (offer == 0) {
        std::cout << "[battle video] the results: Save Replay keeps the video too" << std::endl;
        return;
    }
    std::cout << "[battle video] the results: Save Video offered"
              << (offer == 1 ? " (over Save Replay, shown unavailable)" : "") << std::endl;
    const std::lock_guard<std::mutex> hold(g_prompt_lock);
    g_prompt.up = true;
    g_prompt.top = offer == 1 ? kPlateTop - kAboveBy : kPlateTop;
    g_prompt.since = Clock::now();
    g_prompt.saved = false;
    g_prompt_up.store(true);
}

void run_ending(Guest *g, const decomp::CallState &in, GuestRegs &) {
    g_offer = -1;
    GuestRegs regs{};
    for (int i = 0; i < 8; ++i) regs.a[i] = in.gpr[4 + i];
    for (int i = 0; i < 4; ++i) regs.f[i] = in.fpr[12 + i];
    decomp::call_original(g, kEnding, regs);
    results_up();
}

struct InstallEnding {
    InstallEnding() {
        static const decomp::Override overrides[] = {
            {kEnding, "battle_video_ending", decomp::Module::BattleOverlay, decomp::Returns::Nothing, &run_ending},
        };
        decomp::add_overrides(overrides, 1u, true);
    }
} install_ending;

#if defined(PORTABLEKIT_HAS_RENDERER)
// --- Drawing the prompt ----------------------------------------------------

// The game's Save Replay item, in the PSP's pixels (seen at 2x): a plate 19
// high from the left edge, a light rim at its top and foot, the body navy
// with a lighter left end, fading out from x 120 to 160; the button symbol
// 12 high at (24, top + 3.5) and the text after it.

ImU32 colour(int r, int g, int b, float alpha) {
    return IM_COL32(r, g, b, static_cast<int>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f + 0.5f));
}

void draw_plate(ImDrawList *draw, const portablekit::ui::GamePicture &picture, float top, float alpha,
                const char *text, bool symbol) {
    const float sx = picture.width / 480.0f;
    const float sy = picture.height / 272.0f;
    const auto at = [&](float x, float y) { return ImVec2(picture.left + x * sx, picture.top + y * sy); };
    const auto band = [&](float x0, float x1, float y0, float y1, ImU32 left, ImU32 right) {
        draw->AddRectFilledMultiColor(at(x0, y0), at(x1, y1), left, right, right, left);
    };
    const float body = 0.92f * alpha;
    const ImU32 light = colour(78, 97, 144, body);
    const ImU32 navy = colour(33, 56, 91, body);
    const ImU32 navy_gone = colour(33, 56, 91, 0.0f);
    const ImU32 rim = colour(84, 113, 180, alpha);
    const ImU32 rim_gone = colour(84, 113, 180, 0.0f);
    const float y0 = top + 1.0f;
    const float y1 = top + kPlateHeight - 1.0f;
    band(0.0f, 6.0f, y0, y1, light, light);
    band(6.0f, 36.0f, y0, y1, light, navy);
    band(36.0f, 120.0f, y0, y1, navy, navy);
    band(120.0f, 155.0f, y0, y1, navy, navy_gone);
    for (const float y : {top, y1}) {
        band(0.0f, 120.0f, y, y + 1.0f, rim, rim);
        band(120.0f, 160.0f, y, y + 1.0f, rim, rim_gone);
    }
    float text_x = 24.0f;
    if (symbol) {
        const ImVec2 corner = at(24.0f, top + 3.5f);
        const float width = dialogs::draw_symbol(dialogs::Symbol::Square, corner.x, corner.y, 12.0f * sy, alpha);
        text_x = width > 0.0f ? 24.0f + width / sx + 4.0f : 24.0f;
    }
    // The game's text there is bold, with a dark shadow down and right: drawn
    // twice a third of a pixel apart, over its shadow.
    ImFont *font = portablekit::ui::game_text_font();
    const float size = 11.5f * sy;
    const ImVec2 extent = font->CalcTextSizeA(size, 1.0e9f, 0.0f, text);
    const ImVec2 corner(at(text_x, 0.0f).x, at(0.0f, top + kPlateHeight * 0.5f + 0.5f).y - extent.y * 0.5f);
    const float bold = 0.35f * sx;
    for (const float dx : {0.0f, bold})
        draw->AddText(font, size, ImVec2(corner.x + 0.8f * sx + dx, corner.y + 0.8f * sy), colour(6, 8, 20, alpha),
                      text);
    for (const float dx : {0.0f, bold})
        draw->AddText(font, size, ImVec2(corner.x + dx, corner.y), colour(255, 255, 255, alpha), text);
}

bool prompt_visible() {
    const std::lock_guard<std::mutex> hold(g_prompt_lock);
    if (g_prompt.up) return true;
    if (!g_prompt.saved) return false;
    if (g_prompt.saved_at == Clock::time_point{}) return true;
    if (Clock::now() - g_prompt.saved_at < kSavedFor + kFadeOut) return true;
    g_prompt.saved = false;
    return false;
}

void prompt_draw() {
    Prompt now;
    const Clock::time_point clock = Clock::now();
    {
        const std::lock_guard<std::mutex> hold(g_prompt_lock);
        // "Video Saved" counts from its first frame shown: the game's save
        // dialog is drawn instead of it until then.
        if (!g_prompt.up && g_prompt.saved && g_prompt.saved_at == Clock::time_point{}) g_prompt.saved_at = clock;
        now = g_prompt;
    }
    using Seconds = std::chrono::duration<float>;
    float alpha = 1.0f;
    const char *text = nullptr;
    if (now.up) {
        alpha = std::min(1.0f, Seconds(clock - now.since).count() / Seconds(kFadeIn).count());
        text = "Save Video";
    } else if (now.saved) {
        const float shown = Seconds(clock - now.saved_at).count();
        const float fade_from = Seconds(kSavedFor).count();
        alpha = shown <= fade_from ? 1.0f : 1.0f - (shown - fade_from) / Seconds(kFadeOut).count();
        text = "Video Saved";
    }
    if (text == nullptr || alpha <= 0.0f) return;
    draw_plate(ImGui::GetForegroundDrawList(), portablekit::ui::game_picture(), now.top, alpha, text, now.up);
}

// --- The Video page --------------------------------------------------------

void menu_rows() {
    namespace ui = portablekit::ui;
    ui::section("Battle videos");
    ui::RowOptions options;
    options.description = "Records each battle as you play it. Save Video or Save Replay at the battle's end keeps "
                          "it as a video. Other battles are deleted.";
    const int current = std::clamp(choice().load(), 0, kChoiceCount - 1);
    std::string value = kChoiceLabel[current];
    if (forced() != nullptr) {
        options.disabled = true;
        options.note = "Set by D012_RECORD_BATTLES";
        value = forced_label();
    } else if (!VideoRecorder::instance().available()) {
        options.disabled = true;
        options.note = "Not available on this system yet";
        value = kChoiceLabel[kOff];
    }
    const int step = ui::choice_row("Record battles", value, options);
    if (step != 0 && !options.disabled) save_choice((current + step + kChoiceCount) % kChoiceCount);
    ui::RowOptions folder;
    folder.description = "The folder your battle videos are kept in.";
    if (ui::button_row("Open videos folder", folder)) ui::open_folder(videos_folder());
}
#endif

} // namespace

void install(portablekit::HleRegistrar &) {
    static bool installed = false;
    if (installed) return;
    installed = true;
    if (const std::optional<VideoSize> size = wanted_size(); size)
        std::cout << "[battle video] recording battles"
                  << (forced() != nullptr ? " (D012_RECORD_BATTLES)" : " (Video > Record battles)") << std::endl;
#if defined(PORTABLEKIT_HAS_RENDERER)
    portablekit::ui::add_menu_rows(&menu_rows);
    portablekit::ui::add_game_overlay(&prompt_visible, &prompt_draw);
#endif
}

void poll(Guest *g) {
    VideoRecorder &recorder = VideoRecorder::instance();
    const std::optional<VideoSize> size = wanted_size();
    // Followed with the row Off too, so that turning it on mid-fight waits
    // for the next fight's start.
    const std::optional<Battle> battle = live_battle(g);
    const Battle now = battle.value_or(Battle{});
    if ((size || recorder.holding()) && (now.phase != g_last.phase || now.state != g_last.state))
        std::cout << "[battle video] phase " << now.phase << ", replay state " << now.state << std::endl;
    // The results are on screen in phase 4.
    if (now.phase != 4) take_down_prompt();
    // Square on "Save Video": player 1's buttons as the game's pad read got
    // them this frame (d012_input.hpp), before the results act on them.
    const std::uint32_t buttons = input::current().player1.buttons;
    const bool square = (buttons & kSquare) != 0u && (g_buttons & kSquare) == 0u;
    g_buttons = buttons;
    if (square && g_prompt_up.load()) {
        bool armed = false;
        {
            const std::lock_guard<std::mutex> hold(g_prompt_lock);
            armed = g_prompt.up && Clock::now() - g_prompt.since >= kArmAfter;
        }
        if (tracing())
            std::cout << "[battle video] square on Save Video, " << (armed ? "armed" : "not armed yet") << std::endl;
        if (armed && !keep("square on Save Video", kPlateTop))
            std::cout << "[battle video] square on Save Video: no recording to keep" << std::endl;
    } else if (square && tracing()) {
        std::cout << "[battle video] square, no prompt (phase " << now.phase << ")" << std::endl;
    }
    // The fight: the phases the game's replay recorder runs in.
    const bool fighting = now.phase >= 2 && now.phase <= 4;
    if (recorder.taking()) {
        // The final blow stops the game's replay (state 3); the recording
        // goes on for the win quote, until the save screen opens
        // (save_starting), phase 6 on (after the end menu's choice), a time
        // limit, or the battle is left.
        const bool ended = now.state != REPLAY_STATE_START && now.state != REPLAY_STATE_RECORDING;
        if (ended && g_ended_at == Clock::time_point{}) g_ended_at = Clock::now();
        const char *why = !battle             ? "the battle was left"
                          : now.phase > 4     ? "the end menu's choice"
                          : ended && Clock::now() - g_ended_at >= tail_after_ko() ? "the time after the final blow"
                                                                                   : nullptr;
        if (why != nullptr) {
            recorder.stop();
            std::cout << "[battle video] stopped at " << why << std::endl;
        }
    } else if (fighting && g_last.phase < 2 &&
               (now.state == REPLAY_STATE_START || now.state == REPLAY_STATE_RECORDING)) {
        // A new fight: a recording not kept from the one before goes first.
        recorder.discard();
        g_this_battle = false;
        // Not a Training battle: it never ends, so it would be recorded until
        // it is left, and then thrown away.
        if (size && training::active()) {
            std::cout << "[battle video] a Training battle: not recorded" << std::endl;
        } else if (size) {
            recorder.start(videos_folder(), *size);
            g_this_battle = recorder.holding();
            g_title = fighters(g);
            g_ended_at = {};
            if (g_this_battle) std::cout << "[battle video] the fight starts: recording " << g_title << std::endl;
        }
    }
    // Left: what was not kept goes.
    if (!battle && g_this_battle) {
        g_this_battle = false;
        if (recorder.holding()) {
            recorder.discard();
            std::cout << "[battle video] the battle was left: the recording is not kept" << std::endl;
        }
    }
    g_last = now;
}

void save_starting(const std::string &save_name) {
    // Any save: the results are over (the game's own save after them, or the
    // replay's save screen).
    take_down_prompt();
    VideoRecorder &recorder = VideoRecorder::instance();
    if (!recorder.taking() || save_name.rfind("Replay", 0) != 0) return;
    recorder.stop();
    std::cout << "[battle video] stopped at the replay's save screen" << std::endl;
}

void replay_saved(const std::string &folder) {
    keep(("the replay was saved in " + folder).c_str(), kReplaySavedTop - kAboveBy);
}

void game_offer(std::uint32_t state) { g_offer = static_cast<int>(state); }

} // namespace d012::battle_video
