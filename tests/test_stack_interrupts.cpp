#include "core/CPU.hpp"
#include "memory/MemorySystem.hpp"
#include <cassert>
#include <iostream>

using namespace secure6502;

void testJsrRts() {
    MemorySystem mem;
    CPU cpu(mem);

    mem.setResetVector(0x8000);
    // $8000: JSR $8010 ; $8003: LDA #$99
    // $8010: RTS
    mem.loadProgram(0x8000, {0x20, 0x10, 0x80, 0xA9, 0x99});
    mem.loadProgram(0x8010, {0x60});

    cpu.reset();
    assert(cpu.registers().SP == 0xFD);

    uint64_t before = cpu.totalCycles();
    cpu.step(); // JSR $8010
    assert(cpu.registers().PC == 0x8010);
    assert(cpu.registers().SP == 0xFB);
    // JSR apila PC-1 (= $8002, ultimo byte de la instruccion): primero el alto, luego el bajo
    assert(mem.read(0x01FD) == 0x80);
    assert(mem.read(0x01FC) == 0x02);
    assert(cpu.totalCycles() - before == 6);

    before = cpu.totalCycles();
    cpu.step(); // RTS -> retoma en (PC apilado + 1) = $8003
    assert(cpu.registers().PC == 0x8003);
    assert(cpu.registers().SP == 0xFD);
    assert(cpu.totalCycles() - before == 6);

    cpu.step(); // LDA #$99 (instruccion posterior al JSR)
    assert(cpu.registers().A == 0x99);
    std::cout << "[OK] JSR apila PC-1 y RTS retoma en PC+1\n";
}

void testNestedSubroutines() {
    MemorySystem mem;
    CPU cpu(mem);

    mem.setResetVector(0x8000);
    mem.loadProgram(0x8000, {0x20, 0x10, 0x80, 0xEA}); // JSR $8010; NOP
    mem.loadProgram(0x8010, {0x20, 0x20, 0x80, 0x60}); // JSR $8020; RTS
    mem.loadProgram(0x8020, {0xA2, 0x07, 0x60});       // LDX #$07; RTS

    cpu.reset();
    cpu.step(); // JSR $8010
    cpu.step(); // JSR $8020
    assert(cpu.registers().SP == 0xF9);
    assert(cpu.registers().PC == 0x8020);

    cpu.step(); // LDX #$07
    cpu.step(); // RTS -> $8013
    assert(cpu.registers().PC == 0x8013);
    cpu.step(); // RTS -> $8003
    assert(cpu.registers().PC == 0x8003);
    assert(cpu.registers().SP == 0xFD);
    assert(cpu.registers().X == 0x07);
    std::cout << "[OK] Subrutinas anidadas (JSR/RTS) verificadas\n";
}

void testPhpPlp() {
    MemorySystem mem;
    CPU cpu(mem);

    mem.setResetVector(0x8000);
    // SEC; PHP; CLC; PLP
    mem.loadProgram(0x8000, {0x38, 0x08, 0x18, 0x28});

    cpu.reset(); // P = $24
    cpu.step();  // SEC -> P = $25
    cpu.step();  // PHP
    assert(cpu.registers().SP == 0xFC);
    assert(mem.read(0x01FD) == 0x35); // $25 | $30: B y U en 1 al apilar

    cpu.step(); // CLC
    assert(cpu.registers().getFlag(StatusFlag::C) == false);

    cpu.step(); // PLP
    assert(cpu.registers().SP == 0xFD);
    assert(cpu.registers().getFlag(StatusFlag::C) == true);   // restaurada
    assert(cpu.registers().getFlag(StatusFlag::B) == false);  // B ignorado al desapilar
    assert(cpu.registers().getFlag(StatusFlag::U) == true);
    std::cout << "[OK] PHP marca B/U y PLP ignora B\n";
}

void testPhaPla() {
    MemorySystem mem;
    CPU cpu(mem);

    mem.setResetVector(0x8000);
    // LDA #$80; PHA; LDA #$00; PLA
    mem.loadProgram(0x8000, {0xA9, 0x80, 0x48, 0xA9, 0x00, 0x68});

    cpu.reset();
    cpu.step(); // LDA #$80
    cpu.step(); // PHA
    assert(mem.read(0x01FD) == 0x80);
    cpu.step(); // LDA #$00 -> Z=1
    assert(cpu.registers().getFlag(StatusFlag::Z) == true);
    cpu.step(); // PLA -> A=$80, N=1, Z=0
    assert(cpu.registers().A == 0x80);
    assert(cpu.registers().getFlag(StatusFlag::N) == true);
    assert(cpu.registers().getFlag(StatusFlag::Z) == false);
    assert(cpu.registers().SP == 0xFD);
    std::cout << "[OK] PHA/PLA con actualizacion de banderas N/Z verificados\n";
}

void testTxsTsx() {
    MemorySystem mem;
    CPU cpu(mem);

    mem.setResetVector(0x8000);
    // LDX #$F0; TXS; LDX #$00; TSX
    mem.loadProgram(0x8000, {0xA2, 0xF0, 0x9A, 0xA2, 0x00, 0xBA});

    cpu.reset();
    cpu.step(); // LDX #$F0 -> N=1
    cpu.step(); // TXS
    assert(cpu.registers().SP == 0xF0);
    assert(cpu.registers().getFlag(StatusFlag::N) == true); // TXS no toca banderas

    cpu.step(); // LDX #$00
    cpu.step(); // TSX
    assert(cpu.registers().X == 0xF0);
    assert(cpu.registers().getFlag(StatusFlag::N) == true);
    assert(cpu.registers().getFlag(StatusFlag::Z) == false);
    std::cout << "[OK] TXS (sin banderas) y TSX (con N/Z) verificados\n";
}

