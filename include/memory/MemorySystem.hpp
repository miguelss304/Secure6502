#pragma once
#include "memory/IMemoryBus.hpp"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace secure6502 {

enum class MemoryRegionType {
    RAM,
    ROM,
    UNMAPPED
};

class MemorySystem : public IMemoryBus {
public:
    MemorySystem();

    uint8_t read(uint16_t address) override;
    void write(uint16_t address, uint8_t data) override;
    uint8_t fetch(uint16_t address) override;
    uint8_t peek(uint16_t address) const;

    void clear();
    void setRegionType(uint16_t start, uint16_t end, MemoryRegionType type);
    MemoryRegionType getRegionType(uint16_t address) const;

    // Carga directa de programas y vectores (omite protección ROM, equivalente a grabar EPROM)
    void loadBytes(uint16_t start_address, const std::vector<uint8_t>& data);
    void loadProgram(uint16_t start_address, const std::vector<uint8_t>& data) {
        loadBytes(start_address, data);
    }
    void setResetVector(uint16_t address);
    bool loadBinary(const std::string& filepath, uint16_t start_address);

    // Diagnóstico de tráfico en el bus
    void resetStats();
    uint64_t readCount() const { return read_count_; }
    uint64_t writeCount() const { return write_count_; }
    uint64_t fetchCount() const { return fetch_count_; }

private:
    std::array<uint8_t, 65536> storage_{};
    std::array<MemoryRegionType, 256> page_types_{};

    uint64_t read_count_ = 0;
    uint64_t write_count_ = 0;
    uint64_t fetch_count_ = 0;
};

} // namespace secure6502