#pragma once
// ─── Config ──────────────────────────────────────────────────────────────────
// Central place for tunable values. Two principles:
//   1) NO magic numbers anywhere else in the code -- if it's tunable, it
//      lives here.
//   2) Pin mappings are NOT in this file; they live in the
//      hardware-specific implementation (arduino_hardware.hpp) so that the
//      portable core can be compiled on the host where pin numbers are
//      meaningless.

#include <cstdint>

namespace hh::config {

// ─── Hardware presence flags ─────────────────────────────────────────────────
// What's physically wired on the current prototype. Set to false to skip
// the corresponding phase in the cycle. This keeps the state machine
// honest: it cannot pretend to control hardware that isn't there.
//
// Current HydroHalo prototype (Arduino Uno build):
//   - NO pump            -> rinse phase skipped
//   - NO solenoid valve  -> drain phase skipped
//   - fan / blower       -> drying phase enabled
//   - UV-C lamp/LED      -> sanitizing phase enabled
//   - status LED + buzzer for feedback
//   - lid switch + e-stop wired (active-low to GND, INPUT_PULLUP)
//
// When more hardware is added, flip these to true.
inline constexpr bool HAS_PUMP            = false;
inline constexpr bool HAS_VALVE           = false;
inline constexpr bool HAS_FAN             = true;
inline constexpr bool HAS_UV              = true;
inline constexpr bool HAS_STATUS_LED      = true;
inline constexpr bool HAS_BUZZER          = true;
inline constexpr bool HAS_LID_SWITCH      = true;
inline constexpr bool HAS_E_STOP          = true;
inline constexpr bool HAS_WATER_LEVEL     = false;

// ─── Cycle timing ────────────────────────────────────────────────────────────
// Short defaults for safe bring-up. Tune for the real prototype once
// behavior is characterized on the bench. These are not calibrated against
// any antimicrobial standard -- they are placeholder durations.
inline constexpr uint32_t RINSE_DURATION_MS    = 5000;   // skipped if !HAS_PUMP
inline constexpr uint32_t DRAIN_DURATION_MS    = 3000;   // skipped if !HAS_VALVE
inline constexpr uint32_t DRY_DURATION_MS      = 5000;
inline constexpr uint32_t UV_DURATION_MS       = 6000;
inline constexpr uint32_t COMPLETE_HOLD_MS     = 1500;

// ─── Safety ──────────────────────────────────────────────────────────────────
inline constexpr uint32_t SAFETY_POLL_MS       = 50;

// ─── Logging ─────────────────────────────────────────────────────────────────
inline constexpr uint32_t SERIAL_BAUD          = 115200;

// ─── Version ─────────────────────────────────────────────────────────────────
inline constexpr const char* FIRMWARE_VERSION  = "0.1.0";

}  // namespace hh::config
