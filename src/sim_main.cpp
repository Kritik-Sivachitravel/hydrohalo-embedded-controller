#ifndef ARDUINO

#include <cerrno>
#include <chrono>
#include <fcntl.h>
#include <iomanip>
#include <iostream>
#include <string>
#include <unistd.h>

#include "hh/command_interface.hpp"
#include "hh/config.hpp"
#include "hh/cycle_state_machine.hpp"
#include "hh/iclock.hpp"
#include "hh/ihardware.hpp"
#include "hh/ilogger.hpp"
#include "hh/isafety.hpp"

using namespace hh;
namespace ch = std::chrono;

// ─── Sim implementations of the four firmware interfaces ─────────────────────
// Same interfaces the real Arduino build uses; only the I/O differs.

class SimClock : public IClock {
    ch::steady_clock::time_point start_{ch::steady_clock::now()};
public:
    uint32_t now_ms() const override {
        return static_cast<uint32_t>(
            ch::duration_cast<ch::milliseconds>(ch::steady_clock::now() - start_).count());
    }
};

class SimLogger : public ILogger {
    const IClock& clk_;
public:
    explicit SimLogger(const IClock& c) : clk_(c) {}
    void log(const char* ev) override {
        std::cout << "[" << std::right << std::setfill('0') << std::setw(6) << clk_.now_ms()
                  << std::setfill(' ') << " ms] " << ev << "\n" << std::flush;
    }
};

class SimHardware : public IHardware {
    bool pump_{}, valve_{}, fan_{}, uv_{}, led_{}, buz_{};
    void pin(const char* name, bool on) {
        std::cout << "         [HW] " << std::left << std::setfill(' ') << std::setw(5) << name
                  << std::right << (on ? " ON " : " OFF") << "\n" << std::flush;
    }
public:
    void pump_on()     override { if (!pump_)  { pump_  = true;  pin("PUMP",  true);  } }
    void pump_off()    override { if (pump_)   { pump_  = false; pin("PUMP",  false); } }
    void valve_open()  override { if (!valve_) { valve_ = true;  pin("VALVE", true);  } }
    void valve_close() override { if (valve_)  { valve_ = false; pin("VALVE", false); } }
    void fan_on()      override { if (!fan_)   { fan_   = true;  pin("FAN",   true);  } }
    void fan_off()     override { if (fan_)    { fan_   = false; pin("FAN",   false); } }
    void uv_on()       override { if (!uv_)    { uv_    = true;  pin("UV-C",  true);  } }
    void uv_off()      override { if (uv_)     { uv_    = false; pin("UV-C",  false); } }
    void status_led(bool on) override { led_ = on; }
    void buzzer(bool on) override {
        if (on && !buz_) std::cout << "         [HW] BEEP!\n" << std::flush;
        buz_ = on;
    }
    void all_off() override {
        bool any = pump_ || valve_ || fan_ || uv_ || buz_;
        pump_ = valve_ = fan_ = uv_ = led_ = buz_ = false;
        if (any) std::cout << "         [HW] *** ALL OFF ***\n" << std::flush;
    }
};

class SimSafety : public ISafety {
public:
    bool lid_closed_ = true, emergency_stop_ = false, water_level_safe_ = true;
    bool lid_closed()       const override { return lid_closed_; }
    bool emergency_stop()   const override { return emergency_stop_; }
    bool water_level_safe() const override { return water_level_safe_; }
    bool safe_for_rinse()   const override { return lid_closed_ && !emergency_stop_ && water_level_safe_; }
    bool safe_for_dry()     const override { return lid_closed_ && !emergency_stop_; }
    bool safe_for_uv()      const override { return lid_closed_ && !emergency_stop_; }
    SafetyFault current_fault() const override {
        if (emergency_stop_) return SafetyFault::EmergencyStop;
        if (!lid_closed_)    return SafetyFault::LidOpen;
        if (!water_level_safe_) return SafetyFault::WaterLevelLow;
        return SafetyFault::None;
    }
};

// ─── Loop helpers ─────────────────────────────────────────────────────────────

