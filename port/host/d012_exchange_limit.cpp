// A time limit on Group Battle's fighter exchange (d012_exchange_limit.hpp).
// MIT licence; see port/README.md.
//
// As a Group Battle match starts, the copies exchange their fighters' data
// (main 0x089080C0, the session's state 8), and the menu starts that with no
// time limit (menu 0x08AB7BDC). It starts once the host's go has come, so it
// never waits for a person, but a message lost on the way leaves every copy
// on a white screen for good (docs/port/communication-mode.md, section 22).
//
// Each tick of it the game asks whether the other players are still there
// (0x08907C0C, sceNetAdhocctlGetPeerInfo), and leaves the session if one is
// not. Once the exchange has stood at one step for the limit, that question
// is answered as for a player who has left, so the game ends it the way it
// ends any lost session, with its own notice. Its own code and data are not
// touched; when the exchange goes on as it should the answers are the
// framework's.
//
// The game has a limit of its own for this exchange, but nothing in the game
// uses it, and it would leave the session open (the listener's code 2, menu
// 0x08AB7030), so it is not used here either.
#include "d012_exchange_limit.hpp"

#include "d012_exchange_limit_rules.hpp"

#include "hle/hle_common.hpp"
#include "portablekit/hle_extension.hpp"
#include "psprecomp/runtime.hpp"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace d012::exchange_limit {
namespace {

constexpr std::uint32_t kGetPeerInfo = 0x8DB83FDCu;
constexpr std::uint32_t kPeerCheck = 0x08907C74u;     // where 0x08907C0C's call returns to
constexpr std::uint32_t kSession = 0x089D8364u;       // the session object, or 0
constexpr std::uint32_t kRole = 5700u;                // 0: the host
constexpr std::uint32_t kState = 5720u;
constexpr std::uint32_t kExchange = 5744u;            // the host's step, member and slot, then a guest's step and request
constexpr std::uint32_t kInExchange = 8u;
// What the framework answers for a player who is not in the group; the game
// only tests for failure.
constexpr std::uint32_t kPlayerLeft = 0x80410B04u;

rules::Watch g_watch;

std::uint32_t limit_ms() {
    static const std::uint32_t limit = [] {
        const char *text = std::getenv("D012_EXCHANGE_LIMIT_S");
        return text != nullptr && *text != '\0' ? static_cast<std::uint32_t>(std::strtoul(text, nullptr, 10)) * 1000u
                                                : rules::kHostLimitMs;
    }();
    return limit;
}

std::uint64_t now_ms() {
    using namespace std::chrono;
    return static_cast<std::uint64_t>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

double seconds(std::uint64_t ms) { return static_cast<double>(ms) / 1000.0; }

// The game's own question, as it is about to be answered `answer`.
std::uint32_t answered(psprecomp::GuestMemory &memory, std::uint32_t answer) {
    const std::uint32_t session = memory.load32(kSession);
    if (session == 0u) return answer;
    if (memory.load32(session + kState) != kInExchange) {
        if (g_watch.leave()) {
            std::printf("[group-battle] the fighters' data is exchanged, in %.1f s\n", seconds(g_watch.total_ms()));
            std::fflush(stdout);
        }
        return answer;
    }
    if (static_cast<std::int32_t>(answer) < 0) {
        if (g_watch.leave()) {
            std::printf("[group-battle] a player was lost %.1f s into the exchange of the fighters' data\n",
                        seconds(g_watch.total_ms()));
            std::fflush(stdout);
        }
        return answer;
    }
    rules::Watch::Steps steps{};
    for (std::uint32_t i = 0; i < steps.size(); ++i) steps[i] = memory.load32(session + kExchange + 4u * i);
    const bool host = memory.load32(session + kRole) == 0u;
    switch (g_watch.tick(now_ms(), steps, host, limit_ms())) {
    case rules::Event::None: return answer;
    case rules::Event::Started:
        std::printf("[group-battle] exchanging the fighters' data, as %s\n", host ? "the host" : "a guest");
        std::fflush(stdout);
        return answer;
    case rules::Event::Expired: break;
    }
    if (host) {
        std::printf("[group-battle] the fighters' data stood still for %.1f s (the host's step %u, member %u, slot %u): "
                    "leaving the session\n", seconds(g_watch.still_ms()), steps[0], steps[1], steps[2]);
    } else {
        std::printf("[group-battle] the fighters' data stood still for %.1f s (a guest's step %u, request %u): "
                    "leaving the session\n", seconds(g_watch.still_ms()), steps[3], steps[4]);
    }
    std::fflush(stdout);
    return kPlayerLeft;
}

} // namespace

void install(portablekit::HleRegistrar &hle) {
    const portablekit::HleFunction info = hle.bound_function("sceNetAdhocctl", kGetPeerInfo);
    if (!info) return;
    hle.bind("sceNetAdhocctl", kGetPeerInfo, [info](psprecomp::Runtime &rt, psprecomp::AllegrexContext &ctx) {
        const std::uint32_t caller = ctx.gpr[31];
        info(rt, ctx);
        if (caller == kPeerCheck) ctx.gpr[2] = answered(rt.memory(), ctx.gpr[2]);
    });
}

} // namespace d012::exchange_limit
