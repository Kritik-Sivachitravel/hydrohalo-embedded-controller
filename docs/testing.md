# Testing Strategy

## Why host-runnable tests matter for embedded

The traditional "flash, run, watch the LED" debug loop is too slow for
serious firmware. Every change requires uploading, rebooting, and
manually exercising the device. Worse, you can't easily verify
behaviors that involve specific timing or fault conditions.

This project's architecture deliberately allows **the entire state
machine, command parser, and timing logic to compile and run on a
laptop** with no microcontroller present. That's what the `native`
PlatformIO environment is for.

## How the abstraction enables this

The core never talks to hardware or to `millis()` directly. It depends
on four interfaces:

- `IHardware` — actuator commands
- `ISafety` — safety inputs
- `IClock` — current time
- `ILogger` — log sink

Production builds use the Arduino implementations
(`ArduinoHardware`, `ArduinoClock`, etc.). Tests use the mock
implementations (`MockHardware`, `FakeClock`, etc.).

`FakeClock` is the trick that makes timing-dependent tests fast:
calling `clock.advance(5000)` simulates 5 seconds passing without
actually sleeping.

## What's tested

Sixteen tests cover:

**Boot & state defaults**
- System reaches Idle after construction.

**Happy path**
- Full cycle: Idle → Rinsing → Draining → Drying → Sanitizing → Complete → Idle.
- Actuators turn on/off at the correct transitions.
- Cycle counter increments on completion.

**Five core invariants**
- Error always calls `all_off()` (I1).
- UV blocked when `safe_for_uv()` is false (I2).
- `update()` is non-blocking (implicit from FakeClock-based tests; I3).
- All timing comes from IClock (architectural; no real time waits in tests; I4).
- `begin_cycle()` only succeeds from Idle (I5).

**Safety paths**
- Emergency stop during Rinsing aborts with `all_off()`.
- Lid-open pre-flight rejects start.
- `abort_cycle()` shuts off actuators immediately.

**Recovery & accounting**
- `reset()` is only honored from Error or Complete.
- Failed cycle increments failure counter.

**Command interface**
- `start` from Idle works.
- `test pump` requires Maintenance mode.
- `test uv` is blocked even in Maintenance.
- Unknown command returns a hint.
- `alloff` works in any state.

**Logging**
- State transitions emit the expected event strings.

## Running tests

```bash
pio test -e native
```

Or directly with g++ (handy for IDE integration):

```bash
g++ -std=c++17 -Iinclude -Wall -Wextra -Wpedantic \
    src/cycle_state_machine.cpp \
    src/command_interface.cpp \
    test/test_native/test_state_machine.cpp \
    -lunity -o build/tests
./build/tests
```

## Adding a test

1. Add the test function to `test/test_native/test_state_machine.cpp`.
2. Register it in `main()` with `RUN_TEST(your_test_fn);`.
3. Use the `Fixture` struct to get a fresh state machine in each test —
   sharing state across tests creates flaky pass/fail patterns.

## Coverage of what's NOT tested

These are the honest gaps:

- **The Arduino implementations.** `ArduinoHardware::pump_on()` calls
  `digitalWrite()`, which can't be tested without hardware. The code is
  trivially small and inspection-based; the test value is in the core.
- **Real-time scheduling.** Tests verify *what* happens at each
  transition, not whether the main loop polls fast enough. That requires
  a logic-analyzer measurement on the real device.
- **Power cycling and persistence.** No EEPROM/NVS in v0.1.0.

These are documented future-work items, not gaps in the architecture.
