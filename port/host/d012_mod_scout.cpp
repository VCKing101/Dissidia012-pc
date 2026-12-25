// A hidden start of a modded disc (d012_mod_scout.hpp).
//
// A mod writes part of its changes only once the game runs: hooks its own
// code computes, which no file of the patch holds. PortableKit finds them as
// they take effect (host/patched_edition.hpp) and lists them in learned.txt,
// but only while the game runs. So, before the mod is played, this program
// starts itself once more on the modded disc with nothing to see or hear and
// at full speed. With no input the game goes through its first screens to the
// title and its demo battle, which loads both the menu's and the battle's code
// with the mod's hooks in them.
//
// The hidden start plays from a data folder of its own (settings.ini, the
// executable, an empty memory stick), never the player's, and of the player's
// environment keeps only where the game and its code are. It ends by itself
// kQuietVblanks after the last change it saw, or at kMostVblanks or
// kMostSeconds; whoever started it ends it at kWaitSeconds.
//
// MIT licence; see port/README.md.

#include "d012_mod_scout.hpp"

#include "app_paths.hpp"
#include "install/user_data.hpp"
#include "kernel/kernel.hpp"
#include "patched_edition.hpp"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <fstream>
#include <iostream>
#include <map>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#elif !defined(PORTABLEKIT_ANDROID_APP)
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
#endif

namespace d012::mod_scout {

namespace {

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

constexpr const char *kSwitch = "D012_MOD_SCOUT";
constexpr std::uint64_t kQuietVblanks = 3600u;  // a minute of the game's time
constexpr std::uint64_t kLeastVblanks = 7200u;
constexpr std::uint64_t kMostVblanks = 18000u;
constexpr auto kMostSeconds = std::chrono::seconds(120);
constexpr auto kWaitSeconds = std::chrono::seconds(180);
constexpr const char *kDoneFile = "scout-done.txt";

[[noreturn]] void finish(const char *why, std::uint64_t vblanks) {
    portablekit::patched::report_interpreted();
    std::cout << "[mod scout] done (" << why << ") after " << vblanks << " vblanks: "
              << portablekit::patched::learned_count() << " changes" << std::endl;
    {
        std::ofstream done(portablekit::patched::code_directory() / kDoneFile, std::ios::binary | std::ios::trunc);
        done << portablekit::patched::identity() << "\n";
    }
    std::fflush(nullptr);
    // Nothing here is worth an orderly end: no window, no save, no network.
    std::_Exit(0);
}

void on_vblank() {
    static const Clock::time_point started = Clock::now();
    static std::uint64_t vblanks = 0u, last_change = 0u;
    static std::size_t changes = 0u;
    ++vblanks;
    if (const std::size_t now = portablekit::patched::learned_count(); now != changes) {
        changes = now;
        last_change = vblanks;
        std::cout << "[mod scout] vblank " << vblanks << ": " << changes << " changes" << std::endl;
    }
    if (vblanks >= kLeastVblanks && vblanks - last_change >= kQuietVblanks) finish("nothing new", vblanks);
    if (vblanks >= kMostVblanks) finish("long enough", vblanks);
    if (Clock::now() - started >= kMostSeconds) finish("time", vblanks);
}

#if !defined(PORTABLEKIT_ANDROID_APP)

// The hidden start's environment: this one's without the port's own switches,
// except where the game and its code are, and the switches it needs.
std::map<std::string, std::string> environment(const std::map<std::string, std::string> &own) {
    std::map<std::string, std::string> variables;
    const auto keep = [&](std::string_view name) {
        if (!name.starts_with("D012_") && !name.starts_with("PSPRECOMP_")) return true;
        for (const std::string_view kept : {"D012_GAME_DIR", "D012_GAME_CODE_DIR", "D012_OVERLAY_DIR", "D012_STACK_RAISED"})
            if (name == kept) return true;
        return false;
    };
    const auto take = [&](std::string_view entry) {
        // Windows keeps the drives' folders as "=C:=...".
        const std::size_t equals = entry.find('=', 1u);
        if (equals == std::string_view::npos) return;
        if (keep(entry.substr(0, equals))) variables[std::string(entry.substr(0, equals))] = entry.substr(equals + 1u);
    };
#if defined(_WIN32)
    wchar_t *const block = GetEnvironmentStringsW();
    for (const wchar_t *entry = block; entry != nullptr && *entry != L'\0'; entry += std::wcslen(entry) + 1u) {
        std::string text(static_cast<std::size_t>(WideCharToMultiByte(CP_UTF8, 0, entry, -1, nullptr, 0, nullptr, nullptr)),
                         '\0');
        WideCharToMultiByte(CP_UTF8, 0, entry, -1, text.data(), static_cast<int>(text.size()), nullptr, nullptr);
        text.pop_back();
        take(text);
    }
    if (block != nullptr) FreeEnvironmentStringsW(block);
#else
    for (char **entry = environ; *entry != nullptr; ++entry) take(*entry);
#endif
    for (const auto &[name, value] : own) variables[name] = value;
    return variables;
}

#if defined(_WIN32)
std::wstring wide(const std::string &text) {
    std::wstring out(static_cast<std::size_t>(MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0)), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, out.data(), static_cast<int>(out.size()));
    out.pop_back();
    return out;
}
#endif

#endif

} // namespace

