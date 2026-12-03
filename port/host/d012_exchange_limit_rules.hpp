#pragma once

// When a Group Battle's fighter exchange has waited too long
// (d012_exchange_limit.cpp). No game memory, so tested alone (d012_tests).
// MIT licence; see port/README.md.

#include <algorithm>
#include <array>
#include <cstdint>

namespace d012::exchange_limit::rules {

// The limit the same menu gives a barrier of its own (menu 0x08AB4948: 50 s).
// A guest has no step of its own while the host serves the room's other
// members, so it gives the host twice as long.
inline constexpr std::uint32_t kHostLimitMs = 50'000u;
inline constexpr std::uint32_t kGuestFactor = 2u;
// The most one tick counts: a game that was held (a menu, a sleeping phone)
// goes on with the time it had.
inline constexpr std::uint32_t kMostPerTickMs = 250u;

enum class Event { None, Started, Expired };

// One exchange, ticked while the session is in it.
class Watch {
public:
    // The exchange's own steps: for the host the step, the member and the
    // slot; for a guest the step and the request.
    using Steps = std::array<std::uint32_t, 5>;

    // `limit_ms` is the host's; 0 is no limit. Expired is told once.
    Event tick(std::uint64_t now_ms, const Steps &steps, bool host, std::uint32_t limit_ms) {
        if (!active_) {
            active_ = true;
            steps_ = steps;
            last_ms_ = now_ms;
            total_ms_ = still_ms_ = 0u;
            return Event::Started;
        }
        const std::uint64_t passed = std::min<std::uint64_t>(now_ms - std::min(last_ms_, now_ms), kMostPerTickMs);
        last_ms_ = now_ms;
        total_ms_ += passed;
        still_ms_ += passed;
        if (steps != steps_) {
            steps_ = steps;
            still_ms_ = 0u;
        }
        const std::uint64_t limit = std::uint64_t{limit_ms} * (host ? 1u : kGuestFactor);
        if (limit == 0u || still_ms_ < limit) return Event::None;
        active_ = false;
        return Event::Expired;
    }

    // The session is out of the exchange. True if it was in it until now.
    bool leave() {
        const bool was = active_;
        active_ = false;
        return was;
    }

    [[nodiscard]] bool active() const { return active_; }
    [[nodiscard]] std::uint64_t total_ms() const { return total_ms_; }
    [[nodiscard]] std::uint64_t still_ms() const { return still_ms_; }

private:
    bool active_ = false;
    Steps steps_{};
    std::uint64_t last_ms_ = 0u;
    std::uint64_t total_ms_ = 0u;
    std::uint64_t still_ms_ = 0u;
};

} // namespace d012::exchange_limit::rules
