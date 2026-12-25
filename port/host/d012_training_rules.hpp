#pragma once

// Training's attack rows (d012_training.cpp, docs/port/training-mode.md 7.3
// step 9), apart from the game so that d012_tests can check them. MIT licence;
// see port/README.md.
//
// A fighter's build has 12 attack slots for each form, one byte each: the
// ability's key (its id is the character << 8 | key), 0xFF empty. Slots 0 to 5
// are the Bravery attacks, 6 to 11 the HP attacks; in each, the first three are
// on the ground (the stick neutral, up, down), the last three in the air. An
// ability's record (system.bin ablt) says which it is: +0x16 Bravery (0) or HP
// (1), +0x17 ground (0), air (1) or either (0xFF), and +0x1E the forms it is
// in, a bit for each (bit 0 the first). Four fighters have forms, each with
// its own attacks: Cecil (Dark Knight 1, Paladin 2), Gabranth (Normal 1, EX
// Mode 2), Lightning (Commando 1, Ravager 2, Medic 4) and Chaos (1 and 2).
// Cecil's and Lightning's HP attacks, and every other fighter's abilities,
// have 7, all three (system.bin of the USA disc).
//
// Branches (step 14): after its 12 slots a form's row has three for each
// Bravery slot (row +0x0C + slot * 3), the attacks that can follow the one in
// it. A branch's record has, at +0x06, the id of the Bravery attack it follows
// (-1 for every other attack). In the game's builds (system.bin eqaa, 366 of
// them) an attack's branches follow it in its three slots, Bravery first, then
// HP, one of each at most, with no gap, and no branch is ever in one of the 12:
// Onion Knight's four spells and blade attacks have one of each (Thunder >
// Thundaga, Flare), each of Tifa's eight first parts any of eight second ones,
// and 28 more attacks of 10 fighters an HP attack (Lightning's Launch >
// Flourish of Steel).

#include "d012_random_stage_rules.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace d012::training_attacks {

inline constexpr int kSlots = 12;
inline constexpr std::uint8_t kEmpty = 0xFFu;
inline constexpr std::uint8_t kGround = 0u, kAir = 1u, kEither = 0xFFu;
// A build's forms (a row of slots for each), and the mask of all of them.
inline constexpr int kMostForms = 3;
inline constexpr std::uint8_t kAllForms = 0x07u;

// One of the character's abilities, as its record has it.
struct Ability {
    std::uint8_t key = kEmpty;
    std::uint8_t type = 0;   // 0 Bravery, 1 HP
    std::uint8_t phase = 0;  // kGround, kAir or kEither
    std::uint8_t forms = kAllForms;
    std::uint8_t from = kEmpty;  // a branch: the key of the attack it follows
};

// Whether an ability is in form `form`'s attacks (a mask of 0 counts as all).
inline bool in_form(const Ability &a, int form) {
    return form >= 0 && form < 8 && (a.forms == 0u || ((a.forms >> form) & 1u) != 0u);
}

// How many forms the character's attacks are set for: 1 when every ability is
// in all of them, else the highest form any one of them is in.
inline int form_count(std::span<const Ability> abilities) {
    int forms = 1;
    for (const Ability &a : abilities) {
        if (a.forms == 0u || a.forms == kAllForms) continue;
        int width = 0;
        for (unsigned m = a.forms; m != 0u; m >>= 1u) ++width;
        forms = std::max(forms, std::min(width, kMostForms));
    }
    return forms;
}

inline bool hp_slot(int slot) { return slot >= 6; }
inline bool air_slot(int slot) { return slot % 6 >= 3; }

// Whether an ability can go in a slot of form `form`'s row: a Bravery attack in
// a Bravery slot, an HP attack in an HP slot, one made for the ground, the air
// or either, and one of that form's. A branch goes in its attack's own slots.
inline bool fits(int slot, const Ability &a, int form = 0) {
    if (slot < 0 || slot >= kSlots || a.key == kEmpty || a.from != kEmpty) return false;
    if (a.type != (hp_slot(slot) ? 1u : 0u) || !in_form(a, form)) return false;
    return a.phase == kEither || a.phase == (air_slot(slot) ? kAir : kGround);
}

// What a slot of form `form`'s row can hold, in the order the row steps
// through it: empty first, then the abilities that fit, in the order given
// (the game's table, sorted by id), each once.
inline std::vector<std::uint8_t> choices(int slot, std::span<const Ability> abilities, int form = 0) {
    std::vector<std::uint8_t> out{kEmpty};
    for (const Ability &a : abilities) {
        if (!fits(slot, a, form)) continue;
        bool seen = false;
        for (const std::uint8_t k : out) seen = seen || k == a.key;
        if (!seen) out.push_back(a.key);
    }
    return out;
}

