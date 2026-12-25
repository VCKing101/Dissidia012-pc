// The installer build's compile step: `D012Native --compile-game` makes the
// game's code on the player's PC from their own disc, with the recompiler and
// the compiler the installer ships, and puts it in game-code/ beside the
// program, where host/d012_game_code.cpp loads it. It is the C++ form of the
// developer pipeline's generate step (tools/port/setup/build.py and
// tools/port/overlay_meta.py), so the installer needs no Python, CMake or Git.
//
//   D012Native --compile-game [--iso PATH] [--opt N] [--jobs N] [--force] [--keep-work] [--launcher-progress]
//
// The Android app runs the same steps on the phone (run_in_app(), from
// host/d012_device_compile.cpp): its paths are the app's own (find_paths),
// and clang compiles for --target=aarch64-linux-android29 with the Android
// parts in toolchain/android/sysroot (bionic's headers and link stubs,
// libc++) and the compiler-rt builtins in clang's own lib/clang/<N>/lib/
// folder, all built from source by tools/port/android_runtime.sh.
//
// --keep-work leaves game-code.new/ (the C++ and the objects), for comparing
// with the developer pipeline's output.
//
// The folder it works in is the program's own (the portable layout of
// host/d012_portable.cpp):
//
//   data/EBOOT.ELF          the decrypted executable `--install <iso>` made,
//                           and data/settings.ini naming the disc image (or
//                           game/EBOOT.ELF and game/disc.iso: D012_GAME_DIR)
//   psp_recomp.exe          the recompiler
//   toolchain/bin/clang++   llvm-mingw, trimmed; on Linux clang and lld with
//                           a sysroot that clang++.cfg beside it names
//                           (D012_TOOLCHAIN_DIR names another;
//                           D012_RECOMPILER another recompiler)
//   sdk/                    the three headers the game's code includes, the
//                           two entry-point templates, dispatch-calls.txt and
//                           d012_math.cpp
//   game-code/              the result: main.dll, overlays/*.dll, key.txt
//                           (main.so, overlays/*.so on Linux)
//   dissidia012.png         on Linux, the disc's ICON0.PNG, for the menu entry
//
// Steps: the three overlays and LIBSUPPREACC.PRX are read from the disc and
// checked by SHA-256; each overlay's identity (base, size, FNV-1a 64 of its
// first 4,096 bytes, the PRX relocated to its load address with PortableKit's
// own loader) names its corpus, as overlay_meta.py does; psp_recomp runs five
// times (the dispatch-call rows of port/config/dispatch-calls.txt passed to
// each); clang compiles every unit, in parallel, and links main.dll and one
// library per overlay. Every library links on its own (-static): the game's
// code reaches the program only through the corpus ABI. Each also gets the
// port's own sinf, cosf, asinf, log2f and exp2f (d012_math.cpp), so its maths
// round alike on every machine, as the program's do; linked on its own, it
// would take the C runtime's (docs/port/communication-mode.md, section 13). The result is built
// in game-code.new/ and replaces game-code/ only when everything succeeded.
//
// key.txt holds two SHA-256 keys, so the installer can run this after every
// update and only a change to the game's code compiles again:
//
//   line 1     the input key: everything the code is made from (the inputs'
//              hashes, the recompiler, the compiler, the sdk/ files, the
//              optimisation level and the ABI versions). When it matches, the
//              run stops after reading the disc, in about a second.
//   source=    the source key: everything clang and the linker are given (each
//              file psp_recomp wrote and the entry points beside it, the sdk/
//              files, the compiler and its flags). When the input key differs
//              but psp_recomp writes the same C++ as before (a new recompiler
//              whose changes are to the runtime it shares with the program, not
//              to the code it writes), the libraries stand and only key.txt is
//              rewritten: the run costs the five recompiles only (64 s
//              against 3 min 31 s for a whole compile, 10 November 2026).
//
// A key.txt of 0.7.0 or before has the first line only, so the first update
// from one compiles in full.
//
// When the C++ does change, only the parts (units) that changed compile:
// game-code-cache/ beside the program keeps every part's object under the
// SHA-256 of what it is made from (the tools, the flags, its library's headers
// and its own source), and the libraries are linked from it. A new compiler,
// sdk/ or set of flags compiles every part again. Each object is flushed to
// the disk before it takes its name in the cache (compile_parts); one that is
// a file of zeros counts as missing (parts_to_compile); and a library whose
// link fails with objects from the cache compiles those again and links once
// more (link_parts). A PC that crashed during a compile could leave objects of
// zeros there, which every later compile reused, failing to link with
// "undefined symbol" (a player's report, 18 December 2026).
//
// Progress goes to stdout and to game-code-status.txt beside the program
// (key=value lines: state running|done|failed, step, done, total, message),
// which the installer's wizard reads; the tools' output goes to
// game-code-build.log.
//
// MIT licence; see port/README.md.

#include "app_paths.hpp"
#include "corpus_library.hpp"
#include "d012_disc_mod.hpp"
#include "d012_linux_setup.hpp"
#include "d012_mod_scan.hpp"
#include "d012_portable.hpp"
#include "d012_update_install.hpp"
#include "install/installer.hpp"
#include "install/user_data.hpp"
#include "kernel/iso_image.hpp"
#include "overlay_module.hpp"
#include "patched_edition.hpp"
#include "profile.hpp"

#include "psprecomp/corpus_abi.hpp"
#include "psprecomp/elf32.hpp"
#include "psprecomp/guest_memory.hpp"
#include "psprecomp/sha256.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <initializer_list>
#include <iostream>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#else
#include <dlfcn.h>
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
#endif

namespace d012::compile_game {
namespace {

namespace fs = std::filesystem;

constexpr std::uint32_t kMainBase = 0x08804000u;
constexpr std::uint32_t kPrxBase = 0x09B81000u;  // where host/d012_prx.cpp loads LIBSUPPREACC.PRX
constexpr std::uint32_t kHashWindow = 4096u;     // overlay_meta.py's default identity window

// The game's code as this system loads it (PortableKit's host/corpus_library.cpp).
#if defined(_WIN32)
constexpr const char *kLibrary = ".dll";
constexpr const char *kRecompiler = "psp_recomp.exe";
#elif defined(__APPLE__)
constexpr const char *kLibrary = ".dylib";
constexpr const char *kRecompiler = "psp_recomp";
#else
constexpr const char *kLibrary = ".so";
constexpr const char *kRecompiler = "psp_recomp";
#endif

struct DiscFile {
    const char *path;
    const char *name;  // the corpus's name
    const char *sha256;
};

// The disc's files the game's code is made from besides the executable, as in
// tools/port/setup/game.py.
constexpr DiscFile kDiscFiles[] = {
    {"PSP_GAME/USRDIR/DATA/OVL_MENU_APP.ELF", "menu",
     "f021f96fa05da5907563a28c232966aa8a344526d6b8bdee728053ec75224d0a"},
    {"PSP_GAME/USRDIR/DATA/OVL_BATTLE_APP.ELF", "battle",
     "1f96cfb3be771ff6e94741ae3916fab340df74e36ede07ca39545d015f4c49dc"},
    {"PSP_GAME/USRDIR/DATA/OVL_EXTRA_APP.ELF", "extra",
     "f6b7be5e15c28774985417f1ec2c64f6655e79cc3c9dce7600fa7f6bacabca01"},
    {"PSP_GAME/USRDIR/DATA/MODULE/LIBSUPPREACC.PRX", "suppreacc",
     "aed4d30f80b1e83561bdfdff4ddfc47dead5b29694be314e253bee69f61f8778"},
};

struct Options {
    fs::path iso;
    bool android = false;  // the Android app's code (run_in_app)
    int opt = 1;
    unsigned jobs = 0;
    bool force = false;
    bool keep_work = false;
    // --prepare: RecompLauncher runs the setup, so progress is printed as "progress <0 to 1> <text>".
    bool launcher = false;
    // Stop once the input key is known: run() returns 0 when the game's code
    // is up to date and kNeedsCompile when it is not (the Android app asks
    // before it shows its progress screen).
    bool check_only = false;
};

constexpr int kNeedsCompile = 3;

// Told each step and percentage, besides stdout and the status file (the
// Android app's progress screen).
std::function<void(const std::string &message, unsigned percent)> g_listener;

// Asked before each recompile, each part and each link: true stops the
// compile there (the player cancelled it on the setup's screens). Called from
// the compile's worker threads too. Parts already compiled stay in the cache,
// so the next run goes on from them.
std::function<bool()> g_stop;

constexpr const char *kStopped = "Cancelled.";

bool stop_asked() { return g_stop && g_stop(); }

struct Paths {
    fs::path folder, game_dir, eboot, iso, recompiler, compiler, sdk, out, work, status, log;
    fs::path android_sysroot, android_builtins;  // in the Android app
    fs::path cache;  // each part's object, by what it is made from (compile step)
    fs::path mac_sdk;  // on a Mac: the SDK of Apple's tools
};

// clang's target for the Android app: arm64, Android 10 (API 29).
constexpr const char *kAndroidTarget = "aarch64-linux-android29";
constexpr const char *kAndroidBuiltinsDir = "aarch64-unknown-linux-android29";

// The oldest macOS the app runs on, as PortableKit's release script marks it
// (packaging/sources.sh, MACOS_DEPLOYMENT_TARGET).
[[maybe_unused]] constexpr const char *kMacTarget = "-mmacosx-version-min=13.0";

const char *library_extension(const Options &options) {
    return options.android ? ".so" : kLibrary;
}

struct Error : std::runtime_error {
    using std::runtime_error::runtime_error;
};

std::string text(const fs::path &path) {
    const std::u8string u = path.u8string();
    return {u.begin(), u.end()};
}

fs::path path_of(const char *utf8) {
    return fs::path(std::u8string(utf8, utf8 + std::char_traits<char>::length(utf8)));
}

std::string hex32(std::uint32_t value) {
    char buffer[11];
    std::snprintf(buffer, sizeof buffer, "0x%08X", value);
    return buffer;
}

std::vector<std::uint8_t> read_all(const fs::path &path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw Error("cannot read " + text(path));
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

void write_all(const fs::path &path, std::string_view data) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out.write(data.data(), static_cast<std::streamsize>(data.size()));
    if (!out) throw Error("cannot write " + text(path));
}

// Writes a file's bytes through to the disk. A compiled part is renamed to its
// key in the cache only after this: when a PC shuts down or crashes, the file
// system can keep a renamed file's name and size but not its bytes, which then
// read as zeros, and the linker takes a file of zeros for an object with
// nothing in it ("undefined symbol" for everything the part defines). A file
// that cannot be flushed is kept all the same, as before; a damaged one is
// found before the next compile (parts_to_compile) or at the link
// (link_parts).
void flush_to_disk(const fs::path &file) {
#if defined(_WIN32)
    const HANDLE handle = CreateFileW(file.wstring().c_str(), GENERIC_WRITE,
                                      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                      FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE) return;
    FlushFileBuffers(handle);
    CloseHandle(handle);
#else
    const int fd = ::open(file.c_str(), O_RDONLY);
    if (fd < 0) return;
    ::fsync(fd);
    ::close(fd);
#endif
}

// Progress, for the console and for the wizard, which reads the lines
// "[compile-game] <percent>% <message>" from stdout (or polls the status
// file). The percentage weighs the four steps by their measured share of a
// compile: the disc 2%, psp_recomp 25%, clang 70%, linking 3%.
class Progress {
public:
    Progress(fs::path status, bool launcher) : status_(std::move(status)), launcher_(launcher) {}

