#pragma once

// What a disc mod changes in the game's code, found by reading the mod
// instead of playing it (d012_mod_code.cpp): the list the compile works from
// (learned.txt), the hooks the mod's code will write once it runs, and the
// words of the executable it keeps data in. No game, disc or guest here, so
// d012_tests checks it.
//
// MIT licence; see port/README.md.

#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace d012::mod_scan {

using Words = std::vector<std::pair<std::uint32_t, std::uint32_t>>;  // address, word, in address order

// One line of learned.txt (PortableKit's host/patched_edition.hpp): a unit's
// patch, or, with `module_size`, code of the mod's own whose image is the file
// of that name beside the list.
struct Patch {
    std::string key;  // 16 hex digits
    std::string region;
    std::uint32_t first{};
    Words words;
    std::uint32_t module_size{};
};

struct List {
    std::string edition;  // empty: no list
    std::vector<Patch> patches;
};

[[nodiscard]] List read_list(const std::string &text);
[[nodiscard]] std::string write_list(const List &list);

// Code as the mod's disc has it, and as the release has it: `release` empty
// for code only the mod has.
struct Code {
    std::uint32_t start{};
    std::vector<std::uint32_t> now, release;

    [[nodiscard]] bool holds(std::uint32_t address) const {
        return address >= start && (address - start) / 4u < now.size() && (address & 3u) == 0u;
    }
    [[nodiscard]] std::uint32_t word(std::uint32_t address) const { return now[(address - start) / 4u]; }
    [[nodiscard]] bool changed(std::size_t index) const {
        return index >= release.size() || now[index] != release[index];
    }
};

// What the changed words of `code` do with addresses that can be read off
// them (lui with addiu or ori, then a load or a store).
struct Uses {
    std::set<std::pair<std::uint32_t, std::uint32_t>> written;  // address, the constant stored there
    std::set<std::uint32_t> data;  // addresses loaded from, stored to or passed on
};
void find_uses(const Code &code, Uses &uses);

// Words of the executable the mod keeps data in: zero on its disc, between two
// pieces of code where nothing runs or jumps to, and used by the mod's code.
// They change as the game runs, and each change would look like another patch.
[[nodiscard]] std::set<std::uint32_t> variables(const Code &main, const std::set<std::uint32_t> &data);

// psp_recomp's units: 4,096 instructions each from the code's start.
inline constexpr std::uint32_t kUnitBytes = 0x4000u;

// The patches the executable's units will have once the mod's code writes the
// constants in `written` over it, that no line of `list` has: for each unit
// every combination of its hooks over the patch the unit had last in `list`.
// Neighbouring words are one hook. Their keys are left empty. A unit with more
// than kMostHooks hooks gets none (it is learned by playing).
inline constexpr std::size_t kMostHooks = 5u;
[[nodiscard]] std::vector<Patch> late_patches(const Code &main, const std::set<std::pair<std::uint32_t, std::uint32_t>> &written,
                                              const List &list);

} // namespace d012::mod_scan