bool running() {
    static const bool on = std::getenv(kSwitch) != nullptr;
    return on;
}

void install() {
    static bool installed = false;
    if (installed || !running()) return;
    installed = true;
    portablekit::kernel().add_vblank_hook(on_vblank);
    // A guest that stops before its next vblank would never come to its end.
    std::thread([] {
        std::this_thread::sleep_for(kMostSeconds + std::chrono::seconds(15));
        std::_Exit(3);
    }).detach();
}

Outcome run(const fs::path &disc, const fs::path &eboot, const fs::path &iso, const fs::path &folder,
            const std::function<bool()> &stop, std::string &why) {
#if defined(PORTABLEKIT_ANDROID_APP)
    // An app cannot start itself a second time.
    (void)disc, (void)eboot, (void)iso, (void)folder, (void)stop;
    why = "not on Android";
    return Outcome::Failed;
#else
    using portablekit::install::path_to_utf8;
    std::error_code ec;
    fs::remove_all(folder, ec);
    const fs::path data = folder / "data", code = folder / "code", log = folder / "scout.log";
    fs::create_directories(data / "ms0", ec);
    fs::create_directories(code, ec);
    fs::copy_file(eboot, data / "EBOOT.ELF", fs::copy_options::overwrite_existing, ec);
    if (ec) {
        why = "cannot write " + path_to_utf8(folder) + ": " + ec.message();
        return Outcome::Failed;
    }
    try {
        portablekit::install::write_settings_file(
            data, {{"disc_image", path_to_utf8(fs::absolute(iso))}, {"updates.check_at_start", "0"},
                   {"discord.show_activity", "0"}, {"network.adhoc", "0"}, {"network.online", "0"}});
    } catch (const std::exception &e) {
        why = e.what();
        return Outcome::Failed;
    }
    const auto variables = environment({{kSwitch, "1"},
                                        {"D012_DATA_DIR", path_to_utf8(data)},
                                        {"D012_MEMORY_STICK_DIR", path_to_utf8(data / "ms0")},
                                        {"D012_PATCHED_DISC", path_to_utf8(disc)},
                                        {"D012_PATCHED_CODE_DIR", path_to_utf8(code)},
                                        {"D012_NO_RENDER", "1"},
                                        {"D012_NO_AUDIO", "1"},
                                        {"D012_UNTHROTTLED", "1"},
                                        {"D012_MSGDIALOG_ANSWERS", "ok"},
                                        {"D012_NO_MOD_CODE_COMPILE", "1"},
                                        {"D012_KEEP_OUTPUT", "1"},
                                        {"D012_TRACE_PATCHED", "1"}});
    const auto started = Clock::now();
    int code_of_end = -1;
    bool cancelled = false, late = false;
    const auto give_up = [&] {
        cancelled = stop && stop();
        late = Clock::now() - started >= kWaitSeconds;
        return cancelled || late;
    };
#if defined(_WIN32)
    std::wstring program(32768u, L'\0');
    program.resize(GetModuleFileNameW(nullptr, program.data(), static_cast<DWORD>(program.size())));
    std::wstring block;
    for (const auto &[name, value] : variables) block += wide(name + "=" + value) + L'\0';
    block += L'\0';
    SECURITY_ATTRIBUTES inherit{sizeof inherit, nullptr, TRUE};
    const HANDLE out = CreateFileW(log.wstring().c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                   &inherit, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    STARTUPINFOW startup{};
    startup.cb = sizeof startup;
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = INVALID_HANDLE_VALUE;
    startup.hStdOutput = out;
    startup.hStdError = out;
    PROCESS_INFORMATION process{};
    std::wstring line = L"\"" + program + L"\"";
    const BOOL began = CreateProcessW(program.c_str(), line.data(), nullptr, nullptr, TRUE,
                                      CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | CREATE_SUSPENDED, block.data(),
                                      fs::path(program).parent_path().c_str(), &startup, &process);
    if (out != INVALID_HANDLE_VALUE) CloseHandle(out);
    if (!began) {
        why = "the hidden start did not begin (error " + std::to_string(GetLastError()) + ")";
        return Outcome::Failed;
    }
    // Ends with this program, however that ends.
    const HANDLE job = CreateJobObjectW(nullptr, nullptr);
    if (job != nullptr) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof limits);
        AssignProcessToJobObject(job, process.hProcess);
    }
    ResumeThread(process.hThread);
    CloseHandle(process.hThread);
    while (WaitForSingleObject(process.hProcess, 100) == WAIT_TIMEOUT)
        if (give_up()) {
            TerminateProcess(process.hProcess, 1);
            WaitForSingleObject(process.hProcess, 5000);
            break;
        }
    DWORD ended = 1;
    GetExitCodeProcess(process.hProcess, &ended);
    code_of_end = static_cast<int>(ended);
    CloseHandle(process.hProcess);
    if (job != nullptr) CloseHandle(job);
