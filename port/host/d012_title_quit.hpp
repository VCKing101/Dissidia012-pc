#pragma once

// The title screen's menu as d012_title_quit.cpp sees it, for the other
// pictures of the port's own on the title (d012_title_name.cpp).

#include <chrono>

namespace d012::title_quit {

// When the title screen's menu (New Game, Load Game, Extras) last asked for
// player 1's pad: once a game frame while it takes input, not while the title
// fades in or out. The clock's epoch before the first time, and always when
// both D012_NO_TITLE_QUIT and D012_NO_TITLE_NAME are set.
[[nodiscard]] std::chrono::steady_clock::time_point menu_last_seen();

} // namespace d012::title_quit
