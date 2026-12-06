#include "core/CPU.hpp"
#include "debugger/Debugger.hpp"
#include "memory/MemorySystem.hpp"
#include "security/SecureMemoryBus.hpp"
#include <cassert>
#include <iostream>

using namespace secure6502;

namespace {

void configureStandardMemoryMap(SecureMemoryBus& sec_bus) {
    auto& mpu = sec_bus.memoryProtection();
    mpu.reset();
    mpu.setRegionPermissions(0x0000, 0x01FF, Permission::RW, Permission::RW);
    mpu.setRegionPermissions(0x0200, 0x03FF, Permission::RW, Permission::RW);
    mpu.setRegionPermissions(0x8000, 0x9FFF, Permission::RX, Permission::RWX);
    mpu.setRegionPermissions(0xC000, 0xCFFF, Permission::NONE, Permission::RX);
    mpu.setRegionPermissions(0xD000, 0xDFFF, Permission::NONE, Permission::RW);
    mpu.setRegionPermissions(0xFF00, 0xFFFF, Permission::NONE, Permission::RX);
}

} // namespace

void testAbortRestoresInstructionStart() {
    MemorySystem mem;
    SecureMemoryBus sec_bus(mem);
    CPU cpu(sec_bus);
    sec_bus.attachToCpu(cpu);
    configureStandardMemoryMap(sec_bus);

    mem.setResetVector(0x8000);
    mem.loadBytes(0xFFF8, {0x00, 0xC1}); // Vector de violacion -> $C100
    // $8000: LDA #$11 ; $8002: LDA $D000 (lectura no autorizada)
    mem.loadProgram(0x8000, {0xA9, 0x11, 0xAD, 0x00, 0xD0});

    cpu.reset(); // 7 ciclos
    sec_bus.privilegeManager().dropToUser();
    cpu.step();  // LDA #$11 -> 9 ciclos

    bool caught = false;
    try {
        cpu.step(); // LDA $D000
    } catch (const SecurityException&) {
        caught = true;
    }
    assert(caught);

    // Sin abortar, el PC ya consumio opcode y operandos
    assert(cpu.registers().PC == 0x8005);

    cpu.abortInstruction();
    assert(cpu.registers().PC == 0x8002);  // Apunta a la instruccion infractora
    assert(cpu.registers().A == 0x11);     // Registros intactos
    assert(cpu.totalCycles() == 9);

    // El supervisor (elevado por la excepcion) entra al vector de violacion
    cpu.enterException(0xFFF8);
    assert(cpu.registers().PC == 0xC100);
    assert(cpu.registers().SP == 0xFA);
    assert(mem.read(0x01FD) == 0x80);      // PC alto apilado
    assert(mem.read(0x01FC) == 0x02);      // PC bajo apilado
    assert(mem.read(0x01FB) == 0x24);      // P con B=0, U=1
    assert(cpu.registers().getFlag(StatusFlag::I) == true);
    assert(cpu.totalCycles() == 16);       // 9 + 7 de la entrada a la excepcion
    std::cout << "[OK] abortInstruction() restaura el estado y enterException() apila el marco\n";
}

void testHandlerRecoversExecution() {
    Debugger dbg;

    // Los escenarios originales conservan la politica HALT
    dbg.loadDemoScenario(DemoScenario::WRITE_CORRUPTION, true);
    assert(dbg.violationPolicy() == ViolationPolicy::HALT);

    dbg.loadDemoScenario(DemoScenario::VIOLATION_HANDLER, true);
    assert(dbg.violationPolicy() == ViolationPolicy::VECTOR);

    dbg.addBreakpoint(0x8012); // NOP final del punto de recuperacion
    dbg.run(100);

    assert(dbg.cpu().registers().PC == 0x8012);
    assert(dbg.state() == ExecutionState::PAUSED);
    assert(dbg.cpu().registers().A == 0x77);          // Codigo de recuperacion ejecutado
    assert(dbg.memory().read(0xD000) == 0xAA);        // Dato protegido intacto
    assert(dbg.memory().read(0xD001) == 0xEE);        // El manejador registro la falta

    // El modo y la pila de contexto quedaron limpios tras el RTI
    assert(dbg.securityBus().privilegeManager().currentMode() == PrivilegeMode::USER);
    assert(dbg.securityBus().privilegeManager().contextDepth() == 0);
    assert(dbg.cpu().registers().SP == 0xFD);

    // La violacion quedo registrada con su direccion y ciclo
    assert(dbg.securityBus().logger().events().size() == 1);
    assert(dbg.lastViolation().has_value());
    assert(dbg.lastViolation()->target_address == 0xD000);
    assert(dbg.lastViolation()->operation == AccessType::WRITE);
    assert(dbg.lastViolation()->cycle == 9);

    // La instruccion infractora aparece marcada en la traza
    bool marked = false;
    for (const auto& entry : dbg.traceHistory()) {
        if (entry.instruction.find("[VIOLACION]") != std::string::npos) {
            marked = true;
            assert(entry.pc == 0x8002);
            assert(entry.mode == PrivilegeMode::USER);
        }
    }
    assert(marked);
    std::cout << "[OK] El supervisor atiende la violacion y el usuario retoma la ejecucion\n";
}

void testSupervisorFaultIsFatal() {
    Debugger dbg;
    dbg.loadDemoScenario(DemoScenario::WRITE_CORRUPTION, true);
    dbg.setViolationPolicy(ViolationPolicy::VECTOR); // Vector $FFF8 sin configurar (= $0000)

    size_t executed = dbg.run(50);

    // LDA #$FF (1) + violacion de USER atendida (2); luego el supervisor intenta
    // ejecutar en $0000 (RW-, sin X): falta del supervisor -> fatal
    assert(executed == 2);
    assert(dbg.state() == ExecutionState::SECURITY_VIOLATION);
    assert(dbg.lastViolation().has_value());
    assert(dbg.lastViolation()->mode == PrivilegeMode::SUPERVISOR);
    assert(dbg.lastViolation()->operation == AccessType::EXECUTE);
    assert(dbg.lastViolation()->target_address == 0x0000);
    assert(dbg.memory().read(0xD000) == 0xAA); // El dato sigue protegido
    std::cout << "[OK] Una violacion del supervisor es fatal (sin bucle de doble falta)\n";
}

int main() {
    testAbortRestoresInstructionStart();
    testHandlerRecoversExecution();
    testSupervisorFaultIsFatal();
    std::cout << "Todas las pruebas de la politica de violaciones pasaron.\n";
    return 0;
}
