#pragma once
#include "debugger/Debugger.hpp"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace secure6502 {

// Bloque de bytes que se carga directamente en memoria (omite la MPU, como grabar una EPROM)
struct MemorySegment {
    uint16_t address;
    std::vector<uint8_t> bytes;
};

struct MemoryByte {
    uint16_t address;
    uint8_t value;
};

// Un experimento: programa de usuario, rutinas del supervisor y una "sonda" de memoria
// cuyo valor final indica si el sistema fue comprometido (o si el servicio se completó).
struct ExampleProgram {
    int id;
    std::string name;         // Identificador corto para la CLI (p. ej. "corruption")
    std::string title;
    std::string description;
    std::vector<MemorySegment> segments;
    std::vector<MemoryByte> initial_data; // Valores iniciales de RAM (datos protegidos, secretos...)
    uint16_t probe_address;
    std::string probe_label;
};

struct ExperimentResult {
    bool secure = false;
    ViolationPolicy policy = ViolationPolicy::HALT;

    std::string outcome;
    bool completed = false;                 // Alcanzó el bucle final del programa
    ExecutionState final_state = ExecutionState::READY;

    uint64_t steps = 0;
    uint64_t cycles = 0;                    // Ciclos de CPU consumidos (sin contar el reset)
    uint64_t bus_reads = 0;
    uint64_t bus_writes = 0;
    uint64_t bus_fetches = 0;               // Solo accesos que llegaron a la memoria física

    size_t violations = 0;
    std::optional<SecurityViolationEvent> violation; // Primera violación registrada

    uint16_t final_pc = 0;
    PrivilegeMode final_mode = PrivilegeMode::SUPERVISOR;

    uint8_t probe_initial = 0;
    uint8_t probe_value = 0;
    bool probeChanged() const { return probe_value != probe_initial; }
};

// Catálogo de los 4 experimentos (programas de usuario + rutinas del supervisor)
const std::vector<ExampleProgram>& examplePrograms();

// Busca por identificador numérico ("1") o por nombre corto ("corruption"); nullptr si no existe
const ExampleProgram* findExampleProgram(const std::string& key);

// Carga un experimento en un Debugger existente (memoria, vectores, modo y política)
// y lo deja listo tras el reset. Lo usan el ejecutor de métricas y la interfaz gráfica.
void loadExample(Debugger& dbg,
                 const ExampleProgram& program,
                 bool secure,
                 ViolationPolicy policy = ViolationPolicy::HALT);

// Ejecuta un experimento desde cero en un Debugger nuevo.
// secure=false reproduce el 6502 clásico; la política solo aplica con secure=true.
ExperimentResult runExample(const ExampleProgram& program,
                            bool secure,
                            ViolationPolicy policy = ViolationPolicy::HALT,
                            size_t max_steps = 10000);

} // namespace secure6502
