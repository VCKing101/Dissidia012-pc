#pragma once

// "Renovatio", the project's name, under the logo on the title screen: text
// only, in Cinzel, shown with the title's menu (d012_title_name.cpp,
// docs/port/title-name.md). D012_NO_TITLE_NAME=1 leaves the title as the game
// draws it.

namespace portablekit {
class HleRegistrar;
}

namespace d012::title_name {

// Whether the name is shown (not D012_NO_TITLE_NAME).
[[nodiscard]] bool enabled();
void install(portablekit::HleRegistrar &hle);
// For the native dialogs, which are drawn instead of the port's pictures over
// the game: the name as it is now, under a question over the title (the
// port's "Close the game?", say). Draws nothing anywhere else. Inside an
// ImGui frame only, before the dialog.
void draw_under_dialog();

} // namespace d012::title_name
