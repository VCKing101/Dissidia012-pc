// The portable layout: a folder holding the program with the game and its data
// beside it, as tools/port/package_deck.py assembles it for the Steam Deck.
//
//   <folder>/D012Native.exe, its DLLs, overlays/
//   <folder>/game/EBOOT.ELF, <folder>/game/disc.iso
//   <folder>/data/           settings.ini, pipeline cache, mods/, ms0/
//
// When <folder>/game/EBOOT.ELF exists next to the running executable, each of
// these that the environment does not already set is set, before main() runs:
//
//   D012_GAME_DIR            <folder>/game
//   D012_DATA_DIR            <folder>/data
//   D012_MEMORY_STICK_DIR    <data dir>/ms0 (the data dir in effect)
//   PSPRECOMP_NO_INTERPRETER 1, unless D012_INTERPRETER is set: a packaged
//                            build runs its recompiled code only, as
//                            tools/port/play_d012.ps1 does
//   D012_OVERLAY_DIR         <folder>/game-code/overlays, in the installer
//                            build only (host/d012_game_code.cpp)
//
// The installer build always uses the layout, game/ or not: what the
// installer's `--install <iso>` makes (EBOOT.ELF, and settings.ini naming the
// player's disc image wherever it is) goes in data/ beside the saves, as
// PortableKit lays out a data directory of its own, so D012_GAME_DIR is set
// only when game/EBOOT.ELF is there. Started from a shortcut it has no console
// (it is built as a windowed program), so its output goes to
// <data>/logs/D012Native.log, the previous run's to D012Native-previous.log.
//
// On Linux a portable copy (the installer build or a packaged folder) keeps
// that log too when what it prints would be lost: started from a menu entry
// (its output /dev/null, a socket or closed), or from Steam, whose pipe ends in
// Steam's own console-linux.txt among everything else (Steam sets SteamGameId
// or SteamAppId for every game it starts, a non-Steam one too). A terminal, a
// file, or another pipe keeps the output; so does any run with
// D012_KEEP_OUTPUT=1, which the setup sets for --install and --compile-game,
// whose progress it reads through a pipe. The crash report
// (host/d012_crash_report.cpp) writes to the log.
//
// On a Mac, <folder> of an app (Dissidia012.app) is
// ~/Library/Application Support/Dissidia012-PC: an app is signed, and writing
// into it breaks the signature. Started by RecompLauncher (RECOMPLAUNCHER=1)
// it is the launcher's data folder for the game (RECOMPLAUNCHER_DATA), which
// the launcher keeps, backs up and removes with the game. A program outside an
// app, such as a build's bin/, keeps the folder it is in.
//
// A variable already set always wins, so run_d012.py, play_d012.ps1 and the
// test tools, which set all of them, behave as before. A build directory's
// bin/ has no game/ beside it, so a developer build is unchanged too. A build
// configured with PORTABLEKIT_RELEASE=ON (D012_RELEASE_BUILD) turns the
// interpreter off by default wherever it runs.
//
// An Android app has no environment a tester can set. Its files directory may
// hold test-environment.txt, NAME=VALUE lines that are set before anything
// here reads them (blank lines and # lines skipped). Only the app itself and
// `adb shell run-as` on a debuggable build can write there, and the app never
// does. docs/port/releasing.md uses it to test an update on a phone.
//
// It works through the environment because PortableKit reads these paths
// there (host/main.cpp, host/install/user_data.cpp) and has no hook that runs
// before it locates the game; nothing here is specific to the framework's
// internals.
//
// MIT licence; see port/README.md.

#include "d012_portable.hpp"

#include "app_paths.hpp"
#include "install/user_data.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <system_error>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <io.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

#if defined(D012_INSTALLER_BUILD)
namespace d012::game_code {
std::filesystem::path directory();  // host/d012_game_code.cpp
}
#endif

