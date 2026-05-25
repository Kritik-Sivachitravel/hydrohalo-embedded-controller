#pragma once
// ─── CycleStateMachine ───────────────────────────────────────────────────────
// The brain. Sequences a sanitation cycle through:
//
//   Boot -> Idle -> Rinsing -> Draining -> Drying -> Sanitizing -> Complete -> Idle
//
// Any phase can fall to Error if safety fails or abort_cycle() is called.
// Error is sticky until reset() is called.
//
// Key invariants (the tests verify these):
//   I1: Error always calls IHardware::all_off() before settling.
//   I2: Sanitizing is only entered if ISafety::safe_for_uv() is true.
//   I3: The state machine never blocks; update() returns immediately.
//   I4: All timing comes from IClock; the state machine never calls millis().
//   I5: Calling begin_cycle() while not in Idle is a no-op (rejected).
//
// The state machine OWNS NOTHING. It holds non-owning pointers to its
// dependencies. The composition root (main.cpp or the test) owns them.

#include "hh/ihardware.hpp"
#include "hh/isafety.hpp"
#include "hh/iclock.hpp"
#include "hh/ilogger.hpp"

#include <cstdint>

namespace hh {

enum class CycleState {
    Boot,
    Idle,
    Rinsing,
    Draining,
    Drying,
    Sanitizing,
    Complete,
    Error,
    Maintenance,
};

const char* state_name(CycleState s);

class CycleStateMachine {
public:
    CycleStateMachine(IHardware& hw, ISafety& safety, IClock& clock, ILogger& log);

    // Drive the state machine. Call as often as possible in the main loop.
    // Returns true if a state transition occurred during this call.
    bool update();

    // Request a new cycle. Only succeeds from Idle. Returns true on success.
    bool begin_cycle();

    // Stop everything safely. Transitions to Error.
    void abort_cycle(SafetyFault reason = SafetyFault::UnknownFault);

    // Clear Error / Complete and return to Idle.
    void reset();

    void enter_maintenance();
    void exit_maintenance();

    CycleState state() const { return state_; }
    bool cycle_running() const;
    SafetyFault last_fault() const { return last_fault_; }
    uint32_t cycles_completed() const { return cycles_completed_; }
    uint32_t cycles_failed() const { return cycles_failed_; }

private:
    void transition_to(CycleState next);
    bool elapsed(uint32_t duration_ms) const;
    bool check_safety_or_abort();

    IHardware& hw_;
    ISafety&   safety_;
    IClock&    clock_;
    ILogger&   log_;

    CycleState  state_           = CycleState::Boot;
    uint32_t    state_entered_ms_ = 0;
    SafetyFault last_fault_      = SafetyFault::None;

    uint32_t    cycles_completed_ = 0;
    uint32_t    cycles_failed_    = 0;
};

}  // namespace hh
