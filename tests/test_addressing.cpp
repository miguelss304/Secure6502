#include "core/CPU.hpp"
#include "memory/MemorySystem.hpp"
#include <cassert>
#include <iostream>
#include <vector>

using namespace secure6502;

namespace {

// Ejecuta un step() y devuelve los ciclos que consumio
uint64_t stepCycles(CPU& cpu) {
    uint64_t before = cpu.totalCycles();
    cpu.step();
    return cpu.totalCycles() - before;
}

struct BranchResult {
    uint16_t pc;
    uint64_t cycles;
};

// Ejecuta una sola instruccion cargada en 'start' tras un reset (P=$24: Z=0, C=0, N=0)
BranchResult runOne(uint16_t start, const std::vector<uint8_t>& code) {
    MemorySystem mem;
    CPU cpu(mem);
    mem.setResetVector(start);
    mem.loadBytes(start, code);
    cpu.reset();
    uint64_t cycles = stepCycles(cpu);
    return {cpu.registers().PC, cycles};
}

} // namespace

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

void testPageCrossAbsY() {
    MemorySystem mem;
    CPU cpu(mem);

    mem.setResetVector(0x8000);
    mem.write(0x2101, 0x66);
    mem.write(0x2002, 0x77);

    // LDY #$02; LDA $20FF,Y (cruza: 5 ciclos); LDA $2000,Y (no cruza: 4 ciclos)
    mem.loadBytes(0x8000, {
        0xA0, 0x02,
        0xB9, 0xFF, 0x20,
        0xB9, 0x00, 0x20
    });

    cpu.reset();
    cpu.step(); // LDY #$02

    assert(stepCycles(cpu) == 5);
    assert(cpu.registers().A == 0x66);

    assert(stepCycles(cpu) == 4);
    assert(cpu.registers().A == 0x77);
    std::cout << "[OK] Penalizacion por cruce de pagina (ABY) verificada\n";
}

void testIndirectYPageCross() {
    MemorySystem mem;
    CPU cpu(mem);

    mem.setResetVector(0x8000);
    // Puntero en $40/$41 -> base $20FF ; puntero en $42/$43 -> base $2000
    mem.write(0x0040, 0xFF);
    mem.write(0x0041, 0x20);
    mem.write(0x0042, 0x00);
    mem.write(0x0043, 0x20);
    mem.write(0x2100, 0x33); // $20FF + 1 (cruza pagina)
    mem.write(0x2001, 0x44); // $2000 + 1 (no cruza)

    // LDY #$01; LDA ($40),Y (5+1 ciclos); LDA ($42),Y (5 ciclos)
    mem.loadBytes(0x8000, {
        0xA0, 0x01,
        0xB1, 0x40,
        0xB1, 0x42
    });

    cpu.reset();
    cpu.step(); // LDY #$01

    assert(stepCycles(cpu) == 6);
    assert(cpu.registers().A == 0x33);

    assert(stepCycles(cpu) == 5);
    assert(cpu.registers().A == 0x44);
    std::cout << "[OK] Penalizacion por cruce de pagina (IZY) verificada\n";
}

void testIndirectXZeroPageWrap() {
    MemorySystem mem;
    CPU cpu(mem);

    mem.setResetVector(0x8000);
    // ($FE,X) con X=1 -> puntero en $FF; el byte alto se lee de $00 (wrap), no de $0100
    mem.write(0x00FF, 0x00);
    mem.write(0x0000, 0x30);
    mem.write(0x0100, 0x99); // Trampa: si no hubiera wrap, el destino seria $9900
    mem.write(0x3000, 0x5A);

    // LDX #$01; LDA ($FE,X)
    mem.loadBytes(0x8000, {0xA2, 0x01, 0xA1, 0xFE});

    cpu.reset();
    cpu.step(); // LDX #$01
    assert(stepCycles(cpu) == 6);
    assert(cpu.registers().A == 0x5A);
    std::cout << "[OK] Wrap-around en Pagina Cero (IZX) verificado\n";
}

void testStoresHaveNoPagePenalty() {
    MemorySystem mem;
    CPU cpu(mem);

    mem.setResetVector(0x8000);
    mem.write(0x0040, 0xFF);
    mem.write(0x0041, 0x20);

    // LDX #$02; LDA #$5A; STA $20FF,X (siempre 5); LDY #$01; STA ($40),Y (siempre 6)
    mem.loadBytes(0x8000, {
        0xA2, 0x02,
        0xA9, 0x5A,
        0x9D, 0xFF, 0x20,
        0xA0, 0x01,
        0x91, 0x40
    });

    cpu.reset();
    cpu.step(); // LDX
    cpu.step(); // LDA

    assert(stepCycles(cpu) == 5); // STA ABX cruzando pagina: sin ciclo extra
    assert(mem.read(0x2101) == 0x5A);

    cpu.step(); // LDY
    assert(stepCycles(cpu) == 6); // STA IZY cruzando pagina: sin ciclo extra
    assert(mem.read(0x2100) == 0x5A);
    std::cout << "[OK] Las escrituras (STA) no pagan penalizacion por cruce de pagina\n";
}

void testBranchCycles() {
    // BNE tomado, misma pagina: 3 ciclos
    BranchResult r = runOne(0x8000, {0xD0, 0x02});
    assert(r.pc == 0x8004);
    assert(r.cycles == 3);

    // BEQ no tomado (Z=0): 2 ciclos, PC pasa de largo
    r = runOne(0x8000, {0xF0, 0x02});
    assert(r.pc == 0x8002);
    assert(r.cycles == 2);

    // BNE tomado cruzando pagina hacia adelante: $80FF + 4 = $8103 -> 4 ciclos
    r = runOne(0x80FD, {0xD0, 0x04});
    assert(r.pc == 0x8103);
    assert(r.cycles == 4);

    // BNE tomado cruzando pagina hacia atras: $8102 - 4 = $80FE -> 4 ciclos
    r = runOne(0x8100, {0xD0, 0xFC});
    assert(r.pc == 0x80FE);
    assert(r.cycles == 4);

    // Desplazamiento negativo en la misma pagina: BNE $FE salta a si mismo (-2)
    r = runOne(0x8000, {0xD0, 0xFE});
    assert(r.pc == 0x8000);
    assert(r.cycles == 3);
    std::cout << "[OK] Ciclos de ramas (tomada / no tomada / cruce de pagina / offset negativo) verificados\n";
}

int main() {
    testRomProtection();
    testZeroPageWrapAround();
    testPageCrossPenalty();
    testIndirectJmpPageBug();
    testPageCrossAbsY();
    testIndirectYPageCross();
    testIndirectXZeroPageWrap();
    testStoresHaveNoPagePenalty();
    testBranchCycles();
    std::cout << "Todas las pruebas de memoria y direccionamiento pasaron.\n";
    return 0;
}