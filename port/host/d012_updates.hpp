#pragma once

// Checking for a newer version: GitHub's latest release against this
// program's version (d012_version.hpp), on the menu's System page and, unless
// the player turns it off, once when the game starts, with a notice over the
// title screen. It says so and opens the release's page; a copy the Windows
// setup installed can also install the release from the System page
// (d012_update_install.hpp). See d012_updates.cpp.
// MIT licence; see port/README.md.

#include <string>

namespace portablekit {
class HleRegistrar;
}

namespace d012::updates {

// Adds the System page's rows and the notice. Once.
void install(portablekit::HleRegistrar &hle);

// One HTTPS GET as the check makes it (WinHTTP, Java or the system's libcurl),
// on the caller's thread: it can take 20 s. For the online server's address
// too (d012_online.cpp).
struct Fetched {
    long status = 0;      // HTTP status, 0 when none came
    std::string body;     // at most 1 MiB
    std::string problem;  // for the player, when it could not be fetched
};
[[nodiscard]] Fetched get(const std::string &url);

// Whether this run asks GitHub by itself once its interface is up: the System
// page's "Check when the game starts", in a copy the setup made, unless a test
// switch decides (D012_UPDATE_CHECK, D012_UPDATE_URL, D012_INPUT_SCRIPT). The
// survey notice (d012_survey.cpp) looks for a survey then too.
[[nodiscard]] bool checks_at_start();

// Whether a check found a newer version than this one.
[[nodiscard]] bool newer_version_found();

#if defined(PORTABLEKIT_HAS_RENDERER)
// The band at the top right of the logos and the title screen that the update
// notice draws, and the survey notice: `title` over `hint`. Call it from a
// game overlay's draw.
void draw_title_band(const std::string &title, const char *hint);
#endif

} // namespace d012::updates
