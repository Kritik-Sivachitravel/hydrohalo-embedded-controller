#pragma once
// ─── ISafety ─────────────────────────────────────────────────────────────────
// Encapsulates safety interlocks. Kept separate from IHardware on purpose:
// safety inputs are read-only sensors and a wrong "is_safe" reading should
// be visible at the call site, not buried in a hardware module that also
// drives actuators.
//
// Hierarchical safety model:
//   - lid_closed:           required for any cycle (water containment)
//   - emergency_stop:       takes precedence over everything
//   - water_level_safe:     required for rinse/drain phases
//   - safe_for_uv:          additional check for UV-C exposure
//                            (lid_closed AND no UV fault AND no water leak)

namespace hh {

enum class SafetyFault {
    None,
    EmergencyStop,
    LidOpen,
    WaterLevelLow,
    WaterLevelHigh,
    UvInterlockFailed,
    UnknownFault,
};

const char* safety_fault_name(SafetyFault f);

class ISafety {
public:
    virtual ~ISafety() = default;

    virtual bool lid_closed() const           = 0;
    virtual bool emergency_stop() const       = 0;
    virtual bool water_level_safe() const     = 0;

    virtual bool safe_for_rinse() const       = 0;
    virtual bool safe_for_dry() const         = 0;
    virtual bool safe_for_uv() const          = 0;

    // Returns SafetyFault::None if everything is okay.
    virtual SafetyFault current_fault() const = 0;
};

}  // namespace hh
