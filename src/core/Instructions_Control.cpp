#include "core/CPU.hpp"

namespace secure6502 {

// --- Saltos y Subrutinas ---

uint8_t CPU::JMP() {
    regs_.PC = addr_abs_;
    return 0;
}

uint8_t CPU::JSR() {
    // El 6502 apila la dirección del último byte de la instrucción JSR (PC - 1)
    uint16_t ret_addr = static_cast<uint16_t>(regs_.PC - 1);
    push(static_cast<uint8_t>((ret_addr >> 8) & 0xFF));
    push(static_cast<uint8_t>(ret_addr & 0xFF));
    regs_.PC = addr_abs_;
    return 0;
}

uint8_t CPU::RTS() {
    uint16_t lo = pop();
    uint16_t hi = pop();
    regs_.PC = static_cast<uint16_t>(((hi << 8) | lo) + 1);
    return 0;
}

// --- Bifurcaciones Condicionales ---

void CPU::branchIf(bool condition) {
    if (!condition) return;

    cycles_++; // +1 ciclo por tomar el salto
    uint16_t target = static_cast<uint16_t>(regs_.PC + addr_rel_);
    if ((target & 0xFF00) != (regs_.PC & 0xFF00)) {
        cycles_++; // +1 ciclo adicional por cruce de frontera de página
    }
    regs_.PC = target;
}

uint8_t CPU::BCC() { branchIf(!regs_.getFlag(StatusFlag::C)); return 0; }
uint8_t CPU::BCS() { branchIf(regs_.getFlag(StatusFlag::C));  return 0; }
uint8_t CPU::BEQ() { branchIf(regs_.getFlag(StatusFlag::Z));  return 0; }
uint8_t CPU::BNE() { branchIf(!regs_.getFlag(StatusFlag::Z)); return 0; }
uint8_t CPU::BMI() { branchIf(regs_.getFlag(StatusFlag::N));  return 0; }
uint8_t CPU::BPL() { branchIf(!regs_.getFlag(StatusFlag::N)); return 0; }
uint8_t CPU::BVC() { branchIf(!regs_.getFlag(StatusFlag::V)); return 0; }
uint8_t CPU::BVS() { branchIf(regs_.getFlag(StatusFlag::V));  return 0; }

// --- Interrupciones y Control ---

uint8_t CPU::BRK() {
    regs_.PC++; // El 6502 salta el byte de relleno posterior a BRK

    if (halt_on_brk_) {
        halted_ = true;
        return 0;
    }

    push(static_cast<uint8_t>((regs_.PC >> 8) & 0xFF));
    push(static_cast<uint8_t>(regs_.PC & 0xFF));
    push(regs_.P | 0x30); // Bits B (4) y U (5) en 1

    regs_.setFlag(StatusFlag::I, true);

    if (on_brk_) {
        on_brk_(); // Eleva privilegio a SUPERVISOR antes de leer el vector del sistema
    }

    uint16_t lo = bus_.read(0xFFFE);
    uint16_t hi = bus_.read(0xFFFF);
    regs_.PC = static_cast<uint16_t>((hi << 8) | lo);
    return 0;
}

uint8_t CPU::RTI() {
    regs_.P = (pop() & ~0x10) | 0x20; // Ignora bit B entrante, mantiene U=1
    uint16_t lo = pop();
    uint16_t hi = pop();
    regs_.PC = static_cast<uint16_t>((hi << 8) | lo);

    if (on_rti_) {
        on_rti_(); // Restaura el modo de privilegio previo al regresar al código de usuario
    }
    return 0;
}

void CPU::irq() {
    if (regs_.getFlag(StatusFlag::I)) return; // Ignorada si interrupciones deshabilitadas

    push(static_cast<uint8_t>((regs_.PC >> 8) & 0xFF));
    push(static_cast<uint8_t>(regs_.PC & 0xFF));
    push((regs_.P & ~0x10) | 0x20); // B=0, U=1

    regs_.setFlag(StatusFlag::I, true);

    uint16_t lo = bus_.read(0xFFFE);
    uint16_t hi = bus_.read(0xFFFF);
    regs_.PC = static_cast<uint16_t>((hi << 8) | lo);
    cycles_ += 7;
}

void CPU::nmi() {
    push(static_cast<uint8_t>((regs_.PC >> 8) & 0xFF));
    push(static_cast<uint8_t>(regs_.PC & 0xFF));
    push((regs_.P & ~0x10) | 0x20); // B=0, U=1

    regs_.setFlag(StatusFlag::I, true);

    uint16_t lo = bus_.read(0xFFFA);
    uint16_t hi = bus_.read(0xFFFB);
    regs_.PC = static_cast<uint16_t>((hi << 8) | lo);
    cycles_ += 7;
}

uint8_t CPU::NOP() {
    return 0;
}

} // namespace secure6502