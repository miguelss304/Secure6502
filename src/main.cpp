#include "core/CPU.hpp"
#include "memory/MemorySystem.hpp"
#include <iomanip>
#include <iostream>

int main() {
    secure6502::MemorySystem memory;
    secure6502::CPU cpu(memory);

    // Programa minimo de verificacion de Etapa 0: una instruccion NOP ($EA) en $8000
    memory.loadProgram(0x8000, { 0xEA });
    memory.setResetVector(0x8000);

    cpu.reset();
    std::cout << "=== Secure6502 - Verificacion Etapa 0 ===\n";
    std::cout << "Tras reset -> PC: 0x" << std::hex << std::uppercase << cpu.registers().PC
              << " | SP: 0x" << static_cast<int>(cpu.registers().SP)
              << " | P: 0x" << static_cast<int>(cpu.registers().P) << "\n";

    cpu.step();
    std::cout << "Tras NOP   -> PC: 0x" << cpu.registers().PC
              << " | Ciclos: " << std::dec << cpu.totalCycles() << "\n";

    return 0;
}