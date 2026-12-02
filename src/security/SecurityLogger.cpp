#include "security/SecurityLogger.hpp"

namespace secure6502 {

void SecurityLogger::log(const SecurityViolationEvent& event) {
    events_.push_back(event);
}

void SecurityLogger::clear() {
    events_.clear();
}

} // namespace secure6502