#pragma once
#include "debugger/Debugger.hpp"
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <vector>

// Puente entre el motor C++ (Debugger) y la interfaz Qt. No duplica lógica de emulación:
// solo orquesta la ejecución por lotes y notifica a la interfaz a ~30 FPS.
class EmulatorController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(bool securityEnabled READ securityEnabled WRITE setSecurityEnabled NOTIFY securityChanged)
    Q_PROPERTY(QString privilegeMode READ privilegeMode NOTIFY stateUpdated)
    Q_PROPERTY(QString executionState READ executionState NOTIFY stateUpdated)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY stateUpdated)
    Q_PROPERTY(int violationCount READ violationCount NOTIFY stateUpdated)
    Q_PROPERTY(int pc READ pc NOTIFY stateUpdated)
    Q_PROPERTY(QString lastViolationText READ lastViolationText NOTIFY stateUpdated)

public:
    explicit EmulatorController(QObject* parent = nullptr);

    // Propiedades
    bool running() const { return timer_.isActive(); }
    bool securityEnabled() const { return security_enabled_; }
    QString privilegeMode() const;   // "USER", "SUPERVISOR" o "CLASSIC" (seguridad desactivada)
    QString executionState() const;
    QString statusMessage() const;
    int violationCount() const;
    int pc() const;
    QString lastViolationText() const; // p. ej. "WRITE en $D000 desde USER (PC=$800C)"; vacío si no hay

    // Catálogo de escenarios: 5 demostraciones del Debugger + 4 experimentos comparativos
    QStringList scenarioNames() const { return names_; }
    int currentScenario() const { return current_; }

    // Acceso de solo lectura al motor para los paneles
    const secure6502::Debugger& debugger() const { return dbg_; }

public slots:
    void run();
    void pause();
    void stepInstruction();
    void reset();                        // Recarga el escenario actual (restaura memoria y registros)
    void loadScenario(int index);
    void setSecurityEnabled(bool enabled); // Reinicia el escenario actual con/sin protección
    void setViolationPolicyVector(bool vector); // Solo aplica a los experimentos
    void setSpeed(int instructions_per_second);
    void toggleBreakpoint(quint16 address);

signals:
    void stateUpdated();
    void runningChanged(bool running);
    void securityChanged(bool enabled);
    void scenarioReloaded(); // Se cargó o reinició un escenario (la interfaz recentra la memoria)

private slots:
    void tick();

private:
    struct Entry {
        bool is_example;
        secure6502::DemoScenario demo;
        int example_id;
    };

    void stopTimer();
    void reloadCurrent();
    void markFinishedIfLooping(uint16_t pc_before);

    secure6502::Debugger dbg_;
    QTimer timer_;
    std::vector<Entry> entries_;
    QStringList names_;

    int current_ = -1;
    bool security_enabled_ = true;
    secure6502::ViolationPolicy policy_ = secure6502::ViolationPolicy::HALT;
    int speed_ = 100;          // instrucciones por segundo
    double accum_ = 0.0;       // fracción de instrucción acumulada entre ticks
    bool skip_breakpoint_ = true;
    bool finished_ = false;    // el programa alcanzó su bucle final (JMP *)
    QString note_;             // mensaje propio del controlador (breakpoint, fin de programa)
};