// A Bravery slot's three branch slots.
inline constexpr int kBranchSlots = 3;
inline constexpr int kBravery = 0, kHp = 1;
using Branches = std::array<std::uint8_t, kBranchSlots>;
inline constexpr Branches kNoBranches = {kEmpty, kEmpty, kEmpty};

// The ability with key `key`, or none.
inline const Ability *find(std::span<const Ability> abilities, std::uint8_t key) {
    if (key == kEmpty) return nullptr;
    for (const Ability &a : abilities)
        if (a.key == key) return &a;
    return nullptr;
}

// The branches of attack `opener` of type `type` (kBravery, kHp) in form
// `form`: empty first, then each, in the order given.
inline std::vector<std::uint8_t> branch_choices(std::uint8_t opener, int type, std::span<const Ability> abilities,
                                                int form = 0) {
    std::vector<std::uint8_t> out{kEmpty};
    if (opener == kEmpty) return out;
    for (const Ability &a : abilities)
        if (a.key != kEmpty && a.from == opener && a.type == type && in_form(a, form) &&
            std::find(out.begin(), out.end(), a.key) == out.end())
            out.push_back(a.key);
    return out;
}

// Whether attack `opener` has a branch in form `form`.
inline bool has_branches(std::uint8_t opener, std::span<const Ability> abilities, int form = 0) {
    return branch_choices(opener, kBravery, abilities, form).size() > 1u ||
           branch_choices(opener, kHp, abilities, form).size() > 1u;
}

// The Bravery and the HP branch of `opener` in its branch slots `slots` (the
// first of each there), empty where there is none. One that follows another
// attack (left there when the slot's attack was changed) is not counted.
inline std::array<std::uint8_t, 2> branches_of(const Branches &slots, std::uint8_t opener,
                                               std::span<const Ability> abilities) {
    std::array<std::uint8_t, 2> out{kEmpty, kEmpty};
    for (const std::uint8_t key : slots) {
        const Ability *a = find(abilities, key);
        if (a == nullptr || opener == kEmpty || a->from != opener || a->type > kHp) continue;
        if (out[a->type] == kEmpty) out[a->type] = key;
    }
    return out;
}

// The branch slots holding `bravery` and `hp` as the game's builds hold them:
// Bravery first, no gap.
inline Branches branch_slots(std::uint8_t bravery, std::uint8_t hp) {
    Branches out = kNoBranches;
    int at = 0;
    if (bravery != kEmpty) out[static_cast<std::size_t>(at++)] = bravery;
    if (hp != kEmpty) out[static_cast<std::size_t>(at)] = hp;
    return out;
}

// The branches an attack is given as it is put in a slot: the first of each
// type in form `form`, all of its combo as once its branches are learnt.
inline Branches first_branches(std::uint8_t opener, std::span<const Ability> abilities, int form = 0) {
    const std::vector<std::uint8_t> bravery = branch_choices(opener, kBravery, abilities, form);
    const std::vector<std::uint8_t> hp = branch_choices(opener, kHp, abilities, form);
    return branch_slots(bravery.size() > 1u ? bravery[1] : kEmpty, hp.size() > 1u ? hp[1] : kEmpty);
}

// The choice `by` steps (1 the next, -1 the one before) from `now`, going round
// at either end. A key that is not among them (the build had an ability that
// does not fit, say) steps to the first choice going forward and the last
// going back.
inline std::uint8_t step(std::span<const std::uint8_t> list, std::uint8_t now, int by) {
    if (list.empty()) return now;
    const int n = static_cast<int>(list.size());
    int at = -1;
    for (int i = 0; i < n; ++i)
        if (list[static_cast<std::size_t>(i)] == now) at = i;
    if (at < 0) return list[by >= 0 ? 0u : static_cast<std::size_t>(n - 1)];
    const int next = ((at + by) % n + n) % n;
    return list[static_cast<std::size_t>(next)];
}

} // namespace d012::training_attacks

