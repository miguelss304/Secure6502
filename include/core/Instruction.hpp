#pragma once
#include <cstdint>

namespace secure6502 {

class CPU;

enum class AddrMode {
    IMP, // Implied
    ACC, // Accumulator
    IMM, // Immediate
    ZP0, // Zero Page
    ZPX, // Zero Page, X
    ZPY, // Zero Page, Y
    REL, // Relative (saltos condicionales)
    ABS, // Absolute
    ABX, // Absolute, X
    ABY, // Absolute, Y
    IND, // Indirect (JMP)
    IZX, // (Indirect, X)
    IZY  // (Indirect), Y
};

struct Instruction {
    const char* mnemonic;
    uint8_t (CPU::*operate)();
    uint8_t (CPU::*addrmode)();
    uint8_t cycles;
    AddrMode mode;
};

} // namespace secure6502