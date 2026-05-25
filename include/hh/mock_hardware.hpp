#pragma once
// ─── MockHardware ────────────────────────────────────────────────────────────
// Test double for IHardware. Records every method call into a string vector
// so tests can assert on the sequence and timing of actuator commands.
// Also implements the production behavior of "all_off cuts everything"
// honestly: it tracks each actuator's state and resets them in all_off().

#include "hh/ihardware.hpp"

#include <string>
#include <vector>

namespace hh {

class MockHardware : public IHardware {
public:
    void pump_on()     override { pump_ = true;  log("pump_on"); }
    void pump_off()    override { pump_ = false; log("pump_off"); }
    void valve_open()  override { valve_ = true; log("valve_open"); }
    void valve_close() override { valve_ = false;log("valve_close"); }
    void fan_on()      override { fan_ = true;   log("fan_on"); }
    void fan_off()     override { fan_ = false;  log("fan_off"); }
    void uv_on()       override { uv_ = true;    log("uv_on"); }
    void uv_off()      override { uv_ = false;   log("uv_off"); }
    void status_led(bool on) override { led_ = on;    log(on ? "led_on" : "led_off"); }
    void buzzer(bool on)     override { buzzer_ = on; log(on ? "buzzer_on" : "buzzer_off"); }

    void all_off() override {
        pump_ = false;
        valve_ = false;
        fan_ = false;
        uv_ = false;
        led_ = false;
        buzzer_ = false;
        log("all_off");
    }

    // Test-only inspection.
    bool pump()    const { return pump_; }
    bool valve()   const { return valve_; }
    bool fan()     const { return fan_; }
    bool uv()      const { return uv_; }
    bool led()     const { return led_; }
    bool buzzer_state() const { return buzzer_; }

    const std::vector<std::string>& calls() const { return calls_; }
    void clear_calls() { calls_.clear(); }

    // Returns true if `name` was ever called.
    bool was_called(const std::string& name) const {
        for (const auto& c : calls_) if (c == name) return true;
        return false;
    }

private:
    void log(const char* name) { calls_.emplace_back(name); }

    bool pump_ = false, valve_ = false, fan_ = false, uv_ = false;
    bool led_ = false, buzzer_ = false;
    std::vector<std::string> calls_;
};

}  // namespace hh
