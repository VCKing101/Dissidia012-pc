#pragma once

// The game's button symbols drawn as the buttons of the gamepad in use
// (Controls > Button prompts; GameProfile::edited_textures and edit_texture).

#include "profile.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace d012 {

// The game's textures that hold button symbols, by their keys.
[[nodiscard]] std::span<const portablekit::EditedTexture> button_prompt_textures();

// Which of them is the game's icon sheet (SELECT, START, L, R and the face
// buttons), which the port's own dialogs draw from too (d012_dialogs.cpp).
inline constexpr std::size_t kButtonPromptIcons = 0u;

// Draws texture `index` of button_prompt_textures() again at four times its
// size, its symbols in the context's style; false for the PSP's own.
bool draw_button_prompts(std::size_t index, const std::uint32_t *pixels, std::uint32_t width, std::uint32_t height,
                         const portablekit::TextureEditContext &context, std::vector<std::uint32_t> &out,
                         std::uint32_t &out_width, std::uint32_t &out_height);

// The prompts the game's symbols were last drawn in (the style, the pad's
// shoulders, L and R on the triggers): the port's own hints name the buttons
// the same way. The PSP's until the first symbol sheet is drawn.
[[nodiscard]] portablekit::input::ButtonPrompts current_button_prompts();

// A pad button as the prompts name it in the port's hints: the style's pad
// ("RB", "ZL", "P1", "D-pad up"), PlayStation's names for the PSP's own
// symbols ("L2"), "?" for none.
[[nodiscard]] std::string prompt_button_name(const portablekit::input::ButtonPrompts &prompts,
                                             portablekit::input::PadButton button);

} // namespace d012
