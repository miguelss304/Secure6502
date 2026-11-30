#pragma once

#include "memory/IMemoryBus.hpp"
#include <array>
#include <cstddef>
#include <vector>

namespace secure6502 {

class MemorySystem : public IMemoryBus {
public:
    static constexpr std::size_t MEMORY_SIZE = 65536; // 64 KB ($0000 - $FFFF)
    static constexpr uint16_t RESET_VECTOR_LOW  = 0xFFFC;
    static constexpr uint16_t RESET_VECTOR_HIGH = 0xFFFD;

    MemorySystem();

    uint8_t read(uint16_t address) override;
    void write(uint16_t address, uint8_t data) override;
    uint8_t fetch(uint16_t address) override;

    void reset();
    void loadProgram(uint16_t startAddress, const std::vector<uint8_t>& program);
    void setResetVector(uint16_t startAddress);

private:
    std::array<uint8_t, MEMORY_SIZE> memory_{};
};

} // namespace secure6502