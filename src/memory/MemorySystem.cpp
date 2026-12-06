#include "memory/MemorySystem.hpp"
#include <fstream>

namespace secure6502 {

MemorySystem::MemorySystem() {
    clear();
}

void MemorySystem::clear() {
    storage_.fill(0x00);
    page_types_.fill(MemoryRegionType::RAM);
    resetStats();
}

void MemorySystem::resetStats() {
    read_count_ = 0;
    write_count_ = 0;
    fetch_count_ = 0;
}

void MemorySystem::setRegionType(uint16_t start, uint16_t end, MemoryRegionType type) {
    if (start > end) return;
    uint16_t start_page = start >> 8;
    uint16_t end_page = end >> 8;
    for (uint16_t p = start_page; p <= end_page; ++p) {
        page_types_[p] = type;
    }
}

MemoryRegionType MemorySystem::getRegionType(uint16_t address) const {
    return page_types_[address >> 8];
}

uint8_t MemorySystem::read(uint16_t address) {
    read_count_++;
    if (page_types_[address >> 8] == MemoryRegionType::UNMAPPED) {
        return 0xFF;
    }
    return storage_[address];
}

void MemorySystem::write(uint16_t address, uint8_t data) {
    write_count_++;
    if (page_types_[address >> 8] != MemoryRegionType::RAM) {
        return; // En el 6502 clásico, escribir en ROM o espacio no mapeado no surte efecto
    }
    storage_[address] = data;
}

uint8_t MemorySystem::fetch(uint16_t address) {
    fetch_count_++;
    if (page_types_[address >> 8] == MemoryRegionType::UNMAPPED) {
        return 0xFF;
    }
    return storage_[address];
}

uint8_t MemorySystem::peek(uint16_t address) const {
    if (page_types_[address >> 8] == MemoryRegionType::UNMAPPED) {
        return 0xFF; // Mismo valor que devolvería read() en espacio no mapeado
    }
    return storage_[address];
}

void MemorySystem::loadBytes(uint16_t start_address, const std::vector<uint8_t>& data) {
    for (size_t i = 0; i < data.size(); ++i) {
        uint32_t addr = static_cast<uint32_t>(start_address) + static_cast<uint32_t>(i);
        if (addr > 0xFFFF) break;
        storage_[addr] = data[i];
    }
}

void MemorySystem::setResetVector(uint16_t address) {
    storage_[0xFFFC] = static_cast<uint8_t>(address & 0xFF);
    storage_[0xFFFD] = static_cast<uint8_t>((address >> 8) & 0xFF);
}

bool MemorySystem::loadBinary(const std::string& filepath, uint16_t start_address) {
    std::ifstream file(filepath, std::ios::binary | std::ios::ate);
    if (!file.is_open()) return false;

    std::streamsize size = file.tellg();
    if (size <= 0) return false;
    file.seekg(0, std::ios::beg);

    std::vector<uint8_t> buffer(static_cast<size_t>(size));
    if (!file.read(reinterpret_cast<char*>(buffer.data()), size)) {
        return false;
    }

    loadBytes(start_address, buffer);
    return true;
}

} // namespace secure6502