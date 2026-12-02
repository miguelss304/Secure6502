#pragma once
#include "security/PrivilegeManager.hpp"
#include "security/SecurityLogger.hpp"
#include "security/SecurityTypes.hpp"

namespace secure6502 {

class ExceptionManager {
public:
    ExceptionManager(PrivilegeManager& privilege_mgr, SecurityLogger& logger);

    [[noreturn]] void raiseViolation(const SecurityViolationEvent& event);

private:
    PrivilegeManager& privilege_mgr_;
    SecurityLogger& logger_;
};

} // namespace secure6502