#include "core/CPU.hpp"
#include "memory/MemorySystem.hpp"
#include <cassert>
#include <iostream>

using namespace secure6502;

void testBinaryOverflow() {
    MemorySystem mem;
    CPU cpu(mem);

    mem.setResetVector(0x8000);
    // CLC; LDA #$7F; ADC #$01 (127 + 1 = -128 -> V=1, N=1, C=0)
    // SEC; SBC #$01 (-128 - 1 = +127 -> V=1, N=0, C=1)
    mem.loadProgram(0x8000, {
        0x18,
        0xA9, 0x7F,
        0x69, 0x01,
        0x38,
        0xE9, 0x01
    });

    cpu.reset();
    cpu.step(); // CLC
    cpu.step(); // LDA #$7F
    cpu.step(); // ADC #$01

    assert(cpu.registers().A == 0x80);
    assert(cpu.registers().getFlag(StatusFlag::V) == true);
    assert(cpu.registers().getFlag(StatusFlag::N) == true);
    assert(cpu.registers().getFlag(StatusFlag::C) == false);

    cpu.step(); // SEC
    cpu.step(); // SBC #$01

    assert(cpu.registers().A == 0x7F);
    assert(cpu.registers().getFlag(StatusFlag::V) == true);
    assert(cpu.registers().getFlag(StatusFlag::N) == false);
    assert(cpu.registers().getFlag(StatusFlag::C) == true);
    std::cout << "[OK] Desbordamiento con signo (V) en ADC/SBC verificado\n";
}

void testBinaryCarryAndZero() {
    MemorySystem mem;
    CPU cpu(mem);

    mem.setResetVector(0x8000);
    // CLC; LDA #$FF; ADC #$01 -> A=$00, C=1, Z=1, V=0, N=0 (-1 + 1, sin desbordamiento con signo)
    // CLC; LDA #$80; ADC #$80 -> A=$00, C=1, Z=1, V=1 (-128 + -128)
    mem.loadProgram(0x8000, {
        0x18, 0xA9, 0xFF, 0x69, 0x01,
        0x18, 0xA9, 0x80, 0x69, 0x80
    });

    cpu.reset();
    cpu.step(); cpu.step(); cpu.step();
    assert(cpu.registers().A == 0x00);
    assert(cpu.registers().getFlag(StatusFlag::C) == true);
    assert(cpu.registers().getFlag(StatusFlag::Z) == true);
    assert(cpu.registers().getFlag(StatusFlag::V) == false);
    assert(cpu.registers().getFlag(StatusFlag::N) == false);

    cpu.step(); cpu.step(); cpu.step();
    assert(cpu.registers().A == 0x00);
    assert(cpu.registers().getFlag(StatusFlag::C) == true);
    assert(cpu.registers().getFlag(StatusFlag::Z) == true);
    assert(cpu.registers().getFlag(StatusFlag::V) == true);
    std::cout << "[OK] Acarreo (C) y cero (Z) en ADC binario verificados\n";
}

void testDecimalModeBCD() {
    MemorySystem mem;
    CPU cpu(mem);

    mem.setResetVector(0x8000);
    // SED; CLC; LDA #$58; ADC #$46 -> BCD 58 + 46 = 104 (A=0x04, C=1)
    // SEC; LDA #$20; SBC #$01      -> BCD 20 - 01 = 19  (A=0x19, C=1)
    // CLD
    mem.loadProgram(0x8000, {
        0xF8,
        0x18,
        0xA9, 0x58,
        0x69, 0x46,
        0x38,
        0xA9, 0x20,
        0xE9, 0x01,
        0xD8
    });

    cpu.reset();
    cpu.step(); // SED
    cpu.step(); // CLC
    cpu.step(); // LDA #$58
    cpu.step(); // ADC #$46

    assert(cpu.registers().A == 0x04);
    assert(cpu.registers().getFlag(StatusFlag::C) == true);

    cpu.step(); // SEC
    cpu.step(); // LDA #$20
    cpu.step(); // SBC #$01
    cpu.step(); // CLD

    assert(cpu.registers().A == 0x19);
    assert(cpu.registers().getFlag(StatusFlag::C) == true);
    assert(cpu.registers().getFlag(StatusFlag::D) == false);
    std::cout << "[OK] Modo decimal BCD (ADC/SBC) verificado\n";
}

