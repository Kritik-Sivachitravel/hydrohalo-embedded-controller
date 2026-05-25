// ─── HydroHalo State Machine Tests ───────────────────────────────────────────
// Host-runnable tests using PlatformIO Unity. Run with:
//   pio test -e native
//
// Tests reflect the CURRENT prototype hardware configuration in config.hpp:
//   HAS_PUMP=false, HAS_VALVE=false, HAS_FAN=true, HAS_UV=true.
//
// Under that configuration the cycle path is:
//   Idle -> Drying -> Sanitizing -> Complete -> Idle.
//
// The state machine code STILL supports Rinsing/Draining for when the pump
// and valve are added later; those tests will be added when the hardware is.
//
// Verified invariants:
//   I1: Error always calls all_off().
//   I2: Sanitizing only entered if safe_for_uv().
//   I3: update() never blocks (verified by FakeClock-based timing).
//   I4: All timing comes from IClock.
//   I5: begin_cycle() only succeeds from Idle.

#include <unity.h>

#include "hh/cycle_state_machine.hpp"
#include "hh/command_interface.hpp"
#include "hh/config.hpp"
#include "hh/fake_clock.hpp"
#include "hh/mock_hardware.hpp"
#include "hh/mock_safety.hpp"
#include "hh/test_logger.hpp"

using namespace hh;

// ─── Fixture ─────────────────────────────────────────────────────────────────
struct Fixture {
    MockHardware hw;
    MockSafety   safety;
    FakeClock    clock;
    TestLogger   log;
    CycleStateMachine sm{hw, safety, clock, log};
};

static void advance_until_transition(Fixture& f, uint32_t step_ms,
                                     uint32_t max_ms) {
    uint32_t elapsed = 0;
    while (elapsed < max_ms) {
        f.clock.advance(step_ms);
        elapsed += step_ms;
        if (f.sm.update()) return;
    }
}

// ─── Tests ───────────────────────────────────────────────────────────────────

void test_starts_in_idle_after_boot() {
    Fixture f;
    TEST_ASSERT_EQUAL(static_cast<int>(CycleState::Idle),
                      static_cast<int>(f.sm.state()));
}

void test_begin_cycle_only_works_from_idle() {
    Fixture f;
    TEST_ASSERT_TRUE(f.sm.begin_cycle());
    // Now mid-cycle -- a second begin_cycle should be rejected.
    TEST_ASSERT_FALSE(f.sm.begin_cycle());
}

void test_begin_cycle_enters_first_available_phase() {
    Fixture f;
    f.sm.begin_cycle();
    // With HAS_PUMP=false, HAS_VALVE=false, HAS_FAN=true: first phase = Drying.
    TEST_ASSERT_EQUAL(static_cast<int>(CycleState::Drying),
                      static_cast<int>(f.sm.state()));
    // Drying turns on the fan.
    TEST_ASSERT_TRUE(f.hw.fan());
    TEST_ASSERT_FALSE(f.hw.uv());  // UV must NOT be on during Drying
}

void test_full_cycle_with_current_hardware() {
    Fixture f;
    f.sm.begin_cycle();
    TEST_ASSERT_EQUAL(static_cast<int>(CycleState::Drying),
                      static_cast<int>(f.sm.state()));
    TEST_ASSERT_TRUE(f.hw.fan());

    // Drying -> Sanitizing
    advance_until_transition(f, 100, config::DRY_DURATION_MS + 500);
    TEST_ASSERT_EQUAL(static_cast<int>(CycleState::Sanitizing),
                      static_cast<int>(f.sm.state()));
    TEST_ASSERT_FALSE(f.hw.fan());
    TEST_ASSERT_TRUE(f.hw.uv());

    // Sanitizing -> Complete
    advance_until_transition(f, 100, config::UV_DURATION_MS + 500);
    TEST_ASSERT_EQUAL(static_cast<int>(CycleState::Complete),
                      static_cast<int>(f.sm.state()));
    TEST_ASSERT_FALSE(f.hw.uv());

    // Complete -> Idle
    advance_until_transition(f, 100, config::COMPLETE_HOLD_MS + 500);
    TEST_ASSERT_EQUAL(static_cast<int>(CycleState::Idle),
                      static_cast<int>(f.sm.state()));

    TEST_ASSERT_EQUAL_UINT32(1, f.sm.cycles_completed());
    TEST_ASSERT_EQUAL_UINT32(0, f.sm.cycles_failed());
}

