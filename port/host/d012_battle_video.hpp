// Battle videos (docs/port/battle-video.md): with Video > Record battles on,
// every battle is recorded as it is played, from the fight's start to the win
// quote, and kept as an MP4 when the player keeps it at the battle's end;
// otherwise the recording is thrown away when the next fight starts, the
// battle is left or the game closes.
//
// Keeping it: the game's own Save Replay (square) where the game offers it,
// which keeps both; elsewhere the port's own "Save Video" on square, drawn
// where the game's item sits. The videos go in the data folder's videos/,
// named after the fighters and the time.
//
// Video > Record battles (settings.ini game.record_battles: off, 720, 1080,
// drawn), or D012_RECORD_BATTLES=360|720|1080|drawn|0, which then decides.
// PortableKit's movie::VideoRecorder does the recording.
//
// MIT licence; see port/README.md.
#pragma once

#include "../decomp/guest.h"

#include <cstdint>
#include <string>

namespace portablekit {
class HleRegistrar;
}

namespace d012::battle_video {

// The Video page's rows and the plates drawn over the results. Once.
void install(portablekit::HleRegistrar &hle);
// Once a pad poll (d012_replay.cpp's dead_zone_call, every frame): a battle's
// replay recorder at its start (state 0) starts a recording; the end menu's
// choice, a time after the final blow or the battle gone stops it. Also the
// results' Save Video: square, and when the prompt goes.
void poll(Guest *g);
// d012_replay.cpp's save utility wrapper: a save request starts, for the
// save `save_name` (a pattern such as "Replay*" while listing). The results
// are over; a replay's save ends the recording.
void save_starting(const std::string &save_name);
// d012_replay.cpp's before_save: the replay of the battle just recorded is
// being saved into the save folder `folder` (e.g. ULUS10566Replay03).
void replay_saved(const std::string &folder);
// d012_replay.cpp's override of the ending's item state: the ending set its
// Save Replay item to `state` (0 offered, 1 shown unavailable).
void game_offer(std::uint32_t state);

} // namespace d012::battle_video
