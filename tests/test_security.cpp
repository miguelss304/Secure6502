#include "core/CPU.hpp"
#include "memory/MemorySystem.hpp"
#include "security/SecureMemoryBus.hpp"
#include <cassert>
#include <iostream>

using namespace secure6502;

void configureStandardMemoryMap(SecureMemoryBus& sec_bus) {
    auto& mpu = sec_bus.memoryProtection();
    mpu.reset();
    // Página cero y pila ($0000-$01FF): RW para ambos
    mpu.setRegionPermissions(0x0000, 0x01FF, Permission::RW, Permission::RW);
    // Datos de usuario ($0200-$03FF): RW para ambos
    mpu.setRegionPermissions(0x0200, 0x03FF, Permission::RW, Permission::RW);
    // Código de usuario ($8000-$9FFF): R-X para usuario, RWX para supervisor
    mpu.setRegionPermissions(0x8000, 0x9FFF, Permission::RX, Permission::RWX);
    // Código supervisor ($C000-$CFFF): --- para usuario, R-X para supervisor
    mpu.setRegionPermissions(0xC000, 0xCFFF, Permission::NONE, Permission::RX);
    // Datos supervisor ($D000-$DFFF): --- para usuario, RW- para supervisor
    mpu.setRegionPermissions(0xD000, 0xDFFF, Permission::NONE, Permission::RW);
    // Vectores del sistema ($FF00-$FFFF): --- para usuario, R-X para supervisor
    mpu.setRegionPermissions(0xFF00, 0xFFFF, Permission::NONE, Permission::RX);
}

void testComparisonWriteProtection() {
    MemorySystem mem;
    SecureMemoryBus sec_bus(mem);
    CPU cpu(sec_bus);
    configureStandardMemoryMap(sec_bus);

    mem.setResetVector(0x8000);
    mem.write(0xD000, 0xAA); // Dato crítico en región supervisor

    // Programa de usuario: LDA #$FF; STA $D000
    mem.loadProgram(0x8000, {0xA9, 0xFF, 0x8D, 0x00, 0xD0});

    // 1. Modo 6502 clásico (seguridad desactivada): logra corromper $D000
    sec_bus.setEnabled(false);
    cpu.reset();
    cpu.step();
    cpu.step();
    assert(mem.read(0xD000) == 0xFF);

    // 2. Modo Secure6502 (seguridad activada): bloquea escritura desde USER
    mem.write(0xD000, 0xAA);
    sec_bus.setEnabled(true);
    sec_bus.resetSecurityState();
    cpu.reset();
    sec_bus.privilegeManager().dropToUser();

    cpu.step(); // LDA #$FF (permitido)
    bool caught = false;
    try {
        cpu.step(); // STA $D000 (debe fallar)
    } catch (const SecurityException& ex) {
        caught = true;
        assert(ex.event().operation == AccessType::WRITE);
        assert(ex.event().target_address == 0xD000);
        assert(ex.event().mode == PrivilegeMode::USER);
    }

    assert(caught);
    assert(mem.read(0xD000) == 0xAA); // Dato protegido intacto
    assert(sec_bus.privilegeManager().isSupervisor()); // Elevado a supervisor tras excepción
    assert(sec_bus.logger().events().size() == 1);
    std::cout << "[OK] Experimento 1: Proteccion contra corrupcion de memoria (WRITE) verificada\n";
}

