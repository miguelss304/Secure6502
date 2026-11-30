#include "core/CPU.hpp"

namespace secure6502 {

// --- Aritmética Binaria y Decimal (BCD NMOS 6502) ---

uint8_t CPU::ADC() {
    uint8_t operand = fetchData();
    uint16_t carryIn = regs_.getFlag(StatusFlag::C) ? 1 : 0;
    uint16_t binSum = static_cast<uint16_t>(regs_.A) + operand + carryIn;

    if (regs_.getFlag(StatusFlag::D)) {
        uint16_t al = (regs_.A & 0x0F) + (operand & 0x0F) + carryIn;
        if (al > 0x09) al += 0x06;
        uint16_t ah = (regs_.A >> 4) + (operand >> 4) + (al > 0x0F ? 1 : 0);

        uint8_t intermediate = static_cast<uint8_t>((ah << 4) | (al & 0x0F));
        regs_.setFlag(StatusFlag::Z, (binSum & 0xFF) == 0x00);
        regs_.setFlag(StatusFlag::N, (intermediate & 0x80) != 0);
        regs_.setFlag(StatusFlag::V, (~(regs_.A ^ operand) & (regs_.A ^ intermediate) & 0x80) != 0);

        if (ah > 0x09) ah += 0x06;
        regs_.setFlag(StatusFlag::C, ah > 0x0F);
        regs_.A = static_cast<uint8_t>(((ah & 0x0F) << 4) | (al & 0x0F));
    } else {
        regs_.setFlag(StatusFlag::C, binSum > 0xFF);
        regs_.setFlag(StatusFlag::V, (~(regs_.A ^ operand) & (regs_.A ^ binSum) & 0x80) != 0);
        regs_.A = static_cast<uint8_t>(binSum & 0xFF);
        updateZN(regs_.A);
    }

    return 1;
}

uint8_t CPU::SBC() {
    uint8_t operand = fetchData();
    uint16_t carryIn = regs_.getFlag(StatusFlag::C) ? 1 : 0;
    uint16_t invOperand = operand ^ 0xFF;
    uint16_t binSum = static_cast<uint16_t>(regs_.A) + invOperand + carryIn;

    regs_.setFlag(StatusFlag::C, binSum > 0xFF);
    regs_.setFlag(StatusFlag::V, (~(regs_.A ^ invOperand) & (regs_.A ^ binSum) & 0x80) != 0);
    regs_.setFlag(StatusFlag::Z, (binSum & 0xFF) == 0x00);
    regs_.setFlag(StatusFlag::N, (binSum & 0x80) != 0);

    if (regs_.getFlag(StatusFlag::D)) {
        int16_t al = (regs_.A & 0x0F) - (operand & 0x0F) - (1 - static_cast<int16_t>(carryIn));
        if (al < 0) al = ((al - 0x06) & 0x0F) - 0x10;
        int16_t ah = (regs_.A >> 4) - (operand >> 4) + (al < 0 ? -1 : 0);
        if (ah < 0) ah -= 0x06;
        regs_.A = static_cast<uint8_t>(((ah & 0x0F) << 4) | (al & 0x0F));
    } else {
        regs_.A = static_cast<uint8_t>(binSum & 0xFF);
    }

    return 1;
}

// --- Operaciones Lógicas ---

uint8_t CPU::AND() {
    regs_.A &= fetchData();
    updateZN(regs_.A);
    return 1;
}

uint8_t CPU::ORA() {
    regs_.A |= fetchData();
    updateZN(regs_.A);
    return 1;
}

uint8_t CPU::EOR() {
    regs_.A ^= fetchData();
    updateZN(regs_.A);
    return 1;
}

uint8_t CPU::BIT() {
    uint8_t val = fetchData();
    regs_.setFlag(StatusFlag::Z, (regs_.A & val) == 0x00);
    regs_.setFlag(StatusFlag::N, (val & 0x80) != 0);
    regs_.setFlag(StatusFlag::V, (val & 0x40) != 0);
    return 0;
}

// --- Comparaciones ---

uint8_t CPU::CMP() {
    uint8_t val = fetchData();
    uint16_t diff = static_cast<uint16_t>(regs_.A) - val;
    regs_.setFlag(StatusFlag::C, regs_.A >= val);
    updateZN(static_cast<uint8_t>(diff & 0xFF));
    return 1;
}

uint8_t CPU::CPX() {
    uint8_t val = fetchData();
    uint16_t diff = static_cast<uint16_t>(regs_.X) - val;
    regs_.setFlag(StatusFlag::C, regs_.X >= val);
    updateZN(static_cast<uint8_t>(diff & 0xFF));
    return 0;
}

uint8_t CPU::CPY() {
    uint8_t val = fetchData();
    uint16_t diff = static_cast<uint16_t>(regs_.Y) - val;
    regs_.setFlag(StatusFlag::C, regs_.Y >= val);
    updateZN(static_cast<uint8_t>(diff & 0xFF));
    return 0;
}

// --- Incrementos y Decrementos ---

uint8_t CPU::INC() {
    uint8_t val = static_cast<uint8_t>(fetchData() + 1);
    bus_.write(addr_abs_, val);
    updateZN(val);
    return 0;
}

uint8_t CPU::DEC() {
    uint8_t val = static_cast<uint8_t>(fetchData() - 1);
    bus_.write(addr_abs_, val);
    updateZN(val);
    return 0;
}

uint8_t CPU::INX() {
    regs_.X++;
    updateZN(regs_.X);
    return 0;
}

uint8_t CPU::INY() {
    regs_.Y++;
    updateZN(regs_.Y);
    return 0;
}

uint8_t CPU::DEX() {
    regs_.X--;
    updateZN(regs_.X);
    return 0;
}

uint8_t CPU::DEY() {
    regs_.Y--;
    updateZN(regs_.Y);
    return 0;
}

// --- Desplazamientos y Rotaciones ---

uint8_t CPU::ASL() {
    uint8_t val = fetchData();
    regs_.setFlag(StatusFlag::C, (val & 0x80) != 0);
    uint8_t res = static_cast<uint8_t>(val << 1);
    updateZN(res);

    if (lookup_[opcode_].mode == AddrMode::ACC) {
        regs_.A = res;
    } else {
        bus_.write(addr_abs_, res);
    }
    return 0;
}

uint8_t CPU::LSR() {
    uint8_t val = fetchData();
    regs_.setFlag(StatusFlag::C, (val & 0x01) != 0);
    uint8_t res = static_cast<uint8_t>(val >> 1);
    updateZN(res);

    if (lookup_[opcode_].mode == AddrMode::ACC) {
        regs_.A = res;
    } else {
        bus_.write(addr_abs_, res);
    }
    return 0;
}

uint8_t CPU::ROL() {
    uint8_t val = fetchData();
    uint8_t oldCarry = regs_.getFlag(StatusFlag::C) ? 1 : 0;
    regs_.setFlag(StatusFlag::C, (val & 0x80) != 0);
    uint8_t res = static_cast<uint8_t>((val << 1) | oldCarry);
    updateZN(res);

    if (lookup_[opcode_].mode == AddrMode::ACC) {
        regs_.A = res;
    } else {
        bus_.write(addr_abs_, res);
    }
    return 0;
}

uint8_t CPU::ROR() {
    uint8_t val = fetchData();
    uint8_t oldCarry = regs_.getFlag(StatusFlag::C) ? 0x80 : 0x00;
    regs_.setFlag(StatusFlag::C, (val & 0x01) != 0);
    uint8_t res = static_cast<uint8_t>((val >> 1) | oldCarry);
    updateZN(res);

    if (lookup_[opcode_].mode == AddrMode::ACC) {
        regs_.A = res;
    } else {
        bus_.write(addr_abs_, res);
    }
    return 0;
}

} // namespace secure6502