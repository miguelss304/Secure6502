#pragma once
#include "security/SecurityTypes.hpp"
#include <stack>

namespace secure6502 {

class PrivilegeManager {
public:
    PrivilegeManager();

    void reset();
    PrivilegeMode currentMode() const { return current_mode_; }
    bool isSupervisor() const { return current_mode_ == PrivilegeMode::SUPERVISOR; }
    size_t contextDepth() const { return mode_stack_.size(); }   // <- nueva
    
    // Transiciones de privilegio
    void dropToUser();
    void enterSupervisor();        // Guarda el modo anterior en pila y sube a SUPERVISOR
    void restorePreviousMode();    // Restaura el modo guardado (al retornar con RTI)

private:
    PrivilegeMode current_mode_ = PrivilegeMode::SUPERVISOR;
    std::stack<PrivilegeMode> mode_stack_;
};

} // namespace secure6502