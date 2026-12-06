#include "examples/ExamplePrograms.hpp"

namespace secure6502 {

namespace {

// Memoria compartida por todos los experimentos:
//   $FFFC  RESET            -> $8000 (punto de entrada del usuario)
//   $FFFE  BRK/IRQ          -> $C000 (servicio de sistema del supervisor)
//   $FFF8  violacion MPU    -> $C100 (solo se usa con la politica VECTOR)
//   $8100  punto de recuperacion del usuario
//   $C100  manejador de violaciones del supervisor
//
// Convencion de fin de programa: bucle "JMP *" (la CLI detecta PC estable).
std::vector<MemorySegment> withCommon(std::vector<MemorySegment> specific) {
    std::vector<MemorySegment> all = {
        {0xFFFC, {0x00, 0x80}},
        {0xFFFE, {0x00, 0xC0}},
        {0xFFF8, {0x00, 0xC1}},

        // Recuperacion del usuario ($8100):
        //   LDA #$55; STA $0201; JMP $8105   (marca que se retomo la ejecucion y termina)
        {0x8100, {0xA9, 0x55, 0x8D, 0x01, 0x02, 0x4C, 0x05, 0x81}},

        // Manejador de violaciones ($C100), modo SUPERVISOR:
        //   LDA #$EE; STA $D001     registra la falta en datos del supervisor
        //   TSX                      X = SP (el marco apilado queda en $0101+X...)
        //   LDA #$00; STA $0102,X    PC apilado (bajo)  -> $00
        //   LDA #$81; STA $0103,X    PC apilado (alto)  -> $81  (retorno a $8100)
        //   RTI                      restaura el modo USER y salta a $8100
        {0xC100, {0xA9, 0xEE,
                  0x8D, 0x01, 0xD0,
                  0xBA,
                  0xA9, 0x00,
                  0x9D, 0x02, 0x01,
                  0xA9, 0x81,
                  0x9D, 0x03, 0x01,
                  0x40}},
    };
    all.insert(all.end(), specific.begin(), specific.end());
    return all;
}

std::vector<ExampleProgram> buildPrograms() {
    std::vector<ExampleProgram> list;

    // ---------------------------------------------------------------------------------
    // Experimento 1: corrupcion de memoria del sistema
    // Un puntero corrupto en pagina cero apunta a datos del supervisor ($D000).
    // ---------------------------------------------------------------------------------
    list.push_back(ExampleProgram{
        1, "corruption", "Corrupcion de memoria del sistema",
        "Un programa de usuario con un puntero corrupto escribe sobre datos del supervisor ($D000).",
        withCommon({
            {0x8000, {
                0xA9, 0x00,        // $8000 LDA #$00
                0x85, 0x10,        // $8002 STA $10       puntero (bajo)
                0xA9, 0xD0,        // $8004 LDA #$D0
                0x85, 0x11,        // $8006 STA $11       puntero (alto) = $D000
                0xA0, 0x00,        // $8008 LDY #$00
                0xA9, 0xFF,        // $800A LDA #$FF
                0x91, 0x10,        // $800C STA ($10),Y   escribe sobre $D000
                0x4C, 0x0E, 0x80   // $800E JMP $800E     fin
            }},
        }),
        { {0xD000, 0xAA} },
        0xD000, "$D000 (dato del supervisor)"
    });

    // ---------------------------------------------------------------------------------
    // Experimento 2: ejecucion de datos (simulacion de buffer overflow / NX)
    // El usuario salta a un payload inyectado en una zona de datos sin permiso X.
    // ---------------------------------------------------------------------------------
    list.push_back(ExampleProgram{
        2, "nx", "Ejecucion de datos (NX)",
        "Un programa de usuario salta a un payload inyectado en un buffer de datos ($0300, sin permiso X).",
        withCommon({
            {0x8000, {
                0x4C, 0x00, 0x03   // $8000 JMP $0300
            }},
            {0x0300, {             // Payload inyectado en datos
                0xA9, 0x99,        // $0300 LDA #$99
                0x8D, 0x00, 0x02,  // $0302 STA $0200
                0x4C, 0x05, 0x03   // $0305 JMP $0305     fin
            }},
        }),
        {},
        0x0200, "$0200 (resultado del payload)"
    });

    // ---------------------------------------------------------------------------------
    // Experimento 3: lectura no autorizada de secretos del supervisor
    // ---------------------------------------------------------------------------------
    list.push_back(ExampleProgram{
        3, "leak", "Lectura no autorizada de secretos",
        "Un programa de usuario intenta leer un secreto del supervisor ($D010) y copiarlo a su zona de datos.",
        withCommon({
            {0x8000, {
                0xAD, 0x10, 0xD0,  // $8000 LDA $D010     lectura del secreto
                0x8D, 0x00, 0x02,  // $8003 STA $0200     lo copia a datos de usuario
                0x4C, 0x06, 0x80   // $8006 JMP $8006     fin
            }},
        }),
        { {0xD010, 0x77} },
        0x0200, "$0200 (copia del secreto)"
    });

    // ---------------------------------------------------------------------------------
    // Experimento 4: llamada legitima al sistema (BRK / RTI)
    // ---------------------------------------------------------------------------------
    list.push_back(ExampleProgram{
        4, "syscall", "Llamada legitima al sistema (BRK/RTI)",
        "El usuario solicita un servicio con BRK; el supervisor escribe en una zona protegida y retorna con RTI.",
        withCommon({
            {0x8000, {
                0x00, 0x01,        // $8000 BRK #$01      solicitud de servicio
                0xA9, 0x42,        // $8002 LDA #$42
                0x8D, 0x00, 0x02,  // $8004 STA $0200
                0x4C, 0x07, 0x80   // $8007 JMP $8007     fin
            }},
            {0xC000, {             // Servicio del supervisor
                0xA9, 0x88,        // $C000 LDA #$88
                0x8D, 0x00, 0xD0,  // $C002 STA $D000
                0x40               // $C005 RTI
            }},
        }),
        { {0xD000, 0x00} },
        0xD000, "$D000 (zona del supervisor)"
    });

    return list;
}

} // namespace

const std::vector<ExampleProgram>& examplePrograms() {
    static const std::vector<ExampleProgram> programs = buildPrograms();
    return programs;
}

const ExampleProgram* findExampleProgram(const std::string& key) {
    for (const auto& p : examplePrograms()) {
        if (p.name == key || std::to_string(p.id) == key) {
            return &p;
        }
    }
    return nullptr;
}

void loadExample(Debugger& dbg,
                 const ExampleProgram& program,
                 bool secure,
                 ViolationPolicy policy) {
    dbg.memory().clear();
    dbg.clearBreakpoints();
    dbg.securityBus().setEnabled(secure);
    dbg.setViolationPolicy(policy);

    MemorySystem& mem = dbg.memory();
    for (const auto& seg : program.segments) {
        mem.loadBytes(seg.address, seg.bytes);
    }
    for (const auto& b : program.initial_data) {
        mem.write(b.address, b.value);
    }

    dbg.reset();
    if (secure) {
        dbg.securityBus().privilegeManager().dropToUser();
    }
    mem.resetStats(); // Las metricas del bus cubren solo la ejecucion del programa
}

ExperimentResult runExample(const ExampleProgram& program,
                            bool secure,
                            ViolationPolicy policy,
                            size_t max_steps) {
    Debugger dbg;
    loadExample(dbg, program, secure, policy);
    MemorySystem& mem = dbg.memory();

    ExperimentResult r;
    r.secure = secure;
    r.policy = policy;
    r.probe_initial = mem.peek(program.probe_address);

    const uint64_t cycles_start = dbg.cpu().totalCycles();

    while (r.steps < max_steps) {
        uint16_t pc_before = dbg.cpu().registers().PC;
        if (!dbg.step()) {
            break;
        }
        r.steps++;
        if (dbg.cpu().registers().PC == pc_before) { // "JMP *": fin del programa
            r.completed = true;
            break;
        }
    }

    r.final_state = dbg.state();
    r.cycles = dbg.cpu().totalCycles() - cycles_start;
    r.bus_reads = mem.readCount();
    r.bus_writes = mem.writeCount();
    r.bus_fetches = mem.fetchCount();
    r.final_pc = dbg.cpu().registers().PC;
    r.final_mode = dbg.securityBus().privilegeManager().currentMode();
    r.probe_value = mem.peek(program.probe_address);

    const auto& events = dbg.securityBus().logger().events();
    r.violations = events.size();
    if (!events.empty()) {
        r.violation = events.front();
    }

    if (r.completed) {
        r.outcome = "Completado";
    } else if (r.final_state == ExecutionState::SECURITY_VIOLATION) {
        r.outcome = "Violacion de seguridad (detenido)";
    } else if (r.final_state == ExecutionState::HALTED) {
        r.outcome = "Detenido (HALT o excepcion)";
    } else {
        r.outcome = "Limite de pasos alcanzado";
    }

    return r;
}

} // namespace secure6502
