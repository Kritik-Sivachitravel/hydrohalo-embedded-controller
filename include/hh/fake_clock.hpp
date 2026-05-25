#pragma once
// ─── FakeClock ───────────────────────────────────────────────────────────────
// Test double for IClock. Time only advances when the test calls advance().
// This is what lets a test verify "after RINSE_DURATION_MS the system
// transitions to Draining" in microseconds instead of seconds.

#include "hh/iclock.hpp"

namespace hh {

class FakeClock : public IClock {
public:
    uint32_t now_ms() const override { return now_; }

    void advance(uint32_t ms) { now_ += ms; }
    void set_to(uint32_t ms)  { now_ = ms; }
    void reset()              { now_ = 0; }

private:
    uint32_t now_ = 0;
};

}  // namespace hh