    void step(const std::string &name, unsigned total) {
        const std::lock_guard<std::mutex> guard(lock_);
        if (!step_.empty()) start_ += kWeights[std::min<std::size_t>(index_++, std::size(kWeights) - 1)];
        step_ = name;
        done_ = 0;
        total_ = total;
        print_locked();
        write_locked("running", name);
    }
    void advance() {
        const std::lock_guard<std::mutex> guard(lock_);
        ++done_;
        if (total_ <= 20 || done_ % 4 == 0 || done_ == total_) print_locked();
        write_locked("running", step_);
    }
    void finish(const std::string &state, const std::string &message) {
        const std::lock_guard<std::mutex> guard(lock_);
        if (state == "done") start_ = 100, done_ = total_ = 0;
        print_line(message);
        write_locked(state, message);
    }

    // Where the current step is, to come back to after within().
    struct Mark {
        std::string step;
        unsigned done = 0, total = 0;
    };
    // Work inside the current step under its own name and count, with the
    // percentage held where it is: the parts a failed link compiles again.
    Mark within(const std::string &name, unsigned total) {
        const std::lock_guard<std::mutex> guard(lock_);
        Mark mark{step_, done_, total_};
        held_ = percent();
        step_ = name;
        done_ = 0;
        total_ = total;
        print_locked();
        write_locked("running", name);
        return mark;
    }
    void back_to(const Mark &mark) {
        const std::lock_guard<std::mutex> guard(lock_);
        held_.reset();
        step_ = mark.step;
        done_ = mark.done;
        total_ = mark.total;
        print_locked();
        write_locked("running", step_);
    }

private:
    static constexpr unsigned kWeights[] = {2u, 25u, 70u, 3u};

    unsigned percent() const {
        if (held_) return *held_;
        const unsigned weight = kWeights[std::min<std::size_t>(index_, std::size(kWeights) - 1)];
        return std::min(100u, start_ + (total_ == 0 ? 0u : weight * done_ / total_));
    }
    void print_locked() {
        std::string text = step_;
        if (total_ > 1) text += " (" + std::to_string(done_) + "/" + std::to_string(total_) + ")";
        print_line(text);
    }
    void print_line(const std::string &text) const {
        if (g_listener) g_listener(text, percent());
        if (!launcher_) {
            std::cout << "[compile-game] " << percent() << "% " << text << std::endl;
            return;
        }
        // The launcher's setup screen shows --install's share first (see prepare() below), then this.
        const double fraction = (kInstallShare + (1.0 - kInstallShare) * percent() / 100.0);
        char number[16];
        std::snprintf(number, sizeof number, "%.3f", fraction);
        std::cout << "progress " << number << " " << text << std::endl;
    }
    void write_locked(const std::string &state, const std::string &message) {
        std::ostringstream body;
        body << "state=" << state << "\npercent=" << percent() << "\nstep=" << step_ << "\ndone=" << done_
             << "\ntotal=" << total_ << "\nmessage=" << message << "\n";
        const fs::path partial = status_.string() + ".partial";
        std::error_code ec;
        {
            std::ofstream out(partial, std::ios::binary | std::ios::trunc);
            out << body.str();
        }
        fs::rename(partial, status_, ec);
    }

    static constexpr double kInstallShare = 0.05;

