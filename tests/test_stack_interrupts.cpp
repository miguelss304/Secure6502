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

int main() {
    testBinaryOverflow();
    testDecimalModeBCD();
    testBitAndRotations();
    std::cout << "Todas las pruebas de ALU y banderas pasaron.\n";
    return 0;
}