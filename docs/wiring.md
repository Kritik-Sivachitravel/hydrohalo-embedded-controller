# Wiring Reference -- Arduino Uno

> **Placeholder pin assignments.** Confirm and update against the physical
> prototype before energizing.

## Current pin assignments

| Function | Uno Pin | Type | Notes |
|---|---|---|---|
| Fan relay | D8 | Output | Active-low to relay module IN |
| UV-C relay | D9 | Output | Active-low. **Verify physical interlock in series.** |
| Status LED | D13 | Output | On-board LED on the Uno |
| Buzzer | D7 | Output | Direct drive, low-current piezo |
| Lid switch | D2 | Input pull-up | Active-low; tie to GND when lid closes |
| Emergency stop | D3 | Input pull-up | Active-low latching mushroom switch |
| Pump relay | D10 | Reserved | Unused until `HAS_PUMP = true` |
| Valve relay | D11 | Reserved | Unused until `HAS_VALVE = true` |

## Pin selection rationale

- **Avoided D0, D1** -- these are RX/TX for USB serial. Using them as
  GPIO breaks the serial console.
- **D2, D3 chosen for inputs** -- both support hardware interrupts on
  the Uno (INT0 and INT1), which leaves the door open to interrupt-driven
  emergency-stop in a future version.
- **D13 reused for status LED** -- it's already wired to the on-board LED,
  so the visual indicator works without any extra wiring.
- **Analog pins A0-A5** -- not used yet; reserved for future analog
  sensors (water level, temperature).

## Relay assumptions

- 5 V active-low relay modules (the most common cheap modules).
- Each relay's COM/NO/NC contacts switch the actuator's power line.
- The UV-C lamp/LED is on its own bench supply, not the Uno's USB power.
- Relay coils share a ground with the Uno but **load circuits are
  isolated** -- that's the whole point of using relays.

If your relays are active-HIGH, flip the `RELAY_ON` / `RELAY_OFF`
constants in `include/hh/arduino_hardware.hpp`.

## UV-C safety wiring (do this)

Software interlocks are necessary but not sufficient. Add a **physical
interlock** in series with the UV-C relay's load contact:

```
UV power supply (+) ───► Lid switch ───► UV relay NO ───► UV LED+
```

If the lid is open, the UV-C circuit is broken at the wire level, not
just by software. A firmware bug should not be the only thing protecting
your retinas.

## Confirmation checklist (do before energizing)

- [ ] All grounds tied together?
- [ ] Each relay's IN pin matches the firmware's pin number?
- [ ] Active-low vs. active-high confirmed?
- [ ] UV-C physical interlock in series with relay?
- [ ] UV-C on a supply separate from the Uno?
- [ ] Lid switch wired between D2 and GND (active-low)?
- [ ] E-stop wired between D3 and GND (active-low)?
- [ ] Buzzer doesn't exceed Uno's per-pin current rating (40 mA absolute max)?
- [ ] Fan / UV relay coils not back-EMFing through the Uno (use modules
      with flyback diodes -- most do, but verify)?
