#pragma once

#include <cstdint>

namespace secure6502 {

// Banderas del registro de estado P (NV-BDIZC)
enum class StatusFlag : uint8_t {
    C = 1 << 0, // Carry
    Z = 1 << 1, // Zero
    I = 1 << 2, // Interrupt Disable
    D = 1 << 3, // Decimal Mode
    B = 1 << 4, // Break
    U = 1 << 5, // Unused (siempre en 1 en el 6502)
    V = 1 << 6, // Overflow
    N = 1 << 7  // Negative
};

struct Registers {
    uint8_t A  = 0x00;   // Acumulador
    uint8_t X  = 0x00;   // Índice X
    uint8_t Y  = 0x00;   // Índice Y
    uint8_t SP = 0xFD;   // Puntero de pila
    uint8_t P  = 0x24;   // Registro de estado (U | I activos tras reset)
    uint16_t PC = 0x0000; // Contador de programa

    void reset() {
        A  = 0x00;
        X  = 0x00;
        Y  = 0x00;
        SP = 0xFD;
        P  = static_cast<uint8_t>(StatusFlag::U) | static_cast<uint8_t>(StatusFlag::I);
        PC = 0x0000;
    }

    bool getFlag(StatusFlag flag) const {
        return (P & static_cast<uint8_t>(flag)) != 0;
    }

    void setFlag(StatusFlag flag, bool value) {
        if (value) {
            P |= static_cast<uint8_t>(flag);
        } else {
            P &= ~static_cast<uint8_t>(flag);
        }
        // El bit 5 (Unused) permanece siempre en 1
        P |= static_cast<uint8_t>(StatusFlag::U);
    }

    void updateZN(uint8_t value) {
        setFlag(StatusFlag::Z, value == 0x00);
        setFlag(StatusFlag::N, (value & 0x80) != 0);
    }
};

} // namespace secure6502