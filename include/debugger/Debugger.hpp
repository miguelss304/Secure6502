#pragma once
#include "core/CPU.hpp"
#include "debugger/Disassembler.hpp"
#include "memory/MemorySystem.hpp"
#include "security/SecureMemoryBus.hpp"
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <unordered_set>

namespace secure6502 {

enum class ExecutionState {
    READY,
    PAUSED,
    HALTED,
    SECURITY_VIOLATION
};

// Qué ocurre cuando el código de USER viola la política de la MPU
enum class ViolationPolicy {
    HALT,   // La ejecución se detiene en estado SECURITY_VIOLATION
    VECTOR  // La violación salta al manejador del supervisor (vector $FFF8-$FFF9)
};

enum class DemoScenario {
    WRITE_CORRUPTION,  // Usuario intenta sobrescribir datos del supervisor ($D000)
    NX_EXECUTION,      // Usuario salta a ejecutar código inyectado en datos ($0300)
    READ_LEAK,         // Usuario intenta leer secretos del supervisor ($D010)
    SYSCALL_BRK,       // Llamada legítima de servicio vía BRK -> SUPERVISOR -> RTI -> USER
    VIOLATION_HANDLER  // Violación de USER atendida por el supervisor, que redirige la ejecución
};

struct TraceEntry {
    uint64_t step_number;
    uint16_t pc;
    std::string instruction;
    PrivilegeMode mode;
    uint64_t cycles;
};

class Debugger {
public:
    // Vector de violación de seguridad (libre entre el final de los vectores NMI/RESET/IRQ)
    static constexpr uint16_t kViolationVector = 0xFFF8;

    Debugger();

    void reset();
    bool step();
    size_t run(size_t max_steps = 10000);

    // Control de Breakpoints
    void addBreakpoint(uint16_t address);
    void removeBreakpoint(uint16_t address);
    void toggleBreakpoint(uint16_t address);
    void clearBreakpoints();
    bool hasBreakpoint(uint16_t address) const;
    const std::unordered_set<uint16_t>& breakpoints() const { return breakpoints_; }

    // Política ante violaciones de seguridad (los escenarios de demostración fijan la suya)
    void setViolationPolicy(ViolationPolicy policy) { violation_policy_ = policy; }
    ViolationPolicy violationPolicy() const { return violation_policy_; }

    // Escenarios de demostración precargados
    void loadDemoScenario(DemoScenario scenario, bool enable_security);

    // Accesores de estado para la UI
    ExecutionState state() const { return state_; }
    const std::optional<SecurityViolationEvent>& lastViolation() const { return last_violation_; }
    const std::string& statusMessage() const { return status_message_; }
    const std::deque<TraceEntry>& traceHistory() const { return trace_history_; }

    CPU& cpu() { return cpu_; }
    const CPU& cpu() const { return cpu_; }
    MemorySystem& memory() { return memory_; }
    const MemorySystem& memory() const { return memory_; }
    SecureMemoryBus& securityBus() { return secure_bus_; }
    const SecureMemoryBus& securityBus() const { return secure_bus_; }
    const Disassembler& disassembler() const { return disassembler_; }

private:
    MemorySystem memory_;
    SecureMemoryBus secure_bus_;
    CPU cpu_;
    Disassembler disassembler_;

    ExecutionState state_ = ExecutionState::READY;
    ViolationPolicy violation_policy_ = ViolationPolicy::HALT;
    std::optional<SecurityViolationEvent> last_violation_;
    std::string status_message_ = "Sistema listo";

    std::unordered_set<uint16_t> breakpoints_;
    std::deque<TraceEntry> trace_history_;
    uint64_t step_counter_ = 0;
    static constexpr size_t kMaxTraceEntries = 256;

    void applyDefaultSecurityPolicy();
};

} // namespace secure6502