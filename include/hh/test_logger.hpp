#pragma once
// ─── TestLogger ──────────────────────────────────────────────────────────────
// Captures log events into a vector so tests can verify the right thing was
// logged at the right time.

#include "hh/ilogger.hpp"

#include <string>
#include <vector>

namespace hh {

class TestLogger : public ILogger {
public:
    void log(const char* event) override { events_.emplace_back(event); }

    const std::vector<std::string>& events() const { return events_; }
    void clear() { events_.clear(); }

    bool contains(const std::string& s) const {
        for (const auto& e : events_) if (e == s) return true;
        return false;
    }

    int count_of(const std::string& s) const {
        int n = 0;
        for (const auto& e : events_) if (e == s) ++n;
        return n;
    }

private:
    std::vector<std::string> events_;
};

}  // namespace hh
