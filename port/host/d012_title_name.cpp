// "Recomp Project" under the logo on the title screen: a short label, as text
// only (docs/port/title-name.md).
//
// The letters are Cinzel SemiBold, the menu's heading face, compiled into the
// program (port/CMakeLists.txt): each word a capital, then the face's
// lowercase, which are its small capitals, spaced wide. They are shaded from dark bronze at the
// top of the capitals to champagne at their foot, with a thin sepia rim, a
// pale edge, a soft shadow and a faint white glow that keeps them apart from
// the art behind them. Drawn with ImGui over the game's picture
// (ui::add_game_overlay) at the window's own resolution, so they stay sharp at
// any Resolution. Nothing of the game's is changed: the logo is the game's.
//
// The name shows while the title's menu takes input, which d012_title_quit.cpp
// tells (the title's handler asks for player 1's pad once a frame then), and
// fades in and out with it. While the port's menu pauses the game over the
// title it stays as it was. The port's question over the title ("Close the
// game?") is drawn instead of the pictures over the game, so the native
// dialogs draw the name first, under the question (draw_under_dialog). The
// Load list covers it.
//
// D012_NO_TITLE_NAME=1: the title as the game draws it.
//
// MIT licence; see port/README.md.

#include "d012_title_name.hpp"
#include "d012_title_quit.hpp"

#if defined(PORTABLEKIT_HAS_RENDERER)
#include "ui/save_list_dialog.hpp"
#include "ui/ui.hpp"

#include <imgui.h>
#endif

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <iostream>

namespace d012 {
// Cinzel SemiBold, generated from port/fonts (port/CMakeLists.txt).
extern const unsigned char kHeadingFont[];
extern const std::size_t kHeadingFontSize;
} // namespace d012

