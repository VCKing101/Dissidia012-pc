#pragma once

// HUD size (docs/port/hud-size.md): the game's 2D interface in battle and on
// the Story Mode world map drawn smaller or larger, each part about the edge
// or corner of the screen it sits at.
//
// The HUD is the 2D texture manager's first sprite list (main 0x088CED50),
// drawn by the layout draw (main 0x088D16F4) holder by holder, element by
// element. The hooks below come from the overrides that already own those
// functions (d012_training.cpp: the layer and the node texts;
// d012_split_view.cpp: the layout walk, the batches and sprite placing); when
// those modules are off, this file installs the same overrides itself.
//
// MIT licence; see port/README.md.

#include <cstdint>

struct Guest;
struct GuestRegs;

namespace portablekit {
class HleRegistrar;
}

namespace d012::hud_scale {

// The Video page's row.
void install(portablekit::HleRegistrar &hle);

// main 0x088CED50(manager): the HUD layer's draw starts (true) or ends.
void hud_layer(Guest *g, bool begin);
// main 0x088CEE0C(manager): the second sprite list's draw (the pause, and
// the Brave counters) starts or ends; `zoomed`: in Training's pause zoom.
void second_list(Guest *g, bool begin, bool zoomed);
// main 0x088DBE64 from the layout draw (return 0x088D1874): one element of
// `holder` walked into `vertices` vertices.
void element_walked(Guest *g, std::uint32_t holder, std::uint32_t element, std::uint32_t vertices);
// main 0x089A05F0 from the layout draw: a batch of four-vertex quads (`regs`
// as sceGuDrawArrayN takes them) about to go to the GE. True when this file
// drew it, in pieces, one per element; false to draw it as it is.
bool draw_batch(Guest *g, const GuestRegs &regs);
// main 0x088D9E48(node, z): a node's texts drawn (begin) or done.
void node_texts(Guest *g, std::uint32_t node, bool begin);
// sceGuDrawArrayN (main 0x089A05F0) from anywhere but the layout draw:
// prim, vtype, count, lines, indices, vertices, and the caller.
void other_draw(Guest *g, std::uint32_t prim, std::uint32_t vtype, std::uint32_t count, std::uint32_t lines,
                std::uint32_t indices, std::uint32_t vertices, std::uint32_t caller);
// main 0x088D9C60(instance, x, y): a sprite placed, by `caller`.
void sprite_placed(Guest *g, std::uint32_t instance, std::uint32_t caller);

// The size the HUD was last drawn at, 1 when it was not scaled: for the
// port's own marks beside it (the 1P and 2P tags, d012_versus.cpp).
float drawn_scale();

} // namespace d012::hud_scale