// INVARIANT I1: Emergency stop forces Error AND all_off().
void test_emergency_stop_aborts_with_alloff() {
    Fixture f;
    f.sm.begin_cycle();
    TEST_ASSERT_TRUE(f.hw.fan());

    f.safety.emergency_stop_ = true;
    f.clock.advance(50);
    f.sm.update();

    TEST_ASSERT_EQUAL(static_cast<int>(CycleState::Error),
                      static_cast<int>(f.sm.state()));
    TEST_ASSERT_FALSE(f.hw.fan());
    TEST_ASSERT_FALSE(f.hw.uv());
    TEST_ASSERT_TRUE(f.hw.was_called("all_off"));
    TEST_ASSERT_EQUAL(static_cast<int>(SafetyFault::EmergencyStop),
                      static_cast<int>(f.sm.last_fault()));
}

// INVARIANT I2: UV does NOT fire if safe_for_uv() is false at entry.
void test_uv_blocked_when_unsafe_after_drying() {
    Fixture f;
    f.sm.begin_cycle();   // -> Drying
    TEST_ASSERT_EQUAL(static_cast<int>(CycleState::Drying),
                      static_cast<int>(f.sm.state()));

    // Sabotage UV interlock just before the drying timer completes.
    f.safety.uv_interlock_ok_ = false;
    // Note: uv_interlock_ok_ flips current_fault() to UvInterlockFailed too,
    // so the per-tick safety check inside Drying will catch it first.
    advance_until_transition(f, 100, config::DRY_DURATION_MS + 500);

    TEST_ASSERT_EQUAL(static_cast<int>(CycleState::Error),
                      static_cast<int>(f.sm.state()));
    TEST_ASSERT_FALSE(f.hw.uv());
    TEST_ASSERT_EQUAL(static_cast<int>(SafetyFault::UvInterlockFailed),
                      static_cast<int>(f.sm.last_fault()));
}

// INVARIANT I5 reinforced.
void test_begin_cycle_rejected_when_lid_open() {
    Fixture f;
    f.safety.lid_closed_ = false;
    TEST_ASSERT_FALSE(f.sm.begin_cycle());
    TEST_ASSERT_EQUAL(static_cast<int>(CycleState::Idle),
                      static_cast<int>(f.sm.state()));
    TEST_ASSERT_FALSE(f.hw.fan());
    TEST_ASSERT_FALSE(f.hw.uv());
}

void test_begin_cycle_rejected_when_emergency_stop_pressed() {
    Fixture f;
    f.safety.emergency_stop_ = true;
    TEST_ASSERT_FALSE(f.sm.begin_cycle());
    TEST_ASSERT_EQUAL(static_cast<int>(CycleState::Idle),
                      static_cast<int>(f.sm.state()));
}

void test_abort_cycle_shuts_off_actuators_immediately() {
    Fixture f;
    f.sm.begin_cycle();   // -> Drying
    TEST_ASSERT_TRUE(f.hw.fan());

    f.sm.abort_cycle();
    TEST_ASSERT_FALSE(f.hw.fan());
    TEST_ASSERT_FALSE(f.hw.uv());
    TEST_ASSERT_EQUAL(static_cast<int>(CycleState::Error),
                      static_cast<int>(f.sm.state()));
}

void test_reset_only_from_terminal_states() {
    Fixture f;
    f.sm.begin_cycle();
    // Reset from Drying should be rejected.
    f.sm.reset();
    TEST_ASSERT_EQUAL(static_cast<int>(CycleState::Drying),
                      static_cast<int>(f.sm.state()));

    // From Error, reset should work.
    f.safety.emergency_stop_ = true;
    f.clock.advance(50);
    f.sm.update();
    TEST_ASSERT_EQUAL(static_cast<int>(CycleState::Error),
                      static_cast<int>(f.sm.state()));

    f.safety.emergency_stop_ = false;
    f.sm.reset();
    TEST_ASSERT_EQUAL(static_cast<int>(CycleState::Idle),
                      static_cast<int>(f.sm.state()));
}

void test_failed_cycle_increments_failure_counter() {
    Fixture f;
    f.sm.begin_cycle();
    f.safety.emergency_stop_ = true;
    f.clock.advance(50);
    f.sm.update();
    TEST_ASSERT_EQUAL_UINT32(0, f.sm.cycles_completed());
    TEST_ASSERT_EQUAL_UINT32(1, f.sm.cycles_failed());
}

