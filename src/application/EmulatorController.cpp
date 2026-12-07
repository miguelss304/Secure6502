#include "application/EmulatorController.hpp"
#include "examples/ExamplePrograms.hpp"

using namespace secure6502;

namespace {

constexpr int kTickMs = 33; // ~30 FPS

struct DemoEntry {
    const char* label;
    DemoScenario scenario;
};

const DemoEntry kDemos[] = {
    {"Demo: corrupción de memoria (escritura)", DemoScenario::WRITE_CORRUPTION},
    {"Demo: ejecución de datos (NX)", DemoScenario::NX_EXECUTION},
    {"Demo: lectura de secretos", DemoScenario::READ_LEAK},
    {"Demo: llamada al sistema (BRK/RTI)", DemoScenario::SYSCALL_BRK},
    {"Demo: violación atendida por el supervisor", DemoScenario::VIOLATION_HANDLER},
};

QString hex4(uint16_t value) {
    return QStringLiteral("$") + QString::number(value, 16).rightJustified(4, QLatin1Char('0')).toUpper();
}

} // namespace

EmulatorController::EmulatorController(QObject* parent) : QObject(parent) {
    for (const auto& demo : kDemos) {
        entries_.push_back({false, demo.scenario, 0});
        names_ << QString::fromUtf8(demo.label);
    }
    for (const auto& program : examplePrograms()) {
        entries_.push_back({true, DemoScenario::WRITE_CORRUPTION, program.id});
        names_ << QStringLiteral("Experimento %1: %2")
                      .arg(program.id)
                      .arg(QString::fromStdString(program.title));
    }

    timer_.setInterval(kTickMs);
    connect(&timer_, &QTimer::timeout, this, &EmulatorController::tick);
}

QString EmulatorController::privilegeMode() const {
    if (!security_enabled_) {
        return QStringLiteral("CLASSIC");
    }
    return dbg_.securityBus().privilegeManager().currentMode() == PrivilegeMode::SUPERVISOR
               ? QStringLiteral("SUPERVISOR")
               : QStringLiteral("USER");
}

QString EmulatorController::executionState() const {
    switch (dbg_.state()) {
        case ExecutionState::READY:              return QStringLiteral("Listo");
        case ExecutionState::PAUSED:             return QStringLiteral("Pausado");
        case ExecutionState::HALTED:             return QStringLiteral("Detenido");
        case ExecutionState::SECURITY_VIOLATION: return QStringLiteral("Violación de seguridad");
    }
    return QString();
}

QString EmulatorController::statusMessage() const {
    if (!note_.isEmpty()) {
        return note_;
    }
    return QString::fromStdString(dbg_.statusMessage());
}

int EmulatorController::violationCount() const {
    return static_cast<int>(dbg_.securityBus().logger().events().size());
}

int EmulatorController::pc() const {
    return dbg_.cpu().registers().PC;
}

QString EmulatorController::lastViolationText() const {
    const auto& violation = dbg_.lastViolation();
    if (!violation.has_value()) {
        return QString();
    }
    const char* op = violation->operation == AccessType::READ    ? "READ"
                     : violation->operation == AccessType::WRITE ? "WRITE"
                                                                 : "EXECUTE";
    const char* mode = violation->mode == PrivilegeMode::USER ? "USER" : "SUPERVISOR";
    return QStringLiteral("%1 en %2 desde %3 (PC=%4)")
        .arg(QString::fromLatin1(op), hex4(violation->target_address), QString::fromLatin1(mode),
             hex4(violation->instruction_pc));
}

void EmulatorController::stopTimer() {
    const bool was_running = timer_.isActive();
    timer_.stop();
    if (was_running) {
        emit runningChanged(false);
    }
}

