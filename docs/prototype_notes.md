# HydroHalo Prototype — Physical Context

This firmware is the control layer for a co-founder-built physical
prototype of the HydroHalo UV-C water bottle sanitation system.

## What the prototype is

A bench-scale prototype that demonstrates the three-stage sanitation
sequence end-to-end:

1. **High-pressure rinse** — a pump drives pressurized water through a
   spray nozzle inside the chamber to dislodge debris and biofilm.
2. **Warm-air drying** — a blower circulates warm air through the bottle
   to remove residual moisture, which improves UV-C effectiveness because
   water scatters UV photons.
3. **UV-C sterilization** — UV-C emitters at germicidal wavelengths
   irradiate the dry interior for a fixed exposure time.

The prototype has been demonstrated live to potential partners including
representatives from a regional airport, a hotel, and a hospitality
group.

## What the prototype is NOT

- Not a certified medical or sanitation device.
- Not validated against any microbial reduction standard.
- Not approved by FDA, UL, NSF, EPA, or any regulatory body.
- Not deployed in any commercial setting.

The product vision is a kiosk-style sanitation station. The current
prototype is a bench-scale unit suitable for demonstration and
controlled testing.

## What this firmware contributes

Before this firmware, the prototype was driven by ad-hoc control
electronics. This software replaces that with:

- A documented state machine that encodes the sanitation sequence.
- Explicit safety interlocks at every phase boundary.
- A serial interface for operating the device during demos.
- A test suite that lets the control logic be modified with confidence.
- A maintainable codebase that can be extended toward production.

The firmware exists. The hardware exists. The integration between them
is real engineering work, not a thought experiment.
