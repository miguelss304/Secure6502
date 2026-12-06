#pragma once
#include "core/Instruction.hpp"
#include "core/Registers.hpp"
#include "memory/IMemoryBus.hpp"
#include <array>
#include <cstdint>
#include <functional>

namespace secure6502 {

class CPU {
public:
    explicit CPU(IMemoryBus& bus);

    void reset();
    bool step();
    void irq();
    void nmi();


    // Excepción síncrona (p. ej. violación de seguridad): apila PC y P (B=0), activa I y salta al vector
    void enterException(uint16_t vector_address);
    // Deshace los efectos de la instrucción en curso sobre registros y ciclos (excepción precisa)
    void abortInstruction();
    void setHaltOnBrk(bool halt) { halt_on_brk_ = halt; }
    void setBrkCallback(std::function<void()> cb) { on_brk_ = std::move(cb); }
    void setRtiCallback(std::function<void()> cb) { on_rti_ = std::move(cb); }

    const Registers& registers() const { return regs_; }
    const Registers& getRegisters() const { return regs_; }
    uint64_t totalCycles() const { return cycles_; }
    uint64_t getCycles() const { return cycles_; }
    const std::array<Instruction, 256>& getLookupTable() const { return lookup_; }

private:
    IMemoryBus& bus_;
    Registers regs_{};
    uint64_t cycles_ = 0;

    uint16_t addr_abs_ = 0x0000;
    int8_t addr_rel_ = 0x00;
    uint8_t fetched_ = 0x00;
    uint8_t opcode_ = 0x00;
    bool halted_ = false;
    bool halt_on_brk_ = false;

    std::function<void()> on_brk_;
    std::function<void()> on_rti_;

    std::array<Instruction, 256> lookup_{};
    void initLookupTable();

    uint8_t fetchOpcode();
    uint8_t readByte();
    uint8_t fetchData();
    void push(uint8_t data);
    uint8_t pop();
    void updateZN(uint8_t value);
    void branchIf(bool condition);

    uint8_t IMP(); uint8_t ACC(); uint8_t IMM();
    uint8_t ZP0(); uint8_t ZPX(); uint8_t ZPY();
    uint8_t REL(); uint8_t ABS(); uint8_t ABX();
    uint8_t ABY(); uint8_t IND(); uint8_t IZX();
    uint8_t IZY();

    uint8_t LDA(); uint8_t LDX(); uint8_t LDY();
    uint8_t STA(); uint8_t STX(); uint8_t STY();
    uint8_t TAX(); uint8_t TAY(); uint8_t TXA();
    uint8_t TYA(); uint8_t TSX(); uint8_t TXS();
    uint8_t PHA(); uint8_t PHP(); uint8_t PLA(); uint8_t PLP();
    uint8_t CLC(); uint8_t SEC(); uint8_t CLI(); uint8_t SEI();
    uint8_t CLV(); uint8_t CLD(); uint8_t SED();

    uint8_t ADC(); uint8_t SBC();
    uint8_t AND(); uint8_t ORA(); uint8_t EOR(); uint8_t BIT();
    uint8_t CMP(); uint8_t CPX(); uint8_t CPY();
    uint8_t INC(); uint8_t DEC();
    uint8_t INX(); uint8_t INY(); uint8_t DEX(); uint8_t DEY();
    uint8_t ASL(); uint8_t LSR(); uint8_t ROL(); uint8_t ROR();

    uint8_t JMP(); uint8_t JSR(); uint8_t RTS();
    uint8_t BCC(); uint8_t BCS(); uint8_t BEQ(); uint8_t BNE();
    uint8_t BMI(); uint8_t BPL(); uint8_t BVC(); uint8_t BVS();
    uint8_t BRK(); uint8_t RTI(); uint8_t NOP(); uint8_t XXX();

    Registers instr_start_regs_{};
    uint64_t instr_start_cycles_ = 0;
    void serviceInterrupt(uint16_t vector_address);
};

} // namespace secure6502