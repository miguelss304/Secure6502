#include "memory/MemorySystem.hpp"
#include <algorithm>
#include <stdexcept>

namespace secure6502 {

MemorySystem::MemorySystem() {
    reset();
}

void MemorySystem::reset() {
    memory_.fill(0x00);
}

uint8_t MemorySystem::read(uint16_t address) {
    return memory_[address];
}

void MemorySystem::write(uint16_t address, uint8_t data) {
    memory_[address] = data;
}

uint8_t MemorySystem::fetch(uint16_t address) {
    return memory_[address];
}

void MemorySystem::loadProgram(uint16_t startAddress, const std::vector<uint8_t>& program) {
    if (static_cast<std::size_t>(startAddress) + program.size() > MEMORY_SIZE) {
        throw std::out_of_range("El programa excede el espacio de direcciones de 64 KB");
    }
    std::copy(program.begin(), program.end(), memory_.begin() + startAddress);
}

void MemorySystem::setResetVector(uint16_t startAddress) {
    memory_[RESET_VECTOR_LOW]  = static_cast<uint8_t>(startAddress & 0x00FF);
    memory_[RESET_VECTOR_HIGH] = static_cast<uint8_t>((startAddress >> 8) & 0x00FF);
}

} // namespace secure6502