#else
#if defined(__APPLE__)
    const fs::path program = portablekit::executable_path();  // no /proc on a Mac
#else
    const fs::path program = fs::read_symlink("/proc/self/exe", ec);
#endif
    std::vector<std::string> entries;
    for (const auto &[name, value] : variables) entries.push_back(name + "=" + value);
    std::vector<char *> block;
    for (std::string &entry : entries) block.push_back(entry.data());
    block.push_back(nullptr);
    std::string name = program.string();
    char *arguments[] = {name.data(), nullptr};
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_addopen(&actions, 0, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen(&actions, 1, log.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    posix_spawn_file_actions_adddup2(&actions, 1, 2);
    pid_t pid = 0;
    const int failed = posix_spawn(&pid, name.c_str(), &actions, nullptr, arguments, block.data());
    posix_spawn_file_actions_destroy(&actions);
    if (failed != 0) {
        why = "the hidden start did not begin (error " + std::to_string(failed) + ")";
        return Outcome::Failed;
    }
    int status = 0;
    while (waitpid(pid, &status, WNOHANG) == 0) {
        if (give_up()) {
            kill(pid, SIGKILL);
            waitpid(pid, &status, 0);
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    code_of_end = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
#endif
    const double seconds = std::chrono::duration<double>(Clock::now() - started).count();
    if (cancelled) return Outcome::Cancelled;
    if (!fs::is_regular_file(code / kDoneFile, ec)) {
        why = late ? "the hidden start did not end in time"
                   : "the hidden start stopped early (" + std::to_string(code_of_end) + ")";
        why += "; see " + path_to_utf8(log);
        return Outcome::Failed;
    }
    std::cout << "[mod code] the hidden start took " << seconds << " s" << std::endl;
    return Outcome::Done;
#endif
}

} // namespace d012::mod_scout
