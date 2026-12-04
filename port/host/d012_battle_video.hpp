// Battle videos (docs/port/battle-video.md): every battle is recorded as it
// is played, from its start to its end, and kept as an MP4 when its replay is
// saved (square at the battle's end); otherwise the recording is thrown away
// when the next battle starts or the game closes.
//
// D012_RECORD_BATTLES=360|720|1080|drawn turns it on and picks the size (any
// other value: 720); unset or 0, nothing is recorded. The videos go in the
// data folder's videos/, named after the replay's save folder and the time.
// PortableKit's movie::VideoRecorder does the recording.
//
// MIT licence; see port/README.md.
#pragma once

#include "../decomp/guest.h"

#include <string>

namespace d012::battle_video {

// Once a pad poll (d012_replay.cpp's dead_zone_call, every frame): a battle's
// replay recorder at its start (state 0) starts a recording; its stop (state 3)
// or the battle gone stops it.
void poll(Guest *g);
// d012_replay.cpp's save utility wrapper: a save request starts, for the
// save `save_name` (a pattern such as "Replay*" while listing). A replay's
// ends the recording: what follows is the save screen.
void save_starting(const std::string &save_name);
// d012_replay.cpp's before_save: the replay of the battle just recorded is
// being saved into the save folder `folder` (e.g. ULUS10566Replay03).
void replay_saved(const std::string &folder);

} // namespace d012::battle_video
