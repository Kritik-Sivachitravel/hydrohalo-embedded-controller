#pragma once
// ─── IHardware ───────────────────────────────────────────────────────────────
// Every physical actuator the system controls. The state machine talks to
// this interface, never to GPIO directly. Two implementations:
//
//   ArduinoHardware -- writes real pins through digitalWrite()
//   MockHardware    -- records calls in a vector for test assertions
//
// SAFETY NOTE: all_off() is the panic button. It MUST cut power to every
// actuator regardless of state. The Error transition calls it. The destructor
// of the real implementation should call it. Treat it as the one operation
// that can never fail or be skipped.

namespace hh {

class IHardware {
public:
    virtual ~IHardware() = default;

    // Water-handling actuators
    virtual void pump_on()     = 0;
    virtual void pump_off()    = 0;
    virtual void valve_open()  = 0;
    virtual void valve_close() = 0;

    // Drying
    virtual void fan_on()      = 0;
    virtual void fan_off()     = 0;

    // UV-C: high-risk, used only after SafetyController approves
    virtual void uv_on()       = 0;
    virtual void uv_off()      = 0;

    // Operator feedback
    virtual void status_led(bool on)  = 0;
    virtual void buzzer(bool on)      = 0;

    // Cut power to everything. Idempotent. Called on Error and on shutdown.
    virtual void all_off()     = 0;
};

}  // namespace hh