    fs::path status_;
    bool launcher_ = false;
    std::mutex lock_;
    std::string step_;
    unsigned done_ = 0, total_ = 0;
    std::size_t index_ = 0;
    unsigned start_ = 0;  // the percentage the current step starts at
    std::optional<unsigned> held_;  // within()
};

// Runs a program and waits; its output is appended to `log`. Returns the exit
// status, or -1 when it could not start.
int run_program(const std::vector<std::string> &argv, const fs::path &log) {
#if defined(_WIN32)
    auto widen = [](const std::string &s) {
        std::wstring w(static_cast<std::size_t>(MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0)), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w.data(), static_cast<int>(w.size()));
        w.pop_back();
        return w;
    };
    // The command line as the C runtime parses it back: quotes around each
    // argument, backslashes doubled only before a quote.
    std::wstring line;
    for (const std::string &arg : argv) {
        if (!line.empty()) line += L' ';
        line += L'"';
        const std::wstring w = widen(arg);
        std::size_t slashes = 0;
        for (const wchar_t c : w) {
            if (c == L'\\') {
                ++slashes;
                continue;
            }
            line.append(c == L'"' ? slashes * 2 + 1 : slashes, L'\\');
            slashes = 0;
            line += c;
        }
        line.append(slashes * 2, L'\\');
        line += L'"';
    }
    SECURITY_ATTRIBUTES inherit{sizeof inherit, nullptr, TRUE};
    HANDLE out = CreateFileW(log.wstring().c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit,
                             OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    STARTUPINFOW startup{};
    startup.cb = sizeof startup;
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = INVALID_HANDLE_VALUE;
    startup.hStdOutput = out;
    startup.hStdError = out;
    PROCESS_INFORMATION process{};
    // Below normal priority keeps the PC responsive while every core compiles.
    const BOOL started = CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE,
                                        CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS, nullptr, nullptr, &startup,
                                        &process);
    if (out != INVALID_HANDLE_VALUE) CloseHandle(out);
    if (!started) return -1;
    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return static_cast<int>(code);
#else
    std::vector<char *> args;
    for (const std::string &arg : argv) args.push_back(const_cast<char *>(arg.c_str()));
    args.push_back(nullptr);
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_addopen(&actions, 1, log.c_str(), O_WRONLY | O_CREAT | O_APPEND, 0644);
    posix_spawn_file_actions_adddup2(&actions, 1, 2);
    pid_t pid = 0;
    const int failed = posix_spawn(&pid, args[0], &actions, nullptr, args.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    if (failed != 0) return -1;
    int status = 0;
    waitpid(pid, &status, 0);
    return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
#endif
}

// run_program with the command line and the output in the build log.
int run_logged(const std::vector<std::string> &argv, const Paths &paths) {
    {
        std::ofstream log(paths.log, std::ios::app);
        log << "\n$";
        for (const std::string &arg : argv) log << " " << arg;
        log << "\n";
    }
    return run_program(argv, paths.log);
}

void run_checked(const std::vector<std::string> &argv, const Paths &paths, const std::string &what) {
    const int code = run_logged(argv, paths);
    if (code == -1) throw Error("cannot start " + argv.front() + " (" + what + ")");
    if (code != 0) throw Error(what + " failed (exit code " + std::to_string(code) + "); see " + text(paths.log));
}

std::uint64_t fnv1a64(const std::uint8_t *data, std::size_t size) {
    std::uint64_t value = 0xCBF29CE484222325ull;
    for (std::size_t i = 0; i < size; ++i) value = (value ^ data[i]) * 0x100000001B3ull;
    return value;
}

// An overlay as the game has it in memory: its load address and bytes.
struct Image {
    std::uint32_t base{};
    std::vector<std::uint8_t> bytes;
};

Image load_image(const fs::path &file) {
    const psprecomp::Elf32Image elf = psprecomp::Elf32Image::from_file(file);
    Image image;
    if (elf.is_psp_prx()) {
        // Relocated to its load address, as the game sees it.
        std::uint32_t end = 0;
        for (const auto &segment : elf.segments())
            if (segment.type == 1u) end = std::max(end, segment.vaddr + segment.memory_size);
        psprecomp::GuestMemory memory;
        (void)elf.load_and_relocate(memory, kPrxBase);
        image.base = kPrxBase;
        image.bytes.resize(end);
        memory.copy_out(kPrxBase, image.bytes);
        return image;
    }
    // A Dissidia overlay: one PT_LOAD at the overlay window, type 0xFFA8.
    const psprecomp::ElfSegment *load = nullptr;
    for (const auto &segment : elf.segments())
        if (segment.type == 1u) {
            if (load != nullptr) throw Error(text(file) + " has more than one loadable segment");
            load = &segment;
        }
    if (elf.type() != 0xFFA8u || load == nullptr) throw Error(text(file) + " is not an overlay this port knows");
    image.base = load->vaddr;
    image.bytes.assign(elf.bytes().begin() + load->offset, elf.bytes().begin() + load->offset + load->file_size);
    image.bytes.resize(load->memory_size, 0u);
    return image;
}

std::vector<std::string> dispatch_calls(const std::string &dispatch_text, const std::string &name) {
    std::vector<std::string> args;
    std::istringstream lines(dispatch_text);
    std::string line;
    while (std::getline(lines, line)) {
        std::istringstream words(line.substr(0, line.find('#')));
        std::string who, address;
        if (words >> who >> address && who == name) args.insert(args.end(), {"--dispatch-call", address});
    }
    return args;
}

std::string replace_all(std::string text, const std::string &from, const std::string &to) {
    for (std::size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + to.size()))
        text.replace(at, from.size(), to);
    return text;
}

unsigned default_jobs() {
    const unsigned cpus = std::max(1u, std::thread::hardware_concurrency());
    std::uint64_t memory = 0;
#if defined(_WIN32)
    MEMORYSTATUSEX status{};
    status.dwLength = sizeof status;
    if (GlobalMemoryStatusEx(&status)) memory = status.ullTotalPhys;
#else
    const long pages = sysconf(_SC_PHYS_PAGES), page = sysconf(_SC_PAGE_SIZE);
    if (pages > 0 && page > 0) memory = std::uint64_t(pages) * std::uint64_t(page);
#endif
    // A unit's clang took under 1 GB at -O1; leave room for the rest of the PC.
    const unsigned by_memory = memory == 0 ? cpus : static_cast<unsigned>(std::max<std::uint64_t>(1, memory / (1536ull << 20)));
    return std::max(1u, std::min(cpus, by_memory));
}

#if defined(__APPLE__)
// The compiler and the SDK of Apple's developer tools: the Command Line Tools,
// or Xcode when that is the one chosen. The port may not ship either.
// xcode-select only answers; running clang++ or xcrun from /usr/bin instead
// opens macOS's install window when there are no tools.
void find_apple_tools(Paths &p) {
    std::string folder;
    if (std::FILE *answer = popen("/usr/bin/xcode-select -p 2>/dev/null", "r"); answer != nullptr) {
        char buffer[1024];
        while (std::fgets(buffer, sizeof buffer, answer) != nullptr) folder += buffer;
        pclose(answer);
    }
    while (!folder.empty() && (folder.back() == '\n' || folder.back() == '/')) folder.pop_back();
    if (folder.empty()) return;
    const fs::path tools = path_of(folder.c_str());
    const std::pair<fs::path, fs::path> places[] = {
        {tools / "usr" / "bin" / "clang++", tools / "SDKs" / "MacOSX.sdk"},
        {tools / "Toolchains" / "XcodeDefault.xctoolchain" / "usr" / "bin" / "clang++",
         tools / "Platforms" / "MacOSX.platform" / "Developer" / "SDKs" / "MacOSX.sdk"},
    };
    std::error_code ec;
    for (const auto &[compiler, sdk] : places)
        if (fs::is_regular_file(compiler, ec) && fs::is_directory(sdk, ec)) {
            p.compiler = compiler;
            p.mac_sdk = sdk;
            return;
        }
}
#endif

Paths find_paths(const Options &options) {
    Paths p;
#if defined(PORTABLEKIT_ANDROID_APP)
    // In the Android app: everything in the app's own storage; the programs
    // (libclang.so, liblld.so, libpsp_recomp.so) in its native library folder,
    // which is where executable_directory() is, the only place Android runs
    // programs from (android_device_compile.cpp links clang++ and ld.lld to
    // them in toolchain/bin).
    p.folder = portablekit::install::user_data_directory();
#else
    p.folder = portable::folder();
#endif
    // The executable and the disc image as the game finds them: a game/
    // folder when D012_GAME_DIR names one (game/disc.iso), otherwise what
    // `--install <iso>` set up in the data directory (host/d012_portable.cpp).
    if (const char *game_dir = std::getenv("D012_GAME_DIR"); game_dir != nullptr && *game_dir != '\0') {
        p.game_dir = path_of(game_dir);
        p.eboot = p.game_dir / "EBOOT.ELF";
        p.iso = p.game_dir / "disc.iso";
    } else {
        p.game_dir = portablekit::install::user_data_directory();
        p.eboot = p.game_dir / "EBOOT.ELF";
        if (const auto installation = portablekit::install::find_installation(p.game_dir)) {
            p.eboot = installation->executable;
            p.iso = installation->disc_image;
        }
    }
    if (!options.iso.empty()) p.iso = options.iso;
    const char *recompiler = std::getenv("D012_RECOMPILER");
#if defined(PORTABLEKIT_ANDROID_APP)
    p.recompiler = portablekit::executable_directory() / "libpsp_recomp.so";
#else
    p.recompiler = recompiler != nullptr && *recompiler != '\0' ? path_of(recompiler)
                                                                 : portablekit::executable_directory() / kRecompiler;
#endif
    const char *toolchain = std::getenv("D012_TOOLCHAIN_DIR");
    const fs::path toolchain_dir = toolchain != nullptr && *toolchain != '\0' ? path_of(toolchain) : p.folder / "toolchain";
#if defined(_WIN32)
    p.compiler = toolchain_dir / "bin" / "clang++.exe";
#elif defined(__APPLE__)
    find_apple_tools(p);
#else
    p.compiler = toolchain_dir / "bin" / "clang++";
#endif
#if defined(PORTABLEKIT_ANDROID_APP)
    p.sdk = toolchain_dir / "sdk";
    // Where host/d012_game_code.cpp loads it from.
    const std::string out = "game-code";
#else
    p.sdk = p.folder / "sdk";
#if defined(__APPLE__)
    // An app carries it in Contents/Resources, beside Contents/MacOS.
    p.sdk = portablekit::executable_directory() / "sdk";
    if (const fs::path resources = portablekit::executable_directory().parent_path() / "Resources" / "sdk";
        p.folder != portablekit::executable_directory())
        p.sdk = resources;
#endif
    const std::string out = "game-code";
#endif
    p.out = p.folder / out;
    p.work = p.folder / (out + ".new");
    p.status = p.folder / (out + "-status.txt");
    p.cache = p.folder / (out + "-cache");
    p.log = p.folder / (out + "-build.log");
    if (options.android) {
        p.android_sysroot = toolchain_dir / "android" / "sysroot";
        // In clang's own folder, lib/clang/<major>/lib/<target>/, where
        // the driver looks for it.
        std::error_code ec;
        for (const auto &entry : fs::directory_iterator(toolchain_dir / "lib" / "clang", ec)) {
            const fs::path file = entry.path() / "lib" / kAndroidBuiltinsDir / "libclang_rt.builtins.a";
            if (fs::is_regular_file(file, ec)) p.android_builtins = file;
        }
    }
    return p;
}

// The programs and sdk/, which a compile needs whatever it makes.
void check_tools(const Paths &p) {
    std::error_code ec;
#if defined(__APPLE__)
    if (p.compiler.empty()) {
        const char *launcher = std::getenv("RECOMPLAUNCHER");
        const bool launched = launcher != nullptr && std::string_view(launcher) == "1";
        throw Error(std::string("Apple's Command Line Tools are not installed. Open Terminal, type xcode-select "
                                "--install and press Return. When they have installed, ") +
                    (launched ? "press Set Up again" : "start the game again"));
    }
#endif
    for (const fs::path &tool : {p.recompiler, p.compiler})
        if (!fs::is_regular_file(tool, ec)) throw Error(text(tool) + " is missing; reinstall the port");
    for (const char *name : {"corpus_module.cpp.in", "overlay_module.cpp.in", "dispatch-calls.txt", "d012_math.cpp"})
        if (!fs::is_regular_file(p.sdk / name, ec)) throw Error(text(p.sdk / name) + " is missing; reinstall the port");
}

void check_inputs(const Paths &p) {
    std::error_code ec;
    if (!fs::is_regular_file(p.eboot, ec))
        throw Error("the decrypted executable is missing (" + text(p.eboot) + "): run --install <your ISO> first");
    if (p.iso.empty()) throw Error("the disc image is not known; pass --iso <your ULUS10566 or ULES01505 .iso>");
    if (psprecomp::sha256_file(p.eboot) != portablekit::game().executable_sha256)
        throw Error(text(p.eboot) + " is not the v1.00 executable this port is made for");
    if (p.iso.empty() || !fs::is_regular_file(p.iso, ec))
        throw Error("the disc image is not known; pass --iso <your ULUS10566 or ULES01505 .iso>");
    check_tools(p);
    if (!p.android_sysroot.empty() &&
        (!fs::is_regular_file(p.android_sysroot / "usr" / "include" / "c++" / "v1" / "vector", ec) ||
         p.android_builtins.empty()))
        throw Error("the Android parts of the compiler are missing (" + text(p.android_sysroot.parent_path()) +
                    "); reinstall the port");
}

// What clang is given for each unit, and the linker for each library, besides
// the files' paths.
std::vector<std::string> compile_flags(const Options &options) {
    std::vector<std::string> flags{"-std=c++20", "-O" + std::to_string(options.opt), "-g0", "-fvisibility=hidden",
                                   "-fvisibility-inlines-hidden", "-w", "-DNDEBUG"};
#if defined(_WIN32)
    if (options.android) flags.push_back("-fPIC");
#else
    flags.push_back("-fPIC");
#endif
    // On 64-bit ARM clang fuses a * b + c into one instruction, rounded once,
    // so the phone's battles drift from the x86-64 builds' and online battles
    // part ("Network sync failed"). x86-64 has nothing to fuse into, as for
    // the program (port/CMakeLists.txt).
    if (options.android) flags.push_back("-ffp-contract=off");
#if defined(__APPLE__)
    // The same on a Mac. Apple's clang also takes the maths functions to leave
    // errno alone, and then makes one call to the system's __sincosf_stret of
    // a sinf and a cosf, past the port's own (d012_math.cpp).
    flags.insert(flags.end(), {"-ffp-contract=off", "-fmath-errno", "-arch", "arm64", kMacTarget});
#endif
    return flags;
}

// The target and sysroot in the Android app, given to every clang run but kept
// out of the keys: they name the folder, and the keys name what is in it
// (add_tools).
std::vector<std::string> target_args(const Paths &p) {
    if (!p.mac_sdk.empty()) return {"-isysroot", text(p.mac_sdk)};
    if (p.android_sysroot.empty()) return {};
#if defined(PORTABLEKIT_ANDROID_APP)
    // clang++ is a link to libclang.so: clang then takes its folder, its own
    // headers (../lib/clang/<N>) and ld.lld from the link's path, not the
    // program's.
    return {"-no-canonical-prefixes", std::string("--target=") + kAndroidTarget, "--sysroot=" + text(p.android_sysroot)};
#else
    return {std::string("--target=") + kAndroidTarget, "--sysroot=" + text(p.android_sysroot)};
#endif
}

std::vector<std::string> link_flags(const Options &options) {
    // An Android library links as a Linux one does (below).
    if (options.android)
        return {"-shared", "-fuse-ld=lld", "-static-libgcc", "-static-libstdc++", "-Wl,--exclude-libs,ALL"};
#if defined(_WIN32)
    return {"-shared", "-static", "-static-libgcc", "-static-libstdc++"};
#elif defined(__APPLE__)
    // The C++ runtime is macOS's own, for the program too. Apple's linker
    // signs what it makes for this Mac.
    return {"-dynamiclib", "-arch", "arm64", kMacTarget};
#else
    // Its C++ runtime linked in and kept to itself, as PortableKit links a
    // release's overlay libraries (cmake/PortableKit.cmake).
    return {"-shared", "-fuse-ld=lld", "-static-libgcc", "-static-libstdc++", "-Wl,--exclude-libs,ALL"};
#endif
}

// The files under a folder, by their paths relative to it with '/' between
// names, in name order: the same list on every system and file system.
std::vector<std::pair<std::string, fs::path>> files_under(const fs::path &folder) {
    std::vector<std::pair<std::string, fs::path>> files;
    for (const auto &entry : fs::recursive_directory_iterator(folder))
        if (entry.is_regular_file()) {
            const std::u8string relative = fs::relative(entry.path(), folder).generic_u8string();
            files.emplace_back(std::string(relative.begin(), relative.end()), entry.path());
        }
    std::sort(files.begin(), files.end());
    return files;
}

std::string sha256_text(const std::string &text) {
    return psprecomp::sha256_bytes(std::span(reinterpret_cast<const std::uint8_t *>(text.data()), text.size()));
}

// The compiler, its configuration and sdk/, which both keys name.
void add_tools(std::ostringstream &key, const Paths &p) {
    key << "compiler=" << psprecomp::sha256_file(p.compiler) << "\n";
    // On Linux the compiler's target and sysroot come from the configuration
    // file beside it (tools/port/linux_toolchain.sh).
    std::error_code config_ec;
    if (const fs::path config = fs::path(p.compiler).concat(".cfg"); fs::is_regular_file(config, config_ec))
        key << "compiler-config=" << psprecomp::sha256_file(config) << "\n";
    for (const auto &[name, path] : files_under(p.sdk)) key << "sdk " << name << "=" << psprecomp::sha256_file(path) << "\n";
    // Apple's SDK by the file that names its version.
    if (!p.mac_sdk.empty()) key << "mac-sdk=" << psprecomp::sha256_file(p.mac_sdk / "SDKSettings.json") << "\n";
    if (!p.android_sysroot.empty()) {
        key << "target=" << kAndroidTarget << "\nandroid-builtins=" << psprecomp::sha256_file(p.android_builtins)
            << "\n";
        for (const auto &[name, path] : files_under(p.android_sysroot))
            key << "android-sysroot " << name << "=" << psprecomp::sha256_file(path) << "\n";
    }
}

// The input key: everything the game's code is made from, as one SHA-256.
std::string code_key(const Paths &p, const Options &options, const std::vector<std::string> &disc_hashes) {
    std::ostringstream key;
    key << "corpus-abi=" << psprecomp::kCorpusAbiVersion << "\noverlay-abi=" << portablekit::kOverlayAbiVersion
        << "\nopt=" << options.opt << "\neboot=" << portablekit::game().executable_sha256 << "\n";
    for (const std::string &hash : disc_hashes) key << "disc=" << hash << "\n";
    key << "recompiler=" << psprecomp::sha256_file(p.recompiler) << "\n";
    add_tools(key, p);
    // Android's flags as well: 0.7.2's lacked -ffp-contract=off, so a phone
    // with code compiled before compiles it again. The PC and Linux keys stay
    // as they were, and their updates still skip the compile.
    if (options.android) {
        key << "flags";
        for (const std::string &flag : compile_flags(options)) key << " " << flag;
        key << "\n";
    }
    return sha256_text(key.str());
}

// One C++ file clang compiles, its object kept in the cache under the SHA-256
// of everything it is made from.
struct Part {
    fs::path source;
    fs::path include;  // its library's headers, if any
    fs::path object;   // in the cache, by its key
};

struct Library {
    std::string name;  // main.dll, or overlays/<prefix>.dll (.so on Linux)
    fs::path generated;
    std::vector<std::string> include_dirs;
    std::vector<Part> parts;
};

// The source key: everything clang and the linker are given, as one SHA-256.
// The same C++ compiled by the same compiler with the same flags and headers
// is the same code, whatever wrote the C++.
std::string source_key(const Paths &p, const Options &options, const std::vector<Library> &libraries) {
    std::ostringstream key;
    key << "corpus-abi=" << psprecomp::kCorpusAbiVersion << "\noverlay-abi=" << portablekit::kOverlayAbiVersion
        << "\ncompile";
    for (const std::string &flag : compile_flags(options)) key << " " << flag;
    key << "\nlink";
    for (const std::string &flag : link_flags(options)) key << " " << flag;
    key << "\n";
    add_tools(key, p);
    for (const Library &library : libraries) {
        key << "library " << library.name << "\n";
        for (const auto &[name, path] : files_under(library.generated))
            key << "  " << name << "=" << psprecomp::sha256_file(path) << "\n";
    }
    return sha256_text(key.str());
}

// game-code/key.txt: the input key on its first line, then source=<the
// source key> (none in a key.txt of 0.7.0 or before).
struct StoredKeys {
    std::string input, source;
};

StoredKeys read_keys(const fs::path &file) {
    StoredKeys keys;
    std::ifstream in(file);
    std::string line;
    for (bool first = true; std::getline(in, line); first = false) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (first) keys.input = line;
        else if (line.rfind("source=", 0) == 0) keys.source = line.substr(7);
    }
    return keys;
}