void testDecimalEdgeCases() {
    MemorySystem mem;
    CPU cpu(mem);

    mem.setResetVector(0x8000);
    // SED
    // CLC; LDA #$09; ADC #$01 -> $10, C=0 (acarreo entre nibbles)
    // CLC; LDA #$99; ADC #$01 -> $00, C=1 (desborde BCD completo)
    // SEC; LDA #$00; SBC #$01 -> $99, C=0 (prestamo BCD completo)
    mem.loadProgram(0x8000, {
        0xF8,
        0x18, 0xA9, 0x09, 0x69, 0x01,
        0x18, 0xA9, 0x99, 0x69, 0x01,
        0x38, 0xA9, 0x00, 0xE9, 0x01
    });

    cpu.reset();
    cpu.step(); // SED

    cpu.step(); cpu.step(); cpu.step(); // CLC; LDA #$09; ADC #$01
    assert(cpu.registers().A == 0x10);
    assert(cpu.registers().getFlag(StatusFlag::C) == false);

    cpu.step(); cpu.step(); cpu.step(); // CLC; LDA #$99; ADC #$01
    assert(cpu.registers().A == 0x00);
    assert(cpu.registers().getFlag(StatusFlag::C) == true);

    cpu.step(); cpu.step(); cpu.step(); // SEC; LDA #$00; SBC #$01
    assert(cpu.registers().A == 0x99);
    assert(cpu.registers().getFlag(StatusFlag::C) == false);
    std::cout << "[OK] Casos limite BCD ($09+$01, $99+$01, $00-$01) verificados\n";
}

void testBitAndRotations() {
    MemorySystem mem;
    CPU cpu(mem);

    mem.setResetVector(0x8000);
    mem.write(0x0010, 0xC0); // Bits 7 y 6 en 1

    // LDA #$0F; BIT $10 -> Z=1, N=1, V=1
    // SEC; LDA #$81; ROL A -> A=0x03, C=1
    // ROR A -> A=0x81, C=1
    mem.loadProgram(0x8000, {
        0xA9, 0x0F,
        0x24, 0x10,
        0x38,
        0xA9, 0x81,
        0x2A,
        0x6A
    });

    cpu.reset();
    cpu.step(); // LDA #$0F
    cpu.step(); // BIT $10
    assert(cpu.registers().getFlag(StatusFlag::Z) == true);
    assert(cpu.registers().getFlag(StatusFlag::N) == true);
    assert(cpu.registers().getFlag(StatusFlag::V) == true);

    cpu.step(); // SEC
    cpu.step(); // LDA #$81
    cpu.step(); // ROL A
    assert(cpu.registers().A == 0x03);
    assert(cpu.registers().getFlag(StatusFlag::C) == true);

    cpu.step(); // ROR A
    assert(cpu.registers().A == 0x81);
    assert(cpu.registers().getFlag(StatusFlag::C) == true);
    std::cout << "[OK] Instrucciones BIT, ROL y ROR verificadas\n";
}

