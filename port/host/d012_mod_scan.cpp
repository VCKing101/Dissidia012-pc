// What a disc mod changes in the game's code, found by reading the mod
// (d012_mod_scan.hpp).
//
// MIT licence; see port/README.md.

#include "d012_mod_scan.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <optional>
#include <sstream>
#include <utility>

namespace d012::mod_scan {

namespace {

std::string hex32(std::uint32_t value) {
    char buffer[11];
    std::snprintf(buffer, sizeof buffer, "0x%08X", value);
    return buffer;
}

std::optional<std::uint32_t> number(const std::string &text) {
    char *end = nullptr;
    const unsigned long value = std::strtoul(text.c_str(), &end, 16);
    if (text.empty() || end != text.c_str() + text.size()) return std::nullopt;
    return static_cast<std::uint32_t>(value);
}

std::uint32_t signed16(std::uint32_t word) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(word & 0xFFFFu)));
}

// Where a branch or a jump at `address` goes.
std::optional<std::uint32_t> target_of(std::uint32_t address, std::uint32_t word) {
    const std::uint32_t op = word >> 26u, rs = word >> 21u & 31u;
    if (op == 2u || op == 3u) return ((address + 4u) & 0xF0000000u) | (word & 0x03FFFFFFu) << 2u;
    const bool branch = op == 1u || (op >= 4u && op <= 7u) || (op >= 0x14u && op <= 0x17u) ||
                        ((op == 0x11u || op == 0x12u) && rs == 8u);
    if (branch) return address + 4u + signed16(word) * 4u;
    return std::nullopt;
}

// A jump nothing after its delay slot runs past: j, jr, and b (beq of a
// register with itself).
bool leaves(std::uint32_t word) {
    const std::uint32_t op = word >> 26u, rs = word >> 21u & 31u, rt = word >> 16u & 31u;
    return op == 2u || (op == 0u && (word & 0x3Fu) == 8u) || (op == 4u && rs == rt);
}

} // namespace

List read_list(const std::string &text) {
    List list;
    std::istringstream lines(text);
    for (std::string line; std::getline(lines, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.rfind("# edition ", 0) == 0) {
            list.edition = line.substr(10);
            continue;
        }
        const std::size_t space = line.find(' '), bar = line.find('|');
        if (line.empty() || line[0] == '#' || space != 16u || bar == std::string::npos || bar < space) continue;
        Patch patch;
        patch.key = line.substr(0, 16);
        patch.region = line.substr(17, bar - 17);
        std::istringstream rest(line.substr(bar + 1));
        std::string token;
        rest >> token;
        const auto first = number(token);
        if (!first) continue;
        patch.first = *first;
        while (rest >> token) {
            const std::size_t equals = token.find('=');
            if (equals == std::string::npos) {
                if (patch.region.rfind("module ", 0) == 0) patch.module_size = number(token).value_or(0u);
                continue;
            }
            const auto address = number(token.substr(0, equals)), word = number(token.substr(equals + 1));
            if (address && word) patch.words.emplace_back(*address, *word);
        }
        if (!patch.words.empty() || patch.module_size != 0u) list.patches.push_back(std::move(patch));
    }
    return list;
}

std::string write_list(const List &list) {
    std::string text = "# edition " + list.edition + "\n";
    for (const Patch &patch : list.patches) {
        text += patch.key + " " + patch.region + "|" + hex32(patch.first);
        if (patch.module_size != 0u) text += " " + hex32(patch.module_size);
        for (const auto &[address, word] : patch.words) text += " " + hex32(address) + "=" + hex32(word);
        text += "\n";
    }
    return text;
}

void find_uses(const Code &code, Uses &uses) {
    // The registers whose value is known. Changed words are read in address
    // order; a stretch of the release's code between two of them ends what is
    // known, and so does what a call may change.
    std::array<std::optional<std::uint32_t>, 32> known;
    const auto forget = [&] {
        known.fill(std::nullopt);
        known[0] = 0u;
    };
    forget();
    constexpr std::size_t kGap = 16u;  // words
    std::size_t before = 0u;
    bool after_call = false;
    for (std::size_t i = 0u; i < code.now.size(); ++i) {
        if (!code.changed(i)) continue;
        if (i - before > kGap) forget();
        before = i;
        const std::uint32_t word = code.now[i];
        const std::uint32_t op = word >> 26u, rs = word >> 21u & 31u, rt = word >> 16u & 31u, rd = word >> 11u & 31u;
        const auto put = [&](std::uint32_t reg, std::optional<std::uint32_t> value) {
            if (reg != 0u) known[reg] = value;
        };
        switch (op) {
        case 0x0Fu: put(rt, (word & 0xFFFFu) << 16u); break;
        case 0x09u:
        case 0x0Du:
            if (known[rs]) {
                const std::uint32_t value = op == 0x09u ? *known[rs] + signed16(word) : *known[rs] | (word & 0xFFFFu);
                put(rt, value);
                if (rs != 0u) uses.data.insert(value);
            } else {
                put(rt, std::nullopt);
            }
            break;
        case 0x28u: case 0x29u: case 0x2Bu: case 0x39u:  // sb, sh, sw, swc1
            if (known[rs] && rs != 0u) {
                const std::uint32_t address = *known[rs] + signed16(word);
                uses.data.insert(address & ~3u);
                if (op == 0x2Bu && known[rt]) uses.written.emplace(address, *known[rt]);
            }
            break;
        case 0x20u: case 0x21u: case 0x23u: case 0x24u: case 0x25u: case 0x31u:  // lb, lh, lw, lbu, lhu, lwc1
            if (known[rs] && rs != 0u) uses.data.insert((*known[rs] + signed16(word)) & ~3u);
            if (op != 0x31u) put(rt, std::nullopt);
            break;
        case 0x00u: {
            const std::uint32_t function = word & 0x3Fu;
            // move: addu or or with $zero.
            if ((function == 0x21u || function == 0x25u) && (rs == 0u || rt == 0u)) put(rd, known[rs == 0u ? rt : rs]);
            else if (word != 0u && function != 8u) put(rd, std::nullopt);
            break;
        }
        case 0x08u: case 0x0Au: case 0x0Bu: case 0x0Cu: case 0x0Eu: case 0x22u: case 0x26u:
            put(rt, std::nullopt);
            break;
        case 0x1Fu:  // ext, ins (rt), seb, seh, wsbh (rd)
            put(rt, std::nullopt);
            put(rd, std::nullopt);
            break;
        case 0x11u: case 0x12u:  // mfc1, cfc1, mfv
            if (rs == 0u || rs == 2u || rs == 3u) put(rt, std::nullopt);
            break;
        default: break;
        }
        if (std::exchange(after_call, op == 3u || (op == 0u && (word & 0x3Fu) == 9u))) {
            // This was a call's delay slot. What a call may change: at, v0, v1, a0-a3, t0-t9.
            for (std::uint32_t reg = 1u; reg <= 15u; ++reg) known[reg] = std::nullopt;
            known[24] = known[25] = std::nullopt;
        }
    }
}

