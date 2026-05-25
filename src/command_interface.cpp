#include "hh/command_interface.hpp"
#include "hh/config.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace hh {

namespace {

std::string trim_lower(std::string s) {
    auto not_space = [](unsigned char c) { return !std::isspace(c); };
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), not_space));
    s.erase(std::find_if(s.rbegin(), s.rend(), not_space).base(), s.end());
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return s;
}

}  // namespace

CommandResult CommandInterface::handle(const std::string& raw) {
    const std::string line = trim_lower(raw);
    if (line.empty()) return {false, "empty command"};

    // Single-word commands.
    if (line == "start") {
        const bool ok = sm_.begin_cycle();
        return {ok, ok ? "Cycle started." : "Cycle not started; check status."};
    }
    if (line == "stop") {
        sm_.abort_cycle(SafetyFault::UnknownFault);
        return {true, "Cycle aborted."};
    }
    if (line == "status")           return build_status();
    if (line == "reset")            { sm_.reset();             return {true, "Reset."}; }
    if (line == "maintenance")      { sm_.enter_maintenance(); return {true, "Maintenance mode entered."}; }
    if (line == "exit_maintenance") { sm_.exit_maintenance();  return {true, "Maintenance mode exited."}; }
    if (line == "alloff")           { hw_.all_off();           return {true, "All actuators off."}; }
    if (line == "help")             return help_text();

    // "test X"
    const std::string prefix = "test ";
    if (line.rfind(prefix, 0) == 0) {
        return handle_test(line.substr(prefix.size()));
    }

    return {false, "Unknown command. Type 'help'."};
}

CommandResult CommandInterface::handle_test(const std::string& target) {
    // Manual actuator tests require Maintenance mode -- safety guard against
    // accidentally toggling actuators during a cycle.
    if (sm_.state() != CycleState::Maintenance) {
        return {false, "test commands require Maintenance mode."};
    }
    if (target == "pump")  { hw_.pump_on();    return {true, "Pump pulsed (manual stop with 'alloff')."}; }
    if (target == "valve") { hw_.valve_open(); return {true, "Valve opened (manual stop with 'alloff')."}; }
    if (target == "fan")   { hw_.fan_on();     return {true, "Fan started (manual stop with 'alloff')."}; }
    if (target == "uv") {
        // Extra guard: even in Maintenance, refuse to fire UV without the
        // safety interlock passing. UV-C is the highest-risk actuator.
        return {false, "UV test disabled in CLI for safety; use a wired safety switch."};
    }
    return {false, "Unknown test target. Try: pump, valve, fan."};
}

CommandResult CommandInterface::build_status() const {
    std::ostringstream os;
    os << "Firmware: " << config::FIRMWARE_VERSION
       << " | State: "  << state_name(sm_.state())
       << " | Cycles OK: " << sm_.cycles_completed()
       << " | Cycles FAIL: " << sm_.cycles_failed()
       << " | LastFault: " << safety_fault_name(sm_.last_fault());
    return {true, os.str()};
}

CommandResult CommandInterface::help_text() const {
    return {true,
        "Commands:\n"
        "  start            -- begin sanitation cycle (must be Idle)\n"
        "  stop             -- abort current cycle\n"
        "  status           -- show current state\n"
        "  reset            -- clear Error/Complete, return to Idle\n"
        "  maintenance      -- enter Maintenance mode (Idle only)\n"
        "  exit_maintenance -- leave Maintenance mode\n"
        "  alloff           -- panic-stop all actuators\n"
        "  test <pump|valve|fan>  -- pulse actuator (Maintenance only)\n"
        "  help             -- this message"};
}

}  // namespace hh
