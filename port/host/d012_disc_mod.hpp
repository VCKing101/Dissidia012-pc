#pragma once

// A disc mod: a patched image of the game's disc (Emendatus, for one) played
// on this port's own compiled code, switched on and off on the menu's System
// page and taking effect when the game restarts. The patched edition itself is
// PortableKit's (host/patched_edition.hpp): the executable and overlays are
// compared with the game's own, and only the code the mod changed runs
// interpreted. See d012_disc_mod.cpp. MIT licence; see port/README.md.

#include <filesystem>
#include <string>

namespace portablekit {
class HleRegistrar;
}
namespace portablekit::install {
class InstallerUi;
}

namespace d012::disc_mod {

// The patched disc this start plays (the profile's patched_disc): the image
// chosen on the Disc mods page while its switch is on; empty for the game's own.
[[nodiscard]] std::filesystem::path disc_for_this_start();

// The name of the mod this start plays, as the Disc mods page shows it; empty
// for the game's own disc.
[[nodiscard]] std::string playing_name();

// Adds the Disc mods page to the settings. Once.
void install(portablekit::HleRegistrar &hle);

// The installer build's setup (not on Android):
// Asks for a disc mod on the setup's screens, once the disc is set up, and
// remembers the file until prepare_from_setup().
void ask_at_setup();
// Prepares the mod chosen there and turns it on; needs the game's own code
// compiled. Nothing when none waits. A mod that was cancelled or cannot be
// prepared is left out, the latter with a message that offers Play and Quit.
enum class AfterSetup { Play, Quit };
[[nodiscard]] AfterSetup prepare_from_setup(portablekit::install::InstallerUi *ui);
// `D012Native --prepare-disc-mod <file>`, for the Windows setup: the same with
// its progress on stdout. 0 when the mod is ready.
int prepare_from_command_line(const std::filesystem::path &file);

} // namespace d012::disc_mod
