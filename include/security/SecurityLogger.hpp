#pragma once
#include "security/SecurityTypes.hpp"
#include <vector>

namespace secure6502 {

class SecurityLogger {
public:
    void log(const SecurityViolationEvent& event);
    void clear();

    const std::vector<SecurityViolationEvent>& events() const { return events_; }
    bool hasViolations() const { return !events_.empty(); }

private:
    std::vector<SecurityViolationEvent> events_;
};

} // namespace secure6502