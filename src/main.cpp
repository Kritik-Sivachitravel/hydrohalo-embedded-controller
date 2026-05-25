// ─── HydroHalo Embedded Controller - Firmware Entry Point ───────────────────
// Composition root. Wires up real hardware, the state machine, and the
// serial command interface. Runs the main loop forever.
//
// This file is the only place that knows about Arduino.h, Serial, and the
// real pin numbers. Everything else is platform-independent C++.

#ifdef ARDUINO

#include <Arduino.h>
#include <string>

#include "hh/arduino_hardware.hpp"
#include "hh/arduino_safety.hpp"
#include "hh/command_interface.hpp"
#include "hh/config.hpp"
#include "hh/cycle_state_machine.hpp"
#include "hh/iclock.hpp"
#include "hh/ilogger.hpp"

namespace hh {

// ─── Arduino-flavored implementations of the timing/logging interfaces ──────

class ArduinoClock : public IClock {
public:
    uint32_t now_ms() const override { return millis(); }
};

class SerialLogger : public ILogger {
public:
    void log(const char* event) override {
        Serial.print("[");
        Serial.print(millis());
        Serial.print(" ms] ");
        Serial.println(event);
    }
};

}  // namespace hh

// ─── Globals (composition root) ─────────────────────────────────────────────
hh::ArduinoHardware    g_hw;
hh::ArduinoSafety      g_safety;
hh::ArduinoClock       g_clock;
hh::SerialLogger       g_log;
hh::CycleStateMachine* g_sm = nullptr;  // constructed in setup() after Serial is up
hh::CommandInterface*  g_cli = nullptr;

static std::string g_line_buffer;

void setup() {
    Serial.begin(hh::config::SERIAL_BAUD);
    delay(100);  // settle USB CDC on ESP32

    Serial.println();
    Serial.println("==========================================");
    Serial.print("HydroHalo Embedded Controller v");
    Serial.println(hh::config::FIRMWARE_VERSION);
    Serial.println("==========================================");
    Serial.println();

    if (g_safety.benchtop_mock) {
        Serial.println("WARNING: Safety controller is in BENCHTOP MOCK mode.");
        Serial.println("         All safety inputs are reported as SAFE.");
        Serial.println("         Disable benchtop_mock before running real cycles.");
        Serial.println();
    }

    g_hw.begin();
    g_safety.begin();

    static hh::CycleStateMachine sm(g_hw, g_safety, g_clock, g_log);
    static hh::CommandInterface  cli(sm, g_hw);
    g_sm = &sm;
    g_cli = &cli;

    Serial.println("Type 'help' for the command list.");
}

void loop() {
    // 1) Drive the state machine.
    g_sm->update();

    // 2) Read any pending serial input, line-buffered.
    while (Serial.available() > 0) {
        char c = static_cast<char>(Serial.read());
        if (c == '\r') continue;
        if (c == '\n') {
            if (!g_line_buffer.empty()) {
                auto result = g_cli->handle(g_line_buffer);
                Serial.println(result.message.c_str());
                g_line_buffer.clear();
            }
        } else {
            g_line_buffer.push_back(c);
            if (g_line_buffer.size() > 128) g_line_buffer.clear();  // overflow guard
        }
    }
}

#else
// Native test build: main is provided by test_state_machine.cpp.
#endif  // ARDUINO
