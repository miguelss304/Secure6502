#include "security/PrivilegeManager.hpp"

namespace secure6502 {

PrivilegeManager::PrivilegeManager() {
    reset();
}

void PrivilegeManager::reset() {
    current_mode_ = PrivilegeMode::SUPERVISOR;
    while (!mode_stack_.empty()) {
        mode_stack_.pop();
    }
}

void PrivilegeManager::dropToUser() {
    current_mode_ = PrivilegeMode::USER;
}

void PrivilegeManager::enterSupervisor() {
    mode_stack_.push(current_mode_);
    current_mode_ = PrivilegeMode::SUPERVISOR;
}

void PrivilegeManager::restorePreviousMode() {
    if (!mode_stack_.empty()) {
        current_mode_ = mode_stack_.top();
        mode_stack_.pop();
    } else {
        current_mode_ = PrivilegeMode::USER;
    }
}

} // namespace secure6502