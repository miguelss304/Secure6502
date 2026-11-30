#include "core/CPU.hpp"
#include <cstdio>
#include <stdexcept>

namespace secure6502 {

CPU::CPU(IMemoryBus& bus) : bus_(bus) {
    initLookupTable();
}

void CPU::initLookupTable() {
    for (auto& entry : lookup_) {
        entry = {"XXX", &CPU::XXX, &CPU::IMP, 2, AddrMode::IMP};
    }

    // Control básico
    lookup_[0x00] = {"BRK", &CPU::BRK, &CPU::IMP, 7, AddrMode::IMP};
    lookup_[0xEA] = {"NOP", &CPU::NOP, &CPU::IMP, 2, AddrMode::IMP};

    // LDA
    lookup_[0xA9] = {"LDA", &CPU::LDA, &CPU::IMM, 2, AddrMode::IMM};
    lookup_[0xA5] = {"LDA", &CPU::LDA, &CPU::ZP0, 3, AddrMode::ZP0};
    lookup_[0xB5] = {"LDA", &CPU::LDA, &CPU::ZPX, 4, AddrMode::ZPX};
    lookup_[0xAD] = {"LDA", &CPU::LDA, &CPU::ABS, 4, AddrMode::ABS};
    lookup_[0xBD] = {"LDA", &CPU::LDA, &CPU::ABX, 4, AddrMode::ABX};
    lookup_[0xB9] = {"LDA", &CPU::LDA, &CPU::ABY, 4, AddrMode::ABY};
    lookup_[0xA1] = {"LDA", &CPU::LDA, &CPU::IZX, 6, AddrMode::IZX};
    lookup_[0xB1] = {"LDA", &CPU::LDA, &CPU::IZY, 5, AddrMode::IZY};

    // LDX
    lookup_[0xA2] = {"LDX", &CPU::LDX, &CPU::IMM, 2, AddrMode::IMM};
    lookup_[0xA6] = {"LDX", &CPU::LDX, &CPU::ZP0, 3, AddrMode::ZP0};
    lookup_[0xB6] = {"LDX", &CPU::LDX, &CPU::ZPY, 4, AddrMode::ZPY};
    lookup_[0xAE] = {"LDX", &CPU::LDX, &CPU::ABS, 4, AddrMode::ABS};
    lookup_[0xBE] = {"LDX", &CPU::LDX, &CPU::ABY, 4, AddrMode::ABY};

    // LDY
    lookup_[0xA0] = {"LDY", &CPU::LDY, &CPU::IMM, 2, AddrMode::IMM};
    lookup_[0xA4] = {"LDY", &CPU::LDY, &CPU::ZP0, 3, AddrMode::ZP0};
    lookup_[0xB4] = {"LDY", &CPU::LDY, &CPU::ZPX, 4, AddrMode::ZPX};
    lookup_[0xAC] = {"LDY", &CPU::LDY, &CPU::ABS, 4, AddrMode::ABS};
    lookup_[0xBC] = {"LDY", &CPU::LDY, &CPU::ABX, 4, AddrMode::ABX};

    // STA
    lookup_[0x85] = {"STA", &CPU::STA, &CPU::ZP0, 3, AddrMode::ZP0};
    lookup_[0x95] = {"STA", &CPU::STA, &CPU::ZPX, 4, AddrMode::ZPX};
    lookup_[0x8D] = {"STA", &CPU::STA, &CPU::ABS, 4, AddrMode::ABS};
    lookup_[0x9D] = {"STA", &CPU::STA, &CPU::ABX, 5, AddrMode::ABX};
    lookup_[0x99] = {"STA", &CPU::STA, &CPU::ABY, 5, AddrMode::ABY};
    lookup_[0x81] = {"STA", &CPU::STA, &CPU::IZX, 6, AddrMode::IZX};
    lookup_[0x91] = {"STA", &CPU::STA, &CPU::IZY, 6, AddrMode::IZY};

    // STX y STY
    lookup_[0x86] = {"STX", &CPU::STX, &CPU::ZP0, 3, AddrMode::ZP0};
    lookup_[0x96] = {"STX", &CPU::STX, &CPU::ZPY, 4, AddrMode::ZPY};
    lookup_[0x8E] = {"STX", &CPU::STX, &CPU::ABS, 4, AddrMode::ABS};

    lookup_[0x84] = {"STY", &CPU::STY, &CPU::ZP0, 3, AddrMode::ZP0};
    lookup_[0x94] = {"STY", &CPU::STY, &CPU::ZPX, 4, AddrMode::ZPX};
    lookup_[0x8C] = {"STY", &CPU::STY, &CPU::ABS, 4, AddrMode::ABS};

    // Transferencias
    lookup_[0xAA] = {"TAX", &CPU::TAX, &CPU::IMP, 2, AddrMode::IMP};
    lookup_[0xA8] = {"TAY", &CPU::TAY, &CPU::IMP, 2, AddrMode::IMP};
    lookup_[0x8A] = {"TXA", &CPU::TXA, &CPU::IMP, 2, AddrMode::IMP};
    lookup_[0x98] = {"TYA", &CPU::TYA, &CPU::IMP, 2, AddrMode::IMP};
    lookup_[0xBA] = {"TSX", &CPU::TSX, &CPU::IMP, 2, AddrMode::IMP};
    lookup_[0x9A] = {"TXS", &CPU::TXS, &CPU::IMP, 2, AddrMode::IMP};

    // Pila
    lookup_[0x48] = {"PHA", &CPU::PHA, &CPU::IMP, 3, AddrMode::IMP};
    lookup_[0x08] = {"PHP", &CPU::PHP, &CPU::IMP, 3, AddrMode::IMP};
    lookup_[0x68] = {"PLA", &CPU::PLA, &CPU::IMP, 4, AddrMode::IMP};
    lookup_[0x28] = {"PLP", &CPU::PLP, &CPU::IMP, 4, AddrMode::IMP};

    // Banderas
    lookup_[0x18] = {"CLC", &CPU::CLC, &CPU::IMP, 2, AddrMode::IMP};
    lookup_[0x38] = {"SEC", &CPU::SEC, &CPU::IMP, 2, AddrMode::IMP};
    lookup_[0x58] = {"CLI", &CPU::CLI, &CPU::IMP, 2, AddrMode::IMP};
    lookup_[0x78] = {"SEI", &CPU::SEI, &CPU::IMP, 2, AddrMode::IMP};
    lookup_[0xB8] = {"CLV", &CPU::CLV, &CPU::IMP, 2, AddrMode::IMP};
    lookup_[0xD8] = {"CLD", &CPU::CLD, &CPU::IMP, 2, AddrMode::IMP};
    lookup_[0xF8] = {"SED", &CPU::SED, &CPU::IMP, 2, AddrMode::IMP};

    // ADC (temporal hasta Paso 3)
    lookup_[0x69] = {"ADC", &CPU::ADC, &CPU::IMM, 2, AddrMode::IMM};
    lookup_[0x65] = {"ADC", &CPU::ADC, &CPU::ZP0, 3, AddrMode::ZP0};
    lookup_[0x75] = {"ADC", &CPU::ADC, &CPU::ZPX, 4, AddrMode::ZPX};
    lookup_[0x6D] = {"ADC", &CPU::ADC, &CPU::ABS, 4, AddrMode::ABS};
    lookup_[0x7D] = {"ADC", &CPU::ADC, &CPU::ABX, 4, AddrMode::ABX};
    lookup_[0x79] = {"ADC", &CPU::ADC, &CPU::ABY, 4, AddrMode::ABY};
    lookup_[0x61] = {"ADC", &CPU::ADC, &CPU::IZX, 6, AddrMode::IZX};
    lookup_[0x71] = {"ADC", &CPU::ADC, &CPU::IZY, 5, AddrMode::IZY};
}

void CPU::reset() {
    regs_.A = 0x00;
    regs_.X = 0x00;
    regs_.Y = 0x00;
    regs_.SP = 0xFD;
    regs_.P = 0x24;
    halted_ = false;

    uint16_t lo = bus_.read(0xFFFC);
    uint16_t hi = bus_.read(0xFFFD);
    regs_.PC = static_cast<uint16_t>((hi << 8) | lo);
    cycles_ = 7;
}

uint8_t CPU::fetchOpcode() {
    return bus_.fetch(regs_.PC++);
}

uint8_t CPU::readByte() {
    return bus_.read(regs_.PC++);
}

uint8_t CPU::fetchData() {
    AddrMode mode = lookup_[opcode_].mode;
    if (mode != AddrMode::IMP && mode != AddrMode::ACC) {
        fetched_ = bus_.read(addr_abs_);
    }
    return fetched_;
}

void CPU::push(uint8_t data) {
    bus_.write(0x0100 | regs_.SP, data);
    regs_.SP--;
}

uint8_t CPU::pop() {
    regs_.SP++;
    return bus_.read(0x0100 | regs_.SP);
}

void CPU::updateZN(uint8_t value) {
    regs_.setFlag(StatusFlag::Z, value == 0x00);
    regs_.setFlag(StatusFlag::N, (value & 0x80) != 0);
}

bool CPU::step() {
    if (halted_) return false;

    opcode_ = fetchOpcode();
    const Instruction& inst = lookup_[opcode_];

    uint8_t extraCycle1 = (this->*inst.addrmode)();
    uint8_t extraCycle2 = (this->*inst.operate)();

    cycles_ += inst.cycles + (extraCycle1 & extraCycle2);
    return !halted_;
}

uint8_t CPU::ADC() {
    uint8_t operand = fetchData();
    uint16_t carryIn = regs_.getFlag(StatusFlag::C) ? 1 : 0;
    uint16_t sum = static_cast<uint16_t>(regs_.A) + operand + carryIn;

    regs_.setFlag(StatusFlag::C, sum > 0xFF);
    regs_.setFlag(StatusFlag::V, (~(regs_.A ^ operand) & (regs_.A ^ sum) & 0x80) != 0);
    regs_.A = static_cast<uint8_t>(sum & 0xFF);
    updateZN(regs_.A);
    return 1;
}

uint8_t CPU::NOP() {
    return 0;
}

uint8_t CPU::BRK() {
    regs_.PC++;
    halted_ = true;
    return 0;
}

uint8_t CPU::XXX() {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "Opcode no implementado: 0x%02X en PC=0x%04X", opcode_, regs_.PC - 1);
    throw std::runtime_error(buf);
}

} // namespace secure6502