static void drive_to(CycleStateMachine& sm, const IClock& clk,
                     CycleState target, uint32_t timeout_ms) {
    uint32_t deadline = clk.now_ms() + timeout_ms;
    while (sm.state() != target && clk.now_ms() < deadline) {
        usleep(10'000);
        sm.update();
    }
}

static void drive_ms(CycleStateMachine& sm, const IClock& clk, uint32_t dur_ms) {
    uint32_t deadline = clk.now_ms() + dur_ms;
    while (clk.now_ms() < deadline) {
        usleep(10'000);
        sm.update();
    }
}

static void section(const char* title) {
    std::cout << "\n==========================================\n"
              << "  " << title << "\n"
              << "==========================================\n\n" << std::flush;
}

// ─── Scenarios ────────────────────────────────────────────────────────────────

static void scenario_full_cycle(SimClock& clk) {
    section("SCENARIO 1: Full Sanitisation Cycle");
    SimHardware hw; SimSafety safety; SimLogger log(clk);
    CycleStateMachine sm(hw, safety, clk, log);

    std::cout << "> start\n" << std::flush;
    sm.begin_cycle();
    drive_to(sm, clk, CycleState::Sanitizing, config::DRY_DURATION_MS  + 500);
    drive_to(sm, clk, CycleState::Complete,   config::UV_DURATION_MS   + 500);
    drive_to(sm, clk, CycleState::Idle,       config::COMPLETE_HOLD_MS + 500);

    std::cout << "\n  " << sm.cycles_completed() << " completed, "
              << sm.cycles_failed() << " failed.\n" << std::flush;
}

static void scenario_estop_abort(SimClock& clk) {
    section("SCENARIO 2: Safety Fault - E-Stop During Drying");
    SimHardware hw; SimSafety safety; SimLogger log(clk);
    CycleStateMachine sm(hw, safety, clk, log);

    std::cout << "> start\n" << std::flush;
    sm.begin_cycle();
    drive_ms(sm, clk, 2000);

    std::cout << "\n  [!] Emergency stop pressed.\n\n" << std::flush;
    safety.emergency_stop_ = true;
    drive_ms(sm, clk, 50);

    std::cout << "\n  Fault  : " << safety_fault_name(sm.last_fault()) << "\n"
              << "  Result : " << sm.cycles_completed() << " completed, "
              << sm.cycles_failed() << " failed.\n" << std::flush;
}

static void scenario_preflight_reject(SimClock& clk) {
    section("SCENARIO 3: Pre-Flight Rejection - Lid Open");
    SimHardware hw; SimSafety safety; SimLogger log(clk);
    CycleStateMachine sm(hw, safety, clk, log);

    safety.lid_closed_ = false;
    std::cout << "  [!] Lid is open.\n\n> start\n" << std::flush;
    bool ok = sm.begin_cycle();
    std::cout << "\n  Started : " << (ok ? "YES (unexpected)" : "NO (correctly rejected)") << "\n"
              << "  State   : " << state_name(sm.state()) << "\n" << std::flush;
}

// ─── Interactive session ──────────────────────────────────────────────────────

static void run_interactive(SimClock& clk) {
    section("INTERACTIVE SESSION");
    std::cout << "  Device : start  stop  status  reset  maintenance  alloff  help\n"
              << "  Sim    : lid-open  lid-close  estop  estop-clear  quit\n\n"
              << std::flush;

    SimHardware hw; SimSafety safety; SimLogger log(clk);
    CycleStateMachine sm(hw, safety, clk, log);
    CommandInterface  cli(sm, hw);

    fcntl(STDIN_FILENO, F_SETFL, O_NONBLOCK);
    std::string buf;

    while (true) {
        sm.update();

        char c;
        ssize_t n = read(STDIN_FILENO, &c, 1);
        if (n == 1) {
            if (c == '\r') {
            } else if (c == '\n') {
                if (buf == "quit" || buf == "exit") {
                    hw.all_off();
                    std::cout << "\n  [SIM] Shutting down.\n";
                    break;
                } else if (buf == "lid-open") {
                    safety.lid_closed_ = false;
                    std::cout << "  [SIM] Lid opened.\n" << std::flush;
                } else if (buf == "lid-close") {
                    safety.lid_closed_ = true;
                    std::cout << "  [SIM] Lid closed.\n" << std::flush;
                } else if (buf == "estop") {
                    safety.emergency_stop_ = true;
                    std::cout << "  [SIM] E-stop pressed.\n" << std::flush;
                } else if (buf == "estop-clear") {
                    safety.emergency_stop_ = false;
                    std::cout << "  [SIM] E-stop cleared.\n" << std::flush;
                } else if (!buf.empty()) {
                    auto r = cli.handle(buf);
                    std::cout << "  " << r.message << "\n" << std::flush;
                }
                buf.clear();
            } else {
                buf += c;
            }
        } else if (n == 0) {
            break;
        }

        usleep(10'000);
    }
}

// ─── Entry point ─────────────────────────────────────────────────────────────

int main() {
    std::cout << "\n==========================================\n"
              << "  HydroHalo v" << config::FIRMWARE_VERSION
              << "  -  Hardware Simulation\n"
              << "==========================================\n"
              << "  Firmware code: identical to device build.\n"
              << "  I/O:           SimHardware prints to stdout.\n"
              << "==========================================\n" << std::flush;

    SimClock clk;

    scenario_full_cycle(clk);
    scenario_estop_abort(clk);
    scenario_preflight_reject(clk);
    run_interactive(clk);

    return 0;
}

#endif  // !ARDUINO
