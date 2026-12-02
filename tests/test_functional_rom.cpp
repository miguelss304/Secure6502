#include "core/CPU.hpp"
#include "memory/MemorySystem.hpp"
#include <cassert>
#include <iostream>

using namespace secure6502;

int main() {
    MemorySystem mem;
    CPU cpu(mem);

    const std::string rom_path = "tests/roms/6502_functional_test.bin";
    if (!mem.loadBinary(rom_path, 0x0000)) {
        std::cout << "[INFO] ROM externa no encontrada en '" << rom_path
                  << "'. Coloque el binario de 64 KB para ejecutar la certificacion completa.\n";
        return 0;
    }

    // La suite de Klaus Dormann inicia en $0400 y atrapa la ejecucion en $3469 al pasar todo
    mem.setResetVector(0x0400);
    cpu.reset();

    const uint64_t max_instructions = 100000000;
    uint64_t executed = 0;

    while (executed < max_instructions) {
        uint16_t prev_pc = cpu.registers().PC;
        cpu.step();
        executed++;

        if (cpu.registers().PC == prev_pc) {
            if (prev_pc == 0x3469) {
                std::cout << "[OK] 6502 Functional Test completado con exito en PC=0x3469 ("
                          << executed << " instrucciones, "
                          << cpu.totalCycles() << " ciclos).\n";
                return 0;
            } else {
                std::cerr << "[ERROR] Trampa de fallo detectada en PC=0x"
                          << std::hex << std::uppercase << prev_pc << "\n";
                return 1;
            }
        }
    }

    std::cerr << "[ERROR] Limite de instrucciones excedido sin alcanzar direccion de trampa.\n";
    return 1;
}