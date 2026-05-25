# State Machine — Design Notes

## Why a state machine

Every embedded device that sequences hardware operations is a state machine.
HydroHalo has clear discrete phases (rinse, drain, dry, UV-C), strict
ordering, and safety-driven exit conditions. Writing this as imperative
code (`delay(5000); pump_off(); delay(3000); ...`) would block the main
loop and prevent safety checks from running. A state machine is the right
abstraction: each tick of `update()` advances the system or stays put,
and safety is checked at every tick.

## Invariants (the contract)

Five invariants the state machine guarantees. The unit tests verify all five.

| ID | Invariant | Enforced where |
|---|---|---|
| I1 | Error always calls `IHardware::all_off()` | `abort_cycle()` calls it first |
| I2 | Sanitizing entry requires `safe_for_uv()` true | Check before transition in `update()` |
| I3 | `update()` never blocks | Time-based polling, no `delay()` |
| I4 | All timing comes from `IClock` | Core has no direct `millis()` calls |
| I5 | `begin_cycle()` only succeeds from Idle | Guarded check at top of method |

## Transition table

| From | Event | To | Pre-conditions |
|---|---|---|---|
| Boot | (constructor done) | Idle | none |
| Idle | `begin_cycle()` | Rinsing | safety passes |
| Idle | `enter_maintenance()` | Maintenance | — |
| Rinsing | `RINSE_DURATION_MS` elapsed | Draining | safety holds |
| Rinsing | safety fault | Error | — |
| Draining | `DRAIN_DURATION_MS` elapsed | Drying | safety holds |
| Draining | safety fault | Error | — |
| Drying | `DRY_DURATION_MS` elapsed | Sanitizing | `safe_for_uv()` |
| Drying | `DRY_DURATION_MS` elapsed | Error | `!safe_for_uv()` |
| Drying | safety fault | Error | — |
| Sanitizing | `UV_DURATION_MS` elapsed | Complete | — |
| Sanitizing | safety fault | Error | — |
| Complete | `COMPLETE_HOLD_MS` elapsed | Idle | — |
| Error | `reset()` | Idle | — |
| Maintenance | `exit_maintenance()` | Idle | — |
| Any | `abort_cycle()` | Error | — |

## Non-blocking timing

The state machine never calls `delay()`. Instead, each state records
`state_entered_ms_` on entry, and `elapsed(duration_ms)` checks
`clock_.now_ms() - state_entered_ms_ >= duration_ms`.

This lets `update()` be called every few milliseconds — the main loop
stays responsive to serial commands and safety polling.

## On-entry vs. on-tick logic

A common state-machine bug is putting actuator commands inside `update()`'s
condition body, which causes them to fire every tick. The solution here:
**actuator commands belong on transitions**, not on ticks.

- Pump turns ON when entering Rinsing (in `transition_to`).
- Pump turns OFF when leaving Rinsing (in `update()`'s Rinsing case, just
  before `transition_to(Draining)`).
- During Rinsing ticks, nothing happens to the pump.

This pattern keeps the code readable and prevents redundant pin writes.

## Why not a library state-machine framework

For a 9-state machine on a microcontroller, hand-rolling is clearer than
pulling in (e.g.) Boost.MSM or tinyfsm. The transition logic fits on one
screen and benefits from being directly inspectable.
