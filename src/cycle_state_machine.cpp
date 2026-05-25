#include "hh/cycle_state_machine.hpp"
#include "hh/config.hpp"

namespace hh {

// ─── State-name helpers ──────────────────────────────────────────────────────
const char* state_name(CycleState s) {
    switch (s) {
        case CycleState::Boot:        return "BOOT";
        case CycleState::Idle:        return "IDLE";
        case CycleState::Rinsing:     return "RINSING";
        case CycleState::Draining:    return "DRAINING";
        case CycleState::Drying:      return "DRYING";
        case CycleState::Sanitizing:  return "SANITIZING";
        case CycleState::Complete:    return "COMPLETE";
        case CycleState::Error:       return "ERROR";
        case CycleState::Maintenance: return "MAINTENANCE";
    }
    return "UNKNOWN";
}

const char* safety_fault_name(SafetyFault f) {
    switch (f) {
        case SafetyFault::None:              return "NONE";
        case SafetyFault::EmergencyStop:     return "EMERGENCY_STOP";
        case SafetyFault::LidOpen:           return "LID_OPEN";
        case SafetyFault::WaterLevelLow:     return "WATER_LEVEL_LOW";
        case SafetyFault::WaterLevelHigh:    return "WATER_LEVEL_HIGH";
        case SafetyFault::UvInterlockFailed: return "UV_INTERLOCK_FAILED";
        case SafetyFault::UnknownFault:      return "UNKNOWN_FAULT";
    }
    return "INVALID";
}

// ─── Construction ────────────────────────────────────────────────────────────
CycleStateMachine::CycleStateMachine(IHardware& hw, ISafety& safety,
                                     IClock& clock, ILogger& log)
    : hw_(hw), safety_(safety), clock_(clock), log_(log) {
    state_entered_ms_ = clock_.now_ms();
    log_.log("SYSTEM_BOOT");
    transition_to(CycleState::Idle);
}

// ─── Public API ──────────────────────────────────────────────────────────────
bool CycleStateMachine::begin_cycle() {
    if (state_ != CycleState::Idle) {
        log_.log("CYCLE_START_REJECTED_NOT_IDLE");
        return false;
    }
    // Pre-flight safety check. If the lid is open or e-stop is pressed,
    // the cycle never starts -- this is cheaper than starting then aborting.
    if (auto f = safety_.current_fault(); f != SafetyFault::None) {
        last_fault_ = f;
        log_.log("CYCLE_START_REJECTED_SAFETY");
        return false;
    }
    log_.log("CYCLE_STARTED");
    // Skip Rinsing/Draining if those actuators aren't physically present.
    // The state machine still EXISTS in all phases (so logic, tests, and
    // future hardware additions stay consistent); it just transitions
    // through them in zero time when the matching hardware is absent.
    if      (config::HAS_PUMP)  transition_to(CycleState::Rinsing);
    else if (config::HAS_VALVE) transition_to(CycleState::Draining);
    else if (config::HAS_FAN)   transition_to(CycleState::Drying);
    else if (config::HAS_UV)    {
        if (!safety_.safe_for_uv()) {
            abort_cycle(SafetyFault::UvInterlockFailed);
            return true;  // begin_cycle "succeeded" in the sense that it ran
        }
        hw_.uv_on();
        transition_to(CycleState::Sanitizing);
    } else {
        // No actuators configured -- straight to Complete. Useful for
        // testing the state machine in pure mock mode.
        transition_to(CycleState::Complete);
    }
    return true;
}

void CycleStateMachine::abort_cycle(SafetyFault reason) {
    // I1: panic-stop hardware FIRST. Don't wait for the state transition,
    // don't wait for logging -- physical safety wins over bookkeeping.
    hw_.all_off();
    last_fault_ = reason;
    log_.log("CYCLE_ABORTED");
    transition_to(CycleState::Error);
}

void CycleStateMachine::reset() {
    if (state_ != CycleState::Error && state_ != CycleState::Complete) {
        log_.log("RESET_REJECTED_NOT_TERMINAL");
        return;
    }
    last_fault_ = SafetyFault::None;
    log_.log("RESET");
    transition_to(CycleState::Idle);
}

void CycleStateMachine::enter_maintenance() {
    if (state_ != CycleState::Idle) {
        log_.log("MAINTENANCE_REJECTED_NOT_IDLE");
        return;
    }
    hw_.all_off();   // belt-and-braces; nothing should be running in Idle
    transition_to(CycleState::Maintenance);
}

void CycleStateMachine::exit_maintenance() {
    if (state_ != CycleState::Maintenance) return;
    hw_.all_off();
    transition_to(CycleState::Idle);
}

bool CycleStateMachine::cycle_running() const {
    switch (state_) {
        case CycleState::Rinsing:
        case CycleState::Draining:
        case CycleState::Drying:
        case CycleState::Sanitizing:
            return true;
        default:
            return false;
    }
}

// ─── Tick ────────────────────────────────────────────────────────────────────
bool CycleStateMachine::update() {
    // Phase-independent safety check during any active cycle.
    if (cycle_running() && !check_safety_or_abort()) {
        return true;  // transitioned to Error
    }

    switch (state_) {
        case CycleState::Boot:
        case CycleState::Idle:
        case CycleState::Error:
        case CycleState::Maintenance:
            return false;  // wait for external command

        case CycleState::Rinsing:
            if (elapsed(config::RINSE_DURATION_MS)) {
                hw_.pump_off();
                if (config::HAS_VALVE) {
                    hw_.valve_open();  // open drain valve
                    transition_to(CycleState::Draining);
                } else if (config::HAS_FAN) {
                    hw_.fan_on();
                    transition_to(CycleState::Drying);
                } else {
                    transition_to(CycleState::Complete);
                }
                return true;
            }
            return false;

        case CycleState::Draining:
            if (elapsed(config::DRAIN_DURATION_MS)) {
                hw_.valve_close();
                if (config::HAS_FAN) {
                    hw_.fan_on();
                    transition_to(CycleState::Drying);
                } else if (config::HAS_UV) {
                    if (!safety_.safe_for_uv()) {
                        abort_cycle(SafetyFault::UvInterlockFailed);
                        return true;
                    }
                    hw_.uv_on();
                    transition_to(CycleState::Sanitizing);
                } else {
                    transition_to(CycleState::Complete);
                }
                return true;
            }
            return false;

        case CycleState::Drying:
            if (elapsed(config::DRY_DURATION_MS)) {
                hw_.fan_off();
                if (config::HAS_UV) {
                    // I2: explicit safety check before UV.
                    if (!safety_.safe_for_uv()) {
                        abort_cycle(SafetyFault::UvInterlockFailed);
                        return true;
                    }
                    hw_.uv_on();
                    transition_to(CycleState::Sanitizing);
                } else {
                    transition_to(CycleState::Complete);
                }
                return true;
            }
            return false;

        case CycleState::Sanitizing:
            if (elapsed(config::UV_DURATION_MS)) {
                hw_.uv_off();
                transition_to(CycleState::Complete);
                return true;
            }
            return false;

        case CycleState::Complete:
            if (elapsed(config::COMPLETE_HOLD_MS)) {
                transition_to(CycleState::Idle);
                return true;
            }
            return false;
    }
    return false;
}

// ─── Internal helpers ────────────────────────────────────────────────────────
void CycleStateMachine::transition_to(CycleState next) {
    state_ = next;
    state_entered_ms_ = clock_.now_ms();

    // Start each phase's actuators on entry. Stopping happens on exit
    // (handled in update() to keep the timing logic in one place).
    switch (state_) {
        case CycleState::Idle:
            hw_.status_led(false);
            hw_.all_off();    // belt-and-braces
            log_.log("STATE_IDLE");
            break;
        case CycleState::Rinsing:
            if (config::HAS_VALVE) hw_.valve_close();
            if (config::HAS_PUMP)  hw_.pump_on();
            if (config::HAS_STATUS_LED) hw_.status_led(true);
            log_.log("STATE_RINSING");
            break;
        case CycleState::Draining:
            log_.log("STATE_DRAINING");
            break;
        case CycleState::Drying:
            // Turn on the fan on entry, not on exit from a previous state --
            // this lets Drying be entered directly from Idle when Rinsing
            // and Draining are skipped (no pump or valve on this prototype).
            if (config::HAS_FAN) hw_.fan_on();
            if (config::HAS_STATUS_LED) hw_.status_led(true);
            log_.log("STATE_DRYING");
            break;
        case CycleState::Sanitizing:
            // Same principle: ensure UV is on when we get here, regardless
            // of how we arrived. Sanitizing-entry already checks safety
            // (begin_cycle guards it, and per-tick checks catch fault paths).
            if (config::HAS_UV) hw_.uv_on();
            log_.log("STATE_SANITIZING");
            break;
        case CycleState::Complete:
            hw_.all_off();
            if (config::HAS_BUZZER) hw_.buzzer(true);   // brief beep
            ++cycles_completed_;
            log_.log("CYCLE_COMPLETE");
            break;
        case CycleState::Error:
            // hw_.all_off() already called by abort_cycle() per I1.
            hw_.status_led(false);
            if (config::HAS_BUZZER) hw_.buzzer(true);
            ++cycles_failed_;
            log_.log("STATE_ERROR");
            break;
        case CycleState::Maintenance:
            log_.log("STATE_MAINTENANCE");
            break;
        case CycleState::Boot:
            log_.log("STATE_BOOT");
            break;
    }
}

bool CycleStateMachine::elapsed(uint32_t duration_ms) const {
    return (clock_.now_ms() - state_entered_ms_) >= duration_ms;
}

bool CycleStateMachine::check_safety_or_abort() {
    if (auto f = safety_.current_fault(); f != SafetyFault::None) {
        abort_cycle(f);
        return false;
    }
    return true;
}

}  // namespace hh
