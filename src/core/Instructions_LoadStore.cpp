#include "core/CPU.hpp"

namespace secure6502 {

// --- Carga y Almacenamiento ---

uint8_t CPU::LDA() {
    regs_.A = fetchData();
    updateZN(regs_.A);
    return 1;
}

uint8_t CPU::LDX() {
    regs_.X = fetchData();
    updateZN(regs_.X);
    return 1;
}

uint8_t CPU::LDY() {
    regs_.Y = fetchData();
    updateZN(regs_.Y);
    return 1;
}

uint8_t CPU::STA() {
    bus_.write(addr_abs_, regs_.A);
    return 0;
}

uint8_t CPU::STX() {
    bus_.write(addr_abs_, regs_.X);
    return 0;
}

uint8_t CPU::STY() {
    bus_.write(addr_abs_, regs_.Y);
    return 0;
}

// --- Transferencias entre registros ---

uint8_t CPU::TAX() {
    regs_.X = regs_.A;
    updateZN(regs_.X);
    return 0;
}

uint8_t CPU::TAY() {
    regs_.Y = regs_.A;
    updateZN(regs_.Y);
    return 0;
}

uint8_t CPU::TXA() {
    regs_.A = regs_.X;
    updateZN(regs_.A);
    return 0;
}

uint8_t CPU::TYA() {
    regs_.A = regs_.Y;
    updateZN(regs_.A);
    return 0;
}

uint8_t CPU::TSX() {
    regs_.X = regs_.SP;
    updateZN(regs_.X);
    return 0;
}

uint8_t CPU::TXS() {
    regs_.SP = regs_.X;
    return 0; // No modifica banderas en el 6502
}

// --- Operaciones de Pila ---

uint8_t CPU::PHA() {
    push(regs_.A);
    return 0;
}

uint8_t CPU::PHP() {
    push(regs_.P | 0x30); // Bits B (4) y U (5) en 1 al apilar
    return 0;
}

uint8_t CPU::PLA() {
    regs_.A = pop();
    updateZN(regs_.A);
    return 0;
}

uint8_t CPU::PLP() {
    regs_.P = (pop() & ~0x10) | 0x20; // Ignora bit B, mantiene bit U en 1
    return 0;
}

// --- Control de Banderas ---

uint8_t CPU::CLC() { regs_.setFlag(StatusFlag::C, false); return 0; }
uint8_t CPU::SEC() { regs_.setFlag(StatusFlag::C, true);  return 0; }
uint8_t CPU::CLI() { regs_.setFlag(StatusFlag::I, false); return 0; }
uint8_t CPU::SEI() { regs_.setFlag(StatusFlag::I, true);  return 0; }
uint8_t CPU::CLV() { regs_.setFlag(StatusFlag::V, false); return 0; }
uint8_t CPU::CLD() { regs_.setFlag(StatusFlag::D, false); return 0; }
uint8_t CPU::SED() { regs_.setFlag(StatusFlag::D, true);  return 0; }

} // namespace secure6502