// The pause's rows as the port draws them (step 12): a cursor and a view of
// `shown` places on `count` rows.
namespace d012::training_panel {

// The cursor `by` rows on (back when negative), going round at either end.
inline int step_cursor(int cursor, int by, int count) {
    if (count <= 0) return 0;
    return ((cursor + by) % count + count) % count;
}

// The first row shown so that the cursor is in view, the view moved as
// little as it can from `first`.
inline int view_first(int cursor, int first, int count, int shown) {
    if (shown <= 0 || count <= shown) return 0;
    if (cursor < first) first = cursor;
    if (cursor >= first + shown) first = cursor - shown + 1;
    if (first > count - shown) first = count - shown;
    return first < 0 ? 0 : first;
}

// The same with the first `fixed` rows always shown above the rest (the Moves
// tab's form row): the view, of `shown` places in all, goes over the rows under
// them, and the first row shown is never one of them.
inline int view_first_under(int cursor, int first, int count, int shown, int fixed) {
    if (fixed <= 0) return view_first(cursor, first, count, shown);
    const int under = std::max(first, fixed) - fixed;
    if (cursor < fixed) return fixed + view_first(under, under, count - fixed, shown - fixed);  // the view stays
    return fixed + view_first(cursor - fixed, under, count - fixed, shown - fixed);
}

} // namespace d012::training_panel

// Change assist (step 17): the characters that can be an assist, in the
// game's order (assist.bin's records and objentry's assist rows: every
// character but Chaos 23, Feral Chaos 32 and 34), each in three looks
// (objentry's P_xxx_1P_A to _3P_A: costumes 1 to 3). The assist page's rows
// are None, then these.
namespace d012::training_assists {

inline constexpr std::array<std::uint8_t, 31> kCharacters = {1,  2,  3,  4,  5,  6,  7,  8,  9,  10, 11,
                                                             12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22,
                                                             24, 25, 26, 27, 28, 29, 30, 31, 33};
inline constexpr int kRows = 1 + static_cast<int>(kCharacters.size());
inline constexpr std::uint8_t kNone = 0xFFu;  // no assist, as the battle request has it
inline constexpr int kCostumes = 3;      // Normal and the two alternates, on the disc
inline constexpr int kMostCostume = 12;  // 4 to 12 the downloaded ones (DLC 1 to 9)
inline constexpr unsigned kDiscLooks = 0xEu;  // looks 1 to 3, as a look mask

// The character of row `row` (0: None, kNone).
inline std::uint8_t character_of(int row) {
    return row <= 0 || row >= kRows ? kNone : kCharacters[static_cast<std::size_t>(row - 1)];
}

// The row of `character` (0 for none, or one that cannot be an assist).
inline int row_of(int character) {
    for (std::size_t i = 0; i < kCharacters.size(); ++i)
        if (kCharacters[i] == character) return static_cast<int>(i) + 1;
    return 0;
}

// Whether row `row` is on the list of a side whose fighter is `fighter`: the
// game's Customize menu does not offer a fighter as its own assist. None
// always is.
inline bool listed(int row, int fighter) { return row == 0 || (row > 0 && row < kRows && character_of(row) != fighter); }

// The rows on that side's list, None first.
inline int listed_rows(int fighter) { return row_of(fighter) > 0 ? kRows - 1 : kRows; }

// A look as the request takes it: 1 to 12, else 1.
inline int costume_of(int costume) { return costume >= 1 && costume <= kMostCostume ? costume : 1; }

} // namespace d012::training_assists

