#pragma once

// A disc mod's own code, compiled on the player's machine (d012_mod_code.cpp).
// MIT licence; see port/README.md.

#include <filesystem>
#include <functional>
#include <string>

namespace portablekit::install {
class InstallerUi;
}

namespace d012::mod_code {

enum class Outcome { Done, Failed, Cancelled };

// Finds what the prepared mod `disc` changes in the game's code, unless that
// was done before, and compiles it: a minute or two. `listener` is told each
// step and how far the whole is; `stop` is asked throughout, from threads of
// the compile too. `why` says what went wrong. Not while the mod is playing:
// its compiled code is in use then.
[[nodiscard]] Outcome compile(const std::filesystem::path &disc,
                              const std::function<void(const std::string &message, unsigned percent)> &listener,
                              const std::function<bool()> &stop, std::string &why);

// Before the game starts, after the game's own code is ready: when a disc mod
// plays this start and has code that is not found or not compiled yet, does it
// on the setup's screens (`ui`, or screens of its own when null). It never
// keeps the game from starting: failed or cancelled, the mod's code runs on
// the interpreter, and the next start tries again.
void prepare(portablekit::install::InstallerUi *ui);

} // namespace d012::mod_code
