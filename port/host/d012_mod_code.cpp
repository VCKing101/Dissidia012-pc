// A disc mod's own code, compiled on the player's machine.
//
// A disc mod (d012_disc_mod.cpp) patches some of the game's code. PortableKit
// runs each unit the patch changes on the interpreter until a compiled
// variant of exactly that patch exists, and lists the patch in learned.txt in
// the mod's code folder (data/disc-mods/<mod>.code/; host/patched_edition.hpp).
// So that nobody plays on the interpreter, the list is made before the mod is
// first played (find below):
//
// 1. A hidden start of the modded disc (d012_mod_scout.cpp) lists what the
//    patch holds and what the mod's code changes as it starts, and keeps the
//    code the mod loads for itself.
// 2. The mod's battle and menu code is read for the hooks it writes only
//    later, in a battle (d012_mod_scan.cpp).
// 3. The words of the executable where the mod keeps data are listed in
//    variables.txt, which PortableKit leaves out of its comparison.
//
// Then it is compiled into variants.<dll|so> there (d012_compile_game.cpp,
// run_mod). Both happen when the mod is chosen (d012_disc_mod.cpp), and before
// the game starts for a mod prepared by an earlier version. found.txt says it
// was done, by the mod's identity and kFindVersion. Whatever is missed still
// runs, on the interpreter, is learned as it is played and compiled at the
// next start. On Android there is no hidden start, so there the list comes
// from playing only.
//
// D012_NO_MOD_CODE_COMPILE=1 skips all of it (the mod's code stays
// interpreted); D012_NO_MOD_CODE_FIND=1 skips the finding only.
//
// MIT licence; see port/README.md.

#include "d012_mod_code.hpp"

#include "d012_compile_screens.hpp"
#include "d012_mod_scan.hpp"
#include "d012_mod_scout.hpp"

#include "hle/hle_common.hpp"
#include "install/user_data.hpp"
#include "kernel/iso_image.hpp"
#include "patched_edition.hpp"
#include "profile.hpp"

#include "psprecomp/elf32.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <mutex>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace d012::compile_game {
// d012_compile_game.cpp
int run_mod_code(const std::filesystem::path &code_dir, bool check_only,
                 std::function<void(const std::string &, unsigned)> listener, std::function<bool()> stop);
int needs_compile_code();
std::pair<std::filesystem::path, std::filesystem::path> release_files();
} // namespace d012::compile_game

namespace d012::mod_code {

namespace {

namespace fs = std::filesystem;
using portablekit::install::path_to_utf8;

// Raised when finding finds more, so that mods found by an earlier version
// are looked at again.
constexpr int kFindVersion = 2;
constexpr int kMostTries = 2;  // of a hidden start that fails
constexpr const char *kFoundFile = "found.txt";
constexpr unsigned kFindShare = 15u;     // of 100, of the whole
constexpr double kFindSeconds = 20.0;    // about how long a hidden start takes

// The disc's files with the code that hooks the game as it runs.
constexpr const char *kOverlayFiles[] = {
    "PSP_GAME/USRDIR/DATA/OVL_BATTLE_APP.ELF",
    "PSP_GAME/USRDIR/DATA/OVL_MENU_APP.ELF",
    "PSP_GAME/USRDIR/DATA/OVL_EXTRA_APP.ELF",
};

std::string read_text(const fs::path &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// Written beside it first, so that a crash leaves the old one or the new one.
bool write_text(const fs::path &file, const std::string &text) {
    fs::path partial = file;
    partial += ".new";
    {
        std::ofstream out(partial, std::ios::binary | std::ios::trunc);
        out << text;
        if (!out.flush()) return false;
    }
    std::error_code ec;
    fs::rename(partial, file, ec);
    return !ec;
}

std::string key_of(const mod_scan::Patch &patch) {
    char text[17];
    std::snprintf(text, sizeof text, "%016llX",
                  static_cast<unsigned long long>(portablekit::patched::patch_key(patch.region, patch.first, patch.words)));
    return text;
}

// found.txt: "<version> <tries that failed> <identity>", the tries 0 once it
// is found.
struct Found {
    int version = 0;
    int failed = 0;
    std::string identity;
};

Found read_found(const fs::path &code_dir) {
    Found found;
    std::istringstream(read_text(code_dir / kFoundFile)) >> found.version >> found.failed >> found.identity;
    return found;
}

bool wants_finding(const fs::path &code_dir, const std::string &identity) {
#if defined(PORTABLEKIT_ANDROID_APP)
    (void)code_dir, (void)identity;
    return false;
#else
    if (portablekit::env("NO_MOD_CODE_FIND") != nullptr || mod_scout::running()) return false;
    const Found found = read_found(code_dir);
    if (found.version != kFindVersion || found.identity != identity) return true;
    return found.failed != 0 && found.failed < kMostTries;
#endif
}

void write_found(const fs::path &code_dir, const std::string &identity, int failed) {
    std::error_code ec;
    fs::create_directories(code_dir, ec);
    write_text(code_dir / kFoundFile,
               std::to_string(kFindVersion) + " " + std::to_string(failed) + " " + identity + "\n");
}

std::optional<std::vector<std::uint8_t>> read_disc_file(portablekit::IsoImage &disc, const std::string &path) {
    const auto entry = disc.find(path);
    if (!entry || entry->directory) return std::nullopt;
    std::vector<std::uint8_t> bytes(entry->size);
    if (disc.read(std::uint64_t(entry->lba) * portablekit::IsoImage::kSectorSize, bytes) != bytes.size())
        return std::nullopt;
    return bytes;
}

// The words `elf` loads at [start, start + size); the whole of its first
// loaded segment when `size` is 0.
std::vector<std::uint32_t> loaded_words(const psprecomp::Elf32Image &elf, std::uint32_t &start, std::uint32_t size) {
    for (const auto &segment : elf.segments()) {
        if (segment.type != 1u) continue;
        if (size == 0u) {
            start = segment.vaddr;
            size = segment.file_size;
        }
        if (start < segment.vaddr || std::uint64_t{start} + size > std::uint64_t{segment.vaddr} + segment.file_size) continue;
        const std::size_t at = segment.offset + (start - segment.vaddr);
        if (at + size > elf.bytes().size()) continue;
        std::vector<std::uint32_t> words(size / 4u);
        for (std::size_t i = 0u; i < words.size(); ++i)
            for (unsigned b = 0u; b < 4u; ++b) words[i] |= std::uint32_t{elf.bytes()[at + i * 4u + b]} << (8u * b);
        return words;
    }
    return {};
}

// The executable's code, as PortableKit takes it: its largest executable section.
mod_scan::Code executable_code(const std::vector<std::uint8_t> &now, const fs::path &release) {
    const auto elf = psprecomp::Elf32Image::from_bytes(now, "the mod's executable");
    mod_scan::Code code;
    std::uint32_t size = 0u;
    for (const auto &section : elf.sections())
        if ((section.flags & 4u) != 0u && section.size > size) {
            code.start = section.address;
            size = section.size;
        }
    if (size == 0u) return code;
    code.now = loaded_words(elf, code.start, size);
    code.release = loaded_words(psprecomp::Elf32Image::from_file(release), code.start, size);
    return code;
}

mod_scan::Code overlay_code(portablekit::IsoImage &disc, portablekit::IsoImage &release, const char *path) {
    mod_scan::Code code;
    const auto now = read_disc_file(disc, path), was = read_disc_file(release, path);
    if (!now || !was || *now == *was) return code;
    code.now = loaded_words(psprecomp::Elf32Image::from_bytes(*now, path), code.start, 0u);
    std::uint32_t start = 0u;
    code.release = loaded_words(psprecomp::Elf32Image::from_bytes(*was, path), start, 0u);
    if (start != code.start) code.release.clear();
    return code;
}

// What the hidden start and the reading found, put into the mod's code folder
// beside what playing taught it.
void merge(const fs::path &disc, const fs::path &code_dir, const fs::path &scouted, const fs::path &eboot,
           const fs::path &iso, const portablekit::patched::Edition &edition) {
    mod_scan::List list = mod_scan::read_list(read_text(scouted / "learned.txt"));
    if (list.edition != edition.identity) list = {edition.identity, {}};
    const std::size_t seen = list.patches.size();

    const mod_scan::Code main = executable_code(edition.executable, eboot);
    mod_scan::Uses uses;
    mod_scan::find_uses(main, uses);
    // Its own hooks on itself run as the game starts, where the hidden start sees them.
    uses.written.clear();
    {
        portablekit::IsoImage modded(disc), release(iso);
        for (const char *path : kOverlayFiles) mod_scan::find_uses(overlay_code(modded, release, path), uses);
    }
    const std::set<std::uint32_t> variables = mod_scan::variables(main, uses.data);
    const auto without_data = [&](std::vector<mod_scan::Patch> &patches) {
        for (mod_scan::Patch &patch : patches) {
            if (patch.region != "main") continue;
            if (std::erase_if(patch.words, [&](const auto &word) { return variables.contains(word.first); }) != 0u)
                patch.key = key_of(patch);
        }
        std::erase_if(patches, [](const mod_scan::Patch &patch) { return patch.words.empty() && patch.module_size == 0u; });
    };
    without_data(list.patches);
    std::size_t late = 0u;
    for (mod_scan::Patch &patch : mod_scan::late_patches(main, uses.written, list)) {
        patch.key = key_of(patch);
        list.patches.push_back(std::move(patch));
        ++late;
    }

    // What playing taught stays, after what was found: it may be of a hook
    // neither saw.
    mod_scan::List played = mod_scan::read_list(read_text(code_dir / "learned.txt"));
    without_data(played.patches);
    if (played.edition == edition.identity)
        list.patches.insert(list.patches.end(), played.patches.begin(), played.patches.end());
    std::set<std::string> keys;
    std::erase_if(list.patches, [&](const mod_scan::Patch &patch) { return !keys.insert(patch.key).second; });

    std::error_code ec;
    fs::create_directories(code_dir, ec);
    for (const auto &entry : fs::directory_iterator(scouted, ec)) {
        const std::string name = path_to_utf8(entry.path().filename());
        if (name.starts_with("module_") && name.ends_with(".bin"))
            fs::copy_file(entry.path(), code_dir / entry.path().filename(), fs::copy_options::overwrite_existing, ec);
    }
    std::string text = "# edition " + edition.identity + "\n";
    for (const std::uint32_t address : variables) {
        char line[16];
        std::snprintf(line, sizeof line, "0x%08X\n", address);
        text += line;
    }
    if (!write_text(code_dir / "variables.txt", text) || !write_text(code_dir / "learned.txt", mod_scan::write_list(list)))
        throw std::runtime_error("cannot write in " + path_to_utf8(code_dir));
    std::cout << "[mod code] found " << seen << " changes in the hidden start and " << late
              << " hooks written later; " << variables.size() << " words are the mod's data; " << list.patches.size()
              << " in all" << std::endl;
}

} // namespace

Outcome compile(const fs::path &disc, const std::function<void(const std::string &, unsigned)> &listener,
                const std::function<bool()> &stop, std::string &why) {
    if (portablekit::env("NO_MOD_CODE_COMPILE") != nullptr) return Outcome::Done;
    const auto edition = portablekit::patched::open(disc, why);
    if (!edition) return Outcome::Failed;
    const fs::path code_dir = portablekit::patched::code_directory_for(disc);
    std::error_code ec;
    unsigned share = 0u;
    if (wants_finding(code_dir, edition->identity)) {
        share = kFindShare;
        const Found before = read_found(code_dir);
        const int failed = before.version == kFindVersion && before.identity == edition->identity ? before.failed : 0;
        const fs::path folder = code_dir / "scout";
        const auto [eboot, iso] = compile_game::release_files();
        const auto started = std::chrono::steady_clock::now();
        // Asked ten times a second while the hidden start runs, so the
        // progress moves here.
        const auto tick = [&] {
            const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
            if (listener)
                listener("Finding the code the mod changes",
                         static_cast<unsigned>(std::min(1.0, seconds / kFindSeconds) * kFindShare));
            return stop && stop();
        };
        std::string reason;
        mod_scout::Outcome outcome = mod_scout::run(disc, eboot, iso, folder, tick, reason);
        if (outcome == mod_scout::Outcome::Cancelled) {
            fs::remove_all(folder, ec);
            return Outcome::Cancelled;
        }
        if (outcome == mod_scout::Outcome::Done) {
            try {
                merge(disc, code_dir, folder / "code", eboot, iso, *edition);
            } catch (const std::exception &e) {
                outcome = mod_scout::Outcome::Failed;
                reason = e.what();
            }
        }
        if (outcome == mod_scout::Outcome::Done) {
            write_found(code_dir, edition->identity, 0);
            fs::remove_all(folder, ec);
        } else {
            // The folder stays, with its log. What playing teaches is compiled all the same.
            std::cout << "[mod code] could not find the mod's code ahead: " << reason << std::endl;
            write_found(code_dir, edition->identity, failed + 1);
        }
    }
    // Nothing found or played yet, or only on another version of the mod
    // prepared under the same name: nothing to compile.
    if (mod_scan::read_list(read_text(code_dir / "learned.txt")).edition != edition->identity) return Outcome::Done;
    std::string last;
    std::mutex lock;
    const int code = compile_game::run_mod_code(
        code_dir, false,
        [&](const std::string &message, unsigned percent) {
            {
                const std::lock_guard guard(lock);
                last = message;
            }
            if (listener) listener(message, share + percent * (100u - share) / 100u);
        },
        stop);
    if (code == 0) return Outcome::Done;
    if (stop && stop()) return Outcome::Cancelled;
    why = last;
    return Outcome::Failed;
}

void prepare(portablekit::install::InstallerUi *ui) {
    if (portablekit::env("NO_MOD_CODE_COMPILE") != nullptr) return;
    const fs::path disc = portablekit::patched::requested_disc();
    if (disc.empty()) return;
    const fs::path code_dir = portablekit::patched::code_directory_for(disc);
    std::string why;
    const auto edition = portablekit::patched::open(disc, why);
    if (!edition) return;
    if (!wants_finding(code_dir, edition->identity)) {
        // Learned on another version of the mod prepared under the same name:
        // PortableKit drops it as the game starts, so there is nothing to compile.
        if (mod_scan::read_list(read_text(code_dir / "learned.txt")).edition != edition->identity) return;
        const int check = compile_game::run_mod_code(code_dir, true, {}, {});
        if (check == 0) return;
        if (check != compile_game::needs_compile_code()) {
            std::cout << "[mod code] cannot check the mod's compiled code (see "
                      << path_to_utf8(code_dir / "compile-build.log") << "); it runs as it is" << std::endl;
            return;
        }
    }
    const std::string name = path_to_utf8(disc.stem());
    std::cout << "[mod code] " << name << " has code that is not compiled yet: compiling it" << std::endl;
    const compile_screens::Result result = compile_screens::run(
        ui, "Compiling " + name + "'s code",
        [&](portablekit::install::InstallerUi *, const compile_screens::Hooks &hooks) {
            std::string reason;
            const Outcome outcome = compile(disc, hooks.listener, hooks.stop, reason);
            if (outcome == Outcome::Failed && hooks.listener) hooks.listener(reason, 100u);
            return outcome == Outcome::Done ? 0 : 1;
        },
        "Compiling the mod's code");
    switch (result.outcome) {
    case compile_screens::Outcome::Done: {
        std::error_code ec;
        const bool any = fs::is_regular_file(code_dir / portablekit::patched::variants_library_path().filename(), ec);
        std::cout << (any ? "[mod code] compiled" : "[mod code] nothing to compile yet: the mod's code runs interpreted")
                  << std::endl;
        break;
    }
    case compile_screens::Outcome::Cancelled:
        std::cout << "[mod code] cancelled: the mod's code runs interpreted this time" << std::endl;
        break;
    case compile_screens::Outcome::Failed:
        std::cout << "[mod code] the compile failed (" << result.message
                  << "): the mod's code runs interpreted this time" << std::endl;
        break;
    }
}

} // namespace d012::mod_code
