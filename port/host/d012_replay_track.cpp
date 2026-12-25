// The replay track's format, key and checks (d012_replay_track.hpp). MIT
// licence; see port/README.md.
#include "d012_replay_track.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace d012::replay {
namespace {

// REPLAY.BIN's plaintext (docs/research/replay-module.md 5): file offset =
// replay offset + 0xE8.
constexpr std::size_t kSetup = 0xE8u;         // the format word, then the set-up and the music
constexpr std::size_t kRecords = 0x23D0u;     // fighter 0's records; fighter 1's follow
constexpr std::size_t kRecordsSize = 0x3F48u; // 5,400 records of 3 bytes
constexpr std::size_t kCounts = 0xA260u;      // the two record counts
constexpr std::size_t kFrames = 0xBE94u;      // +0xBDAC, the recorder's clock
constexpr std::size_t kSide = 0xBE9Cu;        // +0xBDB4, the player's side
constexpr std::uint32_t kMaxRecords = 5400u;
constexpr std::size_t kFighterSetup = 0x1060u; // a fighter's set-up, whose first byte is its ID
constexpr std::uint8_t kLastFighter = 32u;     // the last the game's own disc puts in a battle

constexpr char kMagic[4] = {'P', 'C', 'R', 'T'};

std::uint32_t ld32(std::span<const std::uint8_t> b, std::size_t at) {
    return static_cast<std::uint32_t>(b[at]) | static_cast<std::uint32_t>(b[at + 1]) << 8 |
           static_cast<std::uint32_t>(b[at + 2]) << 16 | static_cast<std::uint32_t>(b[at + 3]) << 24;
}

struct Writer {
    std::vector<std::uint8_t> out;
    void u8(std::uint8_t v) { out.push_back(v); }
    void u16(std::uint16_t v) {
        out.push_back(static_cast<std::uint8_t>(v));
        out.push_back(static_cast<std::uint8_t>(v >> 8));
    }
    void u32(std::uint32_t v) {
        for (int i = 0; i < 4; ++i) out.push_back(static_cast<std::uint8_t>(v >> (8 * i)));
    }
    void u64(std::uint64_t v) {
        for (int i = 0; i < 8; ++i) out.push_back(static_cast<std::uint8_t>(v >> (8 * i)));
    }
    void f32(float v) {
        std::uint32_t w;
        std::memcpy(&w, &v, 4);
        u32(w);
    }
};

struct Reader {
    std::span<const std::uint8_t> in;
    std::size_t at = 0u;
    bool failed = false;
    bool take(std::size_t n) {
        if (failed || in.size() - at < n) return failed = true, false;
        return true;
    }
    std::uint8_t u8() {
        if (!take(1)) return 0u;
        return in[at++];
    }
    std::uint16_t u16() {
        if (!take(2)) return 0u;
        const std::uint16_t v = static_cast<std::uint16_t>(in[at] | in[at + 1] << 8);
        at += 2;
        return v;
    }
    std::uint32_t u32() {
        if (!take(4)) return 0u;
        const std::uint32_t v = ld32(in, at);
        at += 4;
        return v;
    }
    std::uint64_t u64() {
        const std::uint64_t lo = u32();
        return lo | static_cast<std::uint64_t>(u32()) << 32;
    }
    float f32() {
        const std::uint32_t w = u32();
        float v;
        std::memcpy(&v, &w, 4);
        return v;
    }
};

// FNV-1a, 64 bits: a self-check, not a defence against a made-up file.
struct Fnv {
    std::uint64_t h = 0xCBF29CE484222325ull;
    void add(std::span<const std::uint8_t> bytes) {
        for (const std::uint8_t b : bytes) {
            h ^= b;
            h *= 0x100000001B3ull;
        }
    }
};

StickSlot normal(StickSlot s) { return s.present ? StickSlot{1u, s.x, s.y} : StickSlot{}; }
CameraSlot normal(CameraSlot s) { return s.present ? CameraSlot{1u, s.turn, s.closer, s.yaw, s.look_closer} : CameraSlot{}; }
MoveSlot normal(MoveSlot s) { return s; }

template <typename Slot, typename Put>
void put_stream(Writer &w, const std::vector<Slot> &slots, std::uint32_t frames, Put put) {
    struct Run {
        Slot slot;
        std::uint32_t length;
    };
    std::vector<Run> runs;
    for (std::uint32_t f = 0; f < frames; ++f) {
        const Slot s = normal(f < slots.size() ? slots[f] : Slot{});
        if (!runs.empty() && runs.back().slot == s && runs.back().length < 0xFFFFu)
            ++runs.back().length;
        else
            runs.push_back({s, 1u});
    }
    w.u32(static_cast<std::uint32_t>(runs.size()));
    for (const Run &r : runs) {
        put(w, r.slot);
        w.u16(static_cast<std::uint16_t>(r.length));
    }
}

template <typename Slot, typename Get>
bool get_stream(Reader &r, std::vector<Slot> &slots, std::uint32_t frames, Get get, std::string &why) {
    const std::uint32_t count = r.u32();
    if (r.failed || count > frames) return why = "a stream holds more runs than frames", false;
    slots.clear();
    slots.reserve(frames);
    for (std::uint32_t i = 0; i < count; ++i) {
        Slot s{};
        if (!get(r, s)) return why = "a run's present byte is neither 0 nor 1", false;
        const std::uint32_t length = r.u16();
        if (r.failed) return why = "the track is cut short", false;
        if (length == 0u || slots.size() + length > frames) return why = "a stream's runs do not add up", false;
        slots.insert(slots.end(), length, s);
    }
    if (slots.size() != frames) return why = "a stream's runs do not add up", false;
    return true;
}

} // namespace

