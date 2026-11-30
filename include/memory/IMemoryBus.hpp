#pragma once

#include <cstdint>

namespace secure6502 {

class IMemoryBus {
public:
    virtual ~IMemoryBus() = default;

    virtual uint8_t read(uint16_t address) = 0;
    virtual void write(uint16_t address, uint8_t data) = 0;
    virtual uint8_t fetch(uint16_t address) = 0;
};

} // namespace secure6502