void testIrqMaskedAndAccepted() {
    MemorySystem mem;
    CPU cpu(mem);

    mem.setResetVector(0x8000);
    mem.loadBytes(0xFFFE, {0x00, 0x90}); // Vector IRQ -> $9000
    mem.loadProgram(0x8000, {0x58, 0xEA}); // CLI; NOP

    cpu.reset();
    assert(cpu.registers().getFlag(StatusFlag::I) == true);

    // Con I=1 la IRQ se ignora por completo
    uint64_t cycles_before = cpu.totalCycles();
    cpu.irq();
    assert(cpu.registers().PC == 0x8000);
    assert(cpu.registers().SP == 0xFD);
    assert(cpu.totalCycles() == cycles_before);

    cpu.step(); // CLI
    assert(cpu.registers().getFlag(StatusFlag::I) == false);
    assert(cpu.registers().PC == 0x8001);

    cycles_before = cpu.totalCycles();
    cpu.irq();
    assert(cpu.registers().PC == 0x9000);
    assert(cpu.registers().SP == 0xFA);
    assert(mem.read(0x01FD) == 0x80); // PC alto
    assert(mem.read(0x01FC) == 0x01); // PC bajo
    uint8_t pushed_p = mem.read(0x01FB);
    assert((pushed_p & 0x10) == 0);   // B=0 en interrupciones por hardware
    assert((pushed_p & 0x20) != 0);   // U=1
    assert((pushed_p & 0x04) == 0);   // I estaba en 0 antes de la IRQ
    assert(cpu.registers().getFlag(StatusFlag::I) == true);
    assert(cpu.totalCycles() - cycles_before == 7);
    std::cout << "[OK] IRQ ignorada con I=1 y atendida con I=0\n";
}

void testNmiIgnoresMask() {
    MemorySystem mem;
    CPU cpu(mem);

    mem.setResetVector(0x8000);
    mem.loadBytes(0xFFFA, {0x00, 0xA0}); // Vector NMI -> $A000

    cpu.reset();
    assert(cpu.registers().getFlag(StatusFlag::I) == true);

    uint64_t cycles_before = cpu.totalCycles();
    cpu.nmi(); // Se ejecuta aunque I=1
    assert(cpu.registers().PC == 0xA000);
    assert(cpu.registers().SP == 0xFA);
    assert(mem.read(0x01FD) == 0x80);
    assert(mem.read(0x01FC) == 0x00);
    assert(mem.read(0x01FB) == 0x24); // P=$24 con B=0, U=1
    assert(cpu.totalCycles() - cycles_before == 7);
    std::cout << "[OK] NMI no enmascarable salta a $FFFA-$FFFB\n";
}

void testBrkRtiRoundTrip() {
    MemorySystem mem;
    CPU cpu(mem);

    mem.setResetVector(0x8000);
    mem.loadBytes(0xFFFE, {0x00, 0x90}); // Vector IRQ/BRK -> $9000
    // $8000: CLI; $8001: BRK; $8002: byte de relleno; $8003: LDA #$11
    mem.loadProgram(0x8000, {0x58, 0x00, 0x00, 0xA9, 0x11});
    mem.loadProgram(0x9000, {0x40}); // RTI

    cpu.reset();
    cpu.step(); // CLI -> P=$20
    assert(cpu.registers().getFlag(StatusFlag::I) == false);

    uint64_t before = cpu.totalCycles();
    cpu.step(); // BRK
    assert(cpu.registers().PC == 0x9000);
    assert(cpu.registers().SP == 0xFA);
    assert(mem.read(0x01FD) == 0x80); // Retorno = $8003 (salta el byte de relleno)
    assert(mem.read(0x01FC) == 0x03);
    assert((mem.read(0x01FB) & 0x30) == 0x30); // B y U en 1 al apilar
    assert(cpu.registers().getFlag(StatusFlag::I) == true);
    assert(cpu.totalCycles() - before == 7);

    before = cpu.totalCycles();
    cpu.step(); // RTI
    assert(cpu.registers().PC == 0x8003);
    assert(cpu.registers().SP == 0xFD);
    assert(cpu.registers().getFlag(StatusFlag::I) == false); // P restaurado
    assert(cpu.registers().getFlag(StatusFlag::B) == false);
    assert(cpu.totalCycles() - before == 6);

    cpu.step(); // LDA #$11
    assert(cpu.registers().A == 0x11);
    std::cout << "[OK] BRK -> vector -> RTI restaura PC y P correctamente\n";
}

void testHaltOnBrk() {
    MemorySystem mem;
    CPU cpu(mem);

    mem.setResetVector(0x8000);
    mem.loadProgram(0x8000, {0x00, 0x00});

    cpu.setHaltOnBrk(true);
    cpu.reset();
    assert(cpu.step() == false); // BRK detiene la CPU
    assert(cpu.step() == false); // y permanece detenida
    assert(cpu.registers().SP == 0xFD); // No apilo nada
    std::cout << "[OK] Modo halt-on-BRK verificado\n";
}

int main() {
    testJsrRts();
    testNestedSubroutines();
    testPhpPlp();
    testPhaPla();
    testTxsTsx();
    testIrqMaskedAndAccepted();
    testNmiIgnoresMask();
    testBrkRtiRoundTrip();
    testHaltOnBrk();
    std::cout << "Todas las pruebas de pila e interrupciones pasaron.\n";
    return 0;
}