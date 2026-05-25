#pragma once
// ─── IClock ──────────────────────────────────────────────────────────────────
// Abstract time source. Production uses millis() on the microcontroller; tests
// inject a FakeClock and advance time manually. This is THE design decision
// that makes the state machine testable: without it, every state-transition
// test would require sleeping for real seconds.

#include <cstdint>

namespace hh {

class IClock {
public:
    virtual ~IClock() = default;

    // Milliseconds since boot. Must be monotonic. Wraparound at ~49 days
    // (uint32_t overflow) is acceptable for this prototype; cycles are
    // measured in seconds, so wraparound during a cycle is impossible.
    virtual uint32_t now_ms() const = 0;
};

}  // namespace hh
