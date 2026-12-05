#ifdef NDEBUG
#undef NDEBUG
#endif
#include "control/relay_state.hpp"
#include <cassert>
#include <cstdio>
using namespace gse::control;
int main() {
    RelayState s(100);
    bool pin = false;
    unsigned on_count = 0;
    auto set = [&](bool on) { pin = on; if (on) ++on_count; return 0; };
    assert(s.output == RelayOutput::Off);
    assert(s.request(100, 500, 1000, set) == RelayResult::Accepted);
    assert(pin && s.remaining(1100) == 400);
    assert(s.request(100, 500, 1200, set) == RelayResult::Accepted);
    assert(on_count == 1 && s.deadline == 1500); // duplicate cannot extend
    assert(s.request(101, 200, 1200, set) == RelayResult::Busy);
    assert(s.deadline == 1500);
    s.expire(1499, set); assert(pin);
    s.expire(1500, set); assert(!pin && s.output == RelayOutput::Off);
    assert(s.request(100, 500, 1600, set) == RelayResult::Accepted);
    assert(!pin && on_count == 1); // replay after expiry cannot restart
    assert(s.request(102, 60001, 1700, set) == RelayResult::Denied);
    assert(s.request(103, 60000, 2000, set) == RelayResult::Accepted);
    assert(s.remaining(2000) == 60000);
    assert(s.request(0, 0, 2200, set) == RelayResult::Accepted); // stale-token OFF works
    assert(!pin && s.deadline == 0);
    assert(s.request(104, 200, 2300, set) == RelayResult::Denied); // queued before OFF
    assert(s.request(103, 60000, 2400, set) == RelayResult::Accepted && !pin);
    assert(s.request(105, 1, 3000, set) == RelayResult::Accepted);
    s.expire(3000, set); assert(pin);
    s.expire(3001, set); assert(!pin);
    // Shutdown failure is reported as unknown, not OFF; explicit OFF can recover.
    s.request(106, 10, 4000, set);
    s.expire(4010, [](bool) { return -1; });
    assert(s.output == RelayOutput::Fault && s.result == RelayResult::Failed);
    assert(s.request(107, 10, 4020, set) == RelayResult::Failed);
    assert(s.request(9, 0, 4030, set) == RelayResult::Accepted && !pin);
    auto fail_on = [&](bool on) { pin = on; return on ? -1 : 0; };
    assert(s.request(s.next_token, 10, 4100, fail_on) == RelayResult::Failed);
    assert(!pin && s.output == RelayOutput::Fault);
    RelayState wrap(UINT32_MAX);
    assert(wrap.request(UINT32_MAX, 10, 0, set) == RelayResult::Accepted);
    assert(wrap.next_token == 0);
    wrap.expire(10, set);
    assert(wrap.request(0, 1, 20, set) == RelayResult::Accepted);
    std::puts("Relay expiry, duplicate, busy, stale token, OFF, range and GPIO failure checks passed");
}
