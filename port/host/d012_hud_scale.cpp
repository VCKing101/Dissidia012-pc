// HUD size: see d012_hud_scale.hpp and docs/port/hud-size.md.
//
// How it is drawn. Port markers either side of the HUD layer (main
// 0x088CED50) have the renderer draw the 2D draws between them at the
// setting's scale (VulkanRenderer::set_interface_scale), each group of draws
// about one point of the screen, so that a part at an edge or in a corner
// stays there. Markers before each piece's quads and texts name its group.
// The layout draw batches all a holder's quads, so a batch is sent in pieces.
//
// The groups. A holder (one layout) is one group, drawn about the edge or
// corner nearest to it (holder_anchor: the column it is drawn in, the row it
// is placed in), so that a card or window stays whole: its rows sit in other
// places than its frame. On the world map and a board every holder is one,
// the party's row goes to the bottom-left corner and a strip across the
// screen (the KP banner) is drawn as it is. Some holders have parts in more than one column of the screen, for
// both players: the gauges (player 1's at 0,272, player 2's at 480,272) and
// the depth-only quads that cut them to length (huge slanted quads, which
// must move with their gauge), or the Brave pool's digits with player 2's.
// There each element is a group of its own, drawn about the point of the
// screen its place (+0x10/+0x14) is nearest, by thirds. The lock-on cursor
// follows a fighter (placed by battle 0x08B418C8), so it keeps its place and
// only changes size. Draws in the layer that are no element's (the HP
// numbers, the level and Bravery bonus figures, drawn by battle code from
// inside the layer) go by their side of the screen. In the second list
// (main 0x088CEE0C) only the Brave counters (layer 50), not the pause.
//
// When: in a fight (FIELD's phase 3 with its fighters, in any mode), on the
// world map (the battle overlay loaded, no fighters) and on a gateway board; not in the menus, nor on the VS and
// Opponent Info pages or the results, which are drawn while FIELD is there.
// A board (the menu overlay, FIELD there) is told from the menus over it
// by its HUD's layouts (field_hud): the layer is scaled from the first of
// them. On the world map and a board, a layout that covers the screen or
// spans its width (a title, a dialog's window, a menu; stop_here) and all
// after it are drawn as they are. settings.ini game.hud_size,
// a percentage from 50 to 100, 100 by default (nothing changed); the HUD is
// only made smaller. D012_HUD_SIZE overrides it.
// D012_TRACE_HUD_SCALE=N logs the lists' holders and elements every Nth HUD
// layer (1: every 120th), and the callers of the other GE draws.
//
// MIT licence; see port/README.md.

#include "d012_hud_scale.hpp"

#include "d012_decomp_harness.hpp"
#include "d012_training.hpp"
#include "d012_versus.hpp"

#include "install/user_data.hpp"

#if defined(PORTABLEKIT_HAS_RENDERER)
#include "gpu/vulkan_renderer.hpp"
#include "ui/layer.hpp"
#include "ui/ui.hpp"
#include "ui/widgets.hpp"
#endif

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

