#pragma once
// ─── CommandInterface ────────────────────────────────────────────────────────
// Parses serial command strings and dispatches to the state machine. Kept
// independent of Stream/Serial so it can be unit-tested on the host.
//
// Supported commands:
//   start                 - begin a sanitation cycle
//   stop                  - abort current cycle
//   status                - print current state and counters
//   reset                 - clear Error / Complete, return to Idle
//   maintenance           - enter Maintenance mode (only from Idle)
//   exit_maintenance      - leave Maintenance mode
//   alloff                - panic-stop all actuators
//   test pump|valve|fan|uv  (Maintenance mode only)
//   help                  - list commands
//
// Each command returns a CommandResult with a human-readable message that
// the embedded layer can print to Serial.

#include "hh/cycle_state_machine.hpp"

#include <string>

namespace hh {

struct CommandResult {
    bool        ok;
    std::string message;
};

class CommandInterface {
public:
    CommandInterface(CycleStateMachine& sm, IHardware& hw)
        : sm_(sm), hw_(hw) {}

    CommandResult handle(const std::string& line);

private:
    CycleStateMachine& sm_;
    IHardware&         hw_;

    CommandResult handle_test(const std::string& target);
    CommandResult build_status() const;
    CommandResult help_text() const;
};

}  // namespace hh