namespace d012::title_name {

bool enabled() {
    static const bool on = std::getenv("D012_NO_TITLE_NAME") == nullptr;
    return on;
}

#if defined(PORTABLEKIT_HAS_RENDERER)
namespace {

namespace ui = portablekit::ui;
using Clock = std::chrono::steady_clock;

// Each word a capital, then Cinzel's small capitals.
constexpr char kName[] = "Recomp Project";
constexpr std::size_t kLetters = sizeof kName - 1;

// Its place on the PSP's 480x272 screen: centred under the logo's "012",
// above the copyright line and left of the title's menu.
constexpr float kCentreX = 240.0f;
constexpr float kBaseline = 225.75f;
constexpr float kCapHeight = 12.5f;  // the R's height
constexpr float kCapPerEm = 0.70f;   // Cinzel's capitals: 700 units of 1000
// The gap between letters' ink, in em, and the open shapes set closer (the
// face's own kerning is not applied when letters are placed one by one).
constexpr float kTracking = 0.30f;
constexpr float kWordGap = 0.75f;  // the gap between the words' ink
struct Pair {
    char first, second;
    float em;
};
constexpr Pair kPairs[] = {{'P', 'r', -0.04f}, {'r', 'o', -0.04f}, {'c', 't', -0.03f}};

// The fill, from the top of the capitals (0) to their foot (1).
struct Stop {
    float at;
    float r, g, b;
};
constexpr Stop kFill[] = {
    {0.00f, 52.0f, 44.0f, 34.0f},
    {0.45f, 98.0f, 88.0f, 70.0f},
    {0.80f, 170.0f, 160.0f, 136.0f},
    {1.00f, 214.0f, 206.0f, 184.0f},
};
constexpr std::size_t kStops = sizeof kFill / sizeof kFill[0];

// How long the name takes to fade in or out, and how long after the title's
// menu last asked for the pad it counts as gone.
constexpr float kFadeSeconds = 0.4f;
constexpr auto kMenuGone = std::chrono::milliseconds(150);

ImU32 rgba(float r, float g, float b, float a) {
    const auto byte = [](float v) { return static_cast<int>(std::lround(std::clamp(v, 0.0f, 255.0f))); };
    return IM_COL32(byte(r), byte(g), byte(b), byte(a * 255.0f));
}

ImU32 fill(float t, float alpha) {
    t = std::clamp(t, 0.0f, 1.0f);
    std::size_t i = 0;
    while (i + 2 < kStops && t > kFill[i + 1].at) ++i;
    const Stop &a = kFill[i], &b = kFill[i + 1];
    const float u = std::clamp((t - a.at) / (b.at - a.at), 0.0f, 1.0f);
    return rgba(a.r + (b.r - a.r) * u, a.g + (b.g - a.g) * u, a.b + (b.b - a.b) * u, alpha);
}

float pair_em(char first, char second) {
    for (const Pair &p : kPairs)
        if (p.first == first && p.second == second) return p.em;
    return 0.0f;
}

// Cinzel in ImGui's atlas, added the first time the name is drawn.
ImFont *face() {
    static ImFont *font = nullptr;
    static bool tried = false;
    if (!tried) {
        tried = true;
        ImFontConfig config;
        config.FontDataOwnedByAtlas = false;  // the program's own bytes
        font = ImGui::GetIO().Fonts->AddFontFromMemoryTTF(const_cast<unsigned char *>(kHeadingFont),
                                                          static_cast<int>(kHeadingFontSize), 0.0f, &config);
        if (font == nullptr) std::cerr << "[title] the name's face could not be loaded\n";
    }
    return font;
}

// The fade, moved on each frame it is asked about.
struct Fade {
    float alpha{};
    Clock::time_point last{};
};
Fade g_fade;

float tick() {
    const Clock::time_point now = Clock::now();
    const Clock::duration since = g_fade.last == Clock::time_point{} ? Clock::duration::zero() : now - g_fade.last;
    const float step = std::chrono::duration<float>(since).count();
    g_fade.last = now;
    if (ui::game_save_list_open()) {
        // The Load list covers the title; it comes back with the menu.
        g_fade.alpha = 0.0f;
    } else if (!ui::menu_over_game() && since < kMenuGone) {
        // Under the port's menu over the running game, and on the first frame
        // after the paused game's menu (which draws none of this) or any other
        // gap, the title's menu has not had a frame to ask in: as it was.
        const bool up = now - title_quit::menu_last_seen() < kMenuGone;
        g_fade.alpha = std::clamp(g_fade.alpha + (up ? step : -step) / kFadeSeconds, 0.0f, 1.0f);
    }
    return g_fade.alpha;
}

void draw(float alpha) {
    ImFont *font = face();
    if (font == nullptr || alpha <= 0.0f) return;
    const ui::GamePicture picture = ui::game_picture();
    const float sx = picture.width / 480.0f, sy = picture.height / 272.0f;
    if (sx <= 0.0f || sy <= 0.0f) return;

    // The size that gives the R kCapHeight, measured once on the face.
    static float cap_per_size = 0.0f;
    if (cap_per_size <= 0.0f) {
        constexpr float kProbe = 64.0f;
        ImFontBaked *probe = font->GetFontBaked(kProbe);
        const ImFontGlyph *r = probe->FindGlyph(static_cast<ImWchar>('R'));
        cap_per_size = (std::round(probe->Ascent) - r->Y0) / kProbe;
        if (cap_per_size <= 0.0f) cap_per_size = kCapPerEm * 0.742f;
    }
    // Laid out at the picture's height scale, then widened to its width's
    // (a stretched picture stretches the name with the logo).
    const float cap = kCapHeight * sy;
    const float size = cap / cap_per_size;
    const float em = cap / kCapPerEm;
    ImFontBaked *baked = font->GetFontBaked(size);
    const float ascent = std::round(baked->Ascent);

    // Each letter's pen position from the left of the first one's ink: an
    // even gap between inks.
    float pen[kLetters]{};
    float x = 0.0f;
    for (std::size_t i = 0; i < kLetters; ++i) {
        if (kName[i] == ' ') continue;  // the next letter's gap is the space
        const ImFontGlyph *g = baked->FindGlyph(static_cast<ImWchar>(kName[i]));
        if (i > 0) x += (kName[i - 1] == ' ' ? kWordGap : kTracking + pair_em(kName[i - 1], kName[i])) * em;
        pen[i] = x - g->X0;
        x += g->X1 - g->X0;
    }
    const float centre = picture.left + kCentreX * sx;
    const float left = centre - x * 0.5f;
    const float baseline = picture.top + kBaseline * sy;
    const float line_top = baseline - ascent;
    const float cap_top = baseline - cap;

    ImDrawList *d = ImGui::GetForegroundDrawList();
    const int first_vertex = d->VtxBuffer.Size;
    // The letters once, moved by (dx, dy) window pixels. ImGui starts text on
    // a whole pixel, so each is drawn there and its vertices moved the rest
    // of the way: the passes below are fractions of a pixel apart at ×1.
    const auto letters = [&](float dx, float dy, ImU32 colour, const ImVec4 *clip) {
        for (std::size_t i = 0; i < kLetters; ++i) {
            if (kName[i] == ' ') continue;
            const ImVec2 at{left + pen[i] + dx, line_top + dy};
            const ImVec2 whole{std::floor(at.x), std::floor(at.y)};
            const int from = d->VtxBuffer.Size;
            d->AddText(font, size, whole, colour, &kName[i], &kName[i] + 1, 0.0f, clip);
            for (int v = from; v < d->VtxBuffer.Size; ++v) {
                d->VtxBuffer[v].pos.x += at.x - whole.x;
                d->VtxBuffer[v].pos.y += at.y - whole.y;
            }
        }
    };
    // The letters in a ring `radius` PSP pixels round (dx, dy).
    const auto ring = [&](float radius, int taps, float dx, float dy, ImU32 colour) {
        for (int k = 0; k < taps; ++k) {
            const float angle = static_cast<float>(k) * 6.2831853f / static_cast<float>(taps);
            letters(dx + std::cos(angle) * radius * sy, dy + std::sin(angle) * radius * sy, colour, nullptr);
        }
    };

    // The glow, faint and wide; the shadow, down and to the right.
    for (const float radius : {1.0f, 1.75f, 2.5f}) ring(radius, 16, 0.0f, 0.0f, rgba(255.0f, 255.0f, 255.0f, 0.045f * alpha));
    ring(0.5f, 12, 0.5f * sy, 0.75f * sy, rgba(20.0f, 16.0f, 10.0f, 0.03f * alpha));
    // The pale edge, then the sepia rim inside it.
    ring(0.625f, 16, 0.0f, 0.0f, rgba(238.0f, 230.0f, 205.0f, alpha));
    ring(0.35f, 12, 0.0f, 0.0f, rgba(28.0f, 21.0f, 13.0f, alpha));
    // The fill in bands between the stops, each band's vertices coloured by
    // their height, so the shading follows every stop.
    for (std::size_t s = 0; s + 1 < kStops; ++s) {
        const float y0 = s == 0 ? -1.0e9f : cap_top + kFill[s].at * cap;
        const float y1 = s + 2 == kStops ? 1.0e9f : cap_top + kFill[s + 1].at * cap;
        const ImVec4 band{-1.0e9f, y0, 1.0e9f, y1};
        const int from = d->VtxBuffer.Size;
        letters(0.0f, 0.0f, IM_COL32_WHITE, &band);
        for (int v = from; v < d->VtxBuffer.Size; ++v)
            d->VtxBuffer[v].col = fill((d->VtxBuffer[v].pos.y - cap_top) / cap, alpha);
    }
    if (std::abs(sx - sy) > 0.001f)
        for (int v = first_vertex; v < d->VtxBuffer.Size; ++v)
            d->VtxBuffer[v].pos.x = centre + (d->VtxBuffer[v].pos.x - centre) * (sx / sy);
}

bool visible() { return tick() > 0.0f; }

void draw_over_game() { draw(g_fade.alpha); }

} // namespace

void install(portablekit::HleRegistrar &) {
    static bool installed = false;
    if (installed) return;
    installed = true;
    if (!enabled()) {
        std::cout << "[title] D012_NO_TITLE_NAME: the title as the game draws it\n";
        return;
    }
    ui::add_game_overlay(&visible, &draw_over_game);
}

void draw_under_dialog() {
    if (!enabled()) return;
    // A question over the Load list: the list covers the title.
    if (ui::game_save_list_open()) {
        g_fade.alpha = 0.0f;
        return;
    }
    const float alpha = tick();
    if (alpha > 0.0f) draw(alpha);
}

#else

void install(portablekit::HleRegistrar &) {}
void draw_under_dialog() {}

#endif

} // namespace d012::title_name
