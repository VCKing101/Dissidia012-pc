// The port's input saved with a battle replay (docs/port/replay-input-track.md):
// the track that follows the game's 48,800 bytes in a PCREPLAY.BIN, its key
// and its checks. Plain functions on bytes, with no guest access, so
// d012_tests can run them. MIT licence; see port/README.md.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace d012::replay {

// REPLAY.BIN's plaintext: the save code's two words and padding, then the
// replay object from +0x0000 to +0xBDB8 (docs/research/replay-module.md 5).
inline constexpr std::size_t kNativeSize = 0xBEA0u;
inline constexpr std::uint32_t kNativeMagic = 0x20081106u;
// Each fighter's 5,400 records of up to 255 frames: no replay is longer.
inline constexpr std::uint32_t kMaxFrames = 5400u * 255u;

// This layout (4.3), and the walk and camera maths it was recorded with
// (3.7). A build plays every version up to its own and refuses a newer one.
// Format 2 adds the moves streams; a track without a move is still written as
// format 1, so older copies play it. Format 3 is format 2 with a move those
// copies do not know (one past kFormat2Moves), which they would leave out;
// format 4 the same with R2 held (kR2Held).
inline constexpr std::uint16_t kFormatVersion = 4u;
inline constexpr std::uint8_t kFormat2Moves = 0x3Fu;  // the dodge to the HP assist
inline constexpr std::uint16_t kRulesVersion = 2u;

// Rules::switches.
inline constexpr std::uint32_t kAnalogWalk = 1u;   // battle fighters walked by the port's stick
inline constexpr std::uint32_t kStickCamera = 2u;  // the right-stick camera
inline constexpr std::uint32_t kMouseCamera = 4u;  // the mouse camera
// Rules 2, an online battle: each player's own choice. kAnalogWalk is then
// fighter 0's alone, and kAnalogWalk1 fighter 1's. Rules 1 (kAnalogWalk for
// both) is still written for every other battle, so that older copies play it.
inline constexpr std::uint32_t kOwnWalks = 8u;
inline constexpr std::uint32_t kAnalogWalk1 = 16u;

// The rules the battle ran with. A playback uses these, whatever the
// player's settings are then.
struct Rules {
    std::uint32_t switches = 0u;
    float dead_zone = 0.1f;         // the analog walk's radial dead zone, a fraction of the nub's range
    float follow_degrees = 0.0f;    // the camera follow's dead zone, degrees each side
    float game_dead_zone = 100.0f;  // the pad manager's (+0x258): where the game's direction bits start
    bool operator==(const Rules &) const = default;
};

// Whether fighter 0 or 1 is walked by the port's stick under these rules.
[[nodiscard]] bool walks_analog(const Rules &rules, int fighter);

// One fighter's left stick in a frame: the two bytes the dead-zone routine
// (main 0x08872138) got from that frame's poll. Not present for a pad with no
// stick (it gets 127.5) or a frame that was not seen.
struct StickSlot {
    std::uint8_t present = 0u;
    std::uint8_t x = 0u;
    std::uint8_t y = 0u;
    bool operator==(const StickSlot &) const = default;
};

// The camera of one logical pad in a frame: what the right stick and the
// mouse asked of it, after the player's camera settings (d012_camera.cpp,
// camera_stick). Present when the port drove that camera that frame.
struct CameraSlot {
    std::uint8_t present = 0u;
    float turn = 0.0f;
    float closer = 0.0f;
    float yaw = 0.0f;          // the mouse's direct degrees
    float look_closer = 0.0f;  // and its closer degrees
    bool operator==(const CameraSlot &) const = default;
};

// The battle moves one fighter's player held by their own keys in a frame
// (d012_combo_moves.hpp): bit i for combo_moves::kMoves[i]. The game's bits
// do not hold them, since those keys press no button the game records. And
// kR2Held, for the R2 a disc mod reads (combo_moves::kDevkitR2), which the
// game's records have no bit for either.
inline constexpr std::uint8_t kR2Held = 0x80u;
struct MoveSlot {
    std::uint8_t moves = 0u;
    bool operator==(const MoveSlot &) const = default;
};

struct Track {
    std::uint16_t rules_version = 1u;
    Rules rules;
    std::uint64_t key = 0u;     // native_key of the replay it belongs to
    std::uint32_t frames = 0u;  // the recorder's clock at the save (+0xBDAC)
    std::string identity;       // the disc mod the battle was fought with (Mod); empty in 0.9.x's files
    // A slot a frame, from frame 0; a shorter stream is padded with slots
    // not present, a longer one is cut at `frames`.
    std::array<std::vector<StickSlot>, 2> sticks;
    std::array<std::vector<CameraSlot>, 2> cameras;
    // From format 2: each fighter's moves; empty in a format 1 file.
    std::array<std::vector<MoveSlot>, 2> moves;
};

