// The player survey (d012_survey.hpp).
//
// online/survey.json on main (survey_rules::kSurveyFile) names the survey
// while one is open: {"url": "...", "until": "2027-01-31"}, or an empty "url"
// when none is. The game reads it when the update check asks GitHub at start
// (updates::checks_at_start(): the System page's "Check when the game
// starts"), through the same HTTPS (updates::get), on a thread of its own.
// Nothing is sent but the request.
//
// While a survey is open:
// - a notice over the logos and the title screen says so, as the update
//   notice does (never when that one has a newer version to show), on at most
//   survey_rules::kNoticeStarts starts, and not once the player has opened the
//   survey or turned the notice off;
// - the System page has a Survey section: "Open the survey" opens it in the
//   browser, with {version} and {platform} in its address filled in, so the
//   form shows them already answered; "Survey notice" turns the notice off and
//   on.
// settings.ini keeps survey.closed (the survey opened or turned off) and
// survey.notices (how many starts the notice has shown on), each naming the
// survey by a hash of its address: a new address is a new survey.
//
// The game opens only addresses of the survey sites in
// survey_rules::kSurveySites.
//
// D012_SURVEY_URL=<file or https address> reads the survey from there instead,
// and looks at start even in a scripted test run (D012_INPUT_SCRIPT).
//
// MIT licence; see port/README.md.

#include "d012_survey.hpp"

#include "d012_input.hpp"
#include "d012_survey_rules.hpp"
#include "d012_updates.hpp"
#include "d012_version.hpp"

#include "install/user_data.hpp"

#if defined(PORTABLEKIT_HAS_RENDERER)
#include "ui/ui.hpp"
#include "ui/widgets.hpp"

#include <SDL3/SDL.h>
#endif

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

namespace d012::survey {
namespace {

namespace rules = survey_rules;
using Clock = std::chrono::steady_clock;

constexpr const char *kClosedKey = "survey.closed";
constexpr const char *kNoticesKey = "survey.notices";
// As the update notice: only when the answer came in the game's first
// minute, at most this long after the game starts, until a press once it has
// been on screen a moment.
constexpr auto kNoticeWithin = std::chrono::seconds(60);
constexpr auto kNoticeAtMost = std::chrono::seconds(120);
constexpr auto kNoticeBeforePress = std::chrono::seconds(2);

const char *env(const char *name) {
    const char *text = std::getenv(name);
    return text != nullptr && *text != '\0' ? text : nullptr;
}

// The player's platform, as {platform} fills it in.
const char *platform() {
#if defined(__ANDROID__)
    return "Android";
#elif defined(_WIN32)
    return "Windows";
#elif defined(__APPLE__)
    return "macOS";
#else
    const char *deck = std::getenv("SteamDeck");  // Steam sets it on a Steam Deck
    return deck != nullptr && std::strcmp(deck, "1") == 0 ? "Steam Deck" : "Linux";
#endif
}

// Today on the player's clock: "2027-01-31".
std::string today() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#if defined(_WIN32)
    if (localtime_s(&local, &now) != 0) return {};
#else
    if (localtime_r(&now, &local) == nullptr) return {};
#endif
    char text[16];
    if (std::strftime(text, sizeof text, "%Y-%m-%d", &local) == 0) return {};
    return text;
}

// --- settings.ini ----------------------------------------------------------

std::mutex g_settings_mutex;
bool g_settings_read = false;
std::string g_closed;
std::string g_notices;

void read_settings() {
    if (g_settings_read) return;
    g_settings_read = true;
    try {
        const std::filesystem::path dir = portablekit::install::user_data_directory();
        if (!std::filesystem::exists(dir / portablekit::install::kSettingsFile)) return;
        const portablekit::install::SettingsEntries entries = portablekit::install::read_settings_file(dir);
        if (const auto found = entries.find(kClosedKey); found != entries.end()) g_closed = found->second;
        if (const auto found = entries.find(kNoticesKey); found != entries.end()) g_notices = found->second;
    } catch (const std::exception &e) {
        std::cerr << "[survey] settings.ini not read: " << e.what() << "\n";
    }
}

void save_setting(const char *key, const std::string &value) {
    try {
        const std::filesystem::path dir = portablekit::install::user_data_directory();
        portablekit::install::SettingsEntries entries = portablekit::install::read_settings_file(dir);
        entries[key] = value;
        portablekit::install::write_settings_file(dir, entries);
    } catch (const std::exception &e) {
        std::cerr << "[survey] settings.ini not written for " << key << ": " << e.what() << "\n";
    }
}

std::string closed() {
    std::lock_guard lock(g_settings_mutex);
    read_settings();
    return g_closed;
}

void set_closed(const std::string &key) {
    std::lock_guard lock(g_settings_mutex);
    read_settings();
    g_closed = key;
    save_setting(kClosedKey, key);
}

std::string notices() {
    std::lock_guard lock(g_settings_mutex);
    read_settings();
    return g_notices;
}

void set_notices(const std::string &value) {
    std::lock_guard lock(g_settings_mutex);
    read_settings();
    g_notices = value;
    save_setting(kNoticesKey, value);
}

// --- Looking for the survey ------------------------------------------------

enum class Stage { Idle, Looking, Found, None, Failed };

struct State {
    Stage stage = Stage::Idle;
    std::optional<rules::Survey> survey;  // Found
    bool due = false;                     // Found: the notice shows this start
    Clock::time_point when{};
};

std::mutex g_mutex;
State g_state;
std::atomic<bool> g_busy{false};
const Clock::time_point g_start = Clock::now();

State state() {
    std::lock_guard lock(g_mutex);
    return g_state;
}

updates::Fetched read_file(const std::string &path) {
    updates::Fetched out;
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        out.problem = "D012_SURVEY_URL's file cannot be read";
        return out;
    }
    out.body.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    out.status = 200;
    return out;
}

