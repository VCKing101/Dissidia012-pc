#pragma once

// Labyrinth runs that can be saved and continued later (d012_labyrinth.cpp,
// docs/port/labyrinth-save.md). MIT licence; see port/README.md.

#include "../decomp/guest.h"

#include <cstdint>

namespace portablekit {
class HleRegistrar;
}

namespace d012::labyrinth {

// The game's vblank waits, where the start menu starts again after Cancel on
// the entry screen.
void install(portablekit::HleRegistrar &hle);

// "Save run and exit" was chosen on the tent question: the exit that follows
// ("Exit without pitching a tent") saves the run before it puts the save's
// things back.
void save_on_exit(Guest *g);

// Saving runs is on (D012_NO_LABYRINTH_SAVE turns it off).
[[nodiscard]] bool enabled();

// The tent question's fourth row, "Save run and exit". The local versus rows
// override the same main functions (d012_versus_menu.cpp) and call these from
// them; without versus the Labyrinth's own overrides do.
//
// main 0x088D46E4 (cursor, row, a2, last row, ...) from the Labyrinth's
// dialog: the row is made, and the cursor's last row is 3.
[[nodiscard]] std::uint32_t dialog_last_row(Guest *g, std::uint32_t cursor, std::uint32_t caller, std::uint32_t last);
// main 0x088D3C24 (layouts, parts, table, ...): the dialog's parts released,
// and the row's with them.
void dialog_parts_released(Guest *g, std::uint32_t parts, std::uint32_t table);
// main 0x088D4BF4 (sound): a row chosen. On the fourth, the game is handed
// "Exit without pitching a tent" and the run is saved on the way out.
[[nodiscard]] std::uint32_t dialog_sound(Guest *g, std::uint32_t caller, std::uint32_t sound);

} // namespace d012::labyrinth
