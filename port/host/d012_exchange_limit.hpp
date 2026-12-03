#pragma once

// A time limit on Group Battle's fighter exchange (docs/port/communication-mode.md,
// section 22). MIT licence; see port/README.md.

namespace portablekit {
class HleRegistrar;
}

namespace d012::exchange_limit {

// After the framework's own bindings. D012_EXCHANGE_LIMIT_S=N makes the
// host's limit N seconds (a guest's is twice that); 0 is no limit, as on the
// PSP.
void install(portablekit::HleRegistrar &hle);

} // namespace d012::exchange_limit
