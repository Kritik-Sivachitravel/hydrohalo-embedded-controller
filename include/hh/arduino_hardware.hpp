#pragma once
// ─── ArduinoHardware (Uno target) ────────────────────────────────────────────
// Production implementation of IHardware for the Arduino Uno build of the
// HydroHalo prototype. Maps logical actuator commands to GPIO pin writes
// via the Arduino framework. Compiled only when targeting a real
// microcontroller.
//
// CURRENT PROTOTYPE HARDWARE (set in config.hpp):
//   HAS_FAN, HAS_UV, HAS_STATUS_LED, HAS_BUZZER  -> true
//   HAS_PUMP, HAS_VALVE                          -> false (not yet wired)
//
// Pin assignments below are placeholders matching a likely Uno wiring.
// CONFIRM AGAINST THE PROTOTYPE before uploading.

#ifdef ARDUINO

#include "hh/config.hpp"
#include "hh/ihardware.hpp"
#include <Arduino.h>

namespace hh {

namespace pins {
// TODO(kritik): confirm against actual wiring. Uno specifics:
//   - Avoid D0, D1 (RX/TX). Avoid D13 if you need the built-in LED for
//     status (D13 is fine for OUTPUT but is wired to a LED on the board).
//   - Use INPUT_PULLUP digital pins for switches.
//   - Analog pins A0-A5 can also be used as digital I/O if needed.
constexpr uint8_t PIN_FAN_RELAY    = 8;     // relay channel (active-low)
constexpr uint8_t PIN_UV_RELAY     = 9;     // relay channel (active-low)
constexpr uint8_t PIN_STATUS_LED   = 13;    // built-in LED is OK
constexpr uint8_t PIN_BUZZER       = 7;     // direct drive, low-current piezo
// Reserved for future hardware -- declare but unused until wired:
constexpr uint8_t PIN_PUMP_RELAY   = 10;    // unused (HAS_PUMP = false)
constexpr uint8_t PIN_VALVE_RELAY  = 11;    // unused (HAS_VALVE = false)
}  // namespace pins

constexpr uint8_t RELAY_ON  = LOW;   // active-low default (typical 5V relay module)
constexpr uint8_t RELAY_OFF = HIGH;

class ArduinoHardware : public IHardware {
public:
    void begin() {
        // Initialize OUTPUT pins to safe (OFF) state BEFORE switching to
        // OUTPUT mode. Otherwise the pin spends a few microseconds reading
        // LOW (= RELAY_ON for active-low boards), which can twitch a relay.
        if (config::HAS_FAN) {
            digitalWrite(pins::PIN_FAN_RELAY, RELAY_OFF);
            pinMode(pins::PIN_FAN_RELAY, OUTPUT);
        }
        if (config::HAS_UV) {
            digitalWrite(pins::PIN_UV_RELAY, RELAY_OFF);
            pinMode(pins::PIN_UV_RELAY, OUTPUT);
        }
        if (config::HAS_STATUS_LED) {
            digitalWrite(pins::PIN_STATUS_LED, LOW);
            pinMode(pins::PIN_STATUS_LED, OUTPUT);
        }
        if (config::HAS_BUZZER) {
            digitalWrite(pins::PIN_BUZZER, LOW);
            pinMode(pins::PIN_BUZZER, OUTPUT);
        }
        all_off();
    }

    // Pump and valve methods are kept as no-ops so the IHardware interface
    // stays satisfied. They become real when HAS_PUMP / HAS_VALVE flip on.
    void pump_on()     override { /* no pump on current prototype */ }
    void pump_off()    override { /* no pump on current prototype */ }
    void valve_open()  override { /* no valve on current prototype */ }
    void valve_close() override { /* no valve on current prototype */ }

    void fan_on() override {
        if (config::HAS_FAN) digitalWrite(pins::PIN_FAN_RELAY, RELAY_ON);
    }
    void fan_off() override {
        if (config::HAS_FAN) digitalWrite(pins::PIN_FAN_RELAY, RELAY_OFF);
    }
    void uv_on() override {
        if (config::HAS_UV) digitalWrite(pins::PIN_UV_RELAY, RELAY_ON);
    }
    void uv_off() override {
        if (config::HAS_UV) digitalWrite(pins::PIN_UV_RELAY, RELAY_OFF);
    }
    void status_led(bool on) override {
        if (config::HAS_STATUS_LED) digitalWrite(pins::PIN_STATUS_LED, on ? HIGH : LOW);
    }
    void buzzer(bool on) override {
        if (config::HAS_BUZZER) digitalWrite(pins::PIN_BUZZER, on ? HIGH : LOW);
    }

    void all_off() override {
        if (config::HAS_FAN)        digitalWrite(pins::PIN_FAN_RELAY,  RELAY_OFF);
        if (config::HAS_UV)         digitalWrite(pins::PIN_UV_RELAY,   RELAY_OFF);
        if (config::HAS_STATUS_LED) digitalWrite(pins::PIN_STATUS_LED, LOW);
        if (config::HAS_BUZZER)     digitalWrite(pins::PIN_BUZZER,     LOW);
    }
};

}  // namespace hh

#endif  // ARDUINO