std::string keys_text(const std::string &input, const std::string &source) {
    return input + "\nsource=" + source + "\n";
}

// A line of this run's own in game-code-build.log, among the tools' output.
void note(const Paths &p, const std::string &line) {
    std::ofstream log(p.log, std::ios::app);
    log << "\n[compile-game] " << line << "\n";
}

// The parts whose objects are not in the cache: missing, or a file of zeros,
// which is removed. Versions up to 0.10.2 kept objects without flushing them
// (flush_to_disk), so a PC that crashed after one of their compiles could keep
// such files. Most of them fail the link (link_parts), but not every one:
// without d012_math.cpp's, a library links with the C runtime's maths.
std::vector<const Part *> parts_to_compile(const Paths &p, const std::vector<const Part *> &parts) {
    std::vector<const Part *> missing;
    std::size_t zeros = 0;
    for (const Part *part : parts) {
        {
            std::ifstream in(part->object, std::ios::binary);
            char head[4] = {};
            if (in && in.read(head, sizeof head) && std::any_of(std::begin(head), std::end(head), [](char c) {
                    return c != 0;
                }))
                continue;
            if (in.is_open()) ++zeros;
        }
        std::error_code ec;
        fs::remove(part->object, ec);
        missing.push_back(part);
    }
    if (zeros != 0)
        note(p, std::to_string(zeros) + " parts in the cache were files of zeros: compiling them again");
    return missing;
}

// Compiles the parts, `jobs` at a time, each into the cache: written under
// another name, flushed to the disk, then renamed to its key, so an object
// under its key is always a whole one. clang's output for the nth part goes
// to <logs>/<prefix><n>.log, kept when it fails. Throws on the first part that
// fails, or when the compile is stopped.
void compile_parts(const Paths &p, const Options &options, const std::vector<const Part *> &parts, unsigned jobs,
                   const fs::path &logs, const std::string &prefix, Progress &progress) {
    const std::string compiler = text(p.compiler);
    const std::string sdk_include = text(p.sdk / "include");
    std::vector<std::string> flags = target_args(p);
    for (const std::string &flag : compile_flags(options)) flags.push_back(flag);
    std::atomic<std::size_t> next{0};
    std::atomic<bool> failed{false};
    std::string failure;
    std::mutex failure_lock;
    std::vector<std::thread> workers;
    for (unsigned j = 0; j < std::min<std::size_t>(jobs, parts.size()); ++j)
        workers.emplace_back([&] {
            for (std::size_t i = next++; i < parts.size() && !failed && !stop_asked(); i = next++) {
                const Part &part = *parts[i];
                const fs::path partial = fs::path(part.object).concat(".partial");
                std::vector<std::string> args{compiler};
                args.insert(args.end(), flags.begin(), flags.end());
                args.insert(args.end(), {"-I", sdk_include});
                if (!part.include.empty()) args.insert(args.end(), {"-I", text(part.include)});
                args.insert(args.end(), {"-c", text(part.source), "-o", text(partial)});
                const fs::path log = logs / (prefix + std::to_string(i) + ".log");
                int code = run_program(args, log);
                if (code == 0) {
                    flush_to_disk(partial);
                    std::error_code rename_ec;
                    fs::rename(partial, part.object, rename_ec);
                    if (rename_ec) code = -1;
                }
                if (code != 0) {
                    const std::lock_guard<std::mutex> guard(failure_lock);
                    if (!failed.exchange(true))
                        failure = "compiling " + text(part.source.filename()) + " failed (exit code " +
                                  std::to_string(code) + "); see " + text(log);
                    return;
                }
                std::error_code remove_ec;
                fs::remove(log, remove_ec);
                progress.advance();
            }
        });
    for (std::thread &worker : workers) worker.join();
    if (failed) throw Error(failure);
    if (stop_asked()) throw Error(kStopped);
}

// Links a library from its parts' objects, listed in the response file `rsp`.
// When the link fails and some of the objects came from the cache rather than
// from `compiled` (this run's compile), those are compiled again and the
// library links once more: a cached object can be damaged in ways
// parts_to_compile does not see (part of a file lost to a crash, or a failing
// disk), and every compile after would reuse it and fail the same way.
// Returns how many parts it compiled again.
std::size_t link_parts(const Paths &p, const Options &options, const std::string &what,
                       const std::vector<const Part *> &parts, const std::set<fs::path> &compiled, const fs::path &rsp,
                       const fs::path &output, unsigned jobs, const fs::path &logs, Progress &progress) {
    {
        std::ofstream out(rsp, std::ios::binary);
        for (const Part *part : parts) {
            std::string name = text(part->object);
            std::replace(name.begin(), name.end(), '\\', '/');
            out << '"' << name << "\"\n";
        }
    }
    std::vector<std::string> args{text(p.compiler)};
    const std::vector<std::string> target = target_args(p);
    args.insert(args.end(), target.begin(), target.end());
    for (const std::string &flag : link_flags(options)) args.push_back(flag);
    args.insert(args.end(), {"-o", text(output), "@" + text(rsp)});
    if (stop_asked()) throw Error(kStopped);
    int code = run_logged(args, p);
    std::vector<const Part *> cached;
    for (const Part *part : parts)
        if (!compiled.contains(part->object)) cached.push_back(part);
    std::size_t again = 0;
    if (code != 0 && code != -1 && !cached.empty()) {
        note(p, what + " failed with " + std::to_string(cached.size()) +
                    " of its parts from the cache: compiling those again");
        for (const Part *part : cached) {
            std::error_code remove_ec;
            fs::remove(part->object, remove_ec);
        }
        const auto mark = progress.within("Compiling " + std::to_string(cached.size()) + " parts again",
                                          static_cast<unsigned>(cached.size()));
        compile_parts(p, options, cached, jobs, logs, "again", progress);
        progress.back_to(mark);
        again = cached.size();
        code = run_logged(args, p);
    }
    if (code == -1) throw Error("cannot start " + args.front() + " (" + what + ")");
    if (code != 0) throw Error(what + " failed (exit code " + std::to_string(code) + "); see " + text(p.log));
    return again;
}

// --check-compiler: makes a small library the way the game's code is made
// (the same tools, flags and link) and loads it, without a disc. It answers
// whether this computer can make the game's code, and whether that code's
// floating point is the same as everywhere else: online play and replays need
// it bit for bit. For tests on a system nobody here can play on.
int check_compiler(const Options &options) {
    // The hash the library below gives on x86-64, Windows and Linux.
    constexpr std::uint64_t kExpected = 0xD2281D5A6F565BFAull;
    const Paths p = find_paths(options);
    const fs::path work = p.folder / "compiler-check";
    Progress progress(p.folder / "compiler-check-status.txt", false);
    try {
        check_tools(p);
        std::error_code ec;
        fs::remove_all(work, ec);
        fs::create_directories(work);
        Paths here = p;
        here.log = work / "build.log";
        write_all(work / "check.cpp",
                  "#include \"psprecomp/corpus_abi.hpp\"\n#include <cmath>\n#include <cstdint>\n#include <vector>\n"
                  "#if defined(_WIN32)\n#define D012_EXPORT __declspec(dllexport)\n#else\n#define D012_EXPORT "
                  "__attribute__((visibility(\"default\")))\n#endif\n"
                  "extern \"C\" D012_EXPORT std::uint32_t portablekit_corpus_abi_version() { return "
                  "psprecomp::kCorpusAbiVersion; }\n"
                  "extern \"C\" D012_EXPORT std::uint64_t d012_check() {\n"
                  "    std::vector<float> results;\n"
                  "    for (int i = -20000; i < 20000; ++i) {\n"
                  "        const float x = static_cast<float>(i) * 0.00317f;\n"
                  "        const float s = std::sin(x), c = std::cos(x);\n"
                  "        results.insert(results.end(), {s, c, s * x + c, c * x - s * s, std::sqrt(x * x + s),\n"
                  "                                       std::exp2(s), std::asin(s), std::log2(x * x + 1.0f)});\n"
                  "    }\n"
                  "    std::uint64_t hash = 0xCBF29CE484222325ull;\n"
                  "    for (const float f : results)\n"
                  "        hash = (hash ^ (f != f ? 0x7FC00000u : std::bit_cast<std::uint32_t>(f))) * "
                  "0x100000001B3ull;\n"
                  "    return hash;\n}\n");
        const std::vector<Part> parts{{work / "check.cpp", {}, work / "check.o"},
                                      {p.sdk / "d012_math.cpp", {}, work / "math.o"}};
        std::vector<const Part *> all;
        std::set<fs::path> compiled;
        for (const Part &part : parts) {
            all.push_back(&part);
            compiled.insert(part.object);
        }
        progress.step("Compiling a test library", static_cast<unsigned>(all.size()));
        compile_parts(here, options, all, 2, work, "p", progress);
        const fs::path library = work / (std::string("check") + library_extension(options));
        link_parts(here, options, "linking the test library", all, compiled, work / "check.rsp", library, 1, work,
                   progress);
#if defined(_WIN32)
        const HMODULE handle = LoadLibraryW(library.wstring().c_str());
        if (handle == nullptr) throw Error("the test library does not load: error " + std::to_string(GetLastError()));
        const auto symbol = [&](const char *name) { return reinterpret_cast<void *>(GetProcAddress(handle, name)); };
#else
        void *const handle = dlopen(library.c_str(), RTLD_NOW | RTLD_LOCAL);
        if (handle == nullptr) throw Error(std::string("the test library does not load: ") + dlerror());
        const auto symbol = [&](const char *name) { return dlsym(handle, name); };
#endif
        const auto version = reinterpret_cast<std::uint32_t (*)()>(symbol("portablekit_corpus_abi_version"));
        const auto check = reinterpret_cast<std::uint64_t (*)()>(symbol("d012_check"));
        if (version == nullptr || check == nullptr) throw Error("the test library does not export its functions");
        if (version() != psprecomp::kCorpusAbiVersion) throw Error("the test library is of another corpus ABI");
        const std::uint64_t hash = check();
        char line[96];
        std::snprintf(line, sizeof line, "floating point %016llx, expected %016llx",
                      static_cast<unsigned long long>(hash), static_cast<unsigned long long>(kExpected));
        std::cout << "[check-compiler] " << text(p.compiler) << "\n[check-compiler] " << line << std::endl;
        if (hash != kExpected) throw Error("the test library's floating point is not the same as on other systems");
        progress.finish("done", "This computer can make the game's code.");
        return 0;
    } catch (const std::exception &e) {
        progress.finish("failed", e.what());
        return 1;
    }
}