void testShiftsOnMemory() {
    MemorySystem mem;
    CPU cpu(mem);

    mem.setResetVector(0x8000);
    mem.write(0x0010, 0x81);
    mem.write(0x0011, 0x01);
    mem.write(0x0300, 0x03);
    mem.write(0x0301, 0x80);

    // ASL $10    : $81 -> $02, C=1                 (ZP0, 5 ciclos)
    // LSR $0300  : $03 -> $01, C=1                 (ABS, 6 ciclos)
    // CLC; ROL $0301 : $80 -> $00, C=1, Z=1
    // ROR $11    : $01 con C=1 -> $80, C=1, N=1
    mem.loadProgram(0x8000, {
        0x06, 0x10,
        0x4E, 0x00, 0x03,
        0x18,
        0x2E, 0x01, 0x03,
        0x66, 0x11
    });

    cpu.reset();

    uint64_t before = cpu.totalCycles();
    cpu.step(); // ASL $10
    assert(mem.read(0x0010) == 0x02);
    assert(cpu.registers().getFlag(StatusFlag::C) == true);
    assert(cpu.registers().getFlag(StatusFlag::N) == false);
    assert(cpu.totalCycles() - before == 5);

    before = cpu.totalCycles();
    cpu.step(); // LSR $0300
    assert(mem.read(0x0300) == 0x01);
    assert(cpu.registers().getFlag(StatusFlag::C) == true);
    assert(cpu.totalCycles() - before == 6);

    cpu.step(); // CLC
    cpu.step(); // ROL $0301
    assert(mem.read(0x0301) == 0x00);
    assert(cpu.registers().getFlag(StatusFlag::C) == true);
    assert(cpu.registers().getFlag(StatusFlag::Z) == true);

    cpu.step(); // ROR $11 (entra el carry por el bit 7)
    assert(mem.read(0x0011) == 0x80);
    assert(cpu.registers().getFlag(StatusFlag::C) == true);
    assert(cpu.registers().getFlag(StatusFlag::N) == true);
    std::cout << "[OK] ASL/LSR/ROL/ROR sobre memoria (ZP0, ABS) verificados\n";
}

void testCompare() {
    MemorySystem mem;
    CPU cpu(mem);

    mem.setResetVector(0x8000);
    // LDA #$40; CMP #$40; CMP #$41; CMP #$3F
    mem.loadProgram(0x8000, {0xA9, 0x40, 0xC9, 0x40, 0xC9, 0x41, 0xC9, 0x3F});

    cpu.reset();
    cpu.step(); // LDA #$40

    cpu.step(); // CMP #$40 -> igual
    assert(cpu.registers().getFlag(StatusFlag::Z) == true);
    assert(cpu.registers().getFlag(StatusFlag::C) == true);
    assert(cpu.registers().getFlag(StatusFlag::N) == false);

    cpu.step(); // CMP #$41 -> menor
    assert(cpu.registers().getFlag(StatusFlag::Z) == false);
    assert(cpu.registers().getFlag(StatusFlag::C) == false);
    assert(cpu.registers().getFlag(StatusFlag::N) == true);

    cpu.step(); // CMP #$3F -> mayor
    assert(cpu.registers().getFlag(StatusFlag::Z) == false);
    assert(cpu.registers().getFlag(StatusFlag::C) == true);
    assert(cpu.registers().getFlag(StatusFlag::N) == false);
    assert(cpu.registers().A == 0x40); // CMP no modifica A
    std::cout << "[OK] CMP (igual / menor / mayor) verificado\n";
}

void testIncDecMemory() {
    MemorySystem mem;
    CPU cpu(mem);

    mem.setResetVector(0x8000);
    mem.write(0x0010, 0xFF);
    // INC $10; DEC $10; DEC $10
    mem.loadProgram(0x8000, {0xE6, 0x10, 0xC6, 0x10, 0xC6, 0x10});

    cpu.reset();
    cpu.step(); // INC -> $00
    assert(mem.read(0x0010) == 0x00);
    assert(cpu.registers().getFlag(StatusFlag::Z) == true);
    assert(cpu.registers().getFlag(StatusFlag::N) == false);

    cpu.step(); // DEC -> $FF
    assert(mem.read(0x0010) == 0xFF);
    assert(cpu.registers().getFlag(StatusFlag::Z) == false);
    assert(cpu.registers().getFlag(StatusFlag::N) == true);

    cpu.step(); // DEC -> $FE
    assert(mem.read(0x0010) == 0xFE);
    std::cout << "[OK] INC/DEC en memoria con wrap-around y banderas verificados\n";
}

int main() {
    testBinaryOverflow();
    testBinaryCarryAndZero();
    testDecimalModeBCD();
    testDecimalEdgeCases();
    testBitAndRotations();
    testShiftsOnMemory();
    testCompare();
    testIncDecMemory();
    std::cout << "Todas las pruebas de ALU y banderas pasaron.\n";
    return 0;
}