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
// corner nearest to it (the renderer's choice, from where it was drawn), so
// that a card or window stays whole: its rows sit in other places than its
// frame. Some holders have parts in more than one column of the screen, for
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
// When: in a fight (FIELD's phase 3, in any mode) and on the world map (mode
// 0, phase 0); not in the menus, nor on the VS and Opponent Info pages or the
// results, which are drawn while FIELD is there. settings.ini game.hud_size,
// a percentage from 50 to 110, 100 by default (nothing changed); larger, the
// two players' gauges meet in the middle. D012_HUD_SIZE overrides it.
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
constexpr std::uint32_t kWorldMapMode = 0u;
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
constexpr std::uint32_t kAnchorAuto = 0u, kAnchorOwnMiddle = 10u;

// The second list's holders drawn at the HUD size: the Brave counters'
// (layer 50: player 1's digits, the Brave pool's and player 2's), not the
// pause's (layer 200).
constexpr std::uint32_t kHolderLayer = 0x15u;
constexpr std::uint8_t kCounterLayer = 50u;

constexpr const char *kSizeKey = "game.hud_size";
constexpr int kSmallest = 50, kLargest = 110, kStep = 5;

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

// The HUD is up: in a fight (phase 3, any mode: Story Mode, Quick Battle,
// Arcade, the Labyrinth, Training, online, replays), or on the world map
// (mode 0, phase 0). Not the pages before a fight (the VS page, Opponent
// Info), nor its end (the results), which are drawn in the same lists.
bool hud_up(Guest *g) {
    if (!battle_resident(g)) return false;
    const std::uint32_t field = g_ld32(g, kBattleManager);
    if (!ram(field)) return false;
    const std::uint32_t phase = g_ld32(g, field + kFieldPhase);
    return phase == kFightPhase || (phase == 0u && g_ld32(g, field + kFieldMode) == kWorldMapMode);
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

// One element walked in a holder: its vertices in the holder's buffer, the
// point the renderer draws it about, and where it was drawn (the probe).
struct Element {
    std::uint32_t holder = 0, element = 0;
    std::uint32_t first = 0, count = 0;
    std::uint32_t anchor = kAnchorAuto;
    float left = 1e9f, top = 1e9f, right = -1e9f, bottom = -1e9f;
    int texts = 0;
};

struct State {
    std::uint64_t layers = 0;
    bool in_layer = false;
    int list = 0;            // the sprite list being drawn (0 the HUD, 1 the second list)
    bool zoomed = false;     // the list is in Training's pause zoom (d012_training.cpp)
    bool scaling = false;    // this layer is drawn at the HUD size
    bool sampling = false;   // the probe logs this layer
    bool in_texts = false;   // inside a node's texts
    std::uint32_t group = 0; // the group last named in the list (0: none)
    // The holder being walked and drawn.
    std::uint32_t holder = 0;
    std::uint32_t walked = 0;
    std::uint32_t buffer = 0;
    std::vector<Element> elements;           // this layer's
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

// The group and point of an element's draws and texts.
std::pair<std::uint32_t, std::uint32_t> group_for(const Element &e) {
    if (e.anchor == kAnchorOwnMiddle || spread(e.holder)) return {group_of(e.element), anchor_drawn(e)};
    return {group_of(e.holder), kAnchorAuto};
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
    const std::uint32_t field = battle_resident(g) ? g_ld32(g, kBattleManager) : 0u;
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
        std::printf("[hud-scale]  texts of node %08X (no element walked at that address)\n", node);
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
    options.description = "The size of the HUD in battle and on the world map. Each part stays at its corner "
                          "or edge of the screen.";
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
        s.text_nodes.clear();
        s.holder = s.walked = s.buffer = 0u;
        s.group = 0u;
        s.in_texts = false;
        const int percent = size().load(std::memory_order_relaxed);
        s.scaling = percent != 100 && hud_up(g);
        if (list == 0) drawn_percent.store(s.scaling ? percent : 100, std::memory_order_relaxed);
        if (s.scaling) tell_renderer(percent);
        if (s.scaling && list == 0) {
            emit(g, kMarkerScaleBegin);
        }
        return;
    }
    if (s.scaling && s.list == 0) emit(g, kMarkerScaleEnd);
    if (s.sampling) {
        print_layer(g);
        s.others.clear();
    }
    s.in_layer = s.scaling = s.sampling = s.zoomed = false;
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
    if (!s.in_layer || (!s.scaling && !s.sampling)) return;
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
    s.elements.push_back(e);
    s.walked += vertices;
}

bool draw_batch(Guest *g, const GuestRegs &regs) {
    State &s = state();
    if (!s.in_layer || s.holder == 0u || (!s.scaling && !s.sampling)) return false;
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
    if (!s.scaling) return false;
    // In the second list only the Brave counters, each between the markers.
    const bool counters = s.list == 1;
    if (counters && g_ld8(g, s.holder + kHolderLayer) != kCounterLayer) return false;
    // Out of Training's pause zoom, which has the rest of the list, so that
    // the counters stay with the HUD's gauges behind the pause.
    if (counters && s.zoomed) emit(g, kMarkerZoomEnd);
    if (counters) emit(g, kMarkerScaleBegin);
    // The batch in runs of one element's quads, each named first.
    const bool whole = !spread(s.holder);
    std::uint32_t q = 0;
    while (q < quads) {
        const Element *e = owner(start + q * 4u);
        std::uint32_t end = q + 1u;
        while (end < quads && owner(start + end * 4u) == e) ++end;
        if (e != nullptr) {
            const auto [group, anchor] = group_for(*e);
            name_group(g, group, anchor);
        } else {
            name_group(g, whole ? group_of(s.holder) : 0u, kAnchorAuto);
        }
        GuestRegs part = regs;
        part.a[3] = end - q;
        part.a[5] = vertices + q * 4u * 16u;
        decomp::call_original(g, kGuDrawArrayN, part);
        q = end;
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
        return;
    }
    const Element *owner = nullptr;
    for (Element &e : s.elements)
        if (e.element == node) {
            ++e.texts;
            owner = &e;
        }
    if (owner == nullptr && s.sampling && s.text_nodes.size() < 64u) s.text_nodes.push_back(node);
    if (s.scaling) {
        // The texts move with their element; a node no element is (its texts
        // drawn with the holder being drawn) with that holder when it is one
        // piece, else as one by where they are.
        if (owner != nullptr) {
            const auto [group, anchor] = group_for(*owner);
            name_group(g, group, anchor);
        } else if (s.holder != 0u && !spread(s.holder)) {
            name_group(g, group_of(s.holder), kAnchorAuto);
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
