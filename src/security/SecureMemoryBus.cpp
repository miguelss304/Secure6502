#include "security/SecureMemoryBus.hpp"
#include <cstdio>

namespace secure6502 {

SecureMemoryBus::SecureMemoryBus(IMemoryBus& underlying_bus)
    : bus_(underlying_bus) {}

void SecureMemoryBus::resetSecurityState() {
    privilege_mgr_.reset();
    logger_.clear();
    last_fetch_pc_ = 0x0000;
}

void SecureMemoryBus::enforceAccess(uint16_t address, AccessType op) {
    if (!enabled_) return;

    PrivilegeMode mode = privilege_mgr_.currentMode();
    if (mpu_.isAuthorized(address, op, mode)) {
        return;
    }

    const char* op_str = (op == AccessType::READ)    ? "READ"
                       : (op == AccessType::WRITE)   ? "WRITE"
                                                     : "EXECUTE";
    const char* mode_str = (mode == PrivilegeMode::SUPERVISOR) ? "SUPERVISOR" : "USER";

    char reason_buf[128];
    std::snprintf(reason_buf, sizeof(reason_buf),
                  "Violacion de seguridad [%s] en $%04X desde modo %s (PC=$%04X)",
                  op_str, address, mode_str, last_fetch_pc_);

    SecurityViolationEvent event{
        last_fetch_pc_,
        address,
        op,
        mode,
        reason_buf
    };

    logger_.log(event);
    privilege_mgr_.enterSupervisor(); // Transfiere control al supervisor ante excepción
    throw SecurityException(event);
}

uint8_t SecureMemoryBus::read(uint16_t address) {
    enforceAccess(address, AccessType::READ);
    return bus_.read(address);
}

void SecureMemoryBus::write(uint16_t address, uint8_t data) {
    enforceAccess(address, AccessType::WRITE);
    bus_.write(address, data);
}

uint8_t SecureMemoryBus::fetch(uint16_t address) {
    last_fetch_pc_ = address;
    enforceAccess(address, AccessType::EXECUTE);
    return bus_.fetch(address);
}

} // namespace secure6502