// Battle Setup (step 18): the battle set-up screen's lists as Training offers
// them again in the pause. The set-up screen keeps, for each of its rows, a
// list of u8 entries (stage, strength, level, CPU type, Judgment, rules):
// a stage entry is a record of the stage table (main 0x089D6F54, 12 bytes
// {id, index, unlock flag}), entry 0 Random; a Judgment entry is the
// request's value (0 None to 3 Double Judgment), 4 Random; a rules entry
// above 0 a rules record (0x154 bytes, its name first), 0 None.
namespace d012::training_setup {

inline constexpr int kStages = 35;
inline constexpr int kRandomStage = random_stage::kRandom;
inline constexpr int kRandomJudgment = 4;
inline constexpr std::size_t kRulesRecord = 0x154u;
inline constexpr std::size_t kRulesName = 0x1Au;  // UTF-16, 13 units
// The rules records' last word differs between copies of the same rules
// (runs bs3, bs4: 0x7EAC6A43, 0x7EAC6A37 for AST-Centric), so records are
// compared without it.
inline constexpr std::size_t kRulesCompared = kRulesRecord - 4u;

// The stage table's names, as the set-up screen shows them: Random, the 19
// stages, then the first 15 again in their (Ω) forms.
inline constexpr std::array<const char *, 20> kStageNames = {
    "Random",           "Old Chaos Shrine",   "Pandaemonium",       "World of Darkness",
    "Lunar Subterrane", "The Rift",           "Kefka's Tower",      "Planet's Core",
    "Ultimecia's Castle", "Crystal World",    "Dream's End",        "Order's Sanctuary",
    "Edge of Madness",  "Empyreal Paradox",   "Sky Fortress Bahamut", "Orphan's Cradle",
    "Pandaemonium - Top Floor", "Crystal Tower", "Phantom Train",   "M.S. Prima Vista"};

inline std::string stage_name(int index) {
    if (index == random_stage::kNoOmega) return random_stage::kName;
    if (index >= 0 && index < static_cast<int>(kStageNames.size())) return kStageNames[static_cast<std::size_t>(index)];
    if (index >= 20 && index < kStages) return std::string(kStageNames[static_cast<std::size_t>(index - 19)]) + " (Ω)";
    return "Stage " + std::to_string(index);
}

inline constexpr std::array<const char *, 5> kJudgmentNames = {"None", "Cosmos Judgment", "Chaos Judgment",
                                                               "Double Judgment", "Random"};

inline std::string judgment_name(int entry) {
    return entry >= 0 && entry < static_cast<int>(kJudgmentNames.size()) ? kJudgmentNames[static_cast<std::size_t>(entry)]
                                                                           : "Judgment " + std::to_string(entry);
}

// The request's rules record for None (run bs4, g_vs_none): no name, these
// u16 values from +0x1A, the rest 0.
inline constexpr std::array<std::uint16_t, 22> kNoneValues = {100, 100, 100, 100, 100, 100, 2,   100, 100, 20,  25,
                                                              10,  100, 100, 100, 100, 100, 100, 100, 100, 5,  0};

inline std::array<std::uint8_t, kRulesRecord> none_record() {
    std::array<std::uint8_t, kRulesRecord> r{};
    for (std::size_t i = 0; i < kNoneValues.size(); ++i) {
        r[kRulesName + 2u * i] = static_cast<std::uint8_t>(kNoneValues[i] & 0xFFu);
        r[kRulesName + 2u * i + 1u] = static_cast<std::uint8_t>(kNoneValues[i] >> 8);
    }
    return r;
}

// A rules record's name (BMP characters, to UTF-8), "" when it has none.
inline std::string rules_name(std::span<const std::uint8_t> record) {
    std::string out;
    for (std::size_t i = 0; i + 1u < kRulesName && i + 1u < record.size(); i += 2u) {
        const unsigned c = record[i] | static_cast<unsigned>(record[i + 1u]) << 8;
        if (c == 0u) break;
        if (c < 0x80u) {
            out += static_cast<char>(c);
        } else if (c < 0x800u) {
            out += static_cast<char>(0xC0u | c >> 6);
            out += static_cast<char>(0x80u | (c & 0x3Fu));
        } else {
            out += static_cast<char>(0xE0u | c >> 12);
            out += static_cast<char>(0x80u | ((c >> 6) & 0x3Fu));
            out += static_cast<char>(0x80u | (c & 0x3Fu));
        }
    }
    return out;
}

// Whether two rules records are the same rules.
inline bool same_rules(std::span<const std::uint8_t> a, std::span<const std::uint8_t> b) {
    return a.size() >= kRulesCompared && b.size() >= kRulesCompared &&
           std::equal(a.begin(), a.begin() + kRulesCompared, b.begin());
}

// The entry `by` on from `value` in `list`, going round; from a value not on
// the list, its first (or last, going back).
inline int step_entry(std::span<const std::uint8_t> list, int value, int by) {
    const int n = static_cast<int>(list.size());
    if (n == 0) return value;
    int at = -1;
    for (int i = 0; i < n; ++i)
        if (list[static_cast<std::size_t>(i)] == value) at = i;
    if (at < 0) return list[by < 0 ? static_cast<std::size_t>(n - 1) : 0u];
    return list[static_cast<std::size_t>(((at + by) % n + n) % n)];
}

// The fighters' looks: costume 1 Normal, 2 and 3 the alternates, 4 to 12 the
// downloaded ones (DLC 1 to 9, as the character select names them), 0 the
// Manikin (when the Manikin look offers it). `mask` has bit n for each look n
// there is (main 0x088D5E0C, which has the downloaded ones whose files are
// there).
inline std::string look_name(int look) {
    if (look == 0) return "Manikin";
    if (look == 1) return "Normal";
    if (look <= 3) return "Alt " + std::to_string(look - 1);
    return "DLC " + std::to_string(look - 3);
}

// The look `by` on from `look` among those in `mask`, going round; `look`
// itself when the mask has no other.
inline int step_look(int look, unsigned mask, int by) {
    mask &= 0x1FFFu;
    if (mask == 0u) return look;
    int at = look;
    for (int step = 0; step < 13; ++step) {
        at = ((at + (by < 0 ? -1 : 1)) % 13 + 13) % 13;
        if ((mask >> at & 1u) != 0u) return at;
    }
    return look;
}

} // namespace d012::training_setup
