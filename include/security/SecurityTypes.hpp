#pragma once
#include <cstdint>
#include <stdexcept>
#include <string>

namespace secure6502 {

enum class PrivilegeMode {
    USER,
    SUPERVISOR
};

enum class AccessType {
    READ,
    WRITE,
    EXECUTE
};

namespace Permission {
    constexpr uint8_t NONE  = 0x00;
    constexpr uint8_t READ  = 0x01; // R
    constexpr uint8_t WRITE = 0x02; // W
    constexpr uint8_t EXEC  = 0x04; // X

    constexpr uint8_t RX    = READ | EXEC;
    constexpr uint8_t RW    = READ | WRITE;
    constexpr uint8_t RWX   = READ | WRITE | EXEC;
}

struct SecurityViolationEvent {
    uint16_t instruction_pc;   // Dirección de la instrucción que provocó el acceso
    uint16_t target_address;   // Dirección de memoria involucrada
    AccessType operation;      // READ, WRITE o EXECUTE
    PrivilegeMode mode;        // Modo activo al momento de la infracción
    std::string reason;        // Descripción del rechazo
    uint64_t cycle = 0;        // Ciclos de CPU acumulados al iniciar la instrucción infractora
};

class SecurityException : public std::runtime_error {
public:
    explicit SecurityException(const SecurityViolationEvent& event)
        : std::runtime_error(event.reason), event_(event) {}

    const SecurityViolationEvent& event() const noexcept { return event_; }

private:
    SecurityViolationEvent event_;
};

} // namespace secure6502