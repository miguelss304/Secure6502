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

void testViolationRecordsCycle() {
    // Escritura no autorizada: LDA #$FF (2 ciclos) y STA $D000 falla
    {
        MemorySystem mem;
        SecureMemoryBus sec_bus(mem);
        CPU cpu(sec_bus);
        sec_bus.attachToCpu(cpu);
        configureStandardMemoryMap(sec_bus);

        mem.setResetVector(0x8000);
        mem.loadProgram(0x8000, {0xA9, 0xFF, 0x8D, 0x00, 0xD0});

        cpu.reset(); // 7 ciclos
        sec_bus.privilegeManager().dropToUser();
        cpu.step();  // LDA #$FF -> 9 ciclos

        bool caught = false;
        try {
            cpu.step(); // STA $D000
        } catch (const SecurityException& ex) {
            caught = true;
            assert(ex.event().cycle == 9); // Ciclo al iniciar la instruccion infractora
            assert(ex.event().instruction_pc == 0x8002);
        }
        assert(caught);
        assert(sec_bus.logger().events().size() == 1);
        assert(sec_bus.logger().events()[0].cycle == 9);
    }

    // Violacion de ejecucion: JMP $0300 (3 ciclos) y el fetch en $0300 falla
    {
        MemorySystem mem;
        SecureMemoryBus sec_bus(mem);
        CPU cpu(sec_bus);
        sec_bus.attachToCpu(cpu);
        configureStandardMemoryMap(sec_bus);

        mem.setResetVector(0x8000);
        mem.loadProgram(0x8000, {0x4C, 0x00, 0x03});

        cpu.reset(); // 7 ciclos
        sec_bus.privilegeManager().dropToUser();
        cpu.step();  // JMP $0300 -> 10 ciclos

        bool caught = false;
        try {
            cpu.step();
        } catch (const SecurityException& ex) {
            caught = true;
            assert(ex.event().operation == AccessType::EXECUTE);
            assert(ex.event().cycle == 10);
        }
        assert(caught);
    }
    std::cout << "[OK] Los eventos de violacion registran el ciclo de reloj\n";
}

void testDebuggerReportsViolationCycle() {
    Debugger dbg;
    dbg.loadDemoScenario(DemoScenario::WRITE_CORRUPTION, true);
    dbg.run(50);

    assert(dbg.state() == ExecutionState::SECURITY_VIOLATION);
    assert(dbg.lastViolation().has_value());
    assert(dbg.lastViolation()->cycle == 9); // reset (7) + LDA #$FF (2)
    std::cout << "[OK] El Debugger expone el ciclo de la ultima violacion\n";
}

void testNestedSyscalls() {
    MemorySystem mem;
    SecureMemoryBus sec_bus(mem);
    CPU cpu(sec_bus);
    sec_bus.attachToCpu(cpu);
    configureStandardMemoryMap(sec_bus);

    mem.setResetVector(0x8000);
    mem.loadBytes(0xFFFE, {0x00, 0xC0}); // BRK -> $C000

    // Usuario: BRK #$01; LDA #$42
    mem.loadProgram(0x8000, {0x00, 0x01, 0xA9, 0x42});

    // Supervisor ($C000): el manejador se invoca dos veces (BRK anidado)
    // C000: INX
    // C001: CPX #$02
    // C003: BEQ $C007   (a la segunda entrada, X=2 y salta al RTI)
    // C005: BRK + relleno (primera entrada: se llama a si mismo)
    // C007: RTI
    mem.loadProgram(0xC000, {0xE8, 0xE0, 0x02, 0xF0, 0x02, 0x00, 0x00, 0x40});

    cpu.reset();
    sec_bus.privilegeManager().dropToUser();
    auto& pm = sec_bus.privilegeManager();
    assert(pm.currentMode() == PrivilegeMode::USER);
    assert(pm.contextDepth() == 0);

    cpu.step(); // 1. BRK desde USER
    assert(pm.isSupervisor());
    assert(pm.contextDepth() == 1);
    assert(cpu.registers().PC == 0xC000);

    cpu.step(); // 2. INX (X=1)
    cpu.step(); // 3. CPX #$02
    cpu.step(); // 4. BEQ no tomado
    assert(cpu.registers().PC == 0xC005);

    cpu.step(); // 5. BRK anidado desde SUPERVISOR
    assert(pm.isSupervisor());
    assert(pm.contextDepth() == 2);
    assert(cpu.registers().PC == 0xC000);

    cpu.step(); // 6. INX (X=2)
    cpu.step(); // 7. CPX #$02
    cpu.step(); // 8. BEQ tomado -> $C007
    assert(cpu.registers().PC == 0xC007);

    cpu.step(); // 9. RTI interno: vuelve a SUPERVISOR
    assert(pm.isSupervisor());
    assert(pm.contextDepth() == 1);
    assert(cpu.registers().PC == 0xC007);

    cpu.step(); // 10. RTI externo: vuelve a USER
    assert(pm.currentMode() == PrivilegeMode::USER);
    assert(pm.contextDepth() == 0);
    assert(cpu.registers().PC == 0x8002);
    assert(cpu.registers().SP == 0xFD); // Pila equilibrada

    cpu.step(); // 11. El usuario continua
    assert(cpu.registers().A == 0x42);
    assert(cpu.registers().X == 0x02);
    assert(!sec_bus.logger().hasViolations());
    std::cout << "[OK] BRK anidado: USER -> SUPERVISOR -> SUPERVISOR -> USER verificado\n";
}

