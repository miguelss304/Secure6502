#pragma once
#include "security/SecurityTypes.hpp"
#include <array>
#include <cstdint>

namespace secure6502 {

struct RegionPermissions {
    uint8_t user_perms = Permission::NONE;
    uint8_t supervisor_perms = Permission::RWX;
};

class MemoryProtection {
public:
    MemoryProtection();

    void reset();
    void setRegionPermissions(uint16_t start, uint16_t end,
                              uint8_t user_perms, uint8_t supervisor_perms);

    RegionPermissions getPagePermissions(uint16_t address) const;
    bool isAuthorized(uint16_t address, AccessType op, PrivilegeMode mode) const;

private:
    std::array<RegionPermissions, 256> page_table_{};
};

} // namespace secure6502