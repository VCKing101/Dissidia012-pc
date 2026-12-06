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
inline constexpr std::size_t kBoardMedalsWon = 0x84u;   // u32
inline constexpr std::size_t kBoardMedalsSpent = 0x88u; // u32, on treasure; taken off at the tally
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

// "Cloister of Beginnings 2F"; empty for a text ID the port does not know.
// The medals the board shows and the exit's tally turns into PP: won less spent.
[[nodiscard]] std::uint32_t board_medals(const std::vector<std::uint8_t> &board);
[[nodiscard]] std::string location(const Summary &summary);
// The lines under "Continue saved run" on the entry screen.
[[nodiscard]] std::string details(const Summary &summary, const char *(*character_name)(int));

} // namespace d012::labyrinth_rules
