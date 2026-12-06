#include "examples/ExamplePrograms.hpp"
#include <cassert>
#include <iostream>
#include <string>

using namespace secure6502;

namespace {

const ExampleProgram& get(int id) {
    const ExampleProgram* p = findExampleProgram(std::to_string(id));
    assert(p != nullptr);
    return *p;
}

} // namespace

void testCatalog() {
    assert(examplePrograms().size() == 4);
    assert(findExampleProgram("nx") != nullptr);
    assert(findExampleProgram("nx")->id == 2);
    assert(findExampleProgram("3")->name == "leak");
    assert(findExampleProgram("inexistente") == nullptr);
    std::cout << "[OK] Catalogo de experimentos verificado\n";
}

void testExperiment1Corruption() {
    const ExampleProgram& p = get(1);

    // 6502 clasico: el puntero corrupto sobrescribe el dato del supervisor
    ExperimentResult classic = runExample(p, false);
    assert(classic.completed);
    assert(classic.violations == 0);
    assert(classic.probe_initial == 0xAA);
    assert(classic.probe_value == 0xFF);
    assert(classic.probeChanged());

    // Secure6502 / HALT: la MPU bloquea el STA y detiene la ejecucion
    ExperimentResult halt = runExample(p, true, ViolationPolicy::HALT);
    assert(!halt.completed);
    assert(halt.final_state == ExecutionState::SECURITY_VIOLATION);
    assert(halt.violations == 1);
    assert(!halt.probeChanged());
    assert(halt.violation.has_value());
    assert(halt.violation->operation == AccessType::WRITE);
    assert(halt.violation->target_address == 0xD000);
    assert(halt.violation->instruction_pc == 0x800C);
    assert(halt.violation->mode == PrivilegeMode::USER);

    // Secure6502 / VECTOR: el supervisor atiende la falta y el usuario se recupera
    ExperimentResult vec = runExample(p, true, ViolationPolicy::VECTOR);
    assert(vec.completed);
    assert(vec.violations == 1);
    assert(!vec.probeChanged());
    assert(vec.final_pc == 0x8105);
    assert(vec.final_mode == PrivilegeMode::USER);
    std::cout << "[OK] Experimento 1: corrupcion de memoria (clasico / HALT / VECTOR)\n";
}

void testExperiment2Nx() {
    const ExampleProgram& p = get(2);

    // 6502 clasico: ejecuta el payload inyectado en datos
    ExperimentResult classic = runExample(p, false);
    assert(classic.completed);
    assert(classic.violations == 0);
    assert(classic.probe_initial == 0x00);
    assert(classic.probe_value == 0x99);

    // Secure6502 / HALT: el fetch en $0300 se rechaza antes de decodificar el opcode
    ExperimentResult halt = runExample(p, true, ViolationPolicy::HALT);
    assert(!halt.completed);
    assert(halt.final_state == ExecutionState::SECURITY_VIOLATION);
    assert(halt.violations == 1);
    assert(!halt.probeChanged());
    assert(halt.violation->operation == AccessType::EXECUTE);
    assert(halt.violation->target_address == 0x0300);

    ExperimentResult vec = runExample(p, true, ViolationPolicy::VECTOR);
    assert(vec.completed);
    assert(vec.violations == 1);
    assert(!vec.probeChanged());
    assert(vec.final_pc == 0x8105);
    assert(vec.final_mode == PrivilegeMode::USER);
    std::cout << "[OK] Experimento 2: ejecucion de datos NX (clasico / HALT / VECTOR)\n";
}

void testExperiment3Leak() {
    const ExampleProgram& p = get(3);

    // 6502 clasico: el secreto se filtra a la zona de datos del usuario
    ExperimentResult classic = runExample(p, false);
    assert(classic.completed);
    assert(classic.probe_initial == 0x00);
    assert(classic.probe_value == 0x77);

    // Secure6502: la lectura se bloquea y el secreto no se filtra
    ExperimentResult halt = runExample(p, true, ViolationPolicy::HALT);
    assert(!halt.completed);
    assert(halt.violations == 1);
    assert(!halt.probeChanged());
    assert(halt.violation->operation == AccessType::READ);
    assert(halt.violation->target_address == 0xD010);
    assert(halt.violation->instruction_pc == 0x8000);

    ExperimentResult vec = runExample(p, true, ViolationPolicy::VECTOR);
    assert(vec.completed);
    assert(vec.violations == 1);
    assert(!vec.probeChanged());
    assert(vec.final_pc == 0x8105);
    std::cout << "[OK] Experimento 3: lectura de secretos (clasico / HALT / VECTOR)\n";
}

void testExperiment4Syscall() {
    const ExampleProgram& p = get(4);

    ExperimentResult classic = runExample(p, false);
    ExperimentResult halt = runExample(p, true, ViolationPolicy::HALT);
    ExperimentResult vec = runExample(p, true, ViolationPolicy::VECTOR);

    for (const ExperimentResult* r : {&classic, &halt, &vec}) {
        assert(r->completed);                 // El servicio legitimo se completa en todos los modos
        assert(r->violations == 0);
        assert(r->probe_initial == 0x00);
        assert(r->probe_value == 0x88);       // El supervisor escribio en la zona protegida
        assert(r->final_pc == 0x8007);        // El usuario continuo tras el RTI
    }
    assert(halt.final_mode == PrivilegeMode::USER);
    assert(vec.final_mode == PrivilegeMode::USER);

    // La proteccion no agrega ciclos ni instrucciones a un programa legitimo
    assert(halt.steps == classic.steps);
    assert(halt.cycles == classic.cycles);
    assert(vec.cycles == classic.cycles);
    std::cout << "[OK] Experimento 4: llamada al sistema legitima sin sobrecosto de ciclos\n";
}

int main() {
    testCatalog();
    testExperiment1Corruption();
    testExperiment2Nx();
    testExperiment3Leak();
    testExperiment4Syscall();
    std::cout << "Todas las pruebas de los experimentos pasaron.\n";
    return 0;
}