// Whether any fighter made a move by its own key, or held R2, within the
// track's frames.
[[nodiscard]] bool has_moves(const Track &track);
// The format the track is written as: the oldest that holds it.
[[nodiscard]] std::uint16_t format_of(const Track &track);

// The track's bytes (4.3), little-endian, ended by a CRC-32.
[[nodiscard]] std::vector<std::uint8_t> encode(const Track &track);
// The CRC-32 (IEEE) that ends it.
[[nodiscard]] std::uint32_t crc32(std::span<const std::uint8_t> bytes);

// The disc mod a battle was fought with, as a track's identity keeps it: the
// mod's identity (portablekit::patched::identity()) and its file's name.
struct Mod {
    bool known = false;  // false: a track of 0.9.0 or 0.9.1, which says nothing of mods
    std::string id;      // empty: no mod
    std::string name;    // for the player
};
[[nodiscard]] std::string mod_text(const std::string &id, const std::string &name);
// The name comes from the file, so it is cut to kModNameLength bytes of UTF-8
// and its control characters are taken out.
[[nodiscard]] Mod mod_of(const std::string &identity);
inline constexpr std::size_t kModNameLength = 60u;

// Whether a fighter of a REPLAY.BIN's plaintext has an ID the game's own disc
// cannot put in a battle (1 to 32 are its fighters; Aerith, 33, is an assist
// there and stays loading for good).
[[nodiscard]] bool modded_fighter(std::span<const std::uint8_t> native);

// What to tell the player when a replay cannot be played with the mod this run
// plays (`id` empty: none), or empty when it can. `track_mod` is the file's
// own, and unknown for a replay with none.
[[nodiscard]] std::string mod_refusal(const Mod &track_mod, const std::string &id, bool modded_fighters);

enum class Decoded { Ok, Broken, Newer };
struct DecodeResult {
    Decoded status = Decoded::Broken;
    Track track;
    std::string reason;
};
[[nodiscard]] DecodeResult decode(std::span<const std::uint8_t> bytes);

// Whether `native` is a REPLAY.BIN's plaintext: its size, the save code's two
// words and the format word.
[[nodiscard]] bool is_native(std::span<const std::uint8_t> native);
// The frames recorded (+0xBDAC), from a native plaintext.
[[nodiscard]] std::optional<std::uint32_t> native_frames(std::span<const std::uint8_t> native);
// The key of 3.3: a 64-bit hash of the format word and set-up, both fighters'
// records up to their counts, the counts, the frames and the player's side.
// Camera Edit and Save data leave all of these as they were. None when the
// counts are out of range.
[[nodiscard]] std::optional<std::uint64_t> native_key(std::span<const std::uint8_t> native);
// The same hash without the set-up (0xEC to 0x23D0): the battle's inputs, what
// tells one replay from another as it plays. A replay recorded on player side 1
// has the fighters' set-ups swap six bytes as the game loads it, so its set-up
// as it plays is not the file's.
[[nodiscard]] std::optional<std::uint64_t> native_battle_key(std::span<const std::uint8_t> native);
// A fighter's four stick-direction bits each frame, from its records: bit 0
// up, 1 down, 2 left, 3 right. None when its runs do not add up to the
// frames recorded.
[[nodiscard]] std::optional<std::vector<std::uint8_t>> native_directions(std::span<const std::uint8_t> native,
                                                                         int fighter);
// The same four bits from a stick's two bytes, as the game's dead-zone
// routine sets them.
[[nodiscard]] std::uint8_t stick_directions(std::uint8_t x, std::uint8_t y, float game_dead_zone);

// The third check of 3.3: the track has the native part's frames, and each
// present stick slot's bytes give that frame's native bits. `why` says where
// it fails.
[[nodiscard]] bool bits_match(const Track &track, std::span<const std::uint8_t> native, std::string &why);

// 3.4: whether the battle needs its track, because the native bits alone
// would not replay it: a fighter's stick past the analog walk's dead zone
// while the analog walk was on, a camera turned by the right stick or the
// mouse, a move made by its own key, or R2 held. `why` says which.
[[nodiscard]] bool needed(const Track &track, std::string &why);

} // namespace d012::replay
