#include "core/CPU.hpp"
#include "memory/MemorySystem.hpp"
#include <cassert>
#include <iostream>

using namespace secure6502;

void testRomProtection() {
    MemorySystem mem;
    mem.loadBytes(0x8000, {0xEA, 0x42});
    mem.setRegionType(0x8000, 0xFFFF, MemoryRegionType::ROM);

    // Intento de escritura por el bus debe ser ignorado en ROM
    mem.write(0x8001, 0x99);
    assert(mem.read(0x8001) == 0x42);

    // Escritura en RAM sí debe funcionar
    mem.write(0x0200, 0x77);
    assert(mem.read(0x0200) == 0x77);
    std::cout << "[OK] Proteccion RAM/ROM verificada\n";
}

void testZeroPageWrapAround() {
    MemorySystem mem;
    CPU cpu(mem);

    mem.loadBytes(0xFFFC, {0x00, 0x80}); // Reset -> $8000
    mem.write(0x0001, 0xAB);             // Dato esperado en $0001
    mem.write(0x0101, 0xCD);             // Trampa en $0101 (no debe leerse)

    // LDX #$02; LDA $FF,X -> ($FF + $02) & 0xFF = $01
    mem.loadBytes(0x8000, {
        0xA2, 0x02,
        0xB5, 0xFF
    });

    cpu.reset();
    cpu.step(); // LDX #$02
    cpu.step(); // LDA $FF,X

    assert(cpu.registers().A == 0xAB);
    std::cout << "[OK] Wrap-around en Pagina Cero (ZPX) verificado\n";
}

void testPageCrossPenalty() {
    MemorySystem mem;
    CPU cpu(mem);

    mem.loadBytes(0xFFFC, {0x00, 0x80});
    mem.write(0x2101, 0x55);

    // LDX #$02 (2 ciclos); LDA $20FF,X (4 base + 1 cruce de pagina = 5 ciclos)
    mem.loadBytes(0x8000, {
        0xA2, 0x02,
        0xBD, 0xFF, 0x20
    });

    cpu.reset(); // 7 ciclos
    cpu.step();  // +2 = 9 ciclos
    uint64_t before = cpu.totalCycles();
    cpu.step();  // +5 = 14 ciclos
    uint64_t elapsed = cpu.totalCycles() - before;

    assert(cpu.registers().A == 0x55);
    assert(elapsed == 5);
    std::cout << "[OK] Penalizacion +1 ciclo por cruce de pagina (ABX) verificada\n";
}

void testIndirectJmpPageBug() {
    MemorySystem mem;
    CPU cpu(mem);

    mem.loadBytes(0xFFFC, {0x00, 0x80});
    mem.write(0x30FF, 0x34); // Byte bajo del destino
    mem.write(0x3000, 0x12); // Byte alto (bug NMOS: lee de $3000)
    mem.write(0x3100, 0x99); // Byte alto erroneo si cruzara pagina

    // JMP ($30FF) -> debe saltar a $1234
    mem.loadBytes(0x8000, {0x6C, 0xFF, 0x30});

    cpu.reset();
    cpu.step();

    assert(cpu.registers().PC == 0x1234);
    std::cout << "[OK] Bug de hardware JMP ($xxFF) del NMOS 6502 verificado\n";
}

int main() {
    testRomProtection();
    testZeroPageWrapAround();
    testPageCrossPenalty();
    testIndirectJmpPageBug();
    std::cout << "Todas las pruebas de memoria y direccionamiento pasaron.\n";
    return 0;
}