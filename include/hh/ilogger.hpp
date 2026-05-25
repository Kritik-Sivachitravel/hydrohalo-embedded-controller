#pragma once
// ─── ILogger ─────────────────────────────────────────────────────────────────
// Abstraction over Serial output. Production uses SerialLogger which writes
// to USB serial; tests use a TestLogger that captures lines into a buffer.
//
// Why abstract this? Two reasons:
//   1) Unit tests run on the host; #include <Arduino.h> doesn't exist there.
//   2) Verifying that the state machine logs the right event at the right
//      moment is itself a testable property.

#include "hh/iclock.hpp"
#include <cstdint>

namespace hh {

class ILogger {
public:
    virtual ~ILogger() = default;

    // Log a single event. The leading [NNNNNN ms] prefix is added by the
    // logger using the IClock the system was constructed with.
    virtual void log(const char* event) = 0;
};

}  // namespace hh
