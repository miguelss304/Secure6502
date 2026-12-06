#include "debugger/Debugger.hpp"
#include <cstdio>

namespace secure6502 {

Debugger::Debugger()
    : secure_bus_(memory_),
      cpu_(secure_bus_),
      disassembler_(memory_, cpu_.getLookupTable()) {
    secure_bus_.attachToCpu(cpu_);
    applyDefaultSecurityPolicy();
}

void Debugger::applyDefaultSecurityPolicy() {
    auto& mpu = secure_bus_.memoryProtection();
    mpu.reset();
    mpu.setRegionPermissions(0x0000, 0x01FF, Permission::RW, Permission::RW);     // Zero Page & Stack
    mpu.setRegionPermissions(0x0200, 0x03FF, Permission::RW, Permission::RW);     // Datos Usuario
    mpu.setRegionPermissions(0x8000, 0x9FFF, Permission::RX, Permission::RWX);    // Código Usuario
    mpu.setRegionPermissions(0xC000, 0xCFFF, Permission::NONE, Permission::RX);   // Código Supervisor
    mpu.setRegionPermissions(0xD000, 0xDFFF, Permission::NONE, Permission::RW);   // Datos Supervisor
    mpu.setRegionPermissions(0xFF00, 0xFFFF, Permission::NONE, Permission::RX);   // Vectores Sistema
}

void Debugger::reset() {
    secure_bus_.resetSecurityState();
    cpu_.reset();
    trace_history_.clear();
    last_violation_.reset();
    step_counter_ = 0;
    state_ = ExecutionState::READY;
    status_message_ = "CPU reiniciado";
}

bool Debugger::step() {
    if (state_ == ExecutionState::HALTED || state_ == ExecutionState::SECURITY_VIOLATION) {
        return false;
    }

    uint16_t current_pc = cpu_.registers().PC;
    PrivilegeMode mode_before = secure_bus_.privilegeManager().currentMode();
    DisassembledInstruction disasm = disassembler_.disassembleAt(current_pc);

    try {
        bool running = cpu_.step();
        step_counter_++;

        if (trace_history_.size() >= kMaxTraceEntries) {
            trace_history_.pop_front();
        }
        trace_history_.push_back(TraceEntry{
            step_counter_,
            current_pc,
            disasm.disassembly,
            mode_before,
            cpu_.totalCycles()
        });

        if (!running) {
            state_ = ExecutionState::HALTED;
            status_message_ = "Ejecucion detenida (BRK/Halt)";
            return false;
        }

        state_ = ExecutionState::PAUSED;
        status_message_ = "Instruccion ejecutada";
        return true;

    } catch (const SecurityException& ex) {
        last_violation_ = ex.event();

        // Solo las violaciones de USER se entregan al manejador; una falta del
        // propio supervisor es fatal (evita bucles de doble falta).
        if (violation_policy_ == ViolationPolicy::VECTOR &&
            ex.event().mode == PrivilegeMode::USER) {
            try {
                cpu_.abortInstruction();                 // PC apunta a la instrucción infractora
                cpu_.enterException(kViolationVector);   // El modo ya fue elevado por el ExceptionManager
                step_counter_++;

                if (trace_history_.size() >= kMaxTraceEntries) {
                    trace_history_.pop_front();
                }
                trace_history_.push_back(TraceEntry{
                    step_counter_,
                    current_pc,
                    disasm.disassembly + " [VIOLACION]",
                    mode_before,
                    cpu_.totalCycles()
                });

                state_ = ExecutionState::PAUSED;
                status_message_ = "Violacion atendida por el supervisor";
                return true;
            } catch (const std::exception&) {
                // El manejador no pudo iniciarse: se trata como falta fatal
            }
        }

        state_ = ExecutionState::SECURITY_VIOLATION;
        status_message_ = ex.what();
        return false;

    } catch (const std::exception& ex) {
        state_ = ExecutionState::HALTED;
        status_message_ = ex.what();
        return false;
    }
}

size_t Debugger::run(size_t max_steps) {
    size_t executed = 0;
    while (executed < max_steps) {
        if (executed > 0 && hasBreakpoint(cpu_.registers().PC)) {
            state_ = ExecutionState::PAUSED;
            char buf[48];
            std::snprintf(buf, sizeof(buf), "Breakpoint alcanzado en $%04X", cpu_.registers().PC);
            status_message_ = buf;
            break;
        }

        if (!step()) {
            break;
        }
        executed++;
    }
    return executed;
}

void Debugger::addBreakpoint(uint16_t address) {
    breakpoints_.insert(address);
}

void Debugger::removeBreakpoint(uint16_t address) {
    breakpoints_.erase(address);
}

void Debugger::toggleBreakpoint(uint16_t address) {
    if (hasBreakpoint(address)) {
        removeBreakpoint(address);
    } else {
        addBreakpoint(address);
    }
}

void Debugger::clearBreakpoints() {
    breakpoints_.clear();
}

bool Debugger::hasBreakpoint(uint16_t address) const {
    return breakpoints_.find(address) != breakpoints_.end();
}

void Debugger::loadDemoScenario(DemoScenario scenario, bool enable_security) {
    memory_.clear();
    clearBreakpoints();
    applyDefaultSecurityPolicy();
    secure_bus_.setEnabled(enable_security);

    memory_.setResetVector(0x8000);
    memory_.loadBytes(0xFFFE, {0x00, 0xC0}); // Vector IRQ/BRK -> $C000
    cpu_.setHaltOnBrk(false);

    switch (scenario) {
        case DemoScenario::WRITE_CORRUPTION:
            memory_.write(0xD000, 0xAA); // Dato protegido del supervisor
            // LDA #$FF; STA $D000; NOP
            memory_.loadProgram(0x8000, {0xA9, 0xFF, 0x8D, 0x00, 0xD0, 0xEA});
            break;

        case DemoScenario::NX_EXECUTION:
            // Payload malicioso en zona de datos $0300 (solo RW-): LDA #$99; STA $0200
            memory_.loadProgram(0x0300, {0xA9, 0x99, 0x8D, 0x00, 0x02});
            // Código de usuario salta a datos: JMP $0300
            memory_.loadProgram(0x8000, {0x4C, 0x00, 0x03});
            break;

        case DemoScenario::READ_LEAK:
            memory_.write(0xD010, 0x77); // Secreto en zona supervisor
            // LDA $D010; STA $0200
            memory_.loadProgram(0x8000, {0xAD, 0x10, 0xD0, 0x8D, 0x00, 0x02});
            break;

        case DemoScenario::SYSCALL_BRK:
            memory_.write(0xD000, 0x00);
            // Usuario ($8000): BRK #$01; LDA #$42; NOP
            memory_.loadProgram(0x8000, {0x00, 0x01, 0xA9, 0x42, 0xEA});
            // Supervisor ($C000): LDA #$88; STA $D000; RTI
            memory_.loadProgram(0xC000, {0xA9, 0x88, 0x8D, 0x00, 0xD0, 0x40});
            break;

        case DemoScenario::VIOLATION_HANDLER:
            memory_.write(0xD000, 0xAA); // Dato protegido del supervisor
            memory_.loadBytes(0xFFF8, {0x00, 0xC1}); // Vector de violación -> $C100
            // Usuario ($8000): LDA #$FF; STA $D000 (viola); LDA #$01 (no se ejecuta); NOP
            memory_.loadProgram(0x8000, {0xA9, 0xFF, 0x8D, 0x00, 0xD0, 0xA9, 0x01, 0xEA});
            // Punto de recuperación del usuario ($8010): LDA #$77; NOP
            memory_.loadProgram(0x8010, {0xA9, 0x77, 0xEA});
            // Manejador ($C100): registra la falta en $D001, redirige el retorno a $8010 y hace RTI
            memory_.loadProgram(0xC100, {
                0xA9, 0xEE,             // LDA #$EE
                0x8D, 0x01, 0xD0,       // STA $D001
                0xBA,                   // TSX
                0xA9, 0x10,             // LDA #$10
                0x9D, 0x02, 0x01,       // STA $0102,X  (PC bajo apilado)
                0xA9, 0x80,             // LDA #$80
                0x9D, 0x03, 0x01,       // STA $0103,X  (PC alto apilado)
                0x40                    // RTI
            });
            break;
    }

    // Cada escenario fija su propia política ante violaciones
    violation_policy_ = (scenario == DemoScenario::VIOLATION_HANDLER)
                            ? ViolationPolicy::VECTOR
                            : ViolationPolicy::HALT;

    reset();
    if (enable_security) {
        secure_bus_.privilegeManager().dropToUser();
    }
}

} // namespace secure6502