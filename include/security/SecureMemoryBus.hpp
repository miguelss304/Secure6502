#pragma once
#include "memory/IMemoryBus.hpp"
#include "security/ExceptionManager.hpp"
#include "security/MemoryProtection.hpp"
#include "security/PrivilegeManager.hpp"
#include "security/SecurityLogger.hpp"
#include <cstdint>

namespace secure6502 {

class CPU;

class SecureMemoryBus : public IMemoryBus {
public:
    explicit SecureMemoryBus(IMemoryBus& underlying_bus);

    void attachToCpu(CPU& cpu);

    uint8_t read(uint16_t address) override;
    void write(uint16_t address, uint8_t data) override;
    uint8_t fetch(uint16_t address) override;

    void setEnabled(bool enabled) { enabled_ = enabled; }
    bool isEnabled() const { return enabled_; }
    void resetSecurityState();

    PrivilegeManager& privilegeManager() { return privilege_mgr_; }
    const PrivilegeManager& privilegeManager() const { return privilege_mgr_; }

    MemoryProtection& memoryProtection() { return mpu_; }
    const MemoryProtection& memoryProtection() const { return mpu_; }

    SecurityLogger& logger() { return logger_; }
    const SecurityLogger& logger() const { return logger_; }

private:
    IMemoryBus& bus_;
    const CPU* cpu_ = nullptr; 
    bool enabled_ = true;
    uint16_t last_fetch_pc_ = 0x0000;

    PrivilegeManager privilege_mgr_;
    MemoryProtection mpu_;
    SecurityLogger logger_;
    ExceptionManager exception_mgr_;

    void enforceAccess(uint16_t address, AccessType op);
};

} // namespace secure6502