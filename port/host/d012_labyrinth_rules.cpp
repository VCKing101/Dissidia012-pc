// A saved Labyrinth run (d012_labyrinth_rules.hpp). MIT licence; see
// port/README.md.

#include "d012_labyrinth_rules.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

namespace d012::labyrinth_rules {
namespace {

constexpr char kMagic[8] = {'D', '0', '1', '2', 'L', 'A', 'B', 'Y'};
// 1: v0.10.x, without the members; 2: with them.
constexpr std::uint32_t kVersion = 2u;
constexpr std::uint32_t kFirstVersion = 1u;

class Writer {
public:
    void u8(std::uint8_t v) { bytes.push_back(v); }
    void u16(std::uint16_t v) {
        u8(static_cast<std::uint8_t>(v));
        u8(static_cast<std::uint8_t>(v >> 8));
    }
    void u32(std::uint32_t v) {
        u16(static_cast<std::uint16_t>(v));
        u16(static_cast<std::uint16_t>(v >> 16));
    }
    void u64(std::uint64_t v) {
        u32(static_cast<std::uint32_t>(v));
        u32(static_cast<std::uint32_t>(v >> 32));
    }
    void text(const std::string &s) {
        u8(static_cast<std::uint8_t>(s.size()));
        bytes.insert(bytes.end(), s.begin(), s.begin() + static_cast<std::ptrdiff_t>(std::min<std::size_t>(s.size(), 255u)));
    }
    void block(const std::vector<std::uint8_t> &b) {
        u32(static_cast<std::uint32_t>(b.size()));
        bytes.insert(bytes.end(), b.begin(), b.end());
    }
    std::vector<std::uint8_t> bytes;
};

class Reader {
public:
    explicit Reader(const std::vector<std::uint8_t> &b) : bytes(b) {}
    bool take(std::size_t n) {
        if (bytes.size() - at < n) {
            short_read = true;
            return false;
        }
        return true;
    }
    std::uint8_t u8() { return take(1) ? bytes[at++] : 0u; }
    std::uint16_t u16() {
        const std::uint16_t lo = u8();
        return static_cast<std::uint16_t>(lo | u8() << 8);
    }
    std::uint32_t u32() {
        const std::uint32_t lo = u16();
        return lo | static_cast<std::uint32_t>(u16()) << 16;
    }
    std::uint64_t u64() {
        const std::uint64_t lo = u32();
        return lo | static_cast<std::uint64_t>(u32()) << 32;
    }
    std::string text() {
        const std::size_t n = u8();
        if (!take(n)) return {};
        std::string s(bytes.begin() + static_cast<std::ptrdiff_t>(at), bytes.begin() + static_cast<std::ptrdiff_t>(at + n));
        at += n;
        return s;
    }
    std::vector<std::uint8_t> block() {
        const std::size_t n = u32();
        if (!take(n)) return {};
        std::vector<std::uint8_t> b(bytes.begin() + static_cast<std::ptrdiff_t>(at),
                                    bytes.begin() + static_cast<std::ptrdiff_t>(at + n));
        at += n;
        return b;
    }
    const std::vector<std::uint8_t> &bytes;
    std::size_t at{};
    bool short_read{};
};

// The Labyrinth's floor names by their text ID (the game's own English texts).
struct Name {
    std::uint16_t text;
    const char *name;
};
constexpr Name kCloisters[] = {
    {159, "Cloister of Heroes"},          {160, "Cloister of Beginnings"},     {161, "Cloister of Encounters"},
    {162, "Cloister of Jobs"},            {163, "Cloister of Adventure"},      {164, "Cloister of Affection"},
    {165, "Cloister of Agony"},           {166, "Cloister of Greed"},          {167, "Cloister of Inquiry"},
    {168, "Pinhole Galleria"},            {169, "Cloister of Mirages"},        {170, "Cloister of Hidden Keys"},
    {171, "Cloister of Demise"},          {172, "Galleria of Repose \"1\""},   {173, "Galleria of Repose \"2\""},
    {174, "Galleria of Repose \"3\""},    {194, "Cloister of Duels \"1\""},    {196, "Cloister of Duels \"2\""},
    {197, "Cloister of Duels \"3\""},     {198, "Cloister of Duels \"4\""},    {199, "Cloister of Rivals \"1\""},
    {200, "Cloister of Rivals \"2\""},    {201, "Cloister of Rivals \"3\""},   {202, "Galleria of Speed \"1\""},
    {203, "Galleria of Speed \"2\""},     {204, "Galleria of Speed \"3\""},
};

std::string names(const std::array<std::int32_t, kPartySlots> &ids, const char *(*character_name)(int)) {
    std::string list;
    for (const std::int32_t id : ids) {
        const char *name = id > 0 && character_name != nullptr ? character_name(id) : nullptr;
        if (name == nullptr) continue;
        if (!list.empty()) list += ", ";
        list += name;
    }
    return list.empty() ? "None" : list;
}

} // namespace

std::uint64_t fnv1a(const std::uint8_t *data, std::size_t size) {
    std::uint64_t h = 0xCBF29CE484222325ull;
    for (std::size_t i = 0; i < size; ++i) h = (h ^ data[i]) * 0x100000001B3ull;
    return h;
}

std::uint32_t board_medals(const std::vector<std::uint8_t> &board) {
    if (board.size() < kBoardMedals + 2u) return 0u;
    return static_cast<std::uint32_t>(board[kBoardMedals]) | static_cast<std::uint32_t>(board[kBoardMedals + 1u]) << 8;
}

SetGear take_gear(const std::uint8_t *set) {
    SetGear gear{};
    std::memcpy(gear.data(), set + kSetGearFirst, kSetGearFirstEnd - kSetGearFirst);
    std::memcpy(gear.data() + (kSetGearFirstEnd - kSetGearFirst), set + kSetGearSecond, kSetGearSecondEnd - kSetGearSecond);
    return gear;
}

void put_gear(std::uint8_t *set, const SetGear &gear) {
    std::memcpy(set + kSetGearFirst, gear.data(), kSetGearFirstEnd - kSetGearFirst);
    std::memcpy(set + kSetGearSecond, gear.data() + (kSetGearFirstEnd - kSetGearFirst), kSetGearSecondEnd - kSetGearSecond);
}

std::vector<std::uint8_t> encode(const Run &run) {
    Writer w;
    for (const char c : kMagic) w.u8(static_cast<std::uint8_t>(c));
    w.u32(kVersion);
    w.text(run.game);
    w.text(run.slot);
    w.u64(run.section_check);
    w.u32(run.entry_param);
    w.u32(run.sub_state);
    w.u32(run.floor_resource);
    for (const std::int32_t id : run.party_slots) w.u32(static_cast<std::uint32_t>(id));
    const Summary &s = run.summary;
    w.u16(s.cloister_text);
    w.u16(s.floor_number);
    w.u16(s.floor_index);
    for (const std::int32_t id : s.party) w.u32(static_cast<std::uint32_t>(id));
    for (const std::int32_t id : s.assists) w.u32(static_cast<std::uint32_t>(id));
    w.u32(s.medals);
    w.u32(s.points);
    w.block(run.board);
    w.block(run.inventory);
    w.u8(static_cast<std::uint8_t>(std::min<std::size_t>(run.members.size(), kPartySlots)));
    for (std::size_t i = 0; i < run.members.size() && i < kPartySlots; ++i) {
        const Member &m = run.members[i];
        w.u32(static_cast<std::uint32_t>(m.character));
        w.u16(m.ex);
        w.u32(m.hp_lost);
        for (const SetGear &set : m.gear)
            for (const std::uint8_t b : set) w.u8(b);
    }
    w.u64(fnv1a(w.bytes.data(), w.bytes.size()));
    return std::move(w.bytes);
}

std::optional<Run> decode(const std::vector<std::uint8_t> &bytes, std::string &error) {
    if (bytes.size() < sizeof kMagic + 4u + 8u || std::memcmp(bytes.data(), kMagic, sizeof kMagic) != 0) {
        error = "not a saved Labyrinth run";
        return std::nullopt;
    }
    const std::size_t body = bytes.size() - 8u;
    std::uint64_t stored = 0;
    for (int i = 7; i >= 0; --i) stored = stored << 8 | bytes[body + static_cast<std::size_t>(i)];
    if (stored != fnv1a(bytes.data(), body)) {
        error = "the file is damaged";
        return std::nullopt;
    }
    Reader r(bytes);
    r.at = sizeof kMagic;
    const std::uint32_t version = r.u32();
    if (version < kFirstVersion || version > kVersion) {
        error = "version " + std::to_string(version) + ", not " + std::to_string(kVersion);
        return std::nullopt;
    }
    Run run;
    run.game = r.text();
    run.slot = r.text();
    run.section_check = r.u64();
    run.entry_param = r.u32();
    run.sub_state = r.u32();
    run.floor_resource = r.u32();
    for (std::int32_t &id : run.party_slots) id = static_cast<std::int32_t>(r.u32());
    Summary &s = run.summary;
    s.cloister_text = r.u16();
    s.floor_number = r.u16();
    s.floor_index = r.u16();
    for (std::int32_t &id : s.party) id = static_cast<std::int32_t>(r.u32());
    for (std::int32_t &id : s.assists) id = static_cast<std::int32_t>(r.u32());
    s.medals = r.u32();
    s.points = r.u32();
    run.board = r.block();
    run.inventory = r.block();
    if (version >= 2u) {
        const std::size_t count = r.u8();
        if (count > kPartySlots) {
            error = "the file has more than five members";
            return std::nullopt;
        }
        for (std::size_t i = 0; i < count && !r.short_read; ++i) {
            Member m;
            m.character = static_cast<std::int32_t>(r.u32());
            m.ex = r.u16();
            m.hp_lost = r.u32();
            for (SetGear &set : m.gear)
                for (std::uint8_t &b : set) b = r.u8();
            run.members.push_back(m);
        }
    }
    if (r.short_read || r.at != body) {
        error = "the file is cut short or too long";
        return std::nullopt;
    }
    if (run.board.size() != kBoardSize || run.inventory.size() != kInventorySize) {
        error = "the board or the inventory is not the game's size";
        return std::nullopt;
    }
    s.medals = board_medals(run.board); // earlier files kept other words
    return run;
}

std::vector<std::uint8_t> merge_inventory(const std::vector<std::uint8_t> &current, const std::vector<std::uint8_t> &run) {
    std::vector<std::uint8_t> merged = current;
    if (current.size() != kInventorySize || run.size() != kInventorySize) return merged;
    for (std::size_t i = 0; i < kEquipmentCount + kAccessoryCount; ++i) merged[4u * i + 2u] = run[4u * i + 2u];
    for (std::size_t i = 0; i < kSummonCount; ++i) {
        merged[kSummonOffset + 4u * i + 1u] = run[kSummonOffset + 4u * i + 1u];
        merged[kSummonOffset + 4u * i + 3u] = run[kSummonOffset + 4u * i + 3u];
    }
    std::memcpy(merged.data() + kGilOffset, run.data() + kGilOffset, 4u);
    return merged;
}

std::string location(const Summary &summary) {
    for (const Name &n : kCloisters)
        if (n.text == summary.cloister_text) return std::string(n.name) + " " + std::to_string(summary.floor_number) + "F";
    return {};
}

std::string details(const Summary &summary, const char *(*character_name)(int)) {
    std::string text;
    if (const std::string where = location(summary); !where.empty()) text += where + "\n";
    text += "Party: " + names(summary.party, character_name) + "\n";
    text += "Assists: " + names(summary.assists, character_name) + "\n";
    text += "Medals: " + std::to_string(summary.medals);
    return text;
}

} // namespace d012::labyrinth_rules