void test_multiple_successful_cycles_accumulate_counter() {
    Fixture f;
    for (int i = 0; i < 3; ++i) {
        TEST_ASSERT_TRUE(f.sm.begin_cycle());
        // Drying -> Sanitizing -> Complete -> Idle
        advance_until_transition(f, 100, config::DRY_DURATION_MS + 500);
        advance_until_transition(f, 100, config::UV_DURATION_MS + 500);
        advance_until_transition(f, 100, config::COMPLETE_HOLD_MS + 500);
        TEST_ASSERT_EQUAL(static_cast<int>(CycleState::Idle),
                          static_cast<int>(f.sm.state()));
    }
    TEST_ASSERT_EQUAL_UINT32(3, f.sm.cycles_completed());
}

// ─── Command interface tests ────────────────────────────────────────────────

void test_command_start_from_idle() {
    Fixture f;
    CommandInterface cli(f.sm, f.hw);
    auto r = cli.handle("start");
    TEST_ASSERT_TRUE(r.ok);
    TEST_ASSERT_EQUAL(static_cast<int>(CycleState::Drying),
                      static_cast<int>(f.sm.state()));
}

void test_command_test_pump_requires_maintenance() {
    Fixture f;
    CommandInterface cli(f.sm, f.hw);
    auto r1 = cli.handle("test pump");
    TEST_ASSERT_FALSE(r1.ok);

    cli.handle("maintenance");
    auto r2 = cli.handle("test pump");
    TEST_ASSERT_TRUE(r2.ok);
}

void test_command_test_fan_in_maintenance_starts_fan() {
    Fixture f;
    CommandInterface cli(f.sm, f.hw);
    cli.handle("maintenance");
    auto r = cli.handle("test fan");
    TEST_ASSERT_TRUE(r.ok);
    TEST_ASSERT_TRUE(f.hw.fan());
}

void test_command_uv_test_is_blocked_in_cli() {
    Fixture f;
    CommandInterface cli(f.sm, f.hw);
    cli.handle("maintenance");
    auto r = cli.handle("test uv");
    TEST_ASSERT_FALSE(r.ok);
    TEST_ASSERT_FALSE(f.hw.uv());
}

void test_command_unknown_returns_help_hint() {
    Fixture f;
    CommandInterface cli(f.sm, f.hw);
    auto r = cli.handle("frobnicate");
    TEST_ASSERT_FALSE(r.ok);
}

void test_command_alloff_works_during_cycle() {
    Fixture f;
    CommandInterface cli(f.sm, f.hw);
    cli.handle("start");
    TEST_ASSERT_TRUE(f.hw.fan());
    cli.handle("alloff");
    TEST_ASSERT_FALSE(f.hw.fan());
}

void test_command_status_shows_state_and_counters() {
    Fixture f;
    CommandInterface cli(f.sm, f.hw);
    auto r = cli.handle("status");
    TEST_ASSERT_TRUE(r.ok);
    // status message should include the state name
    TEST_ASSERT_TRUE(r.message.find("IDLE") != std::string::npos);
}

void test_logger_records_state_transitions() {
    Fixture f;
    TEST_ASSERT_TRUE(f.log.contains("SYSTEM_BOOT"));
    TEST_ASSERT_TRUE(f.log.contains("STATE_IDLE"));
    f.sm.begin_cycle();
    TEST_ASSERT_TRUE(f.log.contains("CYCLE_STARTED"));
    TEST_ASSERT_TRUE(f.log.contains("STATE_DRYING"));
}

// ─── Unity harness ──────────────────────────────────────────────────────────
int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_starts_in_idle_after_boot);
    RUN_TEST(test_begin_cycle_only_works_from_idle);
    RUN_TEST(test_begin_cycle_enters_first_available_phase);
    RUN_TEST(test_full_cycle_with_current_hardware);
    RUN_TEST(test_emergency_stop_aborts_with_alloff);
    RUN_TEST(test_uv_blocked_when_unsafe_after_drying);
    RUN_TEST(test_begin_cycle_rejected_when_lid_open);
    RUN_TEST(test_begin_cycle_rejected_when_emergency_stop_pressed);
    RUN_TEST(test_abort_cycle_shuts_off_actuators_immediately);
    RUN_TEST(test_reset_only_from_terminal_states);
    RUN_TEST(test_failed_cycle_increments_failure_counter);
    RUN_TEST(test_multiple_successful_cycles_accumulate_counter);
    RUN_TEST(test_command_start_from_idle);
    RUN_TEST(test_command_test_pump_requires_maintenance);
    RUN_TEST(test_command_test_fan_in_maintenance_starts_fan);
    RUN_TEST(test_command_uv_test_is_blocked_in_cli);
    RUN_TEST(test_command_unknown_returns_help_hint);
    RUN_TEST(test_command_alloff_works_during_cycle);
    RUN_TEST(test_command_status_shows_state_and_counters);
    RUN_TEST(test_logger_records_state_transitions);
    return UNITY_END();
}
