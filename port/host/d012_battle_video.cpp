// Battle videos (d012_battle_video.hpp). MIT licence; see port/README.md.

#include "d012_battle_video.hpp"

#include "../decomp/pad_types.h"
#include "../decomp/replay_types.h"

#include "install/user_data.hpp"
#include "movie/video_recorder.hpp"

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <iostream>
#include <optional>

namespace d012::battle_video {
namespace {

using portablekit::movie::VideoRecorder;
using portablekit::movie::VideoSize;

// The battle overlay is loaded: the first two words of battle 0x08B2F2E4, as
// d012_discord.cpp and d012_versus.cpp tell it. Without it, FIELD's pointer
// and the replay object may be another overlay's memory.
constexpr gaddr kBattleCode = 0x08B2F2E4u;

std::optional<VideoSize> wanted_size() {
    const char *text = std::getenv("D012_RECORD_BATTLES");
    if (text == nullptr || *text == '\0' || std::strcmp(text, "0") == 0) return std::nullopt;
    if (std::strcmp(text, "360") == 0) return VideoSize::Small;
    if (std::strcmp(text, "1080") == 0) return VideoSize::Large;
    if (std::strcmp(text, "drawn") == 0) return VideoSize::AsDrawn;
    return VideoSize::Medium;
}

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

std::filesystem::path videos_folder() { return portablekit::install::user_data_directory() / "videos"; }

Battle g_last{};
using Clock = std::chrono::steady_clock;
Clock::time_point g_ended_at{};  // the final blow, once seen

// How long after the final blow the recording goes on (D012_RECORD_TAIL_MS
// for tests).
Clock::duration tail_after_ko() {
    static const long ms = [] {
        const char *text = std::getenv("D012_RECORD_TAIL_MS");
        return text != nullptr && *text != '\0' ? std::atol(text) : 15000L;
    }();
    return std::chrono::milliseconds(ms);
}

} // namespace

void poll(Guest *g) {
    static const std::optional<VideoSize> size = wanted_size();
    if (!size) return;
    VideoRecorder &recorder = VideoRecorder::instance();
    const std::optional<Battle> battle = live_battle(g);
    const Battle now = battle.value_or(Battle{});
    if (now.phase != g_last.phase || now.state != g_last.state)
        std::cout << "[battle video] phase " << now.phase << ", replay state " << now.state << std::endl;
    // The fight: the phases the game's replay recorder runs in.
    const bool fighting = now.phase >= 2 && now.phase <= 4;
    if (recorder.taking()) {
        // The final blow stops the game's replay (state 3); the recording
        // goes on for the win quote, until the save screen opens
        // (save_starting), the battle's end menu (phase 6 on), a time limit,
        // or the battle is left.
        const bool ended = now.state != REPLAY_STATE_START && now.state != REPLAY_STATE_RECORDING;
        if (ended && g_ended_at == Clock::time_point{}) g_ended_at = Clock::now();
        const char *why = !battle             ? "the battle was left"
                          : now.phase > 4     ? "the battle's end menu"
                          : ended && Clock::now() - g_ended_at >= tail_after_ko() ? "the time after the final blow"
                                                                                   : nullptr;
        if (why != nullptr) {
            recorder.stop();
            std::cout << "[battle video] stopped at " << why << ": square keeps it" << std::endl;
        }
    } else if (fighting && g_last.phase < 2 &&
               (now.state == REPLAY_STATE_START || now.state == REPLAY_STATE_RECORDING)) {
        // A recording not kept from the battle before goes first.
        recorder.discard();
        recorder.start(videos_folder(), *size);
        g_ended_at = {};
        std::cout << "[battle video] the fight starts: recording" << std::endl;
    }
    g_last = now;
}

void save_starting(const std::string &save_name) {
    VideoRecorder &recorder = VideoRecorder::instance();
    if (!recorder.taking() || save_name.rfind("Replay", 0) != 0) return;
    recorder.stop();
    std::cout << "[battle video] stopped at the replay's save screen" << std::endl;
}

void replay_saved(const std::string &folder) {
    VideoRecorder &recorder = VideoRecorder::instance();
    if (!recorder.holding()) return;
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char stamp[32];
    std::strftime(stamp, sizeof stamp, "%Y-%m-%d %H-%M-%S", &local);
    const std::string name = folder + " " + stamp + ".mp4";
    if (recorder.finish(videos_folder() / std::filesystem::path(std::u8string(name.begin(), name.end()))))
        std::cout << "[battle video] the replay was saved: keeping the battle as " << name << std::endl;
}

} // namespace d012::battle_video
