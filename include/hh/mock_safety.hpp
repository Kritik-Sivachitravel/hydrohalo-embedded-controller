#pragma once
// ─── MockSafety ──────────────────────────────────────────────────────────────
// Test double for ISafety. Each input is independently settable so tests can
// simulate "lid open mid-cycle", "e-stop pressed during UV", etc.

#include "hh/isafety.hpp"

namespace hh {

class MockSafety : public ISafety {
public:
    bool lid_closed_       = true;
    bool emergency_stop_   = false;
    bool water_level_safe_ = true;
    bool uv_interlock_ok_  = true;

    bool lid_closed() const override        { return lid_closed_; }
    bool emergency_stop() const override    { return emergency_stop_; }
    bool water_level_safe() const override  { return water_level_safe_; }

    bool safe_for_rinse() const override {
        return lid_closed_ && !emergency_stop_ && water_level_safe_;
    }
    bool safe_for_dry() const override {
        return lid_closed_ && !emergency_stop_;
    }
    bool safe_for_uv() const override {
        return lid_closed_ && !emergency_stop_ && uv_interlock_ok_;
    }

    SafetyFault current_fault() const override {
        // Check in order of severity.
        if (emergency_stop_)    return SafetyFault::EmergencyStop;
        if (!lid_closed_)       return SafetyFault::LidOpen;
        if (!water_level_safe_) return SafetyFault::WaterLevelLow;
        if (!uv_interlock_ok_)  return SafetyFault::UvInterlockFailed;
        return SafetyFault::None;
    }
};

}  // namespace hh
