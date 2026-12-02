#include "security/ExceptionManager.hpp"

namespace secure6502 {

ExceptionManager::ExceptionManager(PrivilegeManager& privilege_mgr, SecurityLogger& logger)
    : privilege_mgr_(privilege_mgr), logger_(logger) {}

void ExceptionManager::raiseViolation(const SecurityViolationEvent& event) {
    logger_.log(event);
    privilege_mgr_.enterSupervisor();
    throw SecurityException(event);
}

} // namespace secure6502