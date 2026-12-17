#pragma once

// A saved Labyrinth run, as the port keeps it between "Save run and exit" and
// "Continue saved run" (d012_labyrinth.cpp, docs/port/labyrinth-save.md): the
// file's format, the checks on it, the inventory merge and the summary the
// entry screen shows. No game here, so d012_tests checks them.
//
// MIT licence; see port/README.md.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace d012::labyrinth_rules {

// The board block: the run as the game itself keeps it across a battle (work
// block +0x2724, copied to and from the board buffer).
inline constexpr std::size_t kBoardSize = 0x9ACu;
// u16: the medals the board shows (menu 0x089F3498 draws it; treasure costs
// come off it). +0x84 counts every medal won in the run and +0x88 the
// treasures opened (menu 0x089F1E98 adds 1 for each), whatever they cost.
inline constexpr std::size_t kBoardMedals = 0x10u;
// The save's inventory block (save image +0xE7D8): equipment, accessories,
// summonstones and gil. A run starts with all of it put away in the save's
// Labyrinth section and the counts at zero, so during a run the counts are
// what the run found.
inline constexpr std::size_t kInventorySize = 0x160Cu;
inline constexpr std::size_t kEquipmentCount = 683u;     // 4 bytes each, the count at +2
inline constexpr std::size_t kAccessoryCount = 630u;     // after them, the same
inline constexpr std::size_t kSummonOffset = 0x1484u;    // 64 slots: id, uses, recharge, flags
inline constexpr std::size_t kSummonCount = 64u;
inline constexpr std::size_t kGilOffset = 0x15E8u;       // u32
// The save's Labyrinth section (save root +0x1E208): five party records of
// 0xD8 bytes first, each starting with its character's ID (0: empty).
inline constexpr std::size_t kPartySlots = 5u;
inline constexpr std::size_t kSectionSize = 0x1BD0u;

// A character's record in the save (0x778 bytes, main 0x088CB164) keeps the
// character's state in a run: the HP lost (+0xC, u32; menu 0x089FA8AC writes
// it after a battle, 0x089FA83C reads it back) and the EX gauge (+6, u16 up
// to 10000), both cleared for every character at the end of a run (main
// 0x088F3B18). The five sets of 0xC6 bytes from +0x10 hold the gear worn in
// the run: as a character joins, the game puts the character's own gear
// away in a party record and clears it in the sets (main 0x088F3550), and
// the end of the run puts the own gear back over the run's (main 0x088F37BC).
inline constexpr std::size_t kRecordEx = 0x6u;
inline constexpr std::size_t kRecordHpLost = 0xCu;
inline constexpr std::size_t kRecordSets = 0x10u;
inline constexpr std::size_t kSets = 5u;
inline constexpr std::size_t kSetSize = 0xC6u;
// In a set, what the join puts away: equipment (4 x s16 at +0x9A) and
// accessories (10 x s16 at +0xA2), then the assist (+0xB8 character, +0xB9
// costume), the summonstone (+0xBA) and five byte pairs at +0xBB. The two
// bytes at +0xB6 are not the join's and stay the save's.
inline constexpr std::size_t kSetGearFirst = 0x9Au, kSetGearFirstEnd = 0xB6u;
inline constexpr std::size_t kSetGearSecond = 0xB8u, kSetGearSecondEnd = 0xC5u;
inline constexpr std::size_t kSetGearSize = (kSetGearFirstEnd - kSetGearFirst) + (kSetGearSecondEnd - kSetGearSecond);
using SetGear = std::array<std::uint8_t, kSetGearSize>;

// A run's party member as the character's record had it.
struct Member {
    std::int32_t character{};
    std::uint16_t ex{};
    std::uint32_t hp_lost{};
    std::array<SetGear, kSets> gear{};
};

// The gear of one set (kSetSize bytes at `set`), and back.
[[nodiscard]] SetGear take_gear(const std::uint8_t *set);
void put_gear(std::uint8_t *set, const SetGear &gear);

// What the entry screen tells about a run.
struct Summary {
    std::uint16_t cloister_text{};  // the floor's name in the Labyrinth's texts (160: Cloister of Beginnings)
    std::uint16_t floor_number{};   // as the game shows it ("2F")
    std::uint16_t floor_index{};    // the floor's record
    std::array<std::int32_t, kPartySlots> party{};    // character IDs in the game's order, 0 for none
    std::array<std::int32_t, kPartySlots> assists{};  // the same
    std::uint32_t medals{};
    std::uint32_t points{};
};

struct Run {
    std::string game;  // the save's game name, e.g. ULUS10566
    std::string slot;  // its folder's own part, e.g. GameData09
    // FNV-1a of the save's Labyrinth section as the exit left it: a save
    // changed since (another one in the slot) no longer matches.
    std::uint64_t section_check{};
    std::uint32_t entry_param{};     // mode block +4
    std::uint32_t sub_state{};       // mode block +8
    std::uint32_t floor_resource{};  // mode block +0xC
    std::array<std::int32_t, kPartySlots> party_slots{};  // the Labyrinth section's party records
    std::vector<std::uint8_t> board;      // kBoardSize
    std::vector<std::uint8_t> inventory;  // kInventorySize, as the run left it
    // The party's HP, EX gauges and gear. Empty in files of the first
    // version, which did not keep them.
    std::vector<Member> members;
    Summary summary;
};

[[nodiscard]] std::uint64_t fnv1a(const std::uint8_t *data, std::size_t size);

[[nodiscard]] std::vector<std::uint8_t> encode(const Run &run);
// Nullopt with `error` set when the bytes are not a whole run of this version.
[[nodiscard]] std::optional<Run> decode(const std::vector<std::uint8_t> &bytes, std::string &error);

// The live inventory for a continued run: `current` as the game left it once it
// put the save's own things away (counts at zero), with the counts, the
// summonstones' uses and flags, and the gil of `run`. Every other byte stays
// `current`'s, so what changed in the save meanwhile is kept.
[[nodiscard]] std::vector<std::uint8_t> merge_inventory(const std::vector<std::uint8_t> &current,
                                                        const std::vector<std::uint8_t> &run);

// The medals the board shows.
[[nodiscard]] std::uint32_t board_medals(const std::vector<std::uint8_t> &board);
// "Cloister of Beginnings 2F"; empty for a text ID the port does not know.
[[nodiscard]] std::string location(const Summary &summary);
// The lines under "Continue saved run" on the entry screen.
[[nodiscard]] std::string details(const Summary &summary, const char *(*character_name)(int));

} // namespace d012::labyrinth_rules
