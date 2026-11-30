#pragma once

#include "core/Registers.hpp"
#include "memory/IMemoryBus.hpp"
#include <cstdint>

namespace secure6502 {

class CPU {
public:
    explicit CPU(IMemoryBus& bus);

    // Reinicia registros y carga PC desde el vector $FFFC-$FFFD
    void reset();

    // Ejecuta una instrucción completa (Fetch-Decode-Execute) y retorna los ciclos consumidos
    uint8_t step();

    const Registers& registers() const { return regs_; }
    uint64_t totalCycles() const { return totalCycles_; }

private:
    IMemoryBus& bus_;
    Registers regs_{};
    uint64_t totalCycles_ = 0;
};

} // namespace secure6502