namespace d012::portable {

std::filesystem::path folder() {
    const std::filesystem::path program = portablekit::executable_directory();
#if defined(__APPLE__)
    if (program.filename() == "MacOS" && program.parent_path().filename() == "Contents") {
        const char *launcher = std::getenv("RECOMPLAUNCHER");
        const char *data = std::getenv("RECOMPLAUNCHER_DATA");
        if (launcher != nullptr && std::string(launcher) == "1" && data != nullptr && *data != '\0') return data;
        if (const char *home = std::getenv("HOME"); home != nullptr && *home != '\0')
            return std::filesystem::path(home) / "Library" / "Application Support" / "Dissidia012-PC";
    }
#endif
    return program;
}

namespace {

// The profile's prefix (d012_profile.cpp, env_prefix). Spelled out because
// this runs during static initialisation, before anything may ask the profile.
constexpr const char *kGameDir = "D012_GAME_DIR";
constexpr const char *kDataDir = "D012_DATA_DIR";
constexpr const char *kMemoryStickDir = "D012_MEMORY_STICK_DIR";
constexpr const char *kInterpreter = "D012_INTERPRETER";
constexpr const char *kNoInterpreter = "PSPRECOMP_NO_INTERPRETER";
constexpr const char *kOverlayDir = "D012_OVERLAY_DIR";

bool is_set(const char *name) {
    const char *value = std::getenv(name);
    return value != nullptr && *value != '\0';
}

// PortableKit reads these values as UTF-8 (install::path_from_utf8).
std::string utf8(const std::filesystem::path &path) {
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

void set(const char *name, const std::string &value) {
#if defined(_WIN32)
    _putenv_s(name, value.c_str());
#else
    setenv(name, value.c_str(), 0);
#endif
}

// The file what the program prints goes to, once this file has chosen one
// (log_file(), for the message when the game cannot open its window).
std::filesystem::path g_log_file;

#if defined(D012_INSTALLER_BUILD) && defined(_WIN32)
// A windowed program started from a shortcut has no standard output: keep
// what it prints, for the player's bug reports. Output a parent redirected
// (the installer, the test tools) is left where it goes.
//
// Both streams write through one open file, unbuffered, so a crash or a kill
// loses nothing and the lines stay in order. (Windows' C runtime treats
// _IOLBF as full buffering, which lost the last 4 KB of a crashed run; and
// stdout and stderr opened separately each wrote at a position of their own,
// over each other's lines; issue 7.)
void log_to_file_without_console(const std::filesystem::path &logs) {
    const HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    if (out != nullptr && out != INVALID_HANDLE_VALUE) return;
    std::error_code ec;
    std::filesystem::create_directories(logs, ec);
    const std::filesystem::path log = logs / "D012Native.log";
    std::filesystem::rename(log, logs / "D012Native-previous.log", ec);
    if (std::freopen(log.string().c_str(), "w", stdout) == nullptr) return;
    g_log_file = log;
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (std::freopen(log.string().c_str(), "a", stderr) != nullptr) {
        _dup2(_fileno(stdout), _fileno(stderr));
        std::setvbuf(stderr, nullptr, _IONBF, 0);
    }
}
#endif

bool g_printing_to_log = false;

// What the program prints goes to `log` from here on, unbuffered, so that a
// closed or crashed copy loses nothing.
void print_to(const std::string &log) {
    g_printing_to_log = true;
    g_log_file = std::filesystem::path(log);
    if (std::freopen(log.c_str(), "a", stdout) != nullptr) std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (std::freopen(log.c_str(), "a", stderr) != nullptr) std::setvbuf(stderr, nullptr, _IONBF, 0);
}

#if defined(PORTABLEKIT_ANDROID_APP)
// <files>/test-environment.txt (see the top of this file). The files directory
// is worked out as PortableKit's user_data_directory() does, without asking
// the profile, which may not be set up this early: /data/user/<user>/<package>.
void read_test_environment() {
    std::ifstream cmdline("/proc/self/cmdline", std::ios::binary);
    std::string package;
    std::getline(cmdline, package, '\0');
    package = package.substr(0, package.find(':'));
    if (package.empty() || package.find('/') != std::string::npos) return;
    const std::filesystem::path file = std::filesystem::path("/data/user") / std::to_string(getuid() / 100000u) /
                                       package / "files" / "test-environment.txt";
    std::error_code ec;
    if (!std::filesystem::is_regular_file(file, ec)) return;
    std::ifstream in(file);
    for (std::string line; std::getline(in, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const std::size_t equals = line.find('=');
        if (line.empty() || line[0] == '#' || equals == 0 || equals == std::string::npos) continue;
        setenv(line.substr(0, equals).c_str(), line.substr(equals + 1).c_str(), 1);
    }
}
#endif

// D012_LOG_FILE=<path> sends what the program prints to that file, for a copy
// whose output nothing else collects. Under Proton the path is a Windows one
// (Z:/home/deck/...).
void log_to_named_file() {
    const char *path = std::getenv("D012_LOG_FILE");
    if (path == nullptr || *path == '\0') return;
    std::remove(path);
    print_to(path);
}

// A portable copy set up for online play (settings.ini's network.adhoc or
// online.battle_link) keeps its own log, <data>/logs/D012Native.log, the previous run's in
// D012Native-previous.log: a network battle's report needs both copies' logs,
// and under Proton a console program prints into a console of Wine's own, not
// anywhere a launch option's redirection catches.
void log_online_copy(const std::filesystem::path &data) {
    if (is_set("D012_LOG_FILE")) return;
    try {
        const auto entries = portablekit::install::read_settings_file(data);
        const auto link = entries.find("online.battle_link");
        const auto adhoc = entries.find("network.adhoc");
        const bool online = (link != entries.end() && !link->second.empty()) ||
                            (adhoc != entries.end() && (adhoc->second == "1" || adhoc->second == "true"));
        if (!online) return;
    } catch (const std::exception &) {
        return;
    }
    std::error_code ec;
    std::filesystem::create_directories(data / "logs", ec);
    const std::filesystem::path log = data / "logs" / "D012Native.log";
    std::filesystem::remove(data / "logs" / "D012Native-previous.log", ec);
    std::filesystem::rename(log, data / "logs" / "D012Native-previous.log", ec);
    print_to(log.string());
}

#if !defined(_WIN32)
// A copy whose output nothing reads (see the top of this file) logs to
// <data>/logs/D012Native.log, the previous run's kept as D012Native-previous.log.
void log_when_output_is_lost(const std::filesystem::path &data) {
    if (g_printing_to_log || is_set("D012_LOG_FILE") || is_set("D012_KEEP_OUTPUT")) return;
    const bool steam = is_set("SteamGameId") || is_set("SteamAppId");
    struct stat out{};
    if (fstat(STDOUT_FILENO, &out) == 0 &&
        (isatty(STDOUT_FILENO) || S_ISREG(out.st_mode) || (S_ISFIFO(out.st_mode) && !steam)))
        return;
    std::error_code ec;
    std::filesystem::create_directories(data / "logs", ec);
    const std::filesystem::path log = data / "logs" / "D012Native.log";
    // The last line where the output went before, saying where it goes now.
    std::cout << "[portable] the log is " << log.string() << std::endl;
    std::filesystem::remove(data / "logs" / "D012Native-previous.log", ec);
    std::filesystem::rename(log, data / "logs" / "D012Native-previous.log", ec);
    print_to(log.string());
}
#endif

struct PortableLayout {
    PortableLayout() {
#if defined(PORTABLEKIT_ANDROID_APP)
        read_test_environment();
#endif
        log_to_named_file();
        try {
            apply();
        } catch (const std::exception &e) {
            std::cerr << "[portable] " << e.what() << "\n";
        }
    }

    static void apply() {
        const std::filesystem::path folder = portable::folder();
        std::error_code ec;
        const bool game_folder = !folder.empty() && std::filesystem::is_regular_file(folder / "game" / "EBOOT.ELF", ec);
#if defined(PORTABLEKIT_ANDROID_APP)
        // An app keeps everything in its own storage (install/user_data.cpp);
        // the folder is the APK's libraries.
        const bool portable = false;
#elif defined(D012_INSTALLER_BUILD)
        const bool portable = !folder.empty();
#else
        const bool portable = game_folder;
#endif
#if defined(D012_RELEASE_BUILD)
        const bool no_interpreter = true;
#else
        const bool no_interpreter = portable;
#endif
        if (no_interpreter && !is_set(kNoInterpreter) && !is_set(kInterpreter)) set(kNoInterpreter, "1");
#if defined(PORTABLEKIT_ANDROID_APP) && defined(D012_INSTALLER_BUILD)
        // The player's app: the overlay libraries the phone compiled, with
        // main.so in the app's game-code folder.
        if (!is_set(kOverlayDir)) set(kOverlayDir, utf8(d012::game_code::directory() / "overlays"));
        if (!is_set(kNoInterpreter) && !is_set(kInterpreter)) set(kNoInterpreter, "1");
#endif
        if (!portable) return;

        if (game_folder && !is_set(kGameDir)) set(kGameDir, utf8(folder / "game"));
        if (!is_set(kDataDir)) set(kDataDir, utf8(folder / "data"));
        const std::string data = std::getenv(kDataDir);
        std::filesystem::create_directories(std::filesystem::path(std::u8string(data.begin(), data.end())), ec);
#if defined(D012_INSTALLER_BUILD) && defined(_WIN32)
        log_to_file_without_console(std::filesystem::path(std::u8string(data.begin(), data.end())) / "logs");
#endif
        log_online_copy(std::filesystem::path(std::u8string(data.begin(), data.end())));
#if !defined(_WIN32)
        log_when_output_is_lost(std::filesystem::path(std::u8string(data.begin(), data.end())));
#endif
        if (!is_set(kMemoryStickDir))
            set(kMemoryStickDir, utf8(std::filesystem::path(std::u8string(data.begin(), data.end())) / "ms0"));
#if defined(D012_INSTALLER_BUILD)
        if (!is_set(kOverlayDir)) set(kOverlayDir, utf8(d012::game_code::directory() / "overlays"));
#endif
        const char *game = std::getenv(kGameDir);
        std::cout << "[portable] game " << (game != nullptr ? game : "<data dir>") << ", data " << data << ", memory stick "
                  << std::getenv(kMemoryStickDir) << ", interpreter " << (is_set(kNoInterpreter) ? "off" : "on")
                  << std::endl;
    }
};

const PortableLayout layout;

} // namespace

std::filesystem::path log_file() { return g_log_file; }

} // namespace d012::portable