void EmulatorController::reloadCurrent() {
    if (current_ < 0 || current_ >= static_cast<int>(entries_.size())) {
        return;
    }
    stopTimer();

    const Entry& entry = entries_[static_cast<size_t>(current_)];
    if (!entry.is_example) {
        dbg_.loadDemoScenario(entry.demo, security_enabled_);
    } else {
        const ExampleProgram* program = findExampleProgram(std::to_string(entry.example_id));
        if (program) {
            loadExample(dbg_, *program, security_enabled_, policy_);
        }
    }

    note_.clear();
    finished_ = false;
    skip_breakpoint_ = true;
    accum_ = 0.0;
    emit stateUpdated();
    emit scenarioReloaded();
}

void EmulatorController::loadScenario(int index) {
    if (index < 0 || index >= static_cast<int>(entries_.size())) {
        return;
    }
    current_ = index;
    reloadCurrent();
}

void EmulatorController::reset() {
    reloadCurrent();
}

void EmulatorController::setSecurityEnabled(bool enabled) {
    if (enabled == security_enabled_) {
        return;
    }
    security_enabled_ = enabled;
    emit securityChanged(enabled);
    reloadCurrent(); // El modo de privilegio solo es coherente si se reinicia el escenario
}

void EmulatorController::setViolationPolicyVector(bool vector) {
    policy_ = vector ? ViolationPolicy::VECTOR : ViolationPolicy::HALT;
    if (current_ >= 0 && entries_[static_cast<size_t>(current_)].is_example) {
        reloadCurrent();
    }
}

void EmulatorController::setSpeed(int instructions_per_second) {
    speed_ = qMax(1, instructions_per_second);
}

void EmulatorController::toggleBreakpoint(quint16 address) {
    dbg_.toggleBreakpoint(address);
    emit stateUpdated();
}

void EmulatorController::run() {
    if (timer_.isActive() || finished_) {
        return;
    }
    const ExecutionState state = dbg_.state();
    if (state == ExecutionState::HALTED || state == ExecutionState::SECURITY_VIOLATION) {
        return;
    }
    note_.clear();
    skip_breakpoint_ = true; // Permite avanzar si el PC actual tiene un breakpoint
    accum_ = 0.0;
    timer_.start();
    emit runningChanged(true);
    emit stateUpdated();
}

void EmulatorController::pause() {
    if (!timer_.isActive()) {
        return;
    }
    stopTimer();
    emit stateUpdated();
}

void EmulatorController::markFinishedIfLooping(uint16_t pc_before) {
    // Convención de los programas de ejemplo: el fin se señala con un bucle "JMP *"
    if (dbg_.state() == ExecutionState::PAUSED && dbg_.cpu().registers().PC == pc_before) {
        finished_ = true;
        note_ = QStringLiteral("Programa finalizado (bucle en %1)").arg(hex4(pc_before));
    }
}

void EmulatorController::stepInstruction() {
    if (timer_.isActive() || finished_) {
        return;
    }
    note_.clear();
    const uint16_t pc_before = dbg_.cpu().registers().PC;
    if (dbg_.step()) {
        markFinishedIfLooping(pc_before);
    }
    emit stateUpdated();
}

void EmulatorController::tick() {
    accum_ += speed_ * (kTickMs / 1000.0);
    const int budget = static_cast<int>(accum_);
    accum_ -= budget;
    if (budget <= 0) {
        return;
    }

    for (int i = 0; i < budget; ++i) {
        const uint16_t pc_before = dbg_.cpu().registers().PC;

        if (!skip_breakpoint_ && dbg_.hasBreakpoint(pc_before)) {
            note_ = QStringLiteral("Breakpoint alcanzado en %1").arg(hex4(pc_before));
            stopTimer();
            break;
        }
        skip_breakpoint_ = false;

        if (!dbg_.step()) { // Detenido (HALT) o violación de seguridad fatal
            stopTimer();
            break;
        }

        markFinishedIfLooping(pc_before);
        if (finished_) {
            stopTimer();
            break;
        }
    }
    emit stateUpdated();
}
