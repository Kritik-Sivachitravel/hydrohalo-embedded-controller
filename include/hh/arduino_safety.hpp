#pragma once
// ─── ArduinoSafety (Uno target) ──────────────────────────────────────────────
// Production ISafety implementation. Reads the physical inputs that ARE
// wired on the current prototype (lid switch + emergency stop) and stubs
// the rest as SAFE so the cycle can run on the partial sensor set.
//
// When water-level / flow / temp sensors are added, set the matching
// config::HAS_* flag and replace the stub return with a real read.

#ifdef ARDUINO

#include "hh/config.hpp"
#include "hh/isafety.hpp"
#include <Arduino.h>

namespace hh {

namespace safety_pins {
// TODO(kritik): confirm against actual prototype wiring.
constexpr uint8_t PIN_LID_SWITCH = 2;     // INPUT_PULLUP, active-low
constexpr uint8_t PIN_E_STOP     = 3;     // INPUT_PULLUP, active-low, latching
}  // namespace safety_pins

class ArduinoSafety : public ISafety {
public:
    // When true, ALL safety inputs report SAFE regardless of pin state.
    // Use this only on a benchtop where the lid switch isn't connected.
    // Default is FALSE because the lid and e-stop ARE wired.
    bool benchtop_mock = false;

    void begin() {
        if (config::HAS_LID_SWITCH) pinMode(safety_pins::PIN_LID_SWITCH, INPUT_PULLUP);
        if (config::HAS_E_STOP)     pinMode(safety_pins::PIN_E_STOP,     INPUT_PULLUP);
    }

    bool lid_closed() const override {
        if (benchtop_mock || !config::HAS_LID_SWITCH) return true;
        // Active-low: pin reads LOW when switch closes lid contact.
        return digitalRead(safety_pins::PIN_LID_SWITCH) == LOW;
    }
    bool emergency_stop() const override {
        if (benchtop_mock || !config::HAS_E_STOP) return false;
        // Active-low latching button: LOW when pressed.
        return digitalRead(safety_pins::PIN_E_STOP) == LOW;
    }
    bool water_level_safe() const override {
        // No water-level sensor wired yet -- assume safe. When added,
        // flip config::HAS_WATER_LEVEL and replace with a real read.
        return !config::HAS_WATER_LEVEL || true;
    }
    bool safe_for_rinse() const override {
        return lid_closed() && !emergency_stop() && water_level_safe();
    }
    bool safe_for_dry() const override {
        return lid_closed() && !emergency_stop();
    }
    bool safe_for_uv() const override {
        // Strictest gate. The lid being closed is the critical input for UV.
        return lid_closed() && !emergency_stop();
    }
    SafetyFault current_fault() const override {
        if (emergency_stop())    return SafetyFault::EmergencyStop;
        if (!lid_closed())       return SafetyFault::LidOpen;
        return SafetyFault::None;
    }
};

}  // namespace hh

#endif  // ARDUINO
