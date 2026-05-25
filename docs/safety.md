# Safety Model

## What the firmware enforces

**Software-side interlocks (all verified by unit tests):**

1. **UV-C entry guard.** Sanitizing state is only entered if
   `ISafety::safe_for_uv()` returns true. If the check fails, the cycle
   aborts to Error and the UV-C actuator is never energized.
2. **Per-tick safety polling.** During every active phase, `current_fault()`
   is checked. Any non-`None` fault aborts the cycle immediately.
3. **`all_off()` on Error.** `abort_cycle()` calls `IHardware::all_off()`
   *before* changing state, *before* logging -- so the actuators stop in
   the same call frame that detected the fault.
4. **Pre-flight check on `begin_cycle()`.** A cycle that would start with
   the lid open or e-stop pressed is rejected without ever turning a
   relay on.
5. **Manual actuator tests gated by Maintenance mode.** `test fan` only
   responds when the state machine is in Maintenance. It is intentionally
   **not available during a normal cycle.**
6. **CLI cannot fire UV.** `test uv` is disabled in the command interface.
   UV-C is only energized as part of a full cycle, with the full chain of
   safety checks satisfied.

## Sensors currently wired (HydroHalo prototype)

| Sensor | Status | Software handling |
|---|---|---|
| Lid switch | Wired (D2) | Cycle blocked if lid open |
| Emergency stop | Wired (D3) | Latching; aborts any cycle |
| Water level | Not wired | Stubbed as "safe" until wired |
| Flow / leak | Not wired | Not in code yet |
| UV current sense | Not wired | Not in code yet |

The lid switch and emergency stop are the two interlocks that physically
exist on the current prototype. They are not stubs -- they read real
pins and the cycle responds to real switch state.

## What the firmware does NOT enforce

These are deliberately out of software scope:

1. **Physical containment.** A failed seal that leaks water onto the
   relay board is a physical problem. Software cannot detect or fix it.
2. **Electrical isolation.** High-voltage UV-C drivers and water-handling
   wiring must be physically separated. Relays exist for this reason.
3. **UV-C dose efficacy.** This firmware sequences the UV-C actuator for
   `UV_DURATION_MS`. It makes no claim about the actual germicidal effect.
   That requires lab validation against a known indicator organism.
4. **EMI / over-current / brown-outs.** Use a stable bench supply and
   fused circuits. The Uno does not monitor current.

## Recommended physical interlocks

Software is one layer. Add a physical interlock to the UV-C circuit so
that opening the lid breaks the UV-C power line at the wire level. See
[`wiring.md`](wiring.md).

## Known gaps for production

A real product would also need:

- Current sensing on the UV-C circuit to detect open or shorted loads.
- Temperature monitoring of the UV-C driver.
- Watchdog timer to recover from firmware lockup.
- Persistent logging of safety faults for field diagnostics.
- Tamper-evident enclosure.
- Independent secondary microcontroller for the UV-C interlock
  (defense in depth).

This firmware is a prototype controller. It is honest about what it does
and does not protect against.
