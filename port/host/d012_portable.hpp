#pragma once

// The portable layout (d012_portable.cpp).
// MIT licence; see port/README.md.

#include <filesystem>

namespace d012::portable {

// The folder that holds data/, game-code/ and, in a packaged copy, game/: the
// program's own. A Mac app is signed and may not be written into, so for one
// it is ~/Library/Application Support/Dissidia012-PC, or RecompLauncher's
// data folder when that starts it. Safe to ask before main() runs.
[[nodiscard]] std::filesystem::path folder();

// The file what the program prints goes to, when the layout chose one
// (<data>/logs/D012Native.log, or D012_LOG_FILE); empty when the output goes
// where it was going.
[[nodiscard]] std::filesystem::path log_file();

} // namespace d012::portable