std::set<std::uint32_t> variables(const Code &main, const std::set<std::uint32_t> &data) {
    std::set<std::uint32_t> candidates;
    for (const std::uint32_t address : data)
        if (main.holds(address) && main.word(address) == 0u && main.changed((address - main.start) / 4u))
            candidates.insert(address);
    if (candidates.empty()) return candidates;
    std::set<std::uint32_t> targets;
    for (std::size_t i = 0u; i < main.now.size(); ++i)
        if (const auto target = target_of(main.start + static_cast<std::uint32_t>(i * 4u), main.now[i]))
            targets.insert(*target);
    std::set<std::uint32_t> found;
    for (const std::uint32_t address : candidates) {
        // Back over the zeros to the code before them: they are out of reach
        // when it ends in a jump, past the jump's delay slot (which may be a
        // zero itself).
        std::uint32_t last = address;
        while (last > main.start && main.word(last) == 0u) last -= 4u;
        std::uint32_t dead = 0u;
        if (leaves(main.word(last))) dead = last + 8u;
        else if (last > main.start && leaves(main.word(last - 4u))) dead = last + 4u;
        if (dead == 0u || address < dead) continue;
        const auto reached = targets.lower_bound(dead);
        if (reached != targets.end() && *reached <= address) continue;
        found.insert(address);
    }
    return found;
}

std::vector<Patch> late_patches(const Code &main, const std::set<std::pair<std::uint32_t, std::uint32_t>> &written,
                                const List &list) {
    // What each unit had last, and the words already seen there.
    std::map<std::uint32_t, const Patch *> last;
    std::set<std::pair<std::uint32_t, std::uint32_t>> seen;
    std::set<std::pair<std::uint32_t, Words>> have;
    for (const Patch &patch : list.patches) {
        if (patch.region != "main") continue;
        // Units laid out some other way: nothing here can be told.
        if (patch.first < main.start || (patch.first - main.start) % kUnitBytes != 0u) return {};
        last[patch.first] = &patch;
        seen.insert(patch.words.begin(), patch.words.end());
        have.emplace(patch.first, patch.words);
    }
    std::map<std::uint32_t, std::vector<Words>> hooks;  // by unit; neighbours together
    for (const auto &[address, word] : written) {
        if (!main.holds(address) || main.word(address) == word || seen.contains({address, word})) continue;
        const std::uint32_t first = main.start + (address - main.start) / kUnitBytes * kUnitBytes;
        std::vector<Words> &unit = hooks[first];
        if (!unit.empty() && address - unit.back().back().first == 4u) unit.back().emplace_back(address, word);
        else unit.push_back({{address, word}});
    }
    std::vector<Patch> found;
    for (const auto &[first, unit] : hooks) {
        if (unit.size() > kMostHooks) continue;
        for (std::uint32_t chosen = 1u; chosen < 1u << unit.size(); ++chosen) {
            std::map<std::uint32_t, std::uint32_t> words;
            if (const auto base = last.find(first); base != last.end())
                words.insert(base->second->words.begin(), base->second->words.end());
            for (std::size_t i = 0u; i < unit.size(); ++i)
                if ((chosen >> i & 1u) != 0u)
                    for (const auto &[address, word] : unit[i]) words[address] = word;
            // A hook that puts the release's word back leaves no patch there.
            std::erase_if(words, [&](const auto &entry) {
                const std::size_t index = (entry.first - main.start) / 4u;
                return index < main.release.size() && main.release[index] == entry.second;
            });
            Patch patch{{}, "main", first, Words(words.begin(), words.end()), 0u};
            if (patch.words.empty() || !have.emplace(first, patch.words).second) continue;
            found.push_back(std::move(patch));
        }
    }
    return found;
}

} // namespace d012::mod_scan
