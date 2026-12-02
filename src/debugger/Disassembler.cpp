#include "debugger/Disassembler.hpp"
#include <cstdio>

namespace secure6502 {

Disassembler::Disassembler(const MemorySystem& memory, const std::array<Instruction, 256>& lookup)
    : memory_(memory), lookup_(lookup) {}

uint8_t Disassembler::peek(uint16_t address) const {
    return const_cast<MemorySystem&>(memory_).read(address);
}

DisassembledInstruction Disassembler::disassembleAt(uint16_t address) const {
    uint8_t opcode = peek(address);
    const Instruction& inst = lookup_[opcode];

    std::vector<uint8_t> bytes = {opcode};
    char operand_buf[32] = {0};

    auto readOp8 = [&](uint16_t offset) -> uint8_t {
        uint8_t b = peek(static_cast<uint16_t>(address + offset));
        bytes.push_back(b);
        return b;
    };

    auto readOp16 = [&]() -> uint16_t {
        uint8_t lo = readOp8(1);
        uint8_t hi = readOp8(2);
        return static_cast<uint16_t>((hi << 8) | lo);
    };

    switch (inst.mode) {
        case AddrMode::IMP:
            std::snprintf(operand_buf, sizeof(operand_buf), "%s", inst.mnemonic);
            break;
        case AddrMode::ACC:
            std::snprintf(operand_buf, sizeof(operand_buf), "%s A", inst.mnemonic);
            break;
        case AddrMode::IMM: {
            uint8_t val = readOp8(1);
            std::snprintf(operand_buf, sizeof(operand_buf), "%s #$%02X", inst.mnemonic, val);
            break;
        }
        case AddrMode::ZP0: {
            uint8_t zp = readOp8(1);
            std::snprintf(operand_buf, sizeof(operand_buf), "%s $%02X", inst.mnemonic, zp);
            break;
        }
        case AddrMode::ZPX: {
            uint8_t zp = readOp8(1);
            std::snprintf(operand_buf, sizeof(operand_buf), "%s $%02X,X", inst.mnemonic, zp);
            break;
        }
        case AddrMode::ZPY: {
            uint8_t zp = readOp8(1);
            std::snprintf(operand_buf, sizeof(operand_buf), "%s $%02X,Y", inst.mnemonic, zp);
            break;
        }
        case AddrMode::REL: {
            int8_t rel = static_cast<int8_t>(readOp8(1));
            uint16_t target = static_cast<uint16_t>(address + 2 + rel);
            std::snprintf(operand_buf, sizeof(operand_buf), "%s $%04X", inst.mnemonic, target);
            break;
        }
        case AddrMode::ABS: {
            uint16_t abs = readOp16();
            std::snprintf(operand_buf, sizeof(operand_buf), "%s $%04X", inst.mnemonic, abs);
            break;
        }
        case AddrMode::ABX: {
            uint16_t abs = readOp16();
            std::snprintf(operand_buf, sizeof(operand_buf), "%s $%04X,X", inst.mnemonic, abs);
            break;
        }
        case AddrMode::ABY: {
            uint16_t abs = readOp16();
            std::snprintf(operand_buf, sizeof(operand_buf), "%s $%04X,Y", inst.mnemonic, abs);
            break;
        }
        case AddrMode::IND: {
            uint16_t ind = readOp16();
            std::snprintf(operand_buf, sizeof(operand_buf), "%s ($%04X)", inst.mnemonic, ind);
            break;
        }
        case AddrMode::IZX: {
            uint8_t zp = readOp8(1);
            std::snprintf(operand_buf, sizeof(operand_buf), "%s ($%02X,X)", inst.mnemonic, zp);
            break;
        }
        case AddrMode::IZY: {
            uint8_t zp = readOp8(1);
            std::snprintf(operand_buf, sizeof(operand_buf), "%s ($%02X),Y", inst.mnemonic, zp);
            break;
        }
    }

    std::string hex_str;
    for (size_t i = 0; i < bytes.size(); ++i) {
        char b_buf[4];
        std::snprintf(b_buf, sizeof(b_buf), "%s%02X", (i > 0 ? " " : ""), bytes[i]);
        hex_str += b_buf;
    }

    return DisassembledInstruction{address, bytes, hex_str, operand_buf};
}

std::vector<DisassembledInstruction> Disassembler::disassembleRange(uint16_t start_address, size_t count) const {
    std::vector<DisassembledInstruction> result;
    result.reserve(count);

    uint32_t current = start_address;
    for (size_t i = 0; i < count && current <= 0xFFFF; ++i) {
        DisassembledInstruction item = disassembleAt(static_cast<uint16_t>(current));
        current += static_cast<uint32_t>(item.bytes.size());
        result.push_back(std::move(item));
    }

    return result;
}

} // namespace secure6502