std::uint32_t crc32(std::span<const std::uint8_t> bytes) {
    std::uint32_t crc = 0xFFFFFFFFu;
    for (const std::uint8_t b : bytes) {
        crc ^= b;
        for (int i = 0; i < 8; ++i) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

namespace {
// Every move made within the track's frames.
std::uint8_t moves_made(const Track &track) {
    std::uint8_t made = 0u;
    for (const auto &stream : track.moves) {
        const std::size_t n = std::min<std::size_t>(stream.size(), track.frames);
        for (std::size_t i = 0; i < n; ++i) made = static_cast<std::uint8_t>(made | stream[i].moves);
    }
    return made;
}
} // namespace

bool has_moves(const Track &track) { return moves_made(track) != 0u; }

std::uint16_t format_of(const Track &track) {
    const std::uint8_t made = moves_made(track);
    if (made == 0u) return 1u;
    if ((made & kR2Held) != 0u) return 4u;
    return (made & ~static_cast<unsigned>(kFormat2Moves)) == 0u ? std::uint16_t{2u} : std::uint16_t{3u};
}

std::vector<std::uint8_t> encode(const Track &track) {
    Writer w;
    for (const char c : kMagic) w.u8(static_cast<std::uint8_t>(c));
    // Format 1 unless a move was made by its own key, 2 unless one was that
    // format 2's copies do not know, and 4 only with R2 held, so older copies
    // play every track they can.
    const std::uint16_t format = format_of(track);
    const bool moves = format >= 2u;
    w.u16(format);
    // Only a track that says more than rules 1 can is of rules 2.
    w.u16((track.rules.switches & kOwnWalks) != 0u ? std::uint16_t{2u} : track.rules_version);
    w.u32(track.rules.switches);
    w.f32(track.rules.dead_zone);
    w.f32(track.rules.follow_degrees);
    w.f32(track.rules.game_dead_zone);
    w.u64(track.key);
    w.u32(track.frames);
    const std::size_t identity = std::min<std::size_t>(track.identity.size(), 0xFFFFu);
    w.u16(static_cast<std::uint16_t>(identity));
    for (std::size_t i = 0; i < identity; ++i) w.u8(static_cast<std::uint8_t>(track.identity[i]));
    for (const auto &stream : track.sticks)
        put_stream(w, stream, track.frames, [](Writer &out, const StickSlot &s) {
            out.u8(s.present);
            out.u8(s.x);
            out.u8(s.y);
        });
    for (const auto &stream : track.cameras)
        put_stream(w, stream, track.frames, [](Writer &out, const CameraSlot &s) {
            out.u8(s.present);
            out.f32(s.turn);
            out.f32(s.closer);
            out.f32(s.yaw);
            out.f32(s.look_closer);
        });
    if (moves)
        for (const auto &stream : track.moves)
            put_stream(w, stream, track.frames, [](Writer &out, const MoveSlot &s) { out.u8(s.moves); });
    w.u32(crc32(w.out));
    return w.out;
}

DecodeResult decode(std::span<const std::uint8_t> bytes) {
    DecodeResult result;
    if (bytes.size() < 4u + 4u || std::memcmp(bytes.data(), kMagic, 4) != 0) {
        result.reason = "no track after the game's data";
        return result;
    }
    Reader r{bytes, 4u};
    const std::uint16_t format = r.u16();
    result.track.rules_version = r.u16();
    if (format > kFormatVersion || result.track.rules_version > kRulesVersion) {
        result.status = Decoded::Newer;
        result.reason = "made by a newer version (format " + std::to_string(format) + ", rules " +
                        std::to_string(result.track.rules_version) + ")";
        return result;
    }
    if (format == 0u || result.track.rules_version == 0u) {
        result.reason = "an unknown version";
        return result;
    }
    if (bytes.size() < 8u || crc32(bytes.first(bytes.size() - 4u)) != ld32(bytes, bytes.size() - 4u)) {
        result.reason = "the track's CRC does not match";
        return result;
    }
    // From here the reader stops before the CRC.
    r.in = bytes.first(bytes.size() - 4u);
    Track &t = result.track;
    t.rules.switches = r.u32();
    if (t.rules_version < 2u) t.rules.switches &= ~(kOwnWalks | kAnalogWalk1);
    t.rules.dead_zone = r.f32();
    t.rules.follow_degrees = r.f32();
    t.rules.game_dead_zone = r.f32();
    t.key = r.u64();
    t.frames = r.u32();
    const std::uint16_t identity = r.u16();
    if (r.failed || !r.take(identity)) {
        result.reason = "the track is cut short";
        return result;
    }
    t.identity.assign(reinterpret_cast<const char *>(bytes.data() + r.at), identity);
    r.at += identity;
    if (t.frames > kMaxFrames) {
        result.reason = "more frames than a replay holds";
        return result;
    }
    for (auto &stream : t.sticks)
        if (!get_stream(r, stream, t.frames,
                        [](Reader &in, StickSlot &s) {
                            s.present = in.u8();
                            s.x = in.u8();
                            s.y = in.u8();
                            return s.present <= 1u;
                        },
                        result.reason))
            return result;
    for (auto &stream : t.cameras)
        if (!get_stream(r, stream, t.frames,
                        [](Reader &in, CameraSlot &s) {
                            s.present = in.u8();
                            s.turn = in.f32();
                            s.closer = in.f32();
                            s.yaw = in.f32();
                            s.look_closer = in.f32();
                            return s.present <= 1u;
                        },
                        result.reason))
            return result;
    if (format >= 2u)
        for (auto &stream : t.moves)
            if (!get_stream(r, stream, t.frames,
                            [](Reader &in, MoveSlot &s) {
                                s.moves = in.u8();
                                return true;
                            },
                            result.reason))
                return result;
    if (r.at != r.in.size()) {
        result.reason = "bytes after the last stream";
        return result;
    }
    result.status = Decoded::Ok;
    return result;
}

bool is_native(std::span<const std::uint8_t> native) {
    return native.size() == kNativeSize && ld32(native, 0) == 1u && ld32(native, 4) == kNativeSize &&
           ld32(native, kSetup) == kNativeMagic;
}

std::optional<std::uint32_t> native_frames(std::span<const std::uint8_t> native) {
    if (!is_native(native)) return std::nullopt;
    const std::uint32_t frames = ld32(native, kFrames);
    if (frames > kMaxFrames) return std::nullopt;
    return frames;
}

namespace {

// The inputs' part of both keys, after whatever of the set-up comes first.
bool add_inputs(std::span<const std::uint8_t> native, Fnv &h) {
    for (std::size_t f = 0; f < 2u; ++f) {
        const std::uint32_t count = ld32(native, kCounts + 4u * f);
        if (count > kMaxRecords) return false;
        h.add(native.subspan(kRecords + f * kRecordsSize, count * 3u));
    }
    h.add(native.subspan(kCounts, 8u));
    h.add(native.subspan(kFrames, 4u));
    h.add(native.subspan(kSide, 4u));
    return true;
}

} // namespace

std::optional<std::uint64_t> native_key(std::span<const std::uint8_t> native) {
    if (!is_native(native)) return std::nullopt;
    Fnv h;
    h.add(native.subspan(kSetup, kRecords - kSetup));
    if (!add_inputs(native, h)) return std::nullopt;
    return h.h;
}

std::optional<std::uint64_t> native_battle_key(std::span<const std::uint8_t> native) {
    if (!is_native(native)) return std::nullopt;
    Fnv h;
    h.add(native.subspan(kSetup, 4u));
    if (!add_inputs(native, h)) return std::nullopt;
    return h.h;
}

std::optional<std::vector<std::uint8_t>> native_directions(std::span<const std::uint8_t> native, int fighter) {
    const auto frames = native_frames(native);
    if (!frames || fighter < 0 || fighter > 1) return std::nullopt;
    const std::uint32_t count = ld32(native, kCounts + 4u * static_cast<std::size_t>(fighter));
    if (count > kMaxRecords) return std::nullopt;
    std::vector<std::uint8_t> directions;
    directions.reserve(*frames);
    const std::size_t base = kRecords + static_cast<std::size_t>(fighter) * kRecordsSize;
    for (std::uint32_t i = 0; i < count; ++i) {
        const std::size_t at = base + 3u * i;
        const std::uint32_t code = static_cast<std::uint32_t>(native[at]) << 16 |
                                   static_cast<std::uint32_t>(native[at + 1]) << 8 | native[at + 2];
        const std::uint32_t run = code & 0xFFu;
        if (run == 0u || directions.size() + run > *frames) return std::nullopt;
        // Mask bits 4 to 7: the stick's up, down, left and right (the
        // recorder's table at main 0x089D7758).
        directions.insert(directions.end(), run, static_cast<std::uint8_t>((code >> 8 >> 4) & 0xFu));
    }
    if (directions.size() != *frames) return std::nullopt;
    return directions;
}

std::uint8_t stick_directions(std::uint8_t x, std::uint8_t y, float game_dead_zone) {
    // As main 0x08872138 tests each axis: the byte less 127.5, past the dead
    // zone on either side (the positive side's edge included).
    const auto axis = [&](std::uint8_t b, std::uint8_t low, std::uint8_t high) -> std::uint8_t {
        float v = static_cast<float>(b) - 127.5f;
        if (!(v <= 0.0f)) {
            v = v - game_dead_zone;
            return v < 0.0f ? 0u : high;
        }
        v = v + game_dead_zone;
        return v <= 0.0f ? low : 0u;
    };
    return static_cast<std::uint8_t>(axis(y, 1u, 2u) | axis(x, 4u, 8u));
}

bool bits_match(const Track &track, std::span<const std::uint8_t> native, std::string &why) {
    const auto frames = native_frames(native);
    if (!frames) return why = "not a replay's data", false;
    if (track.frames != *frames)
        return why = "the track has " + std::to_string(track.frames) + " frames, the replay " +
                     std::to_string(*frames),
               false;
    for (int f = 0; f < 2; ++f) {
        const auto &slots = track.sticks[static_cast<std::size_t>(f)];
        const auto any = std::find_if(slots.begin(), slots.end(), [](const StickSlot &s) { return s.present != 0u; });
        if (any == slots.end()) continue;
        const auto directions = native_directions(native, f);
        if (!directions) return why = "fighter " + std::to_string(f) + "'s records do not add up to the frames", false;
        const std::size_t n = std::min<std::size_t>(slots.size(), *frames);
        for (std::size_t i = 0; i < n; ++i) {
            if (!slots[i].present) continue;
            const std::uint8_t bits = stick_directions(slots[i].x, slots[i].y, track.rules.game_dead_zone);
            if (bits != (*directions)[i])
                return why = "fighter " + std::to_string(f) + ", frame " + std::to_string(i) + ": the stick (" +
                             std::to_string(slots[i].x) + ", " + std::to_string(slots[i].y) + ") gives bits " +
                             std::to_string(bits) + ", the record " + std::to_string((*directions)[i]),
                       false;
        }
    }
    return true;
}

bool walks_analog(const Rules &rules, int fighter) {
    if ((rules.switches & kOwnWalks) == 0u || fighter == 0) return (rules.switches & kAnalogWalk) != 0u;
    return (rules.switches & kAnalogWalk1) != 0u;
}

namespace {

constexpr const char *kNoMod = "no mod";
constexpr const char *kModPrefix = "mod ";

// A mod's name as a message may show it: no control characters, and no
// more than kModNameLength bytes, cut between characters.
std::string shown_name(const std::string &name) {
    std::string out;
    for (const char c : name) {
        const auto b = static_cast<unsigned char>(c);
        if (b >= 0x20u && b != 0x7Fu) out += c;
    }
    if (out.size() > kModNameLength) {
        std::size_t end = kModNameLength;
        while (end > 0u && (static_cast<unsigned char>(out[end]) & 0xC0u) == 0x80u) --end;
        out.resize(end);
    }
    return out;
}

} // namespace

std::string mod_text(const std::string &id, const std::string &name) {
    if (id.empty()) return kNoMod;
    return std::string(kModPrefix) + id + " " + shown_name(name);
}

Mod mod_of(const std::string &identity) {
    Mod mod;
    if (identity == kNoMod) {
        mod.known = true;
        return mod;
    }
    const std::string prefix = kModPrefix;
    if (identity.compare(0, prefix.size(), prefix) != 0) return mod;
    const std::string rest = identity.substr(prefix.size());
    const std::size_t space = rest.find(' ');
    const std::string id = rest.substr(0, space);
    if (id.empty()) return mod;
    mod.known = true;
    mod.id = id;
    if (space != std::string::npos) mod.name = shown_name(rest.substr(space + 1u));
    return mod;
}

bool modded_fighter(std::span<const std::uint8_t> native) {
    if (!is_native(native)) return false;
    for (std::size_t f = 0; f < 2u; ++f) {
        const std::uint8_t id = native[kSetup + 4u + f * kFighterSetup];
        if (id == 0u || id > kLastFighter) return true;
    }
    return false;
}

std::string mod_refusal(const Mod &track_mod, const std::string &id, bool modded_fighters) {
    if (!track_mod.known) {
        if (id.empty() && modded_fighters) return "This replay was made with a disc mod. Turn on that mod to play it.";
        return {};
    }
    if (track_mod.id == id) return {};
    if (track_mod.id.empty()) return "This replay was made without a disc mod. Turn off the disc mod to play it.";
    if (track_mod.name.empty()) return "This replay was made with a disc mod. Turn on that mod to play it.";
    return "This replay was made with the disc mod " + track_mod.name + ". Turn on that mod to play it.";
}

bool needed(const Track &track, std::string &why) {
    if (const Mod mod = mod_of(track.identity); mod.known && !mod.id.empty()) {
        why = "fought with the disc mod " + mod.name;
        return true;
    }
    {
        for (int f = 0; f < 2; ++f) {
            if (!walks_analog(track.rules, f)) continue;
            const auto &slots = track.sticks[static_cast<std::size_t>(f)];
            const std::size_t n = std::min<std::size_t>(slots.size(), track.frames);
            for (std::size_t i = 0; i < n; ++i) {
                if (!slots[i].present) continue;
                // As pad_smooth_stick (port/decomp/pad.c) measures a push.
                const float bx = static_cast<float>(slots[i].x) - 128.0f, by = static_cast<float>(slots[i].y) - 128.0f;
                const float x = bx / (bx < 0.0f ? 128.0f : 127.0f), y = by / (by < 0.0f ? 128.0f : 127.0f);
                if (std::fmax(std::fabs(x), std::fabs(y)) > track.rules.dead_zone)
                    return why = "fighter " + std::to_string(f) + " walked by the stick from frame " + std::to_string(i),
                           true;
            }
        }
    }
    for (int c = 0; c < 2; ++c) {
        const auto &slots = track.cameras[static_cast<std::size_t>(c)];
        const std::size_t n = std::min<std::size_t>(slots.size(), track.frames);
        for (std::size_t i = 0; i < n; ++i) {
            const CameraSlot &s = slots[i];
            if (s.present && (s.turn != 0.0f || s.closer != 0.0f || s.yaw != 0.0f || s.look_closer != 0.0f))
                return why = "camera " + std::to_string(c) + " turned by the stick or mouse from frame " +
                             std::to_string(i),
                       true;
        }
    }
    for (int f = 0; f < 2; ++f) {
        const auto &slots = track.moves[static_cast<std::size_t>(f)];
        const std::size_t n = std::min<std::size_t>(slots.size(), track.frames);
        for (std::size_t i = 0; i < n; ++i)
            if (slots[i].moves != 0u)
                return why = "fighter " + std::to_string(f) +
                             ((slots[i].moves & kR2Held) != 0u ? " held R2 from frame "
                                                               : " made a move by its own key from frame ") +
                             std::to_string(i),
                       true;
    }
    why = "the game's own bits replay it";
    return false;
}

} // namespace d012::replay