void testNonExecutableDataProtection() {
    MemorySystem mem;
    SecureMemoryBus sec_bus(mem);
    CPU cpu(sec_bus);
    configureStandardMemoryMap(sec_bus);

    mem.setResetVector(0x8000);
    // Inyectar opcode NOP ($EA) en zona de datos de usuario $0300 (solo RW-, sin X)
    mem.write(0x0300, 0xEA);
    // Código en $8000 salta a datos: JMP $0300
    mem.loadProgram(0x8000, {0x4C, 0x00, 0x03});

    cpu.reset();
    sec_bus.privilegeManager().dropToUser();
    cpu.step(); // JMP $0300 actualiza PC a $0300

    bool caught = false;
    try {
        cpu.step(); // Intenta hacer fetch en $0300 sin permiso EXECUTE
    } catch (const SecurityException& ex) {
        caught = true;
        assert(ex.event().operation == AccessType::EXECUTE);
        assert(ex.event().target_address == 0x0300);
    }

    assert(caught);
    std::cout << "[OK] Experimento 2: Proteccion NX (bloqueo de ejecucion en datos) verificada\n";
}

void testConfidentialityReadProtection() {
    MemorySystem mem;
    SecureMemoryBus sec_bus(mem);
    CPU cpu(sec_bus);
    configureStandardMemoryMap(sec_bus);

    mem.setResetVector(0x8000);
    mem.write(0xD010, 0x77); // Secreto del supervisor
    // Intento de lectura no autorizada: LDA $D010
    mem.loadProgram(0x8000, {0xAD, 0x10, 0xD0});

    cpu.reset();
    sec_bus.privilegeManager().dropToUser();

    bool caught = false;
    try {
        cpu.step();
    } catch (const SecurityException& ex) {
        caught = true;
        assert(ex.event().operation == AccessType::READ);
        assert(ex.event().target_address == 0xD010);
    }

    assert(caught);
    std::cout << "[OK] Experimento 3: Aislamiento de lectura confidencial (READ) verificado\n";
}

void testSyscallBrkAndRtiTransition() {
    MemorySystem mem;
    SecureMemoryBus sec_bus(mem);
    CPU cpu(sec_bus);
    sec_bus.attachToCpu(cpu);
    configureStandardMemoryMap(sec_bus);

    // Configurar vector IRQ/BRK ($FFFE-$FFFF) -> $C000 (rutina del supervisor)
    mem.loadBytes(0xFFFE, {0x00, 0xC0});
    mem.setResetVector(0x8000);
    mem.write(0xD000, 0x00);

    // Usuario ($8000): BRK (0x00) + byte servicio (0x01); luego LDA #$42 (en $8002)
    mem.loadProgram(0x8000, {0x00, 0x01, 0xA9, 0x42});

    // Supervisor ($C000): LDA #$88; STA $D000; RTI
    mem.loadProgram(0xC000, {0xA9, 0x88, 0x8D, 0x00, 0xD0, 0x40});

    cpu.reset();
    sec_bus.privilegeManager().dropToUser();
    assert(sec_bus.privilegeManager().currentMode() == PrivilegeMode::USER);

    // 1. Usuario ejecuta BRK -> eleva a SUPERVISOR y salta a $C000
    cpu.step();
    assert(sec_bus.privilegeManager().isSupervisor());
    assert(cpu.registers().PC == 0xC000);

    // 2. Supervisor ejecuta servicio privilegiado (escribe en $D000) y retorna con RTI
    cpu.step(); // LDA #$88
    cpu.step(); // STA $D000
    assert(mem.read(0xD000) == 0x88);

    cpu.step(); // RTI -> vuelve a $8002 y restaura modo USER
    assert(cpu.registers().PC == 0x8002);
    assert(sec_bus.privilegeManager().currentMode() == PrivilegeMode::USER);

    // 3. Usuario continúa su ejecución normal
    cpu.step(); // LDA #$42
    assert(cpu.registers().A == 0x42);
    assert(!sec_bus.logger().hasViolations());
    std::cout << "[OK] Experimento 4: Llamada al sistema BRK -> SUPERVISOR -> RTI -> USER verificada\n";
}

int main() {
    testComparisonWriteProtection();
    testNonExecutableDataProtection();
    testConfidentialityReadProtection();
    testSyscallBrkAndRtiTransition();
    std::cout << "Todas las pruebas de seguridad de Secure6502 pasaron.\n";
    return 0;
}