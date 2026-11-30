#include "core/CPU.hpp"
#include <stdexcept>

namespace secure6502 {

CPU::CPU(IMemoryBus& bus) : bus_(bus) {}

void CPU::reset() {
    regs_.reset();
    uint8_t low  = bus_.read(0xFFFC);
    uint8_t high = bus_.read(0xFFFD);
    regs_.PC = static_cast<uint16_t>((high << 8) | low);
    totalCycles_ = 0;
}

uint8_t CPU::step() {
    uint8_t opcode = bus_.fetch(regs_.PC++);
    uint8_t cycles = 0;

    switch (opcode) {
        case 0xEA: // NOP (Implied, 2 ciclos)
            cycles = 2;
            break;

        default:
            throw std::runtime_error("Opcode aun no implementado en Etapa 0");
    }

    totalCycles_ += cycles;
    return cycles;
}

} // namespace secure6502