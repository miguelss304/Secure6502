#pragma once
#include "core/Instruction.hpp"
#include "memory/MemorySystem.hpp"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace secure6502 {

struct DisassembledInstruction {
    uint16_t address;
    std::vector<uint8_t> bytes;
    std::string hex_bytes;   // Ej: "8D 00 D0"
    std::string disassembly; // Ej: "STA $D000"
};

class Disassembler {
public:
    Disassembler(const MemorySystem& memory, const std::array<Instruction, 256>& lookup);

    DisassembledInstruction disassembleAt(uint16_t address) const;
    std::vector<DisassembledInstruction> disassembleRange(uint16_t start_address, size_t count) const;

private:
    const MemorySystem& memory_;
    const std::array<Instruction, 256>& lookup_;

    uint8_t peek(uint16_t address) const;
};

} // namespace secure6502