int run(const Options &options) {
    const Paths p = find_paths(options);
    Progress progress(p.status, options.launcher);
    const auto started = std::chrono::steady_clock::now();
    try {
        check_inputs(p);
        std::error_code ec;
        fs::remove(p.log, ec);

        // 1. The disc's files.
        progress.step("Reading the overlays from your disc", std::size(kDiscFiles));
        fs::remove_all(p.work, ec);
        fs::create_directories(p.work / "disc", ec);
        std::vector<std::string> disc_hashes;
        std::vector<fs::path> disc_paths;
        {
            portablekit::IsoImage disc(p.iso);
            for (const DiscFile &file : kDiscFiles) {
                const auto entry = disc.find(file.path);
                if (!entry || entry->directory) throw Error(std::string("the disc has no ") + file.path);
                std::vector<std::uint8_t> bytes(entry->size);
                if (disc.read(std::uint64_t(entry->lba) * portablekit::IsoImage::kSectorSize, bytes) != bytes.size())
                    throw Error(std::string("cannot read ") + file.path + " from the disc");
                const std::string hash = psprecomp::sha256_bytes(bytes);
                if (hash != file.sha256)
                    throw Error(std::string(file.path) + " on the disc is not the v1.00 file (SHA-256 " +
                                hash + ")");
                const fs::path target = p.work / "disc" / fs::path(file.path).filename();
                write_all(target, std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()));
                disc_hashes.push_back(hash);
                disc_paths.push_back(target);
                progress.advance();
            }
#if !defined(_WIN32)
            // The menu entry's icon, the disc's own (the Linux setup carries
            // none of the game's, tools/port/linux_setup/AppRun); not needed,
            // so a disc without it is no error.
            if (const auto icon = disc.find("PSP_GAME/ICON0.PNG"); icon && !icon->directory) {
                std::vector<std::uint8_t> bytes(icon->size);
                if (disc.read(std::uint64_t(icon->lba) * portablekit::IsoImage::kSectorSize, bytes) == bytes.size())
                    write_all(p.folder / "dissidia012.png",
                              std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()));
            }
#endif
        }

        const std::string key = code_key(p, options, disc_hashes);
        StoredKeys stored;
        if (!options.force && fs::is_regular_file(p.out / (std::string("main") + library_extension(options)), ec))
            stored = read_keys(p.out / "key.txt");
        if (!stored.input.empty() && stored.input == key) {
            note(p, "the input key matches game-code/key.txt: nothing to do");
            fs::remove_all(p.work, ec);
            progress.finish("done", "The game's code is already compiled and up to date.");
            return 0;
        }
        if (options.check_only) {
            fs::remove_all(p.work, ec);
            return kNeedsCompile;
        }

        // 2. The C++ code, from psp_recomp.
        const auto bytes = read_all(p.sdk / "dispatch-calls.txt");
        const std::string dispatch(bytes.begin(), bytes.end());
        const std::string recompiler = text(p.recompiler);
        std::vector<Library> libraries;
        progress.step("Recompiling the game's code to C++", 1 + std::size(kDiscFiles));
        {
            Library main{std::string("main") + library_extension(options), p.work / "generated", {}, {}};
            std::vector<std::string> args{recompiler, text(p.eboot), "--auto", text(main.generated), hex32(kMainBase)};
            const auto rows = dispatch_calls(dispatch, "main");
            args.insert(args.end(), rows.begin(), rows.end());
            if (stop_asked()) throw Error(kStopped);
            run_checked(args, p, "psp_recomp for the main executable");
            const auto entry = read_all(p.sdk / "corpus_module.cpp.in");
            write_all(main.generated / "main_module.cpp", std::string_view(reinterpret_cast<const char *>(entry.data()), entry.size()));
            libraries.push_back(std::move(main));
            progress.advance();
        }
        const auto template_bytes = read_all(p.sdk / "overlay_module.cpp.in");
        const std::string overlay_template(template_bytes.begin(), template_bytes.end());
        for (std::size_t i = 0; i < std::size(kDiscFiles); ++i) {
            const Image image = load_image(disc_paths[i]);
            const std::uint32_t code_size = std::min<std::uint32_t>(
                kHashWindow - portablekit::kOverlayHeaderBytes,
                static_cast<std::uint32_t>(image.bytes.size()) - portablekit::kOverlayHeaderBytes);
            const std::uint64_t hash = fnv1a64(image.bytes.data(), portablekit::kOverlayHeaderBytes + code_size);
            char prefix[64];
            std::snprintf(prefix, sizeof prefix, "ovl%08X_%s_%016llX", image.base, kDiscFiles[i].name,
                          static_cast<unsigned long long>(hash));
            char hash_text[24];
            std::snprintf(hash_text, sizeof hash_text, "0x%016llX", static_cast<unsigned long long>(hash));
            Library overlay{std::string("overlays/") + prefix + library_extension(options), p.work / "overlays" / prefix,
                            {}, {}};
            std::vector<std::string> args{recompiler, text(disc_paths[i]), "--auto", text(overlay.generated),
                                          hex32(image.base), "--prefix", prefix};
            const auto rows = dispatch_calls(dispatch, kDiscFiles[i].name);
            args.insert(args.end(), rows.begin(), rows.end());
            if (stop_asked()) throw Error(kStopped);
            run_checked(args, p, std::string("psp_recomp for the ") + kDiscFiles[i].name + " overlay");
            std::string entry = overlay_template;
            entry = replace_all(entry, "@PORTABLEKIT_OVERLAY_PREFIX@", prefix);
            entry = replace_all(entry, "@PORTABLEKIT_OVERLAY_BASE@", hex32(image.base));
            entry = replace_all(entry, "@PORTABLEKIT_OVERLAY_SIZE@", std::to_string(image.bytes.size()));
            entry = replace_all(entry, "@PORTABLEKIT_OVERLAY_CODE_SIZE@", std::to_string(code_size));
            entry = replace_all(entry, "@PORTABLEKIT_OVERLAY_HASH@", hash_text);
            entry = replace_all(entry, "@PORTABLEKIT_OVERLAY_NAME@", kDiscFiles[i].name);
            write_all(overlay.generated / (std::string(prefix) + "_module.cpp"), entry);
            overlay.include_dirs.push_back(text(overlay.generated));
            libraries.push_back(std::move(overlay));
            progress.advance();
        }

        // 3. The C++ as the existing game-code/ was compiled from: its
        // libraries stand, and only key.txt changes.
        const std::string source = source_key(p, options, libraries);
        if (!stored.source.empty() && stored.source == source &&
            std::all_of(libraries.begin(), libraries.end(), [&](const Library &library) {
                std::error_code exists_ec;
                return fs::is_regular_file(p.out / library.name, exists_ec);
            })) {
            const fs::path partial = p.out / "key.txt.partial";
            write_all(partial, keys_text(key, source));
            fs::rename(partial, p.out / "key.txt", ec);
            if (ec) throw Error("cannot write " + text(p.out / "key.txt") + ": " + ec.message());
            note(p, "the input key changed but the source key matches game-code/key.txt: the C++ is unchanged, "
                    "so the libraries stand");
            if (!options.keep_work) fs::remove_all(p.work, ec);
            progress.finish("done", "The game's code is already compiled and up to date.");
            return 0;
        }
        note(p, stored.source.empty() ? "no source key in game-code/key.txt: compiling"
                                      : "the source key differs from game-code/key.txt: compiling");

        // 4. Compile every unit that changed, in parallel. Each unit's object
        // is kept in the cache (game-code-cache/), named by the SHA-256 of
        // everything it is made from: the tools and flags (add_tools,
        // compile_flags), its library's headers and its own source. A unit
        // whose key is there is not compiled again, so an update that changes
        // a few of the C++ files psp_recomp writes compiles those few and
        // links. The cache keeps exactly the objects of the last compile.
        fs::create_directories(p.work / "objects", ec);
        fs::create_directories(p.cache, ec);
        std::string unit_base;
        {
            std::ostringstream base;
            base << "corpus-abi=" << psprecomp::kCorpusAbiVersion << "\ncompile";
            for (const std::string &flag : compile_flags(options)) base << " " << flag;
            base << "\n";
            add_tools(base, p);
            unit_base = base.str();
        }
        for (Library &library : libraries) {
            std::vector<fs::path> sources;
            std::ostringstream headers;
            for (const auto &[name, path] : files_under(library.generated)) {
                if (path.extension() == ".cpp") sources.push_back(path);
                else headers << "header " << name << "=" << psprecomp::sha256_file(path) << "\n";
            }
            std::sort(sources.begin(), sources.end());
            sources.push_back(p.sdk / "d012_math.cpp");
            const std::string library_base = unit_base + headers.str();
            for (const fs::path &source : sources) {
                const std::string unit_key =
                    sha256_text(library_base + "unit " + text(source.filename()) + "=" + psprecomp::sha256_file(source));
                library.parts.push_back({source, library.generated, p.cache / (unit_key + ".o")});
            }
        }
        std::vector<const Part *> all;
        for (const Library &library : libraries)
            for (const Part &part : library.parts) all.push_back(&part);
        const std::size_t total = all.size();
        const std::vector<const Part *> to_compile = parts_to_compile(p, all);
        note(p, std::to_string(total - to_compile.size()) + " of " + std::to_string(total) +
                    " parts unchanged since the last compile (in " + text(p.cache) + ")");
        const unsigned jobs = options.jobs != 0 ? options.jobs : default_jobs();
        progress.step(to_compile.size() == total
                          ? "Compiling the game's code (" + std::to_string(total) + " parts, " +
                                std::to_string(jobs) + " at a time)"
                          : "Compiling the game's code (" + std::to_string(to_compile.size()) + " of " +
                                std::to_string(total) + " parts changed)",
                      static_cast<unsigned>(to_compile.size()));
        compile_parts(p, options, to_compile, jobs, p.work / "objects", "u", progress);

        // 5. Link: every library on its own, with its own C++ runtime. A
        // library whose link fails with parts from the cache compiles those
        // again and links once more (link_parts).
        progress.step("Linking the game's code", static_cast<unsigned>(libraries.size()));
        fs::create_directories(p.work / "result" / "overlays", ec);
        std::set<fs::path> compiled;
        for (const Part *part : to_compile) compiled.insert(part->object);
        std::size_t compiled_again = 0;
        for (const Library &library : libraries) {
            std::vector<const Part *> parts;
            for (const Part &part : library.parts) parts.push_back(&part);
            compiled_again += link_parts(p, options, "linking " + library.name, parts, compiled,
                                         p.work / "objects" / (fs::path(library.name).stem().string() + ".rsp"),
                                         p.work / "result" / library.name, jobs, p.work / "objects", progress);
            progress.advance();
        }
        write_all(p.work / "result" / "key.txt", keys_text(key, source));

        // 6. Replace game-code/ with the result.
        const fs::path old = fs::path(p.out).concat(".old");
        fs::remove_all(old, ec);
        if (fs::exists(p.out, ec)) {
            fs::rename(p.out, old, ec);
            if (ec) throw Error("cannot replace " + text(p.out) + " (is the game running?): " + ec.message());
        }
        fs::rename(p.work / "result", p.out, ec);
        if (ec) throw Error("cannot move the result to " + text(p.out) + ": " + ec.message());
        fs::remove_all(old, ec);
        if (!options.keep_work) fs::remove_all(p.work, ec);
        // The cache keeps this compile's objects only.
        {
            std::vector<fs::path> used;
            for (const Library &library : libraries)
                for (const Part &part : library.parts) used.push_back(part.object);
            std::sort(used.begin(), used.end());
            std::vector<fs::path> stale;
            for (const auto &entry : fs::directory_iterator(p.cache, ec))
                if (!std::binary_search(used.begin(), used.end(), entry.path())) stale.push_back(entry.path());
            for (const fs::path &path : stale) fs::remove(path, ec);
        }
        const auto seconds =
            std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - started).count();
        const std::size_t made = std::min(total, to_compile.size() + compiled_again);
        const std::string parts = made == total ? std::to_string(total) + " parts"
                                                : std::to_string(made) + " of " + std::to_string(total) +
                                                      " parts compiled";
        progress.finish("done", "The game's code is compiled (" + parts + " in " + std::to_string(seconds / 60) +
                                    " min " + std::to_string(seconds % 60) + " s).");
        return 0;
    } catch (const std::exception &e) {
        progress.finish("failed", e.what());
        return 1;
    }
}

// ---- A disc mod's own code (PortableKit's host/patched_edition.hpp) -------
//
// While a disc mod plays, each unit of the game's code the mod patches runs
// interpreted until it is compiled, and its patch goes into learned.txt in the
// mod's code folder (data/disc-mods/<mod>.code/): "# edition <identity>", then
// one line per patch, `<key> <region>|<first> <address>=<word> ...`, where
// <region> is "main" or "overlay <the release overlay corpus's hash>". This
// compiles each into variants.<dll|so> beside it: the release's executable or
// overlay with that one patch applied, psp_recomp --prefix --only for that
// unit (self-contained units, a few hundred milliseconds), clang, and a table
// PortableKit reads (portablekit_variants). Two patches of one unit go into
// separate images. compiled.txt holds the key of what the library was made
// from (learned.txt and the tools), so a start compiles again only when the
// mod has learned something new or the program's tools changed; each unit's
// object is kept in cache/ by everything it is made from.
//
// A module line is code of the mod's own, which the release has nothing for:
// all of its image (module_*.bin beside learned.txt) is compiled, each unit
// under the module's key.

using LearnedPatch = mod_scan::Patch;

struct LearnedCode : mod_scan::List {
    std::string text;  // the file, for the key
};

LearnedCode read_learned(const fs::path &file) {
    const auto bytes = read_all(file);
    LearnedCode learned;
    learned.text.assign(bytes.begin(), bytes.end());
    static_cast<mod_scan::List &>(learned) = mod_scan::read_list(learned.text);
    if (learned.edition.empty()) throw Error(text(file) + " names no edition");
    return learned;
}

// The mod's own code, kept as it is in memory, as an executable psp_recomp
// reads: one loaded segment, all of it .text.
void write_module_file(const fs::path &to, std::uint32_t base, const std::vector<std::uint8_t> &code) {
    constexpr std::uint32_t kSections = 0x100u, kNames = 0x1C0u, kCode = 0x200u;
    constexpr std::string_view names("\0.text\0.shstrtab\0", 17u);
    const std::uint32_t size = static_cast<std::uint32_t>(code.size());
    std::string file(kCode, '\0');
    const auto put = [&](std::size_t at, std::uint32_t value, unsigned bytes) {
        for (unsigned i = 0; i < bytes; ++i) file[at + i] = static_cast<char>(value >> (8u * i) & 0xFFu);
    };
    const auto put_words = [&](std::size_t at, std::initializer_list<std::uint32_t> values) {
        for (const std::uint32_t value : values) put(at, value, 4u), at += 4u;
    };
    file.replace(0u, 7u, std::string_view("\x7F" "ELF\1\1\1", 7u));
    put(16u, 2u, 2u);  // an executable
    put(18u, 8u, 2u);  // MIPS
    put_words(20u, {1u, base, 52u, kSections, 0x10A23001u});  // the last: the PSP's processor
    std::size_t at = 40u;
    for (const std::uint32_t value : {52u, 32u, 1u, 40u, 3u, 2u}) put(at, value, 2u), at += 2u;
    put_words(52u, {1u, kCode, base, base, size, size, 7u, 16u});
    put_words(kSections + 40u, {1u, 1u, 6u, base, kCode, size, 0u, 0u, 16u, 0u});
    put_words(kSections + 80u, {7u, 3u, 0u, 0u, kNames, static_cast<std::uint32_t>(names.size()), 0u, 0u, 1u, 0u});
    file.replace(kNames, names.size(), names);
    file.append(reinterpret_cast<const char *>(code.data()), code.size());
    write_all(to, file);
}

// The release's file a region's code was compiled from, and how psp_recomp
// is given it.
struct RegionSource {
    fs::path file;
    std::uint32_t base{};
    std::string dispatch_name;  // its rows of dispatch-calls.txt
};

// The file with words of its loaded image replaced, by their guest addresses.
void write_patched_file(const fs::path &from, const fs::path &to,
                        const std::vector<std::pair<std::uint32_t, std::uint32_t>> &words) {
    std::vector<std::uint8_t> bytes = read_all(from);
    const psprecomp::Elf32Image elf = psprecomp::Elf32Image::from_bytes(bytes, text(from));
    for (const auto &[address, word] : words) {
        bool placed = false;
        for (const auto &segment : elf.segments()) {
            if (segment.type != 1u || address < segment.vaddr || address + 4u > segment.vaddr + segment.file_size)
                continue;
            const std::size_t at = segment.offset + (address - segment.vaddr);
            for (unsigned i = 0; i < 4u; ++i) bytes[at + i] = static_cast<std::uint8_t>(word >> (8u * i));
            placed = true;
            break;
        }
        if (!placed) throw Error("a learned word at " + hex32(address) + " is outside " + text(from));
    }
    write_all(to, std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()));
}

int run_mod(const Options &options, const fs::path &code_dir) {
    Paths p = find_paths(options);
    p.log = code_dir / "compile-build.log";
    Progress progress(code_dir / "compile-status.txt", false);
    const auto started = std::chrono::steady_clock::now();
    try {
        check_inputs(p);
        std::error_code ec;
        const fs::path learned_file = code_dir / "learned.txt";
        if (!fs::is_regular_file(learned_file, ec)) {
            if (options.check_only) return 0;
            throw Error("the mod has learned no code yet (" + text(learned_file) + ")");
        }
        const LearnedCode learned = read_learned(learned_file);
        const fs::path library = code_dir / (std::string("variants") + library_extension(options));
        std::string key;
        {
            std::ostringstream k;
            k << "variants-abi=" << portablekit::kCodeVariantsAbiVersion << "\ncorpus-abi=" << psprecomp::kCorpusAbiVersion
              << "\nopt=" << options.opt << "\neboot=" << portablekit::game().executable_sha256
              << "\nlearned=" << sha256_text(learned.text) << "\nrecompiler=" << psprecomp::sha256_file(p.recompiler)
              << "\n";
            add_tools(k, p);
            if (options.android) {
                k << "flags";
                for (const std::string &flag : compile_flags(options)) k << " " << flag;
                k << "\n";
            }
            key = sha256_text(k.str());
        }
        {
            std::ifstream stored(code_dir / "compiled.txt");
            std::string line;
            if (!options.force && std::getline(stored, line) && line == key && fs::is_regular_file(library, ec)) {
                progress.finish("done", "The mod's code is already compiled.");
                return 0;
            }
        }
        if (options.check_only) return kNeedsCompile;
        fs::remove(p.log, ec);
        const fs::path work = code_dir / "work";
        fs::remove_all(work, ec);
        fs::create_directories(work, ec);

        // 1. The release's files the patches were learned against.
        progress.step("Reading the game's code from your disc", 1u + static_cast<unsigned>(std::size(kDiscFiles)));
        std::map<std::string, RegionSource> sources;
        sources["main"] = {p.eboot, kMainBase, "main"};
        progress.advance();
        {
            portablekit::IsoImage disc(p.iso);
            for (const DiscFile &file : kDiscFiles) {
                const auto entry = disc.find(file.path);
                if (!entry || entry->directory) throw Error(std::string("the disc has no ") + file.path);
                std::vector<std::uint8_t> bytes(entry->size);
                if (disc.read(std::uint64_t(entry->lba) * portablekit::IsoImage::kSectorSize, bytes) != bytes.size())
                    throw Error(std::string("cannot read ") + file.path + " from the disc");
                if (psprecomp::sha256_bytes(bytes) != file.sha256)
                    throw Error(std::string(file.path) + " on the disc is not the v1.00 file");
                const fs::path target = work / fs::path(file.path).filename();
                write_all(target, std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()));
                const Image image = load_image(target);
                const std::uint32_t code_size = std::min<std::uint32_t>(
                    kHashWindow - portablekit::kOverlayHeaderBytes,
                    static_cast<std::uint32_t>(image.bytes.size()) - portablekit::kOverlayHeaderBytes);
                const std::uint64_t hash = fnv1a64(image.bytes.data(), portablekit::kOverlayHeaderBytes + code_size);
                char region[40];
                std::snprintf(region, sizeof region, "overlay %016llX", static_cast<unsigned long long>(hash));
                sources[region] = {target, image.base, file.name};
                progress.advance();
            }
        }

        // The mod's own code, whole: patches of it are laid over it below.
        std::vector<const LearnedPatch *> modules;
        for (const LearnedPatch &patch : learned.patches) {
            if (patch.module_size == 0u) continue;
            const fs::path image =
                code_dir / portablekit::patched::module_file(patch.first, std::stoull(patch.key, nullptr, 16));
            if (!fs::is_regular_file(image, ec) || fs::file_size(image, ec) != patch.module_size) {
                note(p, "skipped " + patch.region + ": its image is not there");
                continue;
            }
            const fs::path elf = work / ("module_" + patch.key + ".elf");
            write_module_file(elf, patch.first, read_all(image));
            if (sources.try_emplace(patch.region, RegionSource{elf, patch.first, "module"}).second)
                modules.push_back(&patch);
        }

        // 2. One image per patch of each unit, psp_recomp for those units only.
        std::map<std::string, std::map<std::uint32_t, std::vector<const LearnedPatch *>>> by_region;
        for (const LearnedPatch &patch : learned.patches) {
            if (patch.module_size != 0u) continue;
            if (!sources.contains(patch.region)) {
                note(p, "skipped a patch of " + patch.region + ": not code this port compiles");
                continue;
            }
            by_region[patch.region][patch.first].push_back(&patch);
        }
        struct Image2 {
            std::string region, prefix;
            fs::path elf, generated;
            std::vector<const LearnedPatch *> patches;  // empty: every unit, a module's own code
            const LearnedPatch *module = nullptr;
        };
        std::vector<Image2> images;
        for (const auto &[region, units] : by_region) {
            std::size_t most = 0;
            for (const auto &[first, patches] : units) most = std::max(most, patches.size());
            // "overlay <16 hex>" by the hash, "module <8 hex> <16 hex>" by the key.
            const std::string tag = region == "main" ? std::string("main")
                                    : region.starts_with("module ") ? "m" + region.substr(16, 16)
                                                                    : "o" + region.substr(8, 8);
            for (std::size_t k = 0; k < most; ++k) {
                Image2 image;
                image.region = region;
                image.prefix = "var_" + tag + "_" + std::to_string(k);
                for (const auto &[first, patches] : units)
                    if (patches.size() > k) image.patches.push_back(patches[k]);
                image.elf = work / (image.prefix + ".elf");
                image.generated = work / image.prefix;
                images.push_back(std::move(image));
            }
        }
        for (const LearnedPatch *module : modules) {
            Image2 image;
            image.region = module->region;
            image.prefix = "var_m" + module->key + "_own";
            image.elf = work / (image.prefix + ".elf");
            image.generated = work / image.prefix;
            image.module = module;
            images.push_back(std::move(image));
        }
        const auto dispatch_bytes = read_all(p.sdk / "dispatch-calls.txt");
        const std::string dispatch(dispatch_bytes.begin(), dispatch_bytes.end());
        progress.step("Recompiling the mod's code to C++", static_cast<unsigned>(images.size()));
        struct VariantUnit {
            const LearnedPatch *patch;
            std::uint32_t first;
            fs::path source, generated;
            std::string register_function;
        };
        std::vector<VariantUnit> variant_units;
        for (const Image2 &image : images) {
            const RegionSource &source = sources.at(image.region);
            std::vector<std::pair<std::uint32_t, std::uint32_t>> words;
            std::string only;
            for (const LearnedPatch *patch : image.patches) {
                words.insert(words.end(), patch->words.begin(), patch->words.end());
                only += (only.empty() ? "" : ",") + hex32(patch->first);
            }
            write_patched_file(source.file, image.elf, words);
            std::vector<std::string> args{text(p.recompiler), text(image.elf), "--auto", text(image.generated),
                                          hex32(source.base), "--prefix", image.prefix};
            if (image.module == nullptr) args.insert(args.end(), {"--only", only});
            const auto rows = dispatch_calls(dispatch, source.dispatch_name);
            args.insert(args.end(), rows.begin(), rows.end());
            if (stop_asked()) throw Error(kStopped);
            run_checked(args, p, "psp_recomp for " + image.prefix);
            // Each unit's file, by the first address its registration names.
            std::map<std::uint32_t, std::pair<fs::path, std::string>> written;
            for (const auto &entry : fs::directory_iterator(image.generated)) {
                const std::string name = text(entry.path().filename());
                if (name.rfind("generated_unit_", 0) != 0) continue;
                const auto source_bytes = read_all(entry.path());
                const std::string_view code(reinterpret_cast<const char *>(source_bytes.data()), source_bytes.size());
                const std::string marker = "void register_" + image.prefix + "_unit_";
                const std::size_t at = code.rfind(marker);
                const std::size_t call = at == std::string_view::npos ? at : code.find("register_function(0x", at);
                if (call == std::string_view::npos) continue;
                const std::size_t open = code.find('(', at);
                const std::uint32_t first =
                    static_cast<std::uint32_t>(std::stoul(std::string(code.substr(call + 18, 10)), nullptr, 16));
                written[first] = {entry.path(), std::string(code.substr(at + 5, open - at - 5))};
            }
            if (image.module != nullptr) {
                if (written.empty()) throw Error("psp_recomp made nothing of " + image.region);
                for (const auto &[first, unit] : written)
                    variant_units.push_back({image.module, first, unit.first, image.generated, unit.second});
            }
            for (const LearnedPatch *patch : image.patches) {
                const auto found = written.find(patch->first);
                if (found == written.end())
                    throw Error("psp_recomp made no unit at " + hex32(patch->first) + " for " + image.prefix);
                variant_units.push_back({patch, patch->first, found->second.first, image.generated, found->second.second});
            }
            progress.advance();
        }

        // 3. The table PortableKit reads, as host/corpus_library.hpp lays it out.
        {
            std::ostringstream table;
            table << "// Made by D012Native's mod compile from learned.txt.\n#include \"psprecomp/corpus_abi.hpp\"\n"
                     "#include <cstddef>\n#include <cstdint>\n#if defined(_WIN32)\n#define D012_EXPORT "
                     "__declspec(dllexport)\n#else\n#define D012_EXPORT __attribute__((visibility(\"default\")))\n"
                     "#endif\nnamespace psprecomp {\n";
            std::set<std::string> declared;
            for (const VariantUnit &unit : variant_units)
                if (declared.insert(unit.register_function).second)
                    table << "void " << unit.register_function << "(CorpusRuntime &);\n";
            table << "}\nnamespace {\nstruct CodeVariant {\n    const char *region;\n    std::uint32_t first;\n"
                     "    std::uint64_t key;\n    void (*register_unit)(psprecomp::CorpusRuntime &);\n};\n"
                     "const CodeVariant kVariants[] = {\n";
            for (const VariantUnit &unit : variant_units)
                table << "    {\"" << unit.patch->region << "\", " << hex32(unit.first) << "u, 0x" << unit.patch->key
                      << "ull, &psprecomp::" << unit.register_function << "},\n";
            table << "};\n} // namespace\n"
                     "extern \"C\" D012_EXPORT std::uint32_t portablekit_variants_abi_version() { return "
                  << portablekit::kCodeVariantsAbiVersion
                  << "u; }\n"
                     "extern \"C\" D012_EXPORT std::uint32_t portablekit_corpus_abi_version() { return "
                     "psprecomp::kCorpusAbiVersion; }\n"
                     "extern \"C\" D012_EXPORT const char *portablekit_variants_edition() { return \""
                  << learned.edition
                  << "\"; }\n"
                     "extern \"C\" D012_EXPORT const CodeVariant *portablekit_variants(std::size_t *count) {\n"
                     "    *count = sizeof kVariants / sizeof kVariants[0];\n    return kVariants;\n}\n";
            write_all(work / "variants_table.cpp", table.str());
        }

        // 4. Compile, in parallel, keeping each object in cache/ by its key.
        std::vector<Part> parts;
        const fs::path cache = code_dir / "cache";
        fs::create_directories(cache, ec);
        std::string part_base;
        {
            std::ostringstream base;
            base << "corpus-abi=" << psprecomp::kCorpusAbiVersion << "\ncompile";
            for (const std::string &flag : compile_flags(options)) base << " " << flag;
            base << "\n";
            add_tools(base, p);
            part_base = base.str();
        }
        const auto add_part = [&](const fs::path &source, const fs::path &include) {
            std::string headers;
            if (!include.empty())
                for (const auto &[name, path] : files_under(include))
                    if (path.extension() == ".hpp") headers += "header " + name + "=" + psprecomp::sha256_file(path) + "\n";
            const std::string part_key = sha256_text(part_base + headers + "unit " + text(source.filename()) + "=" +
                                                     psprecomp::sha256_file(source));
            parts.push_back({source, include, cache / (part_key + ".o")});
        };
        for (const VariantUnit &unit : variant_units) add_part(unit.source, unit.generated);
        add_part(work / "variants_table.cpp", {});
        add_part(p.sdk / "d012_math.cpp", {});
        std::vector<const Part *> all;
        for (const Part &part : parts) all.push_back(&part);
        const std::vector<const Part *> to_compile = parts_to_compile(p, all);
        const unsigned jobs = options.jobs != 0 ? options.jobs : default_jobs();
        progress.step("Compiling the mod's code (" + std::to_string(to_compile.size()) + " parts, " +
                          std::to_string(jobs) + " at a time)",
                      static_cast<unsigned>(to_compile.size()));
        compile_parts(p, options, to_compile, jobs, work, "p", progress);

        // 5. Link (parts from the cache compiled again if that fails,
        // link_parts), then put it in place of the old one.
        progress.step("Linking the mod's code", 1u);
        std::set<fs::path> compiled;
        for (const Part *part : to_compile) compiled.insert(part->object);
        const fs::path linked = fs::path(library).concat(".new");
        link_parts(p, options, "linking the mod's code", all, compiled, work / "variants.rsp", linked, jobs, work,
                   progress);
        fs::remove(library, ec);
        fs::rename(linked, library, ec);
        if (ec) throw Error("cannot replace " + text(library) + " (is the game running?): " + ec.message());
        write_all(code_dir / "compiled.txt", key + "\n");
        progress.advance();
        // The cache keeps this compile's objects only.
        {
            std::set<fs::path> used;
            for (const Part &part : parts) used.insert(part.object);
            std::vector<fs::path> stale;
            for (const auto &entry : fs::directory_iterator(cache, ec))
                if (!used.contains(entry.path())) stale.push_back(entry.path());
            for (const fs::path &path : stale) fs::remove(path, ec);
        }
        if (!options.keep_work) fs::remove_all(work, ec);
        const auto seconds =
            std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - started).count();
        progress.finish("done", "The mod's code is compiled (" + std::to_string(variant_units.size()) + " parts in " +
                                    std::to_string(seconds / 60) + " min " + std::to_string(seconds % 60) + " s).");
        return 0;
    } catch (const std::exception &e) {
        progress.finish("failed", e.what());
        return 1;
    }
}

} // namespace

// The release's executable and disc image, as the compile finds them.
std::pair<fs::path, fs::path> release_files() {
    const Paths p = find_paths({});
    return {p.eboot, p.iso};
}

// What run_here and run_in_app return with check_only when the code must be
// made again.
int needs_compile_code() { return kNeedsCompile; }

// A disc mod's code, in this process (host/d012_mod_code.cpp): 0 when it is
// compiled or has nothing to compile; kNeedsCompile with check_only when it
// must compile; 1 when it failed, the reason given to the listener.
int run_mod_code(const std::filesystem::path &code_dir, bool check_only,
                 std::function<void(const std::string &, unsigned)> listener, std::function<bool()> stop) {
    Options options;
#if defined(PORTABLEKIT_ANDROID_APP)
    options.android = true;
#endif
    options.check_only = check_only;
    g_listener = std::move(listener);
    g_stop = std::move(stop);
    const int code = run_mod(options, code_dir);
    g_listener = nullptr;
    g_stop = nullptr;
    return code;
}

#if defined(PORTABLEKIT_ANDROID_APP)
// The Android app's compile (host/d012_device_compile.cpp): the same steps,
// with the app's paths (find_paths). 0: up to date or compiled;
// kNeedsCompile with check_only when it must compile; 1: failed, with the
// reason given to the listener. With `stop` (asked from the workers too, so
// thread-safe), the compile ends when it says so, and the listener is told
// "Cancelled.".
int run_in_app(bool check_only, std::function<void(const std::string &, unsigned)> listener,
               std::function<bool()> stop) {
    Options options;
    options.android = true;
    options.check_only = check_only;
    g_listener = std::move(listener);
    g_stop = std::move(stop);
    const int code = run(options);
    g_listener = nullptr;
    g_stop = nullptr;
    return code;
}
#else
// The same steps as --compile-game, in this process, with the progress given
// to `listener`: for a copy that updated itself from the menu
// (host/d012_update_install.cpp, Linux) and for a copy whose game code was
// never made (host/d012_game_code.cpp, Windows). 0: up to date or compiled;
// kNeedsCompile with check_only when it must compile; 1: failed, with the
// reason given to the listener. With `stop` (asked from the workers too, so
// thread-safe), the compile ends when it says so, and the listener is told
// "Cancelled.".
int run_here(bool check_only, std::function<void(const std::string &, unsigned)> listener,
             std::function<bool()> stop) {
    Options options;
    options.check_only = check_only;
    g_listener = std::move(listener);
    g_stop = std::move(stop);
    const int code = run(options);
    g_listener = nullptr;
    g_stop = nullptr;
    return code;
}

int main(int argc, char **argv) {
    Options options;
    bool compiler_check = false;  // --check-compiler: a test library instead of the game's code
    fs::path mod_code;  // --compile-mod: a disc mod's code folder instead of the game's code
    for (int i = 2; i < argc; ++i) {
        const std::string_view arg = argv[i];
        auto value = [&]() -> const char * {
            if (i + 1 >= argc) {
                std::cerr << "--compile-game: " << arg << " needs a value\n";
                std::exit(2);
            }
            return argv[++i];
        };
        if (arg == "--iso") {
            options.iso = path_of(value());
        } else if (arg == "--opt") {
            options.opt = std::clamp(std::atoi(value()), 0, 3);
        } else if (arg == "--jobs") {
            options.jobs = static_cast<unsigned>(std::max(0, std::atoi(value())));
        } else if (arg == "--force") {
            options.force = true;
        } else if (arg == "--keep-work") {
            options.keep_work = true;
        } else if (arg == "--launcher-progress") {
            options.launcher = true;
        } else if (arg == "--check-compiler") {
            compiler_check = true;
        } else if (arg == "--compile-mod") {
            mod_code = path_of(value());
        } else {
            std::cerr << "--compile-game: unknown option " << arg
                      << "\nusage: D012Native --compile-game [--iso PATH] [--opt N] [--jobs N] [--force] [--keep-work] "
                         "[--launcher-progress] [--check-compiler] [--compile-mod <mod code folder>]\n";
            return 2;
        }
    }
    if (compiler_check) return check_compiler(options);
    if (!mod_code.empty()) return run_mod(options, mod_code);
    return run(options);
}
#endif

} // namespace d012::compile_game

#if !defined(PORTABLEKIT_ANDROID_APP)
// The program's entry point in the installer build: PortableKit's main() is
// compiled as d012_portablekit_main (portablekit_add_game(... HOST_MAIN_NAME)).
int d012_portablekit_main(int argc, char **argv);

namespace {

// PortableKit's main restarts the program on Linux to raise the stack (host/main.cpp, ensure_main_stack), with the
// arguments it was given. Called here with made-up arguments, that restart would become the whole run, so the marker
// that says "already raised" is set around such a call and cleared before the game itself starts.
void set_stack_marker(bool on) {
#if defined(__linux__)
    const std::string marker = portablekit::env_name("STACK_RAISED");
    if (on) setenv(marker.c_str(), "1", 1);
    else unsetenv(marker.c_str());
#else
    (void)on;
#endif
}

// The same path, as the Windows setup compares them (AlreadyInstalledFrom in tools/port/installer/dissidia012.iss):
// both made absolute and normal, and on Windows without regard to case.
bool same_path(const std::filesystem::path &a, const std::filesystem::path &b) {
    std::error_code ec;
    const std::filesystem::path x = std::filesystem::absolute(a, ec).lexically_normal();
    const std::filesystem::path y = std::filesystem::absolute(b, ec).lexically_normal();
#if defined(_WIN32)
    const std::wstring &l = x.native(), &r = y.native();
    return CompareStringOrdinal(l.c_str(), static_cast<int>(l.size()), r.c_str(), static_cast<int>(r.size()), TRUE) ==
           CSTR_EQUAL;
#else
    return x == y;
#endif
}

// True when `--install` has already set up this disc image: data/EBOOT.ELF is there and settings.ini's disc_image
// names this file. Then the install would only decrypt the same executable again.
bool installed_from(const std::string &iso) {
    try {
        const auto installation =
            portablekit::install::find_installation(portablekit::install::user_data_directory());
        return installation && same_path(installation->disc_image, portablekit::install::path_from_utf8(iso));
    } catch (const std::exception &) {
        return false;
    }
}

} // namespace

// The installer's `--install <iso> --in-place`: decrypts the executable and remembers where the disc image is.
// Skipped when that disc image is already the one set up.
static int install_from(char *program, std::string &iso) {
    if (installed_from(iso)) return 0;
    std::vector<char *> install{program, const_cast<char *>("--install"), iso.data(), const_cast<char *>("--in-place"),
                                nullptr};
    set_stack_marker(true);
    const int code = d012_portablekit_main(static_cast<int>(install.size()) - 1, install.data());
    set_stack_marker(false);
    return code;
}

// `D012Native --game <iso>` plays from that disc image wherever it is, for launchers, scripts and Steam shortcuts:
// the setup's first step (skipped when the image is the one already set up), then the game as usual. The game's
// code must already be compiled (the setup, or --prepare, does that). Only this exact form is taken. On Linux the
// game's start may restart the program with the larger stack; it restarts as a plain start, which plays the copy
// just set up.
static int play_from(char *program, std::string iso) {
    const int install_code = install_from(program, iso);
    if (install_code != 0) return install_code;
    std::vector<char *> start{program, nullptr};
    return d012_portablekit_main(1, start.data());
}

// Launcher installs are updated by the launcher, so the game's own check at start, which points to the release
// page and its setup, is turned off the first time. A choice the player makes in the game's options stays.
static void leave_updates_to_the_launcher() {
    try {
        const std::filesystem::path dir = portablekit::install::user_data_directory();
        portablekit::install::SettingsEntries entries = portablekit::install::read_settings_file(dir);
        if (entries.contains("updates.check_at_start")) return;
        entries["updates.check_at_start"] = "0";
        portablekit::install::write_settings_file(dir, entries);
    } catch (const std::exception &e) {
        std::cerr << "--prepare: settings.ini not written for updates.check_at_start: " << e.what() << "\n";
    }
}

// `D012Native --prepare --game <iso>` is the setup RecompLauncher runs without a window (recomplauncher.json,
// "prepare"): the two steps of the installer, `--install <iso> --in-place` and `--compile-game`, one after the other,
// printing "progress <0 to 1> <text>" lines. The first is skipped and the second quick when nothing changed, so it runs again on every change
// of the player's copy. Without --prepare nothing here is reached.
static int prepare(int argc, char **argv) {
    std::string iso;
    for (int i = 2; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--game" && i + 1 < argc) {
            iso = argv[++i];
        } else {
            std::cerr << "usage: " << argv[0] << " --prepare --game <your ULUS10566 or ULES01505 .iso>\n";
            return 2;
        }
    }
    if (iso.empty()) {
        std::cerr << "--prepare needs --game <your ULUS10566 or ULES01505 .iso>\n";
        return 2;
    }
    std::cout << "progress 0.000 Reading your disc and decrypting the game's program" << std::endl;
    const int install_code = install_from(argv[0], iso);
    if (install_code != 0) return install_code;
    leave_updates_to_the_launcher();
    std::vector<char *> compile{argv[0], const_cast<char *>("--compile-game"),
                                const_cast<char *>("--launcher-progress"), nullptr};
    return d012::compile_game::main(static_cast<int>(compile.size()) - 1, compile.data());
}

// A path the program was given. On Windows argv has only the letters of the
// system's own code page; the command line has them all.
static std::filesystem::path path_argument(char **argv, int index) {
#if defined(_WIN32)
    int count = 0;
    if (LPWSTR *wide = CommandLineToArgvW(GetCommandLineW(), &count)) {
        const std::filesystem::path path = index < count ? std::filesystem::path(wide[index]) : std::filesystem::path();
        LocalFree(wide);
        if (!path.empty()) return path;
    }
#endif
    return argv[index];
}

int main(int argc, char **argv) {
    // A restart (an update, Restart now, Set up game data again): the run that
    // started this one ends first (PortableKit's install/installer.hpp).
    portablekit::install::wait_for_previous_run();
    if (argc == 3 && std::string_view(argv[1]) == "--game") return play_from(argv[0], argv[2]);
    if (argc >= 2 && std::string_view(argv[1]) == "--prepare") return prepare(argc, argv);
#if defined(__linux__)
    // The AppImage's setup on the port's own screens (tools/port/linux_setup/AppRun).
    if (argc >= 2 && std::string_view(argv[1]) == "--linux-setup") return d012::linux_setup::main(argc, argv);
#endif
    if (argc >= 2 && std::string_view(argv[1]) == "--compile-game") return d012::compile_game::main(argc, argv);
    // The Windows setup's optional disc mod, after --compile-game.
    if (argc == 3 && std::string_view(argv[1]) == "--prepare-disc-mod")
        return d012::disc_mod::prepare_from_command_line(path_argument(argv, 2));
    // An update that stopped half way is finished before the game's code loads.
    if (argc == 1 && d012::update_install::finish_at_start()) return 0;
    return d012_portablekit_main(argc, argv);
}
#endif