namespace d012::hud_scale {
namespace {

// main
constexpr std::uint32_t kHudLayer = 0x088CED50u;       // (manager): the first sprite list's draw
constexpr std::uint32_t kSecondList = 0x088CEE0Cu;     // (manager): the second sprite list's draw
constexpr std::uint32_t kNodeTexts = 0x088D9E48u;      // (node, z)
constexpr std::uint32_t kLayoutDraw = 0x088D16F4u;     // (manager, list)
constexpr std::uint32_t kLayoutDrawEnd = 0x088D2980u;
constexpr std::uint32_t kLayoutWalk = 0x088DBE64u;     // (holder, animation, ..., element) -> vertices
constexpr std::uint32_t kLayoutWalkFromDraw = 0x088D1874u;
constexpr std::uint32_t kGuDrawArray = 0x089A0520u;    // (prim, vtype, count, indices, vertices)
constexpr std::uint32_t kGuDrawArrayN = 0x089A05F0u;   // (prim, vtype, count, lines, indices, vertices)
constexpr std::uint32_t kSetPosition = 0x088D9C60u;    // (instance, x, y)
constexpr std::uint32_t kGuContext = 0x09AF6830u;      // -> libGu's current list; write cursor at +8
constexpr std::uint32_t kBattleManager = 0x089D6A10u;  // -> FIELD (battle and the world map)
constexpr std::uint32_t kFieldMode = 0x4Cu;
// FIELD's phase: 0 and 1 the VS and Opponent Info pages, 2 the entrance
// quotes, 3 the fight, 4 its end and the results (docs/port/battle-video.md).
constexpr std::uint32_t kFieldPhase = 0x48u;
constexpr std::uint32_t kFightPhase = 3u;
constexpr std::uint32_t kEndPhase = 4u;  // the final blow, VICTORY, the results
constexpr std::uint32_t kBattleCode = 0x08B2F2E4u;     // battle overlay code (d012_discord.cpp)
// battle: the lock-on cursor's placing (d012_split_view.cpp, kCursorCaller).
constexpr std::uint32_t kCursorCaller = 0x08B418C8u;
// The layout draw's quads: 16-byte vertices (16-bit UV, 8888 colour, 16-bit
// position), through mode, four to a quad.
constexpr std::uint32_t kQuadVertexType = 0x0080011Eu;
constexpr std::uint32_t kThroughMode = 0x00800000u;  // a vertex type's bit: screen positions

// Port markers (GE NOPs, VulkanRenderer::kMarkerScale*).
constexpr std::uint32_t kMarker = 0x00A50000u;
constexpr std::uint32_t kMarkerZoomBegin = kMarker | 3u, kMarkerZoomEnd = kMarker | 4u;
constexpr std::uint32_t kMarkerScaleBegin = kMarker | 7u, kMarkerScaleEnd = kMarker | 8u;
constexpr std::uint32_t kMarkerAnchor = kMarker | 0x1000u;
constexpr std::uint32_t kMarkerGroupHigh = kMarker | 0x2000u, kMarkerGroupLow = kMarker | 0x3000u;
constexpr std::uint32_t kAnchorAuto = 0u, kAnchorOwnMiddle = 10u, kAnchorNone = 11u;
// A point anywhere along the bottom row: | x (VulkanRenderer::kScaleAnchorAcross).
constexpr std::uint32_t kAnchorAcrossBottom = 0x800u | (2u << 9u);

// The second list's holders drawn at the HUD size: the Brave counters'
// (layer 50: player 1's digits, the Brave pool's and player 2's), not the
// pause's (layer 200).
constexpr std::uint32_t kHolderLayer = 0x15u;
constexpr std::uint8_t kCounterLayer = 50u;

constexpr const char *kSizeKey = "game.hud_size";
constexpr int kSmallest = 50, kLargest = 100, kStep = 5;

bool ram(std::uint32_t a) { return a >= 0x08800000u && a < 0x0A000000u; }

float as_float(std::uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

bool battle_resident(Guest *g) {
    return g_ld32(g, kBattleCode) == 0x27BDFFF0u && g_ld32(g, kBattleCode + 4u) == 0x2CA60006u;
}

// -1: no FIELD (the menus); else FIELD's mode (0 the world map, 4 Quick Battle...).
int field_mode(Guest *g) {
    if (!battle_resident(g)) return -1;
    const std::uint32_t field = g_ld32(g, kBattleManager);
    return ram(field) ? static_cast<int>(g_ld32(g, field + kFieldMode)) : -1;
}

// FIELD's fighters (+0x38, +0x3C) and the fight's HUD (+0x7A4): set from the
// VS page to the end of a fight, 0 on the world map.
bool fighters_in(Guest *g, std::uint32_t field) {
    return g_ld32(g, field + 0x38u) != 0u || g_ld32(g, field + 0x3Cu) != 0u || g_ld32(g, field + 0x7A4u) != 0u;
}

// The world map: the battle overlay loaded, FIELD there, no fighters. FIELD's
// mode and phase are no guide there: after a fight elsewhere (Quick Battle,
// say) they keep that fight's last values (mode 4, phase 8) on the world map.
bool world_map(Guest *g) {
    if (!battle_resident(g)) return false;
    const std::uint32_t field = g_ld32(g, kBattleManager);
    return ram(field) && !fighters_in(g, field);
}

// The HUD is up: in a fight (phase 3 with its fighters, any mode: Story Mode,
// Quick Battle, Arcade, the Labyrinth, Training, online, replays), or on the
// world map. Not the pages before a fight (the VS page, Opponent Info), nor
// its end (the results), which are drawn in the same lists.
bool hud_up(Guest *g) {
    if (!battle_resident(g)) return false;
    const std::uint32_t field = g_ld32(g, kBattleManager);
    if (!ram(field)) return false;
    if (!fighters_in(g, field)) return true;  // the world map
    const std::uint32_t phase = g_ld32(g, field + kFieldPhase);
    return phase == kFightPhase || phase == kEndPhase;
}

// FIELD's phase, 0 when there is no FIELD or no battle overlay.
std::uint32_t field_phase(Guest *g) {
    if (!battle_resident(g)) return 0u;
    const std::uint32_t field = g_ld32(g, kBattleManager);
    return ram(field) ? g_ld32(g, field + kFieldPhase) : 0u;
}

// A gateway board: Story Mode's board runs in the menu overlay (the battle
// overlay is not loaded), with FIELD still there, as in every menu once FIELD
// has been made (Customization opened from the world map or a board too). So
// there the layer is sized from the first layout of the field HUD it draws
// (field_hud), if any.
bool board_candidate(Guest *g) {
    return !battle_resident(g) && ram(g_ld32(g, kBattleManager));
}

// --- The setting ---------------------------------------------------------------

// D012_HUD_SIZE, or null when the player's setting decides.
const char *forced() {
    const char *text = std::getenv("D012_HUD_SIZE");
    return text != nullptr && *text != '\0' ? text : nullptr;
}

int clamp_size(int percent) { return std::clamp(percent, kSmallest, kLargest); }

std::atomic<int> &size() {
    static std::atomic<int> value{[] {
        if (const char *text = forced(); text != nullptr) return clamp_size(std::atoi(text));
        // settings.ini's game.hud_size, which PortableKit's own settings leave
        // alone (they rewrite only their keys).
        try {
            const std::filesystem::path dir = portablekit::install::user_data_directory();
            if (!std::filesystem::exists(dir / portablekit::install::kSettingsFile)) return 100;
            const portablekit::install::SettingsEntries entries = portablekit::install::read_settings_file(dir);
            if (const auto found = entries.find(kSizeKey); found != entries.end())
                return clamp_size(std::atoi(found->second.c_str()));
        } catch (const std::exception &e) {
            std::cerr << "[hud-size] settings.ini not read for " << kSizeKey << ": " << e.what() << "\n";
        }
        return 100;
    }()};
    return value;
}

void save_size(int percent) {
    try {
        const std::filesystem::path dir = portablekit::install::user_data_directory();
        portablekit::install::SettingsEntries entries = portablekit::install::read_settings_file(dir);
        entries[kSizeKey] = std::to_string(percent);
        portablekit::install::write_settings_file(dir, entries);
    } catch (const std::exception &e) {
        std::cerr << "[hud-size] settings.ini not written for " << kSizeKey << ": " << e.what() << "\n";
    }
}

// --- The probe (D012_TRACE_HUD_SCALE=N) -----------------------------------------

int trace_every() {
    static const int every = [] {
        const char *text = std::getenv("D012_TRACE_HUD_SCALE");
        if (text == nullptr || *text == '\0') return 0;
        const int n = std::atoi(text);
        return n <= 0 ? 0 : (n == 1 ? 120 : n);
    }();
    return every;
}

// A caller of the GE draws outside the layout draw, since the last sample.
struct OtherDraws {
    std::uint32_t caller = 0;
    std::uint32_t vtype = 0;
    int calls = 0;
    bool in_layer = false;
    float left = 1e9f, top = 1e9f, right = -1e9f, bottom = -1e9f;
};

// Size of a vertex of `vtype`, and where its position is (the GE's order:
// weights, texture, colour, normal, position, each on its own alignment).
struct VertexShape {
    std::uint32_t size = 0, position = 0, position_type = 0;
};
VertexShape vertex_shape(std::uint32_t vtype) {
    VertexShape v;
    std::uint32_t offset = 0, align = 1;
    const auto add = [&](std::uint32_t bytes, std::uint32_t count, std::uint32_t a) {
        offset = (offset + a - 1u) & ~(a - 1u);
        const std::uint32_t at = offset;
        offset += bytes * count;
        align = std::max(align, a);
        return at;
    };
    static const std::uint32_t sizes[4] = {0u, 1u, 2u, 4u};
    const std::uint32_t weights = (vtype >> 9u) & 3u;
    if (weights != 0u) add(sizes[weights], ((vtype >> 14u) & 7u) + 1u, sizes[weights]);
    const std::uint32_t tc = vtype & 3u;
    if (tc != 0u) add(sizes[tc], 2u, sizes[tc]);
    const std::uint32_t col = (vtype >> 2u) & 7u;
    if (col >= 4u) add(col == 7u ? 4u : 2u, 1u, col == 7u ? 4u : 2u);
    const std::uint32_t nrm = (vtype >> 5u) & 3u;
    if (nrm != 0u) add(sizes[nrm], 3u, sizes[nrm]);
    v.position_type = (vtype >> 7u) & 3u;
    if (v.position_type != 0u) v.position = add(sizes[v.position_type], 3u, sizes[v.position_type]);
    v.size = (offset + align - 1u) & ~(align - 1u);
    return v;
}

// --- State ---------------------------------------------------------------------

// Where draws were made: left..right x top..bottom (none yet when left > right).
struct Extent {
    float left = 1e9f, top = 1e9f, right = -1e9f, bottom = -1e9f;
    bool known() const { return left <= right; }
    void add(float l, float t, float r, float b) {
        left = std::min(left, l);
        top = std::min(top, t);
        right = std::max(right, r);
        bottom = std::max(bottom, b);
    }
};

// One element walked in a holder: its vertices in the holder's buffer, the
// point the renderer draws it about, and where it was drawn (the probe).
struct Element {
    std::uint32_t holder = 0, element = 0;
    std::uint32_t first = 0, count = 0;
    std::uint32_t anchor = kAnchorAuto;
    float x = 0.0f, y = 0.0f;  // its place (+0x10/+0x14)
    float left = 1e9f, top = 1e9f, right = -1e9f, bottom = -1e9f;
    int texts = 0;
};

struct State {
    std::uint64_t layers = 0;
    bool in_layer = false;
    int list = 0;            // the sprite list being drawn (0 the HUD, 1 the second list)
    bool zoomed = false;     // the list is in Training's pause zoom (d012_training.cpp)
    bool scaling = false;    // this layer is drawn at the HUD size
    bool field = false;      // the world map's or a board's layer (stop_here)
    bool waiting = false;    // a board's layer, sized from its first field HUD layout
    bool stopped = false;    // a whole-screen or screen-wide layout was drawn: the rest as it is
    // After the final blow (phase 4) the fight's layouts stay at the HUD size
    // and the new ones (THE FINAL BLOW, VICTORY, the results) are drawn as
    // they are: hud_holder.
    std::vector<std::pair<std::uint32_t, std::uint32_t>> fight_holders;  // holder, its first word
    std::vector<std::uint32_t> fight_callers;  // of the loose draws in phase 3's layers
    bool ending = false;     // a layer of phase 4
    bool paused = false;     // out of the HUD size for a layout not the fight's
    bool hud_drawn = false;  // this layer of phase 4 drew one of the fight's layouts
    bool other_drawn = false;  // ... or another
    bool hud_last = false;   // the last layer of phase 4 did
    bool ended = false;      // a layer of phase 4 had layouts and none the fight's: the rest as it is
    bool sampling = false;   // the probe logs this layer
    bool in_texts = false;   // inside a node's texts
    std::uint32_t group = 0; // the group last named in the list (0: none)
    // The holder being walked and drawn.
    std::uint32_t holder = 0;
    std::uint32_t walked = 0;
    std::uint32_t buffer = 0;
    std::vector<Element> elements;           // this layer's
    // The point each holder drawn whole goes to in this layer (holder_anchor),
    // and each list's holders' extents in its last layer.
    std::vector<std::pair<std::uint32_t, std::uint32_t>> holder_anchors;
    std::vector<std::pair<std::uint32_t, Extent>> last_extents[2];
    // Each holder's point chosen with its parts walked, this layer and the
    // list's last (holder_anchor).
    std::vector<std::pair<std::uint32_t, std::uint32_t>> walked_anchors, last_anchors[2];
    bool texts_flat = false; // a piece's texts, drawn out of the HUD size (node_texts)
    // The counters' list: where each element was last drawn across (its
    // middle), the layer it was last seen and the last it moved (moving).
    struct Motion {
        std::uint32_t element = 0;
        float middle = 0.0f;
        std::uint64_t seen = 0, moved = 0;
        int streak = 0;  // layers in a row it moved the same way (+ right, - left)
    };
    std::vector<Motion> motions;
    // Each holder's point this layer for its parts on their way (group_for).
    std::vector<std::pair<std::uint32_t, std::uint32_t>> flight_points;
    std::vector<std::uint32_t> text_nodes;   // the probe: texts of nodes no element is
    std::vector<OtherDraws> others;          // the probe
    // Sprites placed on a fighter (the lock-on cursor), with the layer that
    // last placed them.
    std::vector<std::pair<std::uint32_t, std::uint64_t>> pinned;
    int told_size = -1;      // the size last given to the renderer
};

State &state() {
    static State s;
    return s;
}

void emit(Guest *g, std::uint32_t word) {
    const std::uint32_t context = g_ld32(g, kGuContext);
    const std::uint32_t cursor = g_ld32(g, context + 8u);
    g_st32(g, cursor, word);
    g_st32(g, context + 8u, cursor + 4u);
}

// A group's number from an object's address: never 0 for one in RAM, and
// within the markers' 24 bits.
std::uint32_t group_of(std::uint32_t address) { return ((address & 0x0FFFFFFCu) - 0x08000000u) >> 2u; }

// Names `group` (0: none) with `anchor` for the draws that follow.
void name_group(Guest *g, std::uint32_t group, std::uint32_t anchor) {
    State &s = state();
    if (group == s.group) return;
    emit(g, kMarkerGroupHigh | ((group >> 12u) & 0xFFFu));
    emit(g, kMarkerGroupLow | (group & 0xFFFu));
    if (group != 0u && anchor != kAnchorAuto) emit(g, kMarkerAnchor | anchor);
    s.group = group;
}

bool pinned(std::uint32_t element) {
    const State &s = state();
    for (const auto &[sprite, layer] : s.pinned)
        if (sprite == element && s.layers - layer <= 4u) return true;
    return false;
}

// Where an element is drawn about (VulkanRenderer::ScaleAnchor): by where the
// game placed it, in the screen's thirds; 0,0 is no place.
std::uint32_t anchor_of(Guest *g, std::uint32_t element) {
    if (pinned(element)) return kAnchorOwnMiddle;
    const float x = as_float(g_ld32(g, element + 0x10u)), y = as_float(g_ld32(g, element + 0x14u));
    if (x == 0.0f && y == 0.0f) return kAnchorAuto;
    if (!std::isfinite(x) || !std::isfinite(y)) return kAnchorAuto;
    const std::uint32_t column = x < 160.0f ? 0u : (x > 320.0f ? 2u : 1u);
    const std::uint32_t row = y < 272.0f / 3.0f ? 0u : (y > 544.0f / 3.0f ? 2u : 1u);
    return 1u + column + 3u * row;
}

// An element's point: by its place (+0x10/+0x14), unless what it drew, no
// wider than half the screen, is in another column of the screen: then by
// that column. Player 2's half of the command guide in a split view is
// placed as player 1's (0,39 and 0,64) and drawn in the right half.
std::uint32_t anchor_drawn(const Element &e) {
    if (e.anchor == kAnchorAuto || e.anchor == kAnchorOwnMiddle) return e.anchor;
    if (!(e.left <= e.right) || e.right - e.left > 240.0f) return e.anchor;
    const float middle = (e.left + e.right) * 0.5f;
    const std::uint32_t column = middle < 160.0f ? 0u : middle > 320.0f ? 2u : 1u;
    return 1u + column + 3u * ((e.anchor - 1u) / 3u);
}

// Whether a holder's elements are drawn each about a point of its own: they
// are placed in more than one column of the screen (both players' gauges in
// one layout, or the Brave pool's digits with player 2's). Otherwise the
// holder is one piece (a card, a window, one player's portrait), drawn whole
// about the edge or corner nearest to it, so that its parts stay together.
bool spread(std::uint32_t holder) {
    unsigned columns = 0;
    for (const Element &e : state().elements) {
        const std::uint32_t anchor = anchor_drawn(e);
        if (e.holder != holder || anchor == kAnchorAuto || anchor == kAnchorOwnMiddle) continue;
        columns |= 1u << ((anchor - 1u) % 3u);
    }
    return (columns & (columns - 1u)) != 0u;
}

// Wholly inside the screen, clear of every edge: in a fight, a popup by a
// fighter (HIT!, the Brave damage digits, placed by battle code where the hit
// was), not a part of the HUD, whose parts all lie along an edge.
bool inside(float left, float top, float right, float bottom) {
    return left <= right && left >= 40.0f && right <= 440.0f && top >= 40.0f && bottom <= 232.0f;
}

bool holder_inside(std::uint32_t holder) {
    float left = 1e9f, top = 1e9f, right = -1e9f, bottom = -1e9f;
    for (const Element &e : state().elements) {
        if (e.holder != holder || !(e.left <= e.right)) continue;
        left = std::min(left, e.left);
        top = std::min(top, e.top);
        right = std::max(right, e.right);
        bottom = std::max(bottom, e.bottom);
    }
    return inside(left, top, right, bottom);
}

bool placed(const Element &e) { return e.anchor != kAnchorAuto && e.anchor != kAnchorOwnMiddle; }

std::uint32_t third(float at, float side) { return at < side / 3.0f ? 0u : (at > 2.0f * side / 3.0f ? 2u : 1u); }

// Where a holder is drawn: its elements in this layer so far, and the whole
// holder in the list's last layer (a holder drawn in more than one batch).
Extent holder_extent(std::uint32_t holder) {
    const State &s = state();
    Extent x;
    for (const Element &e : s.elements)
        if (e.holder == holder && e.left <= e.right) x.add(e.left, e.top, e.right, e.bottom);
    for (const auto &[h, last] : s.last_extents[s.list & 1])
        if (h == holder && last.known()) x.add(last.left, last.top, last.right, last.bottom);
    return x;
}

// The point a holder drawn whole goes to: the edge column it is placed in,
// else the column of the screen it is drawn in (by its middle: a window
// placed at its top-left corner in the middle column, drawn by the right
// edge), and the middle row for one about the screen's
// middle (a gateway's window by the left edge, placed in two rows), else
// the row it is placed in or, placed in two, the edge they share: the battle's message log is placed in rows growing
// down from 0,39, so by its middle it went from the top-left corner to the
// left edge's middle as lines were added (the EXP lines after a fight). A
// window placed at its top-left corner in the middle column but drawn by
// the right edge (a chest's or the party battle's) goes right, not to the
// screen's middle. Chosen once a layer, from this layer's and the last's
// extent, so that a layout's first frame is not placed by its first part
// alone (a gateway's window came in from above). The renderer's own choice
// (Auto) for a holder as wide as the screen.
std::uint32_t holder_anchor(std::uint32_t holder) {
    State &s = state();
    for (const auto &[h, a] : s.holder_anchors)
        if (h == holder) return a;
    // Asked before any of its parts are walked this layer (its texts drawn
    // first): the point it had in the list's last layer, if it had one. By
    // its last extent alone, with no places, the party battle's window went
    // to the bottom edge while it faded in.
    const bool walked = std::any_of(s.elements.begin(), s.elements.end(),
                                    [&](const Element &e) { return e.holder == holder; });
    if (!walked)
        for (const auto &[h, a] : s.last_anchors[s.list & 1])
            if (h == holder) return a;
    const auto keep = [&](std::uint32_t anchor) {
        if (!walked) return;  // chosen again once its parts are walked
        if (s.holder_anchors.size() < 256u) s.holder_anchors.push_back({holder, anchor});
        if (s.walked_anchors.size() < 256u) s.walked_anchors.push_back({holder, anchor});
    };
    const Extent x = holder_extent(holder);
    unsigned rows = 0, columns = 0;
    const Element *main = nullptr;  // the first placed part (a window's frame)
    for (const Element &e : s.elements)
        if (e.holder == holder && placed(e)) {
            rows |= 1u << ((e.anchor - 1u) / 3u);
            columns |= 1u << ((e.anchor - 1u) % 3u);
            if (main == nullptr) main = &e;
        }
    const auto edge_row = [](unsigned r) { return (r & 1u) != 0u && (r & 4u) == 0u ? 0u : (r & 4u) != 0u && (r & 1u) == 0u ? 2u : 1u; };
    const auto edge_col = [](unsigned c) { return c == 1u ? 0u : c == 4u ? 2u : 1u; };
    if (!x.known()) {
        // Nothing drawn yet, this layer or the last: by the places alone.
        // A layout's texts can come before its parts have a size (the
        // message log's first lines after a fight on a board): by the
        // renderer's choice they went to the left edge's middle for a few
        // frames, and the rest of the layer with them.
        if (rows == 0u) return kAnchorAuto;
        // The column of the places' middle; on the world map and a board the
        // row of the first part (a window's frame, as below): the party
        // battle's window has its texts drawn before its parts in the first
        // frame of its fade, and by its icons' rows it came in at the bottom.
        float low = 1e9f, high = -1e9f;
        for (const Element &e : s.elements)
            if (e.holder == holder && placed(e)) {
                low = std::min(low, e.x);
                high = std::max(high, e.x);
            }
        const std::uint32_t column = columns == 1u || columns == 4u ? edge_col(columns) : third(0.5f * (low + high), 480.0f);
        const std::uint32_t row = s.field && main != nullptr && !(rows == 1u || rows == 2u || rows == 4u)
                                      ? (main->anchor - 1u) / 3u
                                      : edge_row(rows);
        const std::uint32_t anchor = 1u + column + 3u * row;
        keep(anchor);
        if (s.sampling)
            std::printf("[hud-scale]  point of %08X: %u by places (walked %d)\n", holder, anchor, walked ? 1 : 0);
        return anchor;
    }
    const bool edge_column = columns == 1u || columns == 4u;
    std::uint32_t anchor = kAnchorAuto;
    // As wide as the screen: the renderer's choice, unless placed in one
    // edge column (the message log's lines, drawn wider than the screen as
    // they slide in: by the renderer's choice the EXP lines went to the
    // bottom-left corner for a moment after a fight on a board).
    if (x.right - x.left < 432.0f || edge_column) {
        const float middle_y = 0.5f * (x.top + x.bottom);
        std::uint32_t row = third(middle_y, 272.0f);
        if (rows == 1u || rows == 2u || rows == 4u) {
            // Placed in one row: that row. The message log's line beside
            // its lines grows to most of the screen's height as it comes in,
            // and by the rule below the EXP lines after a fight on a board
            // went to the left edge's middle for a few frames.
            row = rows == 1u ? 0u : rows == 2u ? 1u : 2u;
        } else if (x.top <= 10.0f && x.bottom < 232.0f) {
            row = 0u;
        } else if (std::fabs(middle_y - 136.0f) < 15.0f) {
            row = 1u;
        } else if (s.field && main != nullptr) {
            // On the world map and a board, the row its first part is placed
            // in (a window's frame): the party battle's window (placed at
            // 267,124, its icons in the middle and bottom rows; the Info page
            // without them) went from the bottom to the middle and back with
            // R1.
            row = (main->anchor - 1u) / 3u;
        } else if ((rows & 1u) != 0u && (rows & 4u) == 0u) {
            row = 0u;
        } else if ((rows & 4u) != 0u && (rows & 1u) == 0u) {
            row = 2u;
        } else if (rows == 2u) {
            row = 1u;
        }
        // Placed in one edge column: that edge (the command guide's lines
        // slide in from the right, so by where they were drawn they went to
        // the top middle and back). Else by where it is drawn.
        std::uint32_t column = third(0.5f * (x.left + x.right), 480.0f);
        if (columns == 1u) {
            column = 0u;
        } else if (columns == 4u) {
            column = 2u;
        }
        anchor = 1u + column + 3u * row;
    }
    keep(anchor);
    if (s.sampling)
        std::printf("[hud-scale]  point of %08X: %u (walked %d, rows %u, columns %u, extent %.0f..%.0f x %.0f..%.0f)\n",
                    holder, anchor, walked ? 1 : 0, rows, columns, x.left, x.right, x.top, x.bottom);
    return anchor;
}

// On the world map and a board, the smallest other layout drawn around all
// of `holder` (0: none): the icon of a skill being used is a layout of its
// own inside the skill's window, and by its own place it went to the
// screen's middle while the window went right.
std::uint32_t container(std::uint32_t holder) {
    const State &s = state();
    const Extent x = holder_extent(holder);
    if (!x.known()) return 0u;
    std::uint32_t best = 0u;
    float best_area = 1e12f;
    auto consider = [&](std::uint32_t h) {
        if (h == holder || h == best) return;
        const Extent c = holder_extent(h);
        if (!c.known() || c.right - c.left >= 432.0f || c.bottom - c.top >= 245.0f) return;
        if (c.left > x.left + 1.0f || c.top > x.top + 1.0f || c.right < x.right - 1.0f || c.bottom < x.bottom - 1.0f)
            return;
        const float area = (c.right - c.left) * (c.bottom - c.top);
        if (area <= (x.right - x.left) * (x.bottom - x.top) || area >= best_area) return;
        best = h;
        best_area = area;
    };
    for (const Element &e : s.elements) consider(e.holder);
    for (const auto &[h, last] : s.last_extents[s.list & 1]) consider(h);
    return best;
}

// The party along the bottom of the world map and a board: one layout for
// each member's portrait, one for all the frames, one for the names and
// bars, each placed along the bottom row from 19,236. All go to the
// bottom-left corner, so that the row stays as it is: by the column each
// is drawn in, the portraits went one way and the frames another.
bool party_row(std::uint32_t holder) {
    bool any = false;
    for (const Element &e : state().elements) {
        if (e.holder != holder || !placed(e)) continue;
        if (e.y < 217.0f || e.x >= 400.0f) return false;
        any = true;
    }
    return any;
}

// On the world map and a board, a layout with a strip across the screen
// (the KP banner after a fight on a board): drawn as it is, with its text,
// so that the strip still reaches the screen's edges.
bool field_banner(std::uint32_t holder) {
    for (const Element &e : state().elements)
        if (e.holder == holder && e.left <= e.right && e.right - e.left >= 432.0f && e.bottom - e.top < 100.0f)
            return true;
    return false;
}

// In a fight, a holder drawn whole whose parts with no place lie on both
// sides of the screen and none across its middle: a piece for each player
// (a summon's ink over both Brave counters), each going to its own side.
bool two_sided(std::uint32_t holder) {
    bool left = false, right = false;
    for (const Element &e : state().elements) {
        if (e.holder != holder || !(e.left <= e.right)) continue;
        if (placed(e)) return false;
        if (e.right <= 200.0f) {
            left = true;
        } else if (e.left >= 280.0f) {
            right = true;
        } else {
            return false;
        }
    }
    return left && right;
}

// The corner or edge of the side of the screen `middle_x` is on, in the
// row of `middle_y`.
std::uint32_t side_anchor(float middle_x, float middle_y) {
    return 1u + (middle_x < 240.0f ? 0u : 2u) + 3u * third(middle_y, 272.0f);
}

// In a fight, a part with no place drawn across the screen: a summon's art
// (in the counters' list, about 300 wide and the screen's height) or a
// full-screen fade. These are drawn as they are: shrunk, the art's top edge
// (the screen's at full size) showed in mid-air. The counters' rolling digit
// strips are as tall, but one digit wide. Also the banner a summon's name
// slides in on, across the middle of the screen, and the name itself (placed
// in the screen's middle row, in whichever third it has slid to): shrunk, the
// banner went toward the bottom edge like BREAK and the name stayed, so the
// name sat above it.
bool screen_piece(const Element &e) {
    const State &s = state();
    if (s.field) return field_banner(e.holder);
    if (!(e.left <= e.right)) return false;
    const float wide = e.right - e.left, tall = e.bottom - e.top;
    const bool middle_row = e.anchor >= 4u && e.anchor <= 6u;
    if (s.list == 1 && (e.anchor == kAnchorAuto || middle_row) && wide >= 100.0f && tall >= 25.0f &&
        tall <= 45.0f && e.top >= 80.0f && e.bottom <= 180.0f)
        return true;
    if (e.anchor != kAnchorAuto) return false;
    return s.list == 1 ? wide >= 160.0f && tall >= 200.0f : wide >= 432.0f && tall >= 245.0f;
}

// One popup's parts (a damage figure's digits, which a holder may have for
// both players): a group of the holder's and the half of the screen they are
// in, so that the figure shrinks about its middle as one.
std::uint32_t popup_group(const Element &e) {
    return group_of(e.holder) + 1u + (0.5f * (e.left + e.right) < 240.0f ? 0u : 1u);
}

// Whether a part of the counters' list is on its way across the screen: it
// moved 2 pixels or more across the same way in 3 layers in a row, in the
// last 20 layers (Magic Pot's Mimic: player 2's Brave digits fly to player
// 1's counter). A counter's digits shift once, by a digit's width, when the
// count of its digits changes: not on their way.
bool moving(const Element &e) {
    State &s = state();
    if (!(e.left <= e.right)) return false;
    const float middle = 0.5f * (e.left + e.right);
    std::erase_if(s.motions, [&](const State::Motion &m) { return s.layers - m.seen > 60u; });
    for (State::Motion &m : s.motions) {
        if (m.element != e.element) continue;
        if (m.seen != s.layers) {
            const float step = middle - m.middle;
            const int way = step >= 2.0f ? 1 : step <= -2.0f ? -1 : 0;
            if (way == 0 || s.layers - m.seen > 1u || (m.streak > 0) != (way > 0)) {
                m.streak = way;
            } else {
                m.streak += way;
            }
            if (m.streak >= 3 || m.streak <= -3) m.moved = s.layers;
            m.middle = middle;
            m.seen = s.layers;
        }
        return m.moved != 0u && s.layers - m.moved <= 20u;
    }
    if (s.motions.size() < 128u) s.motions.push_back({e.element, middle, s.layers, 0u, 0});
    return false;
}

// The point along the bottom edge for a part of the counters' list at
// `middle`: player 1's corner up to x 150, player 2's from 330, and in
// between moving evenly from one to the other (through the bottom middle,
// the Brave pool's point, at 240), so that a part flying from one counter
// to the other glides with it instead of jumping between the points.
std::uint32_t across_bottom(float middle) {
    const float t = std::clamp((middle - 150.0f) / 180.0f, 0.0f, 1.0f);
    return kAnchorAcrossBottom | static_cast<std::uint32_t>(std::lround(t * 480.0f));
}

// Whether all of a holder's placed parts are in one corner of the screen.
bool corner_placed(std::uint32_t holder) {
    unsigned rows = 0, columns = 0;
    for (const Element &e : state().elements)
        if (e.holder == holder && placed(e)) {
            rows |= 1u << ((e.anchor - 1u) / 3u);
            columns |= 1u << ((e.anchor - 1u) % 3u);
        }
    return (rows == 1u || rows == 4u) && (columns == 1u || columns == 4u);
}

// The group and point of a holder drawn whole.
std::pair<std::uint32_t, std::uint32_t> holder_group(std::uint32_t holder) {
    if (state().field) {
        if (party_row(holder)) return {group_of(holder), 7u};
        // A layout placed in a corner keeps it: Gil and KP (placed at the
        // bottom-right corner) lie inside the party battle's window in the
        // first frames of its slide in from the right, and went with it.
        if (const std::uint32_t around = corner_placed(holder) ? 0u : container(holder); around != 0u) {
            const std::uint32_t anchor = holder_anchor(around);
            if (anchor != kAnchorAuto) return {group_of(holder), anchor};
        }
    }
    return {group_of(holder), holder_anchor(holder)};
}

// The group and point of an element's draws and texts.
std::pair<std::uint32_t, std::uint32_t> group_for(const Element &e) {
    const State &s = state();
    // On the world map and a board every layout is one piece.
    if (s.field) return holder_group(e.holder);
    // The Brave counters' list: everything but a popup goes with the
    // counters, to the bottom corner of its player's half (BREAK, the
    // digits rolling as a counter changes, a summon's stones and the
    // bar of its effect) or, about the middle, to the bottom edge (the
    // Brave pool). Placed by the screen's thirds, a summon's bar
    // (307,222) and its stone below went different ways.
    if (s.list == 1 && e.anchor != kAnchorOwnMiddle && e.left <= e.right) {
        const bool middle_row = e.anchor >= 4u && e.anchor <= 6u;
        if (middle_row && inside(e.left, e.top, e.right, e.bottom)) return {popup_group(e), kAnchorNone};
        const float middle = 0.5f * (e.left + e.right);
        if (moving(e)) {
            // One point this layer for all of a holder's parts on their way,
            // by the first of them: a point for each by its own middle moves
            // faster than the parts, and spread the digits apart.
            State &st = state();
            for (const auto &[h, point] : st.flight_points)
                if (h == e.holder) return {group_of(e.holder) + 3u, point};
            const std::uint32_t point = across_bottom(middle);
            if (st.flight_points.size() < 32u) st.flight_points.push_back({e.holder, point});
            return {group_of(e.holder) + 3u, point};
        }
        const std::uint32_t point = middle >= 200.0f && middle <= 280.0f ? 8u : middle < 240.0f ? 7u : 9u;
        return {group_of(e.element), point};
    }
    // A popup by a fighter (HIT!, the damage figures) is drawn as the game
    // puts it, at full size: shrunk, each part about its own middle, HIT!
    // and the figures under it on a wall rush no longer lined up, and they
    // were hard to read (the owner's report of 21 December).
    if (spread(e.holder)) {
        if (inside(e.left, e.top, e.right, e.bottom)) return {popup_group(e), kAnchorNone};
    } else if (holder_inside(e.holder)) {
        return {group_of(e.holder), kAnchorNone};
    }
    if (e.anchor == kAnchorOwnMiddle || spread(e.holder)) return {group_of(e.element), anchor_drawn(e)};
    if (e.left <= e.right && two_sided(e.holder))
        return {popup_group(e), side_anchor(0.5f * (e.left + e.right), 0.5f * (e.top + e.bottom))};
    return holder_group(e.holder);
}

bool near(float a, float b) { return std::fabs(a - b) < 0.5f; }

// One of the field HUD's layouts, by the places of its first parts (the same
// on the world map and on a board): the portrait's pieces (19,236), the
// level and HP (20,217), Gil and KP (478,259).
bool field_hud(Guest *g, std::uint32_t holder) {
    for (const Element &e : state().elements) {
        if (e.holder != holder) continue;
        const float x = as_float(g_ld32(g, e.element + 0x10u)), y = as_float(g_ld32(g, e.element + 0x14u));
        if ((near(x, 19.0f) && near(y, 236.0f)) || (near(x, 20.0f) && near(y, 217.0f)) ||
            (near(x, 478.0f) && near(y, 259.0f)))
            return true;
    }
    return false;
}

// A layout that covers the screen (a board's title, a fade, a menu's
// background) or spans its width from its top-left (a dialog's window, a
// menu's bars): not the HUD. On the world map and a board it and every
// layout after it in the layer are drawn as they are: they are a menu,
// a dialog or a title over the HUD.
bool stop_here(const std::uint32_t holder) {
    float left = 1e9f, top = 1e9f, right = -1e9f, bottom = -1e9f;
    bool placed = false;
    for (const Element &e : state().elements) {
        if (e.holder != holder) continue;
        if (e.anchor != kAnchorAuto) placed = true;
        if (!(e.left <= e.right)) continue;
        left = std::min(left, e.left);
        top = std::min(top, e.top);
        right = std::max(right, e.right);
        bottom = std::max(bottom, e.bottom);
    }
    if (!(left <= right)) return false;
    const bool wide = right - left >= 432.0f, tall = bottom - top >= 245.0f;
    return wide && (tall || !placed);
}

// In a layer of phase 4: whether `holder` is drawn at the HUD size (one of
// the fight's layouts), going out of it or back in as needed.
bool hud_holder(Guest *g, std::uint32_t holder) {
    State &s = state();
    const std::pair<std::uint32_t, std::uint32_t> key{holder, g_ld32(g, holder)};
    const bool fight = std::find(s.fight_holders.begin(), s.fight_holders.end(), key) != s.fight_holders.end();
    (fight ? s.hud_drawn : s.other_drawn) = true;
    if (fight == !s.paused) return fight;
    emit(g, fight ? kMarkerScaleBegin : kMarkerScaleEnd);
    s.group = 0u;
    s.paused = !fight;
    return fight;
}

// The fight's layouts, as drawn in phase 3.
void note_fight_holder(Guest *g, std::uint32_t holder) {
    State &s = state();
    const std::pair<std::uint32_t, std::uint32_t> key{holder, g_ld32(g, holder)};
    if (s.fight_holders.size() < 128u &&
        std::find(s.fight_holders.begin(), s.fight_holders.end(), key) == s.fight_holders.end())
        s.fight_holders.push_back(key);
}

void tell_renderer(int percent) {
#if defined(PORTABLEKIT_HAS_RENDERER)
    State &s = state();
    if (s.told_size == percent) return;
    portablekit::ui::Layer &layer = portablekit::ui::Layer::get();
    if (!layer.attached()) return;
    layer.renderer().set_interface_scale(static_cast<float>(percent) / 100.0f);
    s.told_size = percent;
#else
    (void)percent;
#endif
}

// --- The probe's output --------------------------------------------------------

void print_layer(Guest *g) {
    State &s = state();
    for (const OtherDraws &o : s.others)
        std::printf("[hud-scale]  other draws from %08X%s: %d calls, vtype %08X, drawn %.0f..%.0f x %.0f..%.0f\n",
                    o.caller, o.in_layer ? " (in the layer)" : "", o.calls, o.vtype, o.left, o.right, o.top,
                    o.bottom);
    const std::uint32_t field = g_ld32(g, kBattleManager);
    std::printf("[hud-scale] layer %llu list %d, FIELD mode %d, %zu elements%s", static_cast<unsigned long long>(s.layers),
                s.list, field_mode(g), s.elements.size(), s.scaling ? ", scaled" : "");
    if (ram(field))
        std::printf(" | FIELD %08X fighters %08X %08X hud %08X words 40..5C %08X %08X %08X %08X %08X %08X %08X %08X",
                    field, g_ld32(g, field + 0x38u), g_ld32(g, field + 0x3Cu), g_ld32(g, field + 0x7A4u),
                    g_ld32(g, field + 0x40u), g_ld32(g, field + 0x44u), g_ld32(g, field + 0x48u),
                    g_ld32(g, field + 0x4Cu), g_ld32(g, field + 0x50u), g_ld32(g, field + 0x54u),
                    g_ld32(g, field + 0x58u), g_ld32(g, field + 0x5Cu));
    std::printf("\n");
    std::uint32_t last_holder = 0;
    for (const Element &e : s.elements) {
        if (e.holder != last_holder) {
            last_holder = e.holder;
            std::printf("[hud-scale]  holder %08X flags %02X layer %u first word %08X%s\n", e.holder,
                        g_ld8(g, e.holder + 0x14u), g_ld8(g, e.holder + 0x15u), g_ld32(g, e.holder),
                        spread(e.holder) ? ", spread" : ", whole");
        }
        const std::uint32_t el = e.element;
        std::printf("[hud-scale]   element %08X anim %d at %.1f,%.1f scale %.2f,%.2f flags %04X colour %08X | %u "
                    "vertices, anchor %u",
                    el, static_cast<int>(g_ld16s(g, el + 0x0Cu)), as_float(g_ld32(g, el + 0x10u)),
                    as_float(g_ld32(g, el + 0x14u)), as_float(g_ld32(g, el + 0x18u)), as_float(g_ld32(g, el + 0x1Cu)),
                    static_cast<unsigned>(static_cast<std::uint16_t>(g_ld16s(g, el + 0x20u))), g_ld32(g, el + 0x28u),
                    e.count, e.anchor);
        if (e.right >= e.left) std::printf(" drawn %.0f..%.0f x %.0f..%.0f", e.left, e.right, e.top, e.bottom);
        if (anchor_drawn(e) != e.anchor) std::printf(" (drawn at %u)", anchor_drawn(e));
        if (e.texts > 0) std::printf(" texts %d", e.texts);
        std::printf("\n");
    }
    for (std::uint32_t node : s.text_nodes)
        std::printf("[hud-scale]  texts of node %08X (no element walked at that address), holder %08X\n", node,
                    g_ld32(g, node + 0x24u));
    std::fflush(stdout);
}

// Where a GE draw's vertices are (its bounding box), false when it cannot be read.
struct Box {
    float left = 1e9f, top = 1e9f, right = -1e9f, bottom = -1e9f;
};
bool draw_box(Guest *g, std::uint32_t vtype, std::uint32_t count, std::uint32_t lines, std::uint32_t indices,
              std::uint32_t vertices, Box &box) {
    // The uncached mirror (0x4...) names the same memory.
    vertices &= 0x0FFFFFFFu;
    indices &= 0x0FFFFFFFu;
    if (!ram(vertices)) return false;
    const VertexShape shape = vertex_shape(vtype);
    if (shape.size == 0u || shape.position_type == 0u) return false;
    std::uint32_t n = count * std::max(lines, 1u);
    if (((vtype >> 11u) & 3u) != 0u) {
        if (!ram(indices)) return false;
        std::uint32_t top = 0;
        const bool wide = ((vtype >> 11u) & 3u) == 2u;
        for (std::uint32_t i = 0; i < n && i < 4096u; ++i)
            top = std::max<std::uint32_t>(top, wide ? static_cast<std::uint16_t>(g_ld16s(g, indices + 2u * i))
                                                    : g_ld8(g, indices + i));
        n = top + 1u;
    }
    for (std::uint32_t i = 0; i < n && i < 4096u; ++i) {
        const std::uint32_t at = vertices + i * shape.size + shape.position;
        float x = 0.0f, y = 0.0f;
        if (shape.position_type == 3u) {
            x = as_float(g_ld32(g, at));
            y = as_float(g_ld32(g, at + 4u));
        } else if (shape.position_type == 2u) {
            x = static_cast<float>(g_ld16s(g, at));
            y = static_cast<float>(g_ld16s(g, at + 2u));
        } else {
            x = static_cast<float>(static_cast<std::int8_t>(g_ld8(g, at)));
            y = static_cast<float>(static_cast<std::int8_t>(g_ld8(g, at + 1u)));
        }
        box.left = std::min(box.left, x);
        box.right = std::max(box.right, x);
        box.top = std::min(box.top, y);
        box.bottom = std::max(box.bottom, y);
    }
    return box.right >= box.left;
}

void note_other(Guest *g, std::uint32_t vtype, std::uint32_t count, std::uint32_t lines, std::uint32_t indices,
                std::uint32_t vertices, std::uint32_t caller) {
    State &s = state();
    Box box;
    if (!draw_box(g, vtype, count, lines, indices, vertices, box)) return;
    OtherDraws *o = nullptr;
    for (OtherDraws &x : s.others)
        if (x.caller == caller && x.in_layer == s.in_layer && x.vtype == vtype) o = &x;
    if (o == nullptr) {
        if (s.others.size() >= 256u) return;
        s.others.push_back(OtherDraws{caller, vtype, 0, s.in_layer});
        o = &s.others.back();
    }
    ++o->calls;
    o->left = std::min(o->left, box.left);
    o->right = std::max(o->right, box.right);
    o->top = std::min(o->top, box.top);
    o->bottom = std::max(o->bottom, box.bottom);
}

// A draw in the HUD layer that is no element's (the HP numbers, the level
// and Bravery bonus figures): drawn about the corner or edge of its side of
// the screen, as the gauges beside it are. In a group of its caller's and
// side's, so that one figure's pieces stay together.
void loose_draw(Guest *g, std::uint32_t vtype, std::uint32_t count, std::uint32_t lines, std::uint32_t indices,
                std::uint32_t vertices, std::uint32_t caller) {
    State &s = state();
    if (!s.scaling || s.in_texts || s.list != 0) return;
    // Phase 4: only what drew in the fight's layers (a line spoken over a
    // defeat is drawn as it is, not at the HUD size while the HUD goes).
    if (!s.field) {
        const bool fight = std::find(s.fight_callers.begin(), s.fight_callers.end(), caller) != s.fight_callers.end();
        if (!s.ending && !fight && s.fight_callers.size() < 64u) s.fight_callers.push_back(caller);
        if (s.ending && !fight) {
            if (!s.paused) {
                emit(g, kMarkerScaleEnd);
                s.group = 0u;
                s.paused = true;
            }
            return;
        }
    }
    // Phase 4: the numbers and messages of the fight while its HUD is up.
    if (s.ending && s.paused) {
        if (!s.hud_last) return;
        emit(g, kMarkerScaleBegin);
        s.group = 0u;
        s.paused = false;
    }
    Box box;
    if ((vtype & kThroughMode) == 0u || !draw_box(g, vtype, count, lines, indices, vertices, box)) {
        name_group(g, 0u, kAnchorAuto);
        return;
    }
    const float middle_x = 0.5f * (box.left + box.right), middle_y = 0.5f * (box.top + box.bottom);
    const std::uint32_t column = middle_x < 216.0f ? 0u : (middle_x > 264.0f ? 2u : 1u);
    const std::uint32_t row = middle_y < 272.0f / 3.0f ? 0u : (middle_y > 544.0f / 3.0f ? 2u : 1u);
    name_group(g, group_of(caller + 4u * column), 1u + column + 3u * row);
}

// --- Overrides of its own, when the modules that own them are off --------------

GuestRegs regs_of(const decomp::CallState &in) {
    GuestRegs regs{};
    for (int i = 0; i < 8; ++i) regs.a[i] = in.gpr[4 + i];
    for (int i = 0; i < 4; ++i) regs.f[i] = in.fpr[12 + i];
    return regs;
}

void run_hud_layer(Guest *g, const decomp::CallState &in, GuestRegs &) {
    GuestRegs regs = regs_of(in);
    hud_layer(g, true);
    decomp::call_original(g, kHudLayer, regs);
    hud_layer(g, false);
}

void run_second_list(Guest *g, const decomp::CallState &in, GuestRegs &) {
    GuestRegs regs = regs_of(in);
    second_list(g, true, false);
    decomp::call_original(g, kSecondList, regs);
    second_list(g, false, false);
}

void run_node_texts(Guest *g, const decomp::CallState &in, GuestRegs &) {
    GuestRegs regs = regs_of(in);
    node_texts(g, in.gpr[4], true);
    decomp::call_original(g, kNodeTexts, regs);
    node_texts(g, in.gpr[4], false);
}

void run_layout_walk(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    GuestRegs regs = regs_of(in);
    decomp::call_original(g, kLayoutWalk, regs);
    out.v0 = regs.v0;
    if (in.gpr[31] == kLayoutWalkFromDraw) element_walked(g, in.gpr[4], in.gpr[7], regs.v0);
}

void run_gu_draw_array_n(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    GuestRegs regs = regs_of(in);
    const std::uint32_t ra = in.gpr[31];
    if (ra > kLayoutDraw && ra < kLayoutDrawEnd && in.gpr[5] == kQuadVertexType && in.gpr[6] == 4u) {
        if (draw_batch(g, regs)) return;
    } else {
        other_draw(g, in.gpr[4], in.gpr[5], in.gpr[6], in.gpr[7], in.gpr[8], in.gpr[9], ra);
    }
    decomp::call_original(g, kGuDrawArrayN, regs);
    out.v0 = regs.v0;
}

void run_set_position(Guest *g, const decomp::CallState &in, GuestRegs &) {
    GuestRegs regs = regs_of(in);
    sprite_placed(g, in.gpr[4], in.gpr[31]);
    decomp::call_original(g, kSetPosition, regs);
}

// sceGuDrawArray: in the layer, a draw that is no element's.
void run_gu_draw_array(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    if (state().in_layer) loose_draw(g, in.gpr[5], in.gpr[6], 1u, in.gpr[7], in.gpr[8], in.gpr[31]);
    if (trace_every() > 0) note_other(g, in.gpr[5], in.gpr[6], 1u, in.gpr[7], in.gpr[8], in.gpr[31]);
    GuestRegs regs = regs_of(in);
    decomp::call_original(g, kGuDrawArray, regs);
    out.v0 = regs.v0;
}

struct Install {
    Install() {
        using decomp::Module;
        using decomp::Returns;
        static const decomp::Override own[] = {
            {kGuDrawArray, "hud_size_draw_array", Module::Main, Returns::Nothing, &run_gu_draw_array},
        };
        decomp::add_overrides(own, sizeof own / sizeof own[0], true);
        // The HUD layer and the node texts are Training's (its pause); the
        // walk, the batches and the placing are local versus's (the split view).
        if (!training::enabled()) {
            static const decomp::Override layer[] = {
                {kHudLayer, "hud_size_layer", Module::Main, Returns::Nothing, &run_hud_layer},
                {kSecondList, "hud_size_second_list", Module::Main, Returns::Nothing, &run_second_list},
                {kNodeTexts, "hud_size_node_texts", Module::Main, Returns::Nothing, &run_node_texts},
            };
            decomp::add_overrides(layer, sizeof layer / sizeof layer[0], true);
        }
        if (!versus::enabled()) {
            static const decomp::Override draws[] = {
                {kLayoutWalk, "hud_size_layout_walk", Module::Main, Returns::Integer, &run_layout_walk},
                {kGuDrawArrayN, "hud_size_draw_array_n", Module::Main, Returns::Nothing, &run_gu_draw_array_n},
                {kSetPosition, "hud_size_set_position", Module::Main, Returns::Nothing, &run_set_position},
            };
            decomp::add_overrides(draws, sizeof draws / sizeof draws[0], true);
        }
    }
} install_overrides;

#if defined(PORTABLEKIT_HAS_RENDERER)
// The menu's Video page, kept in settings.ini as PortableKit keeps its own.
void menu_rows() {
    namespace ui = portablekit::ui;
    ui::section("Interface");
    ui::RowOptions options;
    options.key = kSizeKey;
    options.description = "The size of the HUD in battle, on the world map and on the gateway boards.\n"
                          "Suggested: 100% on small screens such as handhelds, 75% on monitors, 50% on very "
                          "large screens.";
    if (forced() != nullptr) {
        options.disabled = true;
        options.note = "Set by D012_HUD_SIZE";
    }
    int percent = size().load();
    if (!ui::slider_row("HUD size", percent, kSmallest, kLargest, kStep, "%d%%", options)) return;
    percent = clamp_size(percent);
    size().store(percent);
    save_size(percent);
}
#endif

} // namespace

void install(portablekit::HleRegistrar &) {
    static bool installed = false;
    if (installed) return;
    installed = true;
    if (size().load() != 100)
        std::cout << "[hud-size] " << size().load() << "%" << (forced() != nullptr ? " (D012_HUD_SIZE)" : "")
                  << std::endl;
#if defined(PORTABLEKIT_HAS_RENDERER)
    portablekit::ui::add_menu_rows(&menu_rows);
#endif
}

namespace {

// The size of the HUD layer last drawn, in percent (drawn_scale).
std::atomic<int> drawn_percent{100};

void sprite_list(Guest *g, int list, bool begin, bool zoomed) {
    State &s = state();
    if (begin) {
        if (list == 0) ++s.layers;
        s.list = list;
        s.zoomed = zoomed;
        s.in_layer = true;
        s.sampling = trace_every() > 0 && s.layers % static_cast<std::uint64_t>(trace_every()) == 0u;
        s.elements.clear();
        s.flight_points.clear();
        s.holder_anchors.clear();
        s.walked_anchors.clear();
        s.text_nodes.clear();
        s.texts_flat = false;
        s.holder = s.walked = s.buffer = 0u;
        s.group = 0u;
        s.in_texts = false;
        const int percent = size().load(std::memory_order_relaxed);
        s.scaling = percent != 100 && hud_up(g);
        // Phase 4: the fight's layouts until a layer has only others.
        const std::uint32_t phase = field_phase(g);
        if (list == 0 && phase != kFightPhase && phase != kEndPhase) {
            s.fight_holders.clear();
            s.fight_callers.clear();
            s.ended = s.hud_last = false;
        }
        if (phase == kEndPhase && (s.ended || s.fight_holders.empty())) s.scaling = false;
        s.ending = s.scaling && phase == kEndPhase;
        s.paused = s.hud_drawn = s.other_drawn = false;
        s.stopped = false;
        s.field = s.waiting = false;
        if (percent != 100 && list == 0) {
            s.field = s.scaling && world_map(g);
            s.waiting = !s.scaling && board_candidate(g);
            s.field = s.field || s.waiting;
        }
        if (list == 0) drawn_percent.store(s.scaling ? percent : 100, std::memory_order_relaxed);
        if (s.scaling) tell_renderer(percent);
        if (s.scaling && list == 0) {
            emit(g, kMarkerScaleBegin);
        }
        return;
    }
    if (s.scaling && s.list == 0 && !s.paused) emit(g, kMarkerScaleEnd);
    s.last_anchors[s.list & 1] = s.walked_anchors;
    // Each holder's extent, for the list's next layer (holder_extent).
    std::vector<std::pair<std::uint32_t, Extent>> &extents = s.last_extents[s.list & 1];
    extents.clear();
    for (const Element &e : s.elements) {
        if (!(e.left <= e.right)) continue;
        auto at = std::find_if(extents.begin(), extents.end(), [&](const auto &x) { return x.first == e.holder; });
        if (at == extents.end()) {
            if (extents.size() >= 256u) continue;
            extents.push_back({e.holder, Extent{}});
            at = extents.end() - 1;
        }
        at->second.add(e.left, e.top, e.right, e.bottom);
    }
    if (s.ending && s.list == 0) {
        s.hud_last = s.hud_drawn;
        if (s.other_drawn && !s.hud_drawn) s.ended = true;
    }
    if (s.sampling) {
        print_layer(g);
        s.others.clear();
    }
    s.in_layer = s.scaling = s.sampling = s.zoomed = false;
    s.field = s.waiting = s.stopped = s.ending = s.paused = false;
    s.group = 0u;
    // Sprites no layer has placed on a fighter for a while are forgotten.
    std::erase_if(s.pinned, [&](const auto &p) { return s.layers - p.second > 4u; });
}

} // namespace

void hud_layer(Guest *g, bool begin) { sprite_list(g, 0, begin, false); }

float drawn_scale() { return static_cast<float>(drawn_percent.load(std::memory_order_relaxed)) / 100.0f; }

void second_list(Guest *g, bool begin, bool zoomed) { sprite_list(g, 1, begin, zoomed); }

void element_walked(Guest *g, std::uint32_t holder, std::uint32_t element, std::uint32_t vertices) {
    State &s = state();
    if (!s.in_layer || (!s.scaling && !s.sampling && !s.field)) return;
    // A holder's elements are walked into its buffer, then drawn from it.
    if (holder != s.holder || s.buffer != 0u) {
        s.holder = holder;
        s.walked = 0u;
        s.buffer = 0u;
    }
    if (s.elements.size() >= 1024u) return;
    Element e;
    e.holder = holder;
    e.element = element;
    e.first = s.walked;
    e.count = vertices;
    e.anchor = anchor_of(g, element);
    e.x = as_float(g_ld32(g, element + 0x10u));
    e.y = as_float(g_ld32(g, element + 0x14u));
    s.elements.push_back(e);
    s.walked += vertices;
}

// In a fight, an element with no place whose quads lie on both sides of the
// screen and none across its middle (a summon's ink over both Brave
// counters, if it is one element): each side's quads drawn to that side, as
// the counters are. False, drawing nothing, for any other.
bool draw_sides(Guest *g, const GuestRegs &regs, const Element &e, std::uint32_t start, std::uint32_t from,
                std::uint32_t to) {
    const State &s = state();
    if (s.field || e.anchor != kAnchorAuto || !(e.left < 200.0f && e.right > 280.0f) || to - from > 256u)
        return false;
    // Each quad's side (0 left, 1 right), and each side's extent.
    std::array<std::uint8_t, 256> side{};
    std::array<Extent, 2> sides{};
    for (std::uint32_t q = from; q < to; ++q) {
        Extent quad;
        for (std::uint32_t k = 0; k < 4u; ++k) {
            const std::uint32_t v = s.buffer + ((start + q * 4u) + k) * 16u;
            const float x = static_cast<float>(g_ld16s(g, v + 8u)), y = static_cast<float>(g_ld16s(g, v + 10u));
            quad.add(x, y, x, y);
        }
        if (quad.right <= 200.0f) {
            side[q - from] = 0u;
        } else if (quad.left >= 280.0f) {
            side[q - from] = 1u;
        } else {
            return false;
        }
        sides[side[q - from]].add(quad.left, quad.top, quad.right, quad.bottom);
    }
    if (!sides[0].known() || !sides[1].known()) return false;
    const std::uint32_t vertices = regs.a[5];
    std::uint32_t q = from;
    while (q < to) {
        std::uint32_t end = q + 1u;
        while (end < to && side[end - from] == side[q - from]) ++end;
        const Extent &x = sides[side[q - from]];
        name_group(g, group_of(e.element) + 1u + side[q - from],
                   side_anchor(0.5f * (x.left + x.right), 0.5f * (x.top + x.bottom)));
        GuestRegs part = regs;
        part.a[3] = end - q;
        part.a[5] = vertices + q * 4u * 16u;
        decomp::call_original(g, kGuDrawArrayN, part);
        q = end;
    }
    return true;
}

bool draw_batch(Guest *g, const GuestRegs &regs) {
    State &s = state();
    if (!s.in_layer || s.holder == 0u || (!s.scaling && !s.sampling && !s.field)) return false;
    const std::uint32_t vertices = regs.a[5], quads = regs.a[3];
    if (s.buffer == 0u) s.buffer = vertices;
    if (vertices < s.buffer || ((vertices - s.buffer) & 15u) != 0u) return false;
    const std::uint32_t start = (vertices - s.buffer) / 16u;
    // The element of the holder's whose vertices these are.
    const auto owner = [&](std::uint32_t vertex) -> const Element * {
        for (const Element &e : s.elements)
            if (e.holder == s.holder && vertex >= e.first && vertex < e.first + e.count) return &e;
        return nullptr;
    };
    // Where each element's quads are (anchor_drawn).
    {
        for (Element &e : s.elements) {
            if (e.holder != s.holder) continue;
            const std::uint32_t from = std::max(start, e.first), to = std::min(start + quads * 4u, e.first + e.count);
            for (std::uint32_t i = from; i < to; ++i) {
                const std::uint32_t v = s.buffer + i * 16u;
                const float x = static_cast<float>(g_ld16s(g, v + 8u)), y = static_cast<float>(g_ld16s(g, v + 10u));
                e.left = std::min(e.left, x);
                e.right = std::max(e.right, x);
                e.top = std::min(e.top, y);
                e.bottom = std::max(e.bottom, y);
            }
        }
    }
    if (s.field && !s.stopped) {
        if (stop_here(s.holder)) {
            if (s.scaling) emit(g, kMarkerScaleEnd);
            s.scaling = s.waiting = false;
            s.stopped = true;
            s.group = 0u;
        } else if (s.waiting && field_hud(g, s.holder)) {
            const int percent = size().load(std::memory_order_relaxed);
            s.waiting = false;
            s.scaling = true;
            if (s.list == 0) drawn_percent.store(percent, std::memory_order_relaxed);
            tell_renderer(percent);
            emit(g, kMarkerScaleBegin);
        }
    }
    if (s.scaling && s.list == 0 && !s.field) {
        if (s.ending) {
            if (!hud_holder(g, s.holder)) return false;
        } else {
            note_fight_holder(g, s.holder);
        }
    }
    if (!s.scaling) return false;
    // In the second list only the Brave counters, each between the markers.
    const bool counters = s.list == 1;
    if (counters && g_ld8(g, s.holder + kHolderLayer) != kCounterLayer) return false;
    // Out of Training's pause zoom, which has the rest of the list, so that
    // the counters stay with the HUD's gauges behind the pause.
    if (counters && s.zoomed) emit(g, kMarkerZoomEnd);
    if (counters) emit(g, kMarkerScaleBegin);
    // The batch in runs of one element's quads, each named first.
    const bool whole = s.field || !spread(s.holder);
    bool flat = false;  // out of the scaled draws for a screen_piece
    std::uint32_t q = 0;
    while (q < quads) {
        const Element *e = owner(start + q * 4u);
        std::uint32_t end = q + 1u;
        while (end < quads && owner(start + end * 4u) == e) ++end;
        const bool piece = e != nullptr && screen_piece(*e);
        if (piece != flat) {
            emit(g, piece ? kMarkerScaleEnd : kMarkerScaleBegin);
            s.group = 0u;
            flat = piece;
        }
        if (!piece && e != nullptr && draw_sides(g, regs, *e, start, q, end)) {
            q = end;
            continue;
        }
        if (piece) {
        } else if (e != nullptr) {
            const auto [group, anchor] = group_for(*e);
            name_group(g, group, anchor);
        } else if (whole) {
            const auto [group, anchor] = holder_group(s.holder);
            name_group(g, group, anchor);
        } else {
            name_group(g, 0u, kAnchorAuto);
        }
        GuestRegs part = regs;
        part.a[3] = end - q;
        part.a[5] = vertices + q * 4u * 16u;
        decomp::call_original(g, kGuDrawArrayN, part);
        q = end;
    }
    if (flat) {
        emit(g, kMarkerScaleBegin);
        s.group = 0u;
    }
    if (counters) {
        emit(g, kMarkerScaleEnd);
        s.group = 0u;  // the end forgets the group
        if (s.zoomed) emit(g, kMarkerZoomBegin);
    }
    return true;
}

void node_texts(Guest *g, std::uint32_t node, bool begin) {
    State &s = state();
    if (!s.in_layer) return;
    if (!begin) {
        s.in_texts = false;
        if (s.texts_flat) {
            emit(g, kMarkerScaleBegin);
            s.group = 0u;
            s.texts_flat = false;
        }
        return;
    }
    const Element *owner = nullptr;
    for (Element &e : s.elements)
        if (e.element == node) {
            ++e.texts;
            owner = &e;
        }
    if (owner == nullptr && s.sampling && s.text_nodes.size() < 64u) s.text_nodes.push_back(node);
    // A node no element is (no parts of its own): its texts go with its
    // holder (+0x24), else with the holder being drawn.
    std::uint32_t holder = s.holder;
    if (owner != nullptr) {
        holder = owner->holder;
    } else if (ram(g_ld32(g, node + 0x24u))) {
        holder = g_ld32(g, node + 0x24u);
    }
    if (s.scaling && s.list == 0 && !s.field && holder != 0u) {
        if (s.ending) {
            // Phase 4: with their layout, in or out of the HUD size. A line
            // spoken over a defeat is a node of the defeat's layout, with
            // no parts, not the fight's: drawn as it is.
            if (!hud_holder(g, holder)) return;
        } else {
            note_fight_holder(g, holder);
        }
    }
    if (s.scaling && !s.paused) {
        if (owner != nullptr && s.list == 0 && screen_piece(*owner)) {
            // A piece's texts are drawn as it is (the second list is drawn
            // as it is but for its counters).
            emit(g, kMarkerScaleEnd);
            s.group = 0u;
            s.texts_flat = true;
        } else if (owner != nullptr) {
            // The texts move with their element.
            const auto [group, anchor] = group_for(*owner);
            name_group(g, group, anchor);
        } else if (holder != 0u && (s.field || !spread(holder))) {
            const auto [group, anchor] = holder_group(holder);
            name_group(g, group, anchor);
        } else {
            name_group(g, group_of(node), kAnchorAuto);
        }
        s.in_texts = true;
    }
}

void other_draw(Guest *g, std::uint32_t prim, std::uint32_t vtype, std::uint32_t count, std::uint32_t lines,
                std::uint32_t indices, std::uint32_t vertices, std::uint32_t caller) {
    (void)prim;
    if (state().in_layer) loose_draw(g, vtype, count, lines, indices, vertices, caller);
    if (trace_every() > 0) note_other(g, vtype, count, lines, indices, vertices, caller);
}

void sprite_placed(Guest *g, std::uint32_t instance, std::uint32_t caller) {
    (void)g;
    if (caller != kCursorCaller) return;
    State &s = state();
    for (auto &p : s.pinned)
        if (p.first == instance) {
            p.second = s.layers;
            return;
        }
    if (s.pinned.size() < 16u) s.pinned.push_back({instance, s.layers});
}

} // namespace d012::hud_scale