State look() {
    State s;
    const char *source = env("D012_SURVEY_URL");
    const updates::Fetched answer = source == nullptr                           ? updates::get(rules::kSurveyFile)
                                    : std::strncmp(source, "https://", 8) == 0 ? updates::get(source)
                                                                                : read_file(source);
    s.when = Clock::now();
    if (!answer.problem.empty()) {
        std::cout << "[survey] could not look: " << answer.problem << std::endl;
        s.stage = Stage::Failed;
        return s;
    }
    if (answer.status == 404) {
        std::cout << "[survey] no survey file" << std::endl;
        s.stage = Stage::None;
        return s;
    }
    if (answer.status != 200) {
        std::cout << "[survey] could not look: error " << answer.status << std::endl;
        s.stage = Stage::Failed;
        return s;
    }
    std::string error;
    s.survey = rules::parse_survey(answer.body, error);
    if (!error.empty()) {
        std::cout << "[survey] the survey file not read: " << error << std::endl;
        s.stage = Stage::Failed;
        return s;
    }
    if (!s.survey) {
        std::cout << "[survey] no survey is open" << std::endl;
        s.stage = Stage::None;
        return s;
    }
    const std::string day = today();
    if (!rules::open_on(*s.survey, day)) {
        std::cout << "[survey] the survey closed on " << s.survey->until << std::endl;
        s.survey.reset();
        s.stage = Stage::None;
        return s;
    }
    s.stage = Stage::Found;
    s.due = rules::notice_due(*s.survey, day, closed(), notices());
    std::cout << "[survey] a survey is open (" << s.survey->key << ")"
              << (s.due ? "" : ", no notice: opened, turned off or shown enough") << std::endl;
    return s;
}

void start_look(const char *why) {
    if (g_busy.exchange(true)) return;
    {
        std::lock_guard lock(g_mutex);
        g_state.stage = Stage::Looking;
    }
    std::cout << "[survey] looking (" << why << ")" << std::endl;
    try {
        std::thread([] {
            const State s = look();
            {
                std::lock_guard lock(g_mutex);
                g_state = s;
            }
            g_busy.store(false);
        }).detach();
    } catch (const std::exception &e) {
        std::cout << "[survey] could not start looking: " << e.what() << std::endl;
        std::lock_guard lock(g_mutex);
        g_state.stage = Stage::Failed;
        g_busy.store(false);
    }
}

