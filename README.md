# HydroHalo Embedded Controller

[![CI](https://github.com/Kritik-Sivachitravel/hydrohalo-embedded-controller/actions/workflows/ci.yml/badge.svg)](https://github.com/Kritik-Sivachitravel/hydrohalo-embedded-controller/actions/workflows/ci.yml)

Embedded C++17 control firmware for the HydroHalo UV-C water bottle
sanitation prototype. Implements a non-blocking finite state machine to
sequence drying and UV-C sterilization, with safety interlocks, serial
diagnostics, and host-runnable unit tests.

Target hardware: **Arduino Uno**. The architecture also supports ESP32 for
future migration.

> **Honest scope.** This firmware is being developed alongside a co-founder-
> built physical prototype. It is not certified for medical, industrial, or
> commercial use. No claims of medical-grade sterilization, microbial
> reduction efficacy, or regulatory approval are made. UV-C is treated as
> the highest-risk actuator with explicit safety interlocks at every
> entry point. **Hardware bring-up is staged for completion when the
> co-founder team is back together with the physical prototype**; until
> then the firmware is verified end-to-end against 20 host-runnable unit
> tests covering every state-machine invariant.

---

## Current prototype hardware

| Component | Status | Controlled by |
|---|---|---|
| Fan / blower | Present | `HAS_FAN` (relay) |
| UV-C LED / lamp | Present | `HAS_UV` (relay) |
| Status LED | Present | `HAS_STATUS_LED` (direct pin) |
| Buzzer | Present | `HAS_BUZZER` (direct pin) |
| Lid / door switch | Wired | `HAS_LID_SWITCH` (INPUT_PULLUP) |
| Emergency stop | Wired | `HAS_E_STOP` (INPUT_PULLUP) |
| Pump | Not yet | `HAS_PUMP = false` |
| Solenoid valve | Not yet | `HAS_VALVE = false` |
| Water level sensor | Not yet | `HAS_WATER_LEVEL = false` |

Hardware-presence flags live in `include/hh/config.hpp`. When the pump and
valve are added, flip those flags to `true` and the state machine
automatically enables the rinse and drain phases.

---

## What the firmware does

With the current hardware, the cycle path is:

```
Idle  →  Drying  →  Sanitizing  →  Complete  →  Idle
```

When pump and valve are added later, the cycle expands to:

```
Idle  →  Rinsing  →  Draining  →  Drying  →  Sanitizing  →  Complete  →  Idle
```

The state-machine code already supports the full path; only the
configuration changes.

## Cycle state diagram

```mermaid
stateDiagram-v2
    [*] --> Boot
    Boot --> Idle
    Idle --> Rinsing : begin_cycle (if HAS_PUMP)
    Idle --> Drying  : begin_cycle (current config)
    Rinsing --> Draining : rinse timer
    Draining --> Drying : drain timer
    Drying --> Sanitizing : dry timer && safe_for_uv
    Sanitizing --> Complete : UV timer
    Complete --> Idle : hold timer
    Idle --> Maintenance : maintenance cmd
    Maintenance --> Idle : exit
    Rinsing --> Error : safety fault
    Draining --> Error : safety fault
    Drying --> Error : safety fault
    Sanitizing --> Error : safety fault
    Error --> Idle : reset
```

State transitions are time-driven (non-blocking, `millis()`-based) and
guarded by safety checks on every tick.

---

## Architecture

The codebase is split into a **portable core** (no Arduino dependencies)
and **platform-specific glue**. This is what makes the firmware unit-
testable on a regular laptop, without flashing hardware for every change.

```
┌─────────────────────────────────────────────────────────────┐
│  Portable core (compiles on host AND microcontroller)        │
│                                                              │
│   CycleStateMachine  ──► IHardware*  ISafety*  IClock*       │
│                          ILogger*                            │
│   CommandInterface                                           │
└─────────────────────────────────────────────────────────────┘
         ▲                                       ▲
         │ implements (production)               │ implements (tests)
┌────────┴───────────────┐               ┌──────┴─────────────┐
│  ArduinoHardware       │               │  MockHardware       │
│  ArduinoSafety         │               │  MockSafety         │
│  ArduinoClock          │               │  FakeClock          │
│  SerialLogger          │               │  TestLogger         │
└────────────────────────┘               └─────────────────────┘
```

Key invariants enforced by the state machine and verified by tests:

- **I1**: Error always calls `IHardware::all_off()`.
- **I2**: Sanitizing is only entered when `ISafety::safe_for_uv()` is true.
- **I3**: `update()` never blocks; the main loop stays responsive.
- **I4**: All timing comes from `IClock`; the core never touches `millis()`.
- **I5**: `begin_cycle()` only succeeds from `Idle`.

---

## Features

- Modular, interface-driven C++17 architecture.
- Non-blocking state machine -- main loop never sleeps, so safety checks
  and serial commands stay responsive.
- Explicit safety controller separate from hardware actuation.
- UV-C interlock enforced at the state transition AND per-tick during
  active phases.
- Hardware-presence flags let the cycle scale with the prototype: ship
  with what's wired today, enable more phases as hardware is added.
- Serial command interface: `start`, `stop`, `status`, `reset`,
  `maintenance`, `alloff`, `test fan`, `help`.
- **20 unit tests**, all passing, covering the full cycle, every
  safety path, command parsing, and the five state-machine invariants.
- **Host hardware simulation** (`pio run -e sim`): runs scripted scenarios
  (full cycle, mid-cycle e-stop, pre-flight rejection) then drops into an
  interactive session — same firmware code, simulated I/O to stdout.
- Multi-target build (Arduino Uno default, ESP32 optional, native host
  for tests, native host simulation).

---

## Build

Requires [PlatformIO Core](https://platformio.org/install).

```bash
# Arduino Uno (current prototype target)
pio run -e uno
pio run -e uno -t upload
pio device monitor -e uno -b 115200

# Native host tests (20 tests, < 1 second)
pio test -e native

# Host hardware simulation — scripted scenarios + interactive session
pio run -e sim && .pio/build/sim/program

# ESP32 (optional, for future migration)
pio run -e esp32
```

### Simulation commands

Once the simulation is running, the state machine ticks in real time. Type
device commands or sim-only fault injectors:

| Input | Effect |
|---|---|
| `start` | Begin a cycle |
| `stop` | Abort |
| `status` | State, firmware version, counters |
| `reset` | Clear Error/Complete → Idle |
| `maintenance` / `alloff` | Maintenance mode / panic stop |
| `lid-open` / `lid-close` | Simulate lid sensor (sim only) |
| `estop` / `estop-clear` | Simulate emergency stop (sim only) |
| `quit` | Exit |

---

## Serial command reference

| Command | Effect | Required state |
|---|---|---|
| `start` | Begin a sanitation cycle | Idle |
| `stop` | Abort current cycle | Any active phase |
| `status` | Print version, state, counters, last fault | Any |
| `reset` | Clear Error/Complete, return to Idle | Error or Complete |
| `maintenance` | Enter Maintenance mode | Idle |
| `exit_maintenance` | Leave Maintenance | Maintenance |
| `alloff` | Cut power to every actuator | Any |
| `test fan` | Pulse fan | Maintenance |
| `help` | List commands | Any |

`test pump`, `test valve`, and `test uv` are intentionally restricted.
`test pump` and `test valve` only do anything when the hardware is
physically present (currently a no-op). `test uv` is **always blocked
in the CLI** -- UV-C is only ever energized as part of a full cycle with
the safety interlock satisfied.

---

## Sample serial output

```
==========================================
HydroHalo Embedded Controller v0.1.0
==========================================
[    24 ms] SYSTEM_BOOT
[    24 ms] STATE_BOOT
[    24 ms] STATE_IDLE
Type 'help' for the command list.
> status
Firmware: 0.1.0 | State: IDLE | Cycles OK: 0 | Cycles FAIL: 0 | LastFault: NONE
> start
Cycle started.
[  3214 ms] CYCLE_STARTED
[  3214 ms] STATE_DRYING
[  8215 ms] STATE_SANITIZING
[ 14215 ms] CYCLE_COMPLETE
[ 15717 ms] STATE_IDLE
> status
Firmware: 0.1.0 | State: IDLE | Cycles OK: 1 | Cycles FAIL: 0 | LastFault: NONE
```

A longer log lives at [`examples/sample_serial_log.txt`](examples/sample_serial_log.txt).

---

## Tests

```bash
pio test -e native
```

Expected: **20 passing tests** in under a second. Coverage includes the
full happy path, emergency stop, lid-open pre-flight rejection, UV-C
interlock blocking, abort behavior, reset state guards, counter
accumulation across multiple cycles, command parsing including UV-test
blocking, and structured log event emission. See
[`docs/testing.md`](docs/testing.md) for the detailed test strategy.

---

## Documentation

- [`docs/state_machine.md`](docs/state_machine.md) -- invariants, transition table, design notes
- [`docs/wiring.md`](docs/wiring.md) -- pin assignments and wiring diagram
- [`docs/safety.md`](docs/safety.md) -- safety model and known gaps
- [`docs/testing.md`](docs/testing.md) -- test strategy and how to add tests
- [`docs/prototype_notes.md`](docs/prototype_notes.md) -- physical prototype context

---

## Future work

- Hardware bring-up: flash to the actual Uno, verify each actuator
  channel through `test` commands, run a full cycle with calibrated
  durations.
- Add pump and valve once wired; flip `HAS_PUMP`/`HAS_VALVE`.
- Persist cycle counters across reboots (EEPROM on Uno / NVS on ESP32).
- Replace hard-coded cycle durations with EEPROM-stored calibration values.
- Add a TFT/OLED display driver for on-device status.
- Add real water-level and flow sensors.
- Integrate with the HydroHalo web platform via a USB-tethered serial
  bridge (Uno) or WiFi (after ESP32 migration).

---

## License

MIT.