void testForgedRtiDoesNotEscalate() {
    MemorySystem mem;
    SecureMemoryBus sec_bus(mem);
    CPU cpu(sec_bus);
    sec_bus.attachToCpu(cpu);
    configureStandardMemoryMap(sec_bus);

    mem.setResetVector(0x8000);
    mem.loadProgram(0x8000, {0x40}); // RTI directo desde USER

    // El usuario falsifica un marco de pila que apunta al codigo del supervisor ($C000)
    mem.write(0x01FE, 0x00); // P
    mem.write(0x01FF, 0x00); // PC bajo
    mem.write(0x0100, 0xC0); // PC alto (el 3er pop envuelve a $0100)

    cpu.reset();
    sec_bus.privilegeManager().dropToUser();

    cpu.step(); // RTI con pila de modos vacia
    assert(sec_bus.privilegeManager().currentMode() == PrivilegeMode::USER); // Sin escalada
    assert(cpu.registers().PC == 0xC000);

    bool caught = false;
    try {
        cpu.step(); // fetch en $C000 sin permiso X para USER
    } catch (const SecurityException& ex) {
        caught = true;
        assert(ex.event().operation == AccessType::EXECUTE);
        assert(ex.event().target_address == 0xC000);
        assert(ex.event().mode == PrivilegeMode::USER);
    }
    assert(caught);
    std::cout << "[OK] Un RTI falsificado desde USER no escala privilegios\n";
}

void testViolationLeavesRestorableContext() {
    MemorySystem mem;
    SecureMemoryBus sec_bus(mem);
    CPU cpu(sec_bus);
    sec_bus.attachToCpu(cpu);
    configureStandardMemoryMap(sec_bus);

    mem.setResetVector(0x8000);
    mem.loadProgram(0x8000, {0xA9, 0xFF, 0x8D, 0x00, 0xD0});

    cpu.reset();
    auto& pm = sec_bus.privilegeManager();
    pm.dropToUser();
    cpu.step(); // LDA #$FF

    bool caught = false;
    try {
        cpu.step(); // STA $D000
    } catch (const SecurityException&) {
        caught = true;
    }
    assert(caught);

    // Una violacion se comporta como una excepcion de hardware: apila el modo y sube a SUPERVISOR
    assert(pm.isSupervisor());
    assert(pm.contextDepth() == 1);

    // Un manejador que termine con RTI recupera el modo de la tarea interrumpida
    pm.restorePreviousMode();
    assert(pm.currentMode() == PrivilegeMode::USER);
    assert(pm.contextDepth() == 0);

    // Sin manejador, reset() limpia por completo el contexto
    pm.dropToUser();
    sec_bus.resetSecurityState();
    assert(pm.isSupervisor());
    assert(pm.contextDepth() == 0);
    std::cout << "[OK] Tras una violacion el contexto de privilegio es restaurable\n";
}

int main() {
    testViolationRecordsCycle();
    testDebuggerReportsViolationCycle();
    testNestedSyscalls();
    testForgedRtiDoesNotEscalate();
    testViolationLeavesRestorableContext();
    std::cout << "Todas las pruebas de endurecimiento de seguridad pasaron.\n";
    return 0;
}