// Whether this run looks once its interface is up.
bool looks_at_start() {
    if (env("D012_SURVEY_URL") != nullptr) return true;
    return updates::checks_at_start();
}

#if defined(PORTABLEKIT_HAS_RENDERER)
// --- The notice ------------------------------------------------------------

std::atomic<bool> g_started{false};
Clock::duration g_notice_shown{};
Clock::time_point g_notice_drawn{};
std::uint32_t g_notice_buttons = 0;
bool g_notice_done = false;

// Called every frame the interface draws the game: looking at start begins
// here, so a run with no interface never looks.
bool notice_visible() {
    if (!g_started.exchange(true) && looks_at_start()) start_look("at start");
    if (g_notice_done) return false;
    const State s = state();
    return s.stage == Stage::Found && s.due && s.when - g_start <= kNoticeWithin &&
           Clock::now() - g_start < kNoticeAtMost && !updates::newer_version_found();
}

void notice_draw() {
    const Clock::time_point now = Clock::now();
    const std::uint32_t buttons = input::current().player1.buttons;
    if (g_notice_drawn != Clock::time_point{}) {
        g_notice_shown += std::min<Clock::duration>(now - g_notice_drawn, std::chrono::milliseconds(100));
        if ((buttons & ~g_notice_buttons) != 0u && g_notice_shown >= kNoticeBeforePress) g_notice_done = true;
    } else {
        // Counts this start towards kNoticeStarts.
        const State s = state();
        if (s.survey) {
            const int shown = rules::notices_shown(notices(), s.survey->key) + 1;
            set_notices(rules::notices_value(s.survey->key, shown));
            std::cout << "[survey] notice shown (start " << shown << " of " << rules::kNoticeStarts << ")"
                      << std::endl;
        }
    }
    g_notice_drawn = now;
    g_notice_buttons = buttons;
#if defined(__ANDROID__)
    const char *hint = "Menu (or Back): System, Survey";
#else
    const char *hint = "Esc (or L3 + R3): System, Survey";
#endif
    updates::draw_title_band("A player survey is open", hint);
}

// --- The System page -------------------------------------------------------

// "31 January 2027" for "2027-01-31".
std::string spoken_date(const std::string &date) {
    static constexpr const char *kMonths[] = {"January", "February", "March",     "April",   "May",      "June",
                                              "July",    "August",   "September", "October", "November", "December"};
    if (!rules::is_date(date)) return date;
    const int month = std::stoi(date.substr(5, 2));
    const int day = std::stoi(date.substr(8, 2));
    return std::to_string(day) + " " + kMonths[month - 1] + " " + date.substr(0, 4);
}

void system_rows() {
    namespace ui = portablekit::ui;
    const State s = state();
    if (s.stage != Stage::Found || !s.survey) return;
    const rules::Survey &survey = *s.survey;
    ui::section("Survey");

    ui::RowOptions open;
    open.description = "Opens the player survey in your browser.";
    if (ui::button_row("Open the survey", open)) {
        const std::string address = rules::fill_address(survey.url, kVersion, platform());
        if (SDL_OpenURL(address.c_str())) {
            std::cout << "[survey] opened" << std::endl;
            set_closed(survey.key);
            g_notice_done = true;
        } else {
            std::cout << "[survey] cannot open the survey: " << SDL_GetError() << std::endl;
        }
    }

    ui::RowOptions notice;
    notice.description = "Shows the survey's notice over the title screen until you open the survey.";
    const bool on = closed() != survey.key;
    if (ui::toggle_row("Survey notice", on, notice)) {
        if (on) {
            set_closed(survey.key);
            g_notice_done = true;
        } else {
            set_closed("");
            set_notices(rules::notices_value(survey.key, 0));
        }
    }
    if (!survey.until.empty()) ui::info_row("Open until##survey", spoken_date(survey.until));
}
#endif

} // namespace

void install(portablekit::HleRegistrar &) {
    static bool installed = false;
    if (installed) return;
    installed = true;
#if defined(PORTABLEKIT_HAS_RENDERER)
    portablekit::ui::add_system_rows(&system_rows);
    portablekit::ui::add_game_overlay(&notice_visible, &notice_draw);
#endif
}

} // namespace d012::survey
