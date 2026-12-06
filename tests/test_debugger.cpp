#include "debugger/Debugger.hpp"
#include <cassert>
#include <iostream>

using namespace secure6502;

void testDisassemblerOutput() {
    Debugger dbg;
    dbg.memory().loadProgram(0x8000, {
        0xA9, 0x05,       // LDA #$05
        0x8D, 0x00, 0xD0, // STA $D000
        0xD0, 0xF9        // BNE $8000 (-7 desde $8007)
    });

    auto list = dbg.disassembler().disassembleRange(0x8000, 3);
    assert(list.size() == 3);
    assert(list[0].disassembly == "LDA #$05");
    assert(list[0].hex_bytes == "A9 05");
    assert(list[1].disassembly == "STA $D000");
    assert(list[2].disassembly == "BNE $8000");
    std::cout << "[OK] Desensamblador verificado\n";
}

void testDisassemblerHasNoSideEffects() {
    Debugger dbg;
    dbg.memory().loadProgram(0x8000, {0xAD, 0x00, 0xD0}); // LDA $D000
    dbg.memory().resetStats();

    auto inst = dbg.disassembler().disassembleAt(0x8000);
    auto list = dbg.disassembler().disassembleRange(0x8000, 4);

    assert(inst.disassembly == "LDA $D000");
    assert(list.size() == 4);
    assert(dbg.memory().readCount() == 0);
    assert(dbg.memory().writeCount() == 0);
    assert(dbg.memory().fetchCount() == 0);
    std::cout << "[OK] El desensamblador no altera los contadores del bus\n";
}

void testBreakpointsAndTrace() {
    Debugger dbg;
    dbg.securityBus().setEnabled(false);
    dbg.memory().setResetVector(0x8000);
    dbg.memory().loadProgram(0x8000, {
        0xA9, 0x01, // $8000: LDA #$01
        0xE8,       // $8002: INX
        0xE8,       // $8003: INX
        0xEA        // $8004: NOP
    });

    dbg.reset();
    dbg.addBreakpoint(0x8003);
    size_t steps = dbg.run(100);

    assert(steps == 2); // Ejecuta $8000 y $8002, frena antes de $8003
    assert(dbg.cpu().registers().PC == 0x8003);
    assert(dbg.state() == ExecutionState::PAUSED);
    assert(dbg.traceHistory().size() == 2);
    std::cout << "[OK] Breakpoints y traza de ejecucion verificados\n";
}

void testDemoScenariosIntegration() {
    Debugger dbg;

    // 1. Escenario Write Corruption con seguridad activada -> captura excepción sin colgarse
    dbg.loadDemoScenario(DemoScenario::WRITE_CORRUPTION, true);
    dbg.run(50);
    assert(dbg.state() == ExecutionState::SECURITY_VIOLATION);
    assert(dbg.lastViolation().has_value());
    assert(dbg.lastViolation()->target_address == 0xD000);
    assert(dbg.memory().read(0xD000) == 0xAA);

    // 2. Escenario Syscall BRK -> completa servicio privilegiado y vuelve a USER
    dbg.loadDemoScenario(DemoScenario::SYSCALL_BRK, true);
    dbg.addBreakpoint(0x8004); // Parar en el NOP final de usuario
    dbg.run(50);
    assert(dbg.cpu().registers().PC == 0x8004);
    assert(dbg.cpu().registers().A == 0x42);
    assert(dbg.memory().read(0xD000) == 0x88);
    assert(dbg.securityBus().privilegeManager().currentMode() == PrivilegeMode::USER);
    std::cout << "[OK] Escenarios de demostracion y manejo de fallos en Debugger verificados\n";
}

int main() {
    testDisassemblerOutput();
    testBreakpointsAndTrace();
    testDemoScenariosIntegration();
    testDisassemblerHasNoSideEffects();
    std::cout << "Todas las pruebas del Debugger pasaron.\n";
    return 0;
}