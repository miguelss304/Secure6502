#include "security/MemoryProtection.hpp"

namespace secure6502 {

MemoryProtection::MemoryProtection() {
    reset();
}

void MemoryProtection::reset() {
    // Política base Zero-Trust: Supervisor tiene RWX, Usuario no tiene acceso hasta configurar regiones
    for (auto& entry : page_table_) {
        entry = {Permission::NONE, Permission::RWX};
    }
}

void MemoryProtection::setRegionPermissions(uint16_t start, uint16_t end,
                                            uint8_t user_perms, uint8_t supervisor_perms) {
    if (start > end) return;
    uint16_t start_page = start >> 8;
    uint16_t end_page = end >> 8;
    for (uint16_t p = start_page; p <= end_page; ++p) {
        page_table_[p] = {user_perms, supervisor_perms};
    }
}

RegionPermissions MemoryProtection::getPagePermissions(uint16_t address) const {
    return page_table_[address >> 8];
}

bool MemoryProtection::isAuthorized(uint16_t address, AccessType op, PrivilegeMode mode) const {
    const RegionPermissions& perms = page_table_[address >> 8];
    uint8_t active_mask = (mode == PrivilegeMode::SUPERVISOR)
                              ? perms.supervisor_perms
                              : perms.user_perms;

    switch (op) {
        case AccessType::READ:    return (active_mask & Permission::READ) != 0;
        case AccessType::WRITE:   return (active_mask & Permission::WRITE) != 0;
        case AccessType::EXECUTE: return (active_mask & Permission::EXEC) != 0;
    }
    return false;
}

} // namespace secure6502