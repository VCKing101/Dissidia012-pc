#pragma once

// A hidden start of a modded disc, to see what the mod does to the game's code
// before anyone plays it (d012_mod_scout.cpp).
// MIT licence; see port/README.md.

#include <filesystem>
#include <functional>
#include <string>

namespace d012::mod_scout {

// True in the hidden start itself.
[[nodiscard]] bool running();

// In the hidden start: ends it once the mod has shown its code. Once.
void install();

enum class Outcome { Done, Failed, Cancelled };

// Starts this program on `disc` (a prepared mod) with no window and no sound,
// on data of its own in `folder`, and waits for it: a few seconds. What the
// mod changed is then in `folder`/code (learned.txt and the images of its own
// code). `eboot` and `iso` are the release's. `why` says what went wrong.
[[nodiscard]] Outcome run(const std::filesystem::path &disc, const std::filesystem::path &eboot,
                          const std::filesystem::path &iso, const std::filesystem::path &folder,
                          const std::function<bool()> &stop, std::string &why);

} // namespace d012::mod_scout
