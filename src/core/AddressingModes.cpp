#include "core/CPU.hpp"

namespace secure6502 {

uint8_t CPU::IMP() {
    fetched_ = regs_.A;
    return 0;
}

uint8_t CPU::ACC() {
    fetched_ = regs_.A;
    return 0;
}

uint8_t CPU::IMM() {
    addr_abs_ = regs_.PC++;
    return 0;
}

uint8_t CPU::ZP0() {
    addr_abs_ = readByte() & 0x00FF;
    return 0;
}

uint8_t CPU::ZPX() {
    addr_abs_ = (readByte() + regs_.X) & 0x00FF;
    return 0;
}

uint8_t CPU::ZPY() {
    addr_abs_ = (readByte() + regs_.Y) & 0x00FF;
    return 0;
}

uint8_t CPU::REL() {
    uint8_t offset = readByte();
    addr_rel_ = static_cast<int8_t>(offset);
    return 0;
}

uint8_t CPU::ABS() {
    uint16_t lo = readByte();
    uint16_t hi = readByte();
    addr_abs_ = (hi << 8) | lo;
    return 0;
}

uint8_t CPU::ABX() {
    uint16_t lo = readByte();
    uint16_t hi = readByte();
    uint16_t base = (hi << 8) | lo;
    addr_abs_ = base + regs_.X;
    return ((addr_abs_ & 0xFF00) != (base & 0xFF00)) ? 1 : 0;
}

uint8_t CPU::ABY() {
    uint16_t lo = readByte();
    uint16_t hi = readByte();
    uint16_t base = (hi << 8) | lo;
    addr_abs_ = base + regs_.Y;
    return ((addr_abs_ & 0xFF00) != (base & 0xFF00)) ? 1 : 0;
}

uint8_t CPU::IND() {
    uint16_t ptr_lo = readByte();
    uint16_t ptr_hi = readByte();
    uint16_t ptr = (ptr_hi << 8) | ptr_lo;

    // Bug del hardware NMOS 6502: si ptr termina en $FF, no cruza de página al leer el byte alto
    uint16_t hi_addr = (ptr & 0xFF00) | ((ptr + 1) & 0x00FF);
    addr_abs_ = (static_cast<uint16_t>(bus_.read(hi_addr)) << 8) | bus_.read(ptr);
    return 0;
}

uint8_t CPU::IZX() {
    uint16_t base = readByte();
    uint16_t lo = bus_.read((base + regs_.X) & 0x00FF);
    uint16_t hi = bus_.read((base + regs_.X + 1) & 0x00FF);
    addr_abs_ = (hi << 8) | lo;
    return 0;
}

uint8_t CPU::IZY() {
    uint16_t zp_addr = readByte();
    uint16_t lo = bus_.read(zp_addr & 0x00FF);
    uint16_t hi = bus_.read((zp_addr + 1) & 0x00FF);
    uint16_t base = (hi << 8) | lo;
    addr_abs_ = base + regs_.Y;
    return ((addr_abs_ & 0xFF00) != (base & 0xFF00)) ? 1 : 0;
}

} // namespace secure6502