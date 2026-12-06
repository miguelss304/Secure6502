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

    // Interrupciones y NOP
    lookup_[0x00] = {"BRK", &CPU::BRK, &CPU::IMP, 7, AddrMode::IMP};
    lookup_[0x40] = {"RTI", &CPU::RTI, &CPU::IMP, 6, AddrMode::IMP};
    lookup_[0xEA] = {"NOP", &CPU::NOP, &CPU::IMP, 2, AddrMode::IMP};

    // Saltos y Subrutinas
    lookup_[0x4C] = {"JMP", &CPU::JMP, &CPU::ABS, 3, AddrMode::ABS};
    lookup_[0x6C] = {"JMP", &CPU::JMP, &CPU::IND, 5, AddrMode::IND};
    lookup_[0x20] = {"JSR", &CPU::JSR, &CPU::ABS, 6, AddrMode::ABS};
    lookup_[0x60] = {"RTS", &CPU::RTS, &CPU::IMP, 6, AddrMode::IMP};

    // Bifurcaciones Condicionales
    lookup_[0x90] = {"BCC", &CPU::BCC, &CPU::REL, 2, AddrMode::REL};
    lookup_[0xB0] = {"BCS", &CPU::BCS, &CPU::REL, 2, AddrMode::REL};
    lookup_[0xF0] = {"BEQ", &CPU::BEQ, &CPU::REL, 2, AddrMode::REL};
    lookup_[0x30] = {"BMI", &CPU::BMI, &CPU::REL, 2, AddrMode::REL};
    lookup_[0xD0] = {"BNE", &CPU::BNE, &CPU::REL, 2, AddrMode::REL};
    lookup_[0x10] = {"BPL", &CPU::BPL, &CPU::REL, 2, AddrMode::REL};
    lookup_[0x50] = {"BVC", &CPU::BVC, &CPU::REL, 2, AddrMode::REL};
    lookup_[0x70] = {"BVS", &CPU::BVS, &CPU::REL, 2, AddrMode::REL};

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

    // ADC y SBC
    lookup_[0x69] = {"ADC", &CPU::ADC, &CPU::IMM, 2, AddrMode::IMM};
    lookup_[0x65] = {"ADC", &CPU::ADC, &CPU::ZP0, 3, AddrMode::ZP0};
    lookup_[0x75] = {"ADC", &CPU::ADC, &CPU::ZPX, 4, AddrMode::ZPX};
    lookup_[0x6D] = {"ADC", &CPU::ADC, &CPU::ABS, 4, AddrMode::ABS};
    lookup_[0x7D] = {"ADC", &CPU::ADC, &CPU::ABX, 4, AddrMode::ABX};
    lookup_[0x79] = {"ADC", &CPU::ADC, &CPU::ABY, 4, AddrMode::ABY};
    lookup_[0x61] = {"ADC", &CPU::ADC, &CPU::IZX, 6, AddrMode::IZX};
    lookup_[0x71] = {"ADC", &CPU::ADC, &CPU::IZY, 5, AddrMode::IZY};

    lookup_[0xE9] = {"SBC", &CPU::SBC, &CPU::IMM, 2, AddrMode::IMM};
    lookup_[0xE5] = {"SBC", &CPU::SBC, &CPU::ZP0, 3, AddrMode::ZP0};
    lookup_[0xF5] = {"SBC", &CPU::SBC, &CPU::ZPX, 4, AddrMode::ZPX};
    lookup_[0xED] = {"SBC", &CPU::SBC, &CPU::ABS, 4, AddrMode::ABS};
    lookup_[0xFD] = {"SBC", &CPU::SBC, &CPU::ABX, 4, AddrMode::ABX};
    lookup_[0xF9] = {"SBC", &CPU::SBC, &CPU::ABY, 4, AddrMode::ABY};
    lookup_[0xE1] = {"SBC", &CPU::SBC, &CPU::IZX, 6, AddrMode::IZX};
    lookup_[0xF1] = {"SBC", &CPU::SBC, &CPU::IZY, 5, AddrMode::IZY};

    // AND, ORA, EOR, BIT
    lookup_[0x29] = {"AND", &CPU::AND, &CPU::IMM, 2, AddrMode::IMM};
    lookup_[0x25] = {"AND", &CPU::AND, &CPU::ZP0, 3, AddrMode::ZP0};
    lookup_[0x35] = {"AND", &CPU::AND, &CPU::ZPX, 4, AddrMode::ZPX};
    lookup_[0x2D] = {"AND", &CPU::AND, &CPU::ABS, 4, AddrMode::ABS};
    lookup_[0x3D] = {"AND", &CPU::AND, &CPU::ABX, 4, AddrMode::ABX};
    lookup_[0x39] = {"AND", &CPU::AND, &CPU::ABY, 4, AddrMode::ABY};
    lookup_[0x21] = {"AND", &CPU::AND, &CPU::IZX, 6, AddrMode::IZX};
    lookup_[0x31] = {"AND", &CPU::AND, &CPU::IZY, 5, AddrMode::IZY};

    lookup_[0x09] = {"ORA", &CPU::ORA, &CPU::IMM, 2, AddrMode::IMM};
    lookup_[0x05] = {"ORA", &CPU::ORA, &CPU::ZP0, 3, AddrMode::ZP0};
    lookup_[0x15] = {"ORA", &CPU::ORA, &CPU::ZPX, 4, AddrMode::ZPX};
    lookup_[0x0D] = {"ORA", &CPU::ORA, &CPU::ABS, 4, AddrMode::ABS};
    lookup_[0x1D] = {"ORA", &CPU::ORA, &CPU::ABX, 4, AddrMode::ABX};
    lookup_[0x19] = {"ORA", &CPU::ORA, &CPU::ABY, 4, AddrMode::ABY};
    lookup_[0x01] = {"ORA", &CPU::ORA, &CPU::IZX, 6, AddrMode::IZX};
    lookup_[0x11] = {"ORA", &CPU::ORA, &CPU::IZY, 5, AddrMode::IZY};

    lookup_[0x49] = {"EOR", &CPU::EOR, &CPU::IMM, 2, AddrMode::IMM};
    lookup_[0x45] = {"EOR", &CPU::EOR, &CPU::ZP0, 3, AddrMode::ZP0};
    lookup_[0x55] = {"EOR", &CPU::EOR, &CPU::ZPX, 4, AddrMode::ZPX};
    lookup_[0x4D] = {"EOR", &CPU::EOR, &CPU::ABS, 4, AddrMode::ABS};
    lookup_[0x5D] = {"EOR", &CPU::EOR, &CPU::ABX, 4, AddrMode::ABX};
    lookup_[0x59] = {"EOR", &CPU::EOR, &CPU::ABY, 4, AddrMode::ABY};
    lookup_[0x41] = {"EOR", &CPU::EOR, &CPU::IZX, 6, AddrMode::IZX};
    lookup_[0x51] = {"EOR", &CPU::EOR, &CPU::IZY, 5, AddrMode::IZY};

    lookup_[0x24] = {"BIT", &CPU::BIT, &CPU::ZP0, 3, AddrMode::ZP0};
    lookup_[0x2C] = {"BIT", &CPU::BIT, &CPU::ABS, 4, AddrMode::ABS};

    // CMP, CPX, CPY
    lookup_[0xC9] = {"CMP", &CPU::CMP, &CPU::IMM, 2, AddrMode::IMM};
    lookup_[0xC5] = {"CMP", &CPU::CMP, &CPU::ZP0, 3, AddrMode::ZP0};
    lookup_[0xD5] = {"CMP", &CPU::CMP, &CPU::ZPX, 4, AddrMode::ZPX};
    lookup_[0xCD] = {"CMP", &CPU::CMP, &CPU::ABS, 4, AddrMode::ABS};
    lookup_[0xDD] = {"CMP", &CPU::CMP, &CPU::ABX, 4, AddrMode::ABX};
    lookup_[0xD9] = {"CMP", &CPU::CMP, &CPU::ABY, 4, AddrMode::ABY};
    lookup_[0xC1] = {"CMP", &CPU::CMP, &CPU::IZX, 6, AddrMode::IZX};
    lookup_[0xD1] = {"CMP", &CPU::CMP, &CPU::IZY, 5, AddrMode::IZY};

    lookup_[0xE0] = {"CPX", &CPU::CPX, &CPU::IMM, 2, AddrMode::IMM};
    lookup_[0xE4] = {"CPX", &CPU::CPX, &CPU::ZP0, 3, AddrMode::ZP0};
    lookup_[0xEC] = {"CPX", &CPU::CPX, &CPU::ABS, 4, AddrMode::ABS};

    lookup_[0xC0] = {"CPY", &CPU::CPY, &CPU::IMM, 2, AddrMode::IMM};
    lookup_[0xC4] = {"CPY", &CPU::CPY, &CPU::ZP0, 3, AddrMode::ZP0};
    lookup_[0xCC] = {"CPY", &CPU::CPY, &CPU::ABS, 4, AddrMode::ABS};

    // INC, DEC, INX, INY, DEX, DEY
    lookup_[0xE6] = {"INC", &CPU::INC, &CPU::ZP0, 5, AddrMode::ZP0};
    lookup_[0xF6] = {"INC", &CPU::INC, &CPU::ZPX, 6, AddrMode::ZPX};
    lookup_[0xEE] = {"INC", &CPU::INC, &CPU::ABS, 6, AddrMode::ABS};
    lookup_[0xFE] = {"INC", &CPU::INC, &CPU::ABX, 7, AddrMode::ABX};

    lookup_[0xC6] = {"DEC", &CPU::DEC, &CPU::ZP0, 5, AddrMode::ZP0};
    lookup_[0xD6] = {"DEC", &CPU::DEC, &CPU::ZPX, 6, AddrMode::ZPX};
    lookup_[0xCE] = {"DEC", &CPU::DEC, &CPU::ABS, 6, AddrMode::ABS};
    lookup_[0xDE] = {"DEC", &CPU::DEC, &CPU::ABX, 7, AddrMode::ABX};

    lookup_[0xE8] = {"INX", &CPU::INX, &CPU::IMP, 2, AddrMode::IMP};
    lookup_[0xC8] = {"INY", &CPU::INY, &CPU::IMP, 2, AddrMode::IMP};
    lookup_[0xCA] = {"DEX", &CPU::DEX, &CPU::IMP, 2, AddrMode::IMP};
    lookup_[0x88] = {"DEY", &CPU::DEY, &CPU::IMP, 2, AddrMode::IMP};

    // ASL, LSR, ROL, ROR
    lookup_[0x0A] = {"ASL", &CPU::ASL, &CPU::ACC, 2, AddrMode::ACC};
    lookup_[0x06] = {"ASL", &CPU::ASL, &CPU::ZP0, 5, AddrMode::ZP0};
    lookup_[0x16] = {"ASL", &CPU::ASL, &CPU::ZPX, 6, AddrMode::ZPX};
    lookup_[0x0E] = {"ASL", &CPU::ASL, &CPU::ABS, 6, AddrMode::ABS};
    lookup_[0x1E] = {"ASL", &CPU::ASL, &CPU::ABX, 7, AddrMode::ABX};

    lookup_[0x4A] = {"LSR", &CPU::LSR, &CPU::ACC, 2, AddrMode::ACC};
    lookup_[0x46] = {"LSR", &CPU::LSR, &CPU::ZP0, 5, AddrMode::ZP0};
    lookup_[0x56] = {"LSR", &CPU::LSR, &CPU::ZPX, 6, AddrMode::ZPX};
    lookup_[0x4E] = {"LSR", &CPU::LSR, &CPU::ABS, 6, AddrMode::ABS};
    lookup_[0x5E] = {"LSR", &CPU::LSR, &CPU::ABX, 7, AddrMode::ABX};

    lookup_[0x2A] = {"ROL", &CPU::ROL, &CPU::ACC, 2, AddrMode::ACC};
    lookup_[0x26] = {"ROL", &CPU::ROL, &CPU::ZP0, 5, AddrMode::ZP0};
    lookup_[0x36] = {"ROL", &CPU::ROL, &CPU::ZPX, 6, AddrMode::ZPX};
    lookup_[0x2E] = {"ROL", &CPU::ROL, &CPU::ABS, 6, AddrMode::ABS};
    lookup_[0x3E] = {"ROL", &CPU::ROL, &CPU::ABX, 7, AddrMode::ABX};

    lookup_[0x6A] = {"ROR", &CPU::ROR, &CPU::ACC, 2, AddrMode::ACC};
    lookup_[0x66] = {"ROR", &CPU::ROR, &CPU::ZP0, 5, AddrMode::ZP0};
    lookup_[0x76] = {"ROR", &CPU::ROR, &CPU::ZPX, 6, AddrMode::ZPX};
    lookup_[0x6E] = {"ROR", &CPU::ROR, &CPU::ABS, 6, AddrMode::ABS};
    lookup_[0x7E] = {"ROR", &CPU::ROR, &CPU::ABX, 7, AddrMode::ABX};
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

    instr_start_regs_ = regs_;
    instr_start_cycles_ = cycles_;

    opcode_ = fetchOpcode();
    const Instruction& inst = lookup_[opcode_];

    uint8_t extraCycle1 = (this->*inst.addrmode)();
    uint8_t extraCycle2 = (this->*inst.operate)();

    cycles_ += inst.cycles + (extraCycle1 & extraCycle2);
    return !halted_;
}

uint8_t CPU::XXX() {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "Opcode no implementado: 0x%02X en PC=0x%04X", opcode_, regs_.PC - 1);
    throw std::runtime_error(buf);
}

void CPU::abortInstruction() {
    regs_ = instr_start_regs_;
    cycles_ = instr_start_cycles_;
}

} // namespace secure6502
