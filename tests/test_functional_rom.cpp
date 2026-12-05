#include "core/CPU.hpp"
#include "memory/MemorySystem.hpp"
#include <cstdint>
#include <exception>
#include <iomanip>
#include <iostream>
#include <string>

using namespace secure6502;

namespace {

constexpr int kSkipCode = 77; // Debe coincidir con SKIP_RETURN_CODE en CMakeLists.txt

void printState(const CPU& cpu) {
    const Registers& r = cpu.registers();
    std::cerr << std::hex << std::uppercase << std::setfill('0')
              << "        PC=$" << std::setw(4) << r.PC
              << " A=$" << std::setw(2) << static_cast<int>(r.A)
              << " X=$" << std::setw(2) << static_cast<int>(r.X)
              << " Y=$" << std::setw(2) << static_cast<int>(r.Y)
              << " SP=$" << std::setw(2) << static_cast<int>(r.SP)
              << " P=$" << std::setw(2) << static_cast<int>(r.P) << std::dec << "\n";
}

} // namespace

int main() {
    MemorySystem mem;
    CPU cpu(mem);

    const std::string rom_path = "tests/roms/6502_functional_test.bin";
    if (!mem.loadBinary(rom_path, 0x0000)) {
        std::cout << "[SKIP] ROM externa no encontrada en '" << rom_path
                  << "'. Coloque el binario de 64 KB para ejecutar la certificacion completa.\n";
        return kSkipCode; // CTest lo reporta como "Skipped", no como "Passed"
    }

    // La suite de Klaus Dormann inicia en $0400 y atrapa la ejecucion en $3469 al pasar todo
    mem.setResetVector(0x0400);
    cpu.reset();

    const uint64_t max_instructions = 100000000;
    uint64_t executed = 0;

    try {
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
                }
                std::cerr << "[ERROR] Trampa de fallo detectada en PC=0x"
                          << std::hex << std::uppercase << prev_pc << std::dec
                          << " tras " << executed << " instrucciones.\n"
                          << "        Busque esa direccion en 6502_functional_test.lst\n";
                printState(cpu);
                return 1;
            }
        }
    } catch (const std::exception& ex) {
        std::cerr << "[ERROR] Excepcion durante la ejecucion: " << ex.what() << "\n";
        printState(cpu);
        return 1;
    }

    std::cerr << "[ERROR] Limite de instrucciones excedido sin alcanzar direccion de trampa.\n";
    printState(cpu);
    return 1;
}