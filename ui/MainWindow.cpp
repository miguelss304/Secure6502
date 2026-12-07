#include "MainWindow.hpp"
#include "MemoryModel.hpp"
#include "application/EmulatorController.hpp"

#include <QAbstractItemView>
#include <QAction>
#include <QBrush>
#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QDockWidget>
#include <QFontDatabase>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QSignalBlocker>
#include <QStatusBar>
#include <QTableView>
#include <QTableWidget>
#include <QToolBar>
#include <QVBoxLayout>

#ifdef SECURE6502_WITH_QML
#include <QDirIterator>
#include <QFile>
#include <QQmlContext>
#include <QQmlError>
#include <QQuickWidget>
#include <QUrl>
#endif

using namespace secure6502;

namespace {

QString hexStr(unsigned value, int width) {
    return QString::number(value, 16).rightJustified(width, QLatin1Char('0')).toUpper();
}

QString binStr8(unsigned value) {
    const QString b = QString::number(value, 2).rightJustified(8, QLatin1Char('0'));
    return b.left(4) + QLatin1Char(' ') + b.right(4);
}

QFont monoFont() {
    return QFontDatabase::systemFont(QFontDatabase::FixedFont);
}

const char* accessText(AccessType op) {
    switch (op) {
        case AccessType::READ:    return "READ";
        case AccessType::WRITE:   return "WRITE";
        case AccessType::EXECUTE: return "EXECUTE";
    }
    return "?";
}

const char* modeText(PrivilegeMode mode) {
    return mode == PrivilegeMode::USER ? "USER" : "SUPERVISOR";
}

QTableWidgetItem* makeItem(const QString& text = QString(), bool mono = false) {
    auto* item = new QTableWidgetItem(text);
    item->setFlags(Qt::ItemIsEnabled);
    if (mono) {
        item->setFont(monoFont());
    }
    return item;
}

void configureReadOnlyTable(QTableWidget* table) {
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionMode(QAbstractItemView::NoSelection);
    table->verticalHeader()->setVisible(false);
    table->horizontalHeader()->setStretchLastSection(true);
    table->setAlternatingRowColors(true);
}

} // namespace

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent),
      controller_(new EmulatorController(this)),
      memory_model_(new MemoryModel(controller_, this)) {
    setWindowTitle(QStringLiteral("Secure6502 — Emulador 6502 con aislamiento de memoria"));

    buildCentral();
    buildToolBar();
    buildDocks();

    status_label_ = new QLabel(this);
    statusBar()->addWidget(status_label_, 1);

    connect(controller_, &EmulatorController::stateUpdated, this, &MainWindow::refresh);
    connect(controller_, &EmulatorController::runningChanged, this, &MainWindow::onRunningChanged);
    connect(controller_, &EmulatorController::scenarioReloaded, this, &MainWindow::scrollMemoryToPc);
    connect(controller_, &EmulatorController::securityChanged, this, [this](bool enabled) {
        const QSignalBlocker blocker(security_check_);
        security_check_->setChecked(enabled);
    });

    controller_->loadScenario(0); // Emite stateUpdated -> refresh()
    refresh();
}

// ---------------------------------------------------------------------------------------
// Construcción de la interfaz
// ---------------------------------------------------------------------------------------

void MainWindow::buildToolBar() {
    QToolBar* tb = addToolBar(QStringLiteral("Control"));
    tb->setMovable(false);

    run_action_ = new QAction(QStringLiteral("Ejecutar"), this);
    step_action_ = new QAction(QStringLiteral("Paso"), this);
    reset_action_ = new QAction(QStringLiteral("Reiniciar"), this);
    tb->addAction(run_action_);
    tb->addAction(step_action_);
    tb->addAction(reset_action_);

    connect(run_action_, &QAction::triggered, this, [this]() {
        if (controller_->running()) {
            controller_->pause();
        } else {
            controller_->run();
        }
    });
    connect(step_action_, &QAction::triggered, controller_, &EmulatorController::stepInstruction);
    connect(reset_action_, &QAction::triggered, controller_, &EmulatorController::reset);

    tb->addSeparator();

    tb->addWidget(new QLabel(QStringLiteral(" Escenario: "), this));
    scenario_combo_ = new QComboBox(this);
    scenario_combo_->addItems(controller_->scenarioNames());
    scenario_combo_->setMinimumContentsLength(34);
    tb->addWidget(scenario_combo_);
    connect(scenario_combo_, &QComboBox::activated, controller_, &EmulatorController::loadScenario);

    tb->addSeparator();

    tb->addWidget(new QLabel(QStringLiteral(" Velocidad: "), this));
    speed_combo_ = new QComboBox(this);
    speed_combo_->addItem(QStringLiteral("1 inst/s"), 1);
    speed_combo_->addItem(QStringLiteral("10 inst/s"), 10);
    speed_combo_->addItem(QStringLiteral("100 inst/s"), 100);
    speed_combo_->addItem(QStringLiteral("1.000 inst/s"), 1000);
    speed_combo_->addItem(QStringLiteral("10.000 inst/s"), 10000);
    speed_combo_->addItem(QStringLiteral("Máxima"), 200000);
    speed_combo_->setCurrentIndex(2);
    tb->addWidget(speed_combo_);
    connect(speed_combo_, &QComboBox::currentIndexChanged, this, [this](int index) {
        controller_->setSpeed(speed_combo_->itemData(index).toInt());
    });
    controller_->setSpeed(speed_combo_->currentData().toInt());

    tb->addSeparator();

    security_check_ = new QCheckBox(QStringLiteral("Secure6502"), this);
    security_check_->setChecked(controller_->securityEnabled());
    security_check_->setToolTip(QStringLiteral("Activa o desactiva el aislamiento de memoria. Reinicia el escenario."));
    tb->addWidget(security_check_);
    connect(security_check_, &QCheckBox::toggled, controller_, &EmulatorController::setSecurityEnabled);

    tb->addWidget(new QLabel(QStringLiteral("  Política: "), this));
    policy_combo_ = new QComboBox(this);
    policy_combo_->addItem(QStringLiteral("HALT"));
    policy_combo_->addItem(QStringLiteral("VECTOR"));
    policy_combo_->setToolTip(QStringLiteral("Política ante violaciones (solo aplica a los experimentos)"));
    tb->addWidget(policy_combo_);
    connect(policy_combo_, &QComboBox::currentIndexChanged, this, [this](int index) {
        controller_->setViolationPolicyVector(index == 1);
    });
}

void MainWindow::buildCentral() {
    disasm_table_ = new QTableWidget(kDisasmRows, 4, this);
    disasm_table_->setHorizontalHeaderLabels({QString(), QStringLiteral("Dirección"),
                                              QStringLiteral("Bytes"), QStringLiteral("Instrucción")});
    configureReadOnlyTable(disasm_table_);
    disasm_table_->setAlternatingRowColors(false);
    disasm_table_->setColumnWidth(0, 28);
    disasm_table_->setColumnWidth(1, 90);
    disasm_table_->setColumnWidth(2, 110);
    disasm_table_->verticalHeader()->setDefaultSectionSize(22);
    disasm_table_->setToolTip(QStringLiteral("Doble clic en una fila para alternar un breakpoint"));

    for (int r = 0; r < kDisasmRows; ++r) {
        for (int c = 0; c < 4; ++c) {
            disasm_table_->setItem(r, c, makeItem(QString(), true));
        }
    }
    row_addresses_.assign(kDisasmRows, 0);

    connect(disasm_table_, &QTableWidget::cellDoubleClicked, this, &MainWindow::onDisassemblyDoubleClicked);
    setCentralWidget(disasm_table_);
}

QWidget* MainWindow::buildRegistersPanel() {
    auto* panel = new QWidget(this);
    auto* layout = new QVBoxLayout(panel);

    mode_badge_ = new QLabel(panel);
    mode_badge_->setAlignment(Qt::AlignCenter);
    layout->addWidget(mode_badge_);

    auto* grid = new QGridLayout;
    const char* names[kRegisterCount] = {"A", "X", "Y", "SP", "PC"};
    for (int i = 0; i < kRegisterCount; ++i) {
        auto* name = new QLabel(QString::fromLatin1(names[i]), panel);
        name->setStyleSheet(QStringLiteral("font-weight:bold;"));
        reg_value_[i] = new QLabel(panel);
        reg_value_[i]->setFont(monoFont());
        reg_value_[i]->setTextInteractionFlags(Qt::TextSelectableByMouse);
        grid->addWidget(name, i, 0);
        grid->addWidget(reg_value_[i], i, 1);
    }
    layout->addLayout(grid);

    layout->addWidget(new QLabel(QStringLiteral("Banderas (P)"), panel));
    auto* flags = new QHBoxLayout;
    const char* flag_names[8] = {"N", "V", "-", "B", "D", "I", "Z", "C"};
    for (int i = 0; i < 8; ++i) {
        flag_label_[i] = new QLabel(QString::fromLatin1(flag_names[i]), panel);
        flag_label_[i]->setAlignment(Qt::AlignCenter);
        flag_label_[i]->setMinimumWidth(26);
        flags->addWidget(flag_label_[i]);
    }
    layout->addLayout(flags);

    cycles_label_ = new QLabel(panel);
    violations_label_ = new QLabel(panel);
    layout->addSpacing(8);
    layout->addWidget(cycles_label_);
    layout->addWidget(violations_label_);
    layout->addStretch();
    return panel;
}

QWidget* MainWindow::buildMemoryPanel() {
    auto* panel = new QWidget(this);
    auto* layout = new QVBoxLayout(panel);

    auto* top = new QHBoxLayout;
    top->addWidget(new QLabel(QStringLiteral("Ir a $"), panel));
    goto_edit_ = new QLineEdit(panel);
    goto_edit_->setMaximumWidth(80);
    goto_edit_->setPlaceholderText(QStringLiteral("8000"));
    top->addWidget(goto_edit_);
    top->addStretch();
    layout->addLayout(top);
    connect(goto_edit_, &QLineEdit::returnPressed, this, &MainWindow::onGotoAddress);

    memory_view_ = new QTableView(panel);
    memory_view_->setModel(memory_model_);
    memory_view_->setFont(monoFont());
    memory_view_->setSelectionMode(QAbstractItemView::SingleSelection);
    memory_view_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    memory_view_->verticalHeader()->setDefaultSectionSize(20);
    memory_view_->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    memory_view_->horizontalHeader()->setDefaultSectionSize(26);
    memory_view_->setColumnWidth(MemoryModel::kBytesPerRow, 130); // Columna ASCII
    layout->addWidget(memory_view_, 1);

    auto* legend = new QLabel(panel);
    legend->setTextFormat(Qt::RichText);
    legend->setText(QStringLiteral(
        "<span style='background:#FFE2A8;color:black'>&nbsp;Supervisor&nbsp;</span> "
        "<span style='background:#C4DCFF;color:black'>&nbsp;Código usuario&nbsp;</span> "
        "<span style='background:#CDEBC5;color:black'>&nbsp;Datos usuario&nbsp;</span> "
        "<span style='background:#FFEB3B;color:black'>&nbsp;PC&nbsp;</span> "
        "<span style='background:#FF8A80;color:black'>&nbsp;Violación&nbsp;</span>"));
    layout->addWidget(legend);
    return panel;
}

void MainWindow::buildDocks() {
    // Diagrama de arquitectura animado (QML)
    auto* diagram_dock = new QDockWidget(QStringLiteral("Arquitectura"), this);
    diagram_dock->setWidget(buildDiagramPanel());
    addDockWidget(Qt::TopDockWidgetArea, diagram_dock);

    // CPU
    auto* cpu_dock = new QDockWidget(QStringLiteral("CPU"), this);
    cpu_dock->setWidget(buildRegistersPanel());
    addDockWidget(Qt::RightDockWidgetArea, cpu_dock);

    // Memoria
    auto* mem_dock = new QDockWidget(QStringLiteral("Memoria (64 KB)"), this);
    mem_dock->setWidget(buildMemoryPanel());
    addDockWidget(Qt::LeftDockWidgetArea, mem_dock);

    // Eventos de seguridad
    events_table_ = new QTableWidget(0, 6, this);
    events_table_->setHorizontalHeaderLabels({QStringLiteral("Ciclo"), QStringLiteral("Acceso"),
                                              QStringLiteral("Dirección"), QStringLiteral("Modo"),
                                              QStringLiteral("PC"), QStringLiteral("Motivo")});
    configureReadOnlyTable(events_table_);
    auto* events_dock = new QDockWidget(QStringLiteral("Eventos de seguridad"), this);
    events_dock->setWidget(events_table_);
    addDockWidget(Qt::BottomDockWidgetArea, events_dock);

    // Traza de ejecución
    trace_table_ = new QTableWidget(0, 5, this);
    trace_table_->setHorizontalHeaderLabels({QStringLiteral("Paso"), QStringLiteral("PC"),
                                             QStringLiteral("Instrucción"), QStringLiteral("Modo"),
                                             QStringLiteral("Ciclos")});
    configureReadOnlyTable(trace_table_);
    auto* trace_dock = new QDockWidget(QStringLiteral("Traza de ejecución"), this);
    trace_dock->setWidget(trace_table_);
    addDockWidget(Qt::BottomDockWidgetArea, trace_dock);

    tabifyDockWidget(events_dock, trace_dock);
    events_dock->raise();

    resizeDocks({mem_dock, cpu_dock}, {640, 300}, Qt::Horizontal);

    QMenu* view_menu = menuBar()->addMenu(QStringLiteral("Ver"));
    view_menu->addAction(diagram_dock->toggleViewAction());
    view_menu->addAction(cpu_dock->toggleViewAction());
    view_menu->addAction(mem_dock->toggleViewAction());
    view_menu->addAction(events_dock->toggleViewAction());
    view_menu->addAction(trace_dock->toggleViewAction());
}

// ---------------------------------------------------------------------------------------
// Actualización
// ---------------------------------------------------------------------------------------

#ifdef SECURE6502_WITH_QML
// Localiza Diagram.qml: primero en los recursos incrustados (sin depender del prefijo)
// y, si no está, en la carpeta de fuentes (modo desarrollo).
static QUrl diagramUrl() {
    QDirIterator it(QStringLiteral(":/"), QStringList{QStringLiteral("Diagram.qml")}, QDir::Files,
                    QDirIterator::Subdirectories);
    if (it.hasNext()) {
        return QUrl(QStringLiteral("qrc") + it.next()); // ":/ui/qml/Diagram.qml" -> "qrc:/ui/qml/Diagram.qml"
    }
#ifdef SECURE6502_QML_DIR
    const QString disk = QStringLiteral(SECURE6502_QML_DIR) + QStringLiteral("/Diagram.qml");
    if (QFile::exists(disk)) {
        return QUrl::fromLocalFile(disk);
    }
#endif
    return QUrl(QStringLiteral("qrc:/ui/qml/Diagram.qml"));
}
#endif

QWidget* MainWindow::buildDiagramPanel() {
#ifdef SECURE6502_WITH_QML
    auto* quick = new QQuickWidget(this);
    quick->setResizeMode(QQuickWidget::SizeRootObjectToView);
    quick->rootContext()->setContextProperty(QStringLiteral("emulator"), controller_);
    quick->setSource(diagramUrl());
    if (quick->status() == QQuickWidget::Error) {
        QString message = QStringLiteral("No se pudo cargar el diagrama QML (") + quick->source().toString() +
                          QStringLiteral("):\n");
        const auto errors = quick->errors();
        for (const auto& error : errors) {
            message += error.toString() + QLatin1Char('\n');
        }
        auto* label = new QLabel(message, this);
        label->setWordWrap(true);
        label->setMinimumHeight(80);
        return label;
    }
    quick->setMinimumHeight(250);
    return quick;
#else
    auto* label = new QLabel(QStringLiteral("Diagrama QML desactivado (SECURE6502_UI_QML=OFF)"), this);
    label->setAlignment(Qt::AlignCenter);
    label->setMinimumHeight(60);
    return label;
#endif
}

void MainWindow::refresh() {
    refreshRegisters();
    refreshDisassembly();
    refreshEvents();
    refreshTrace();
    refreshStatus();
    memory_model_->refresh();
}

void MainWindow::onRunningChanged(bool running) {
    run_action_->setText(running ? QStringLiteral("Pausar") : QStringLiteral("Ejecutar"));
    step_action_->setEnabled(!running);
}

void MainWindow::refreshRegisters() {
    const Debugger& dbg = controller_->debugger();
    const Registers& regs = dbg.cpu().registers();

    auto fmt8 = [](unsigned v) {
        return QStringLiteral("$") + hexStr(v, 2) + QStringLiteral("   ") + binStr8(v) +
               QStringLiteral("   (") + QString::number(v) + QLatin1Char(')');
    };
    reg_value_[0]->setText(fmt8(regs.A));
    reg_value_[1]->setText(fmt8(regs.X));
    reg_value_[2]->setText(fmt8(regs.Y));
    reg_value_[3]->setText(QStringLiteral("$") + hexStr(regs.SP, 2) + QStringLiteral("   (pila: $01") +
                           hexStr(regs.SP, 2) + QLatin1Char(')'));
    reg_value_[4]->setText(QStringLiteral("$") + hexStr(regs.PC, 4));

    // Bits de P en el orden N V - B D I Z C
    static const unsigned masks[8] = {0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01};
    for (int i = 0; i < 8; ++i) {
        const bool on = (regs.P & masks[i]) != 0 && i != 2; // El bit 5 siempre es 1: se muestra neutro
        flag_label_[i]->setStyleSheet(
            on ? QStringLiteral("background:#2e7d32;color:white;font-weight:bold;border-radius:3px;padding:3px;")
               : QStringLiteral("background:#e0e0e0;color:#757575;border-radius:3px;padding:3px;"));
    }

    const QString mode = controller_->privilegeMode();
    QString text;
    QString color;
    if (mode == QLatin1String("USER")) {
        text = QStringLiteral("MODO USER");
        color = QStringLiteral("#1565c0");
    } else if (mode == QLatin1String("SUPERVISOR")) {
        text = QStringLiteral("MODO SUPERVISOR");
        color = QStringLiteral("#ef6c00");
    } else {
        text = QStringLiteral("6502 CLÁSICO (sin protección)");
        color = QStringLiteral("#616161");
    }
    mode_badge_->setText(text);
    mode_badge_->setStyleSheet(
        QStringLiteral("background:%1;color:white;font-weight:bold;font-size:14px;padding:8px;border-radius:4px;")
            .arg(color));

    cycles_label_->setText(QStringLiteral("Ciclos: %1").arg(static_cast<qulonglong>(dbg.cpu().totalCycles())));
    violations_label_->setText(QStringLiteral("Violaciones registradas: %1").arg(controller_->violationCount()));
}

void MainWindow::refreshDisassembly() {
    const Debugger& dbg = controller_->debugger();
    const uint16_t pc = dbg.cpu().registers().PC;
    const auto list = dbg.disassembler().disassembleRange(pc, kDisasmRows);

    for (int r = 0; r < kDisasmRows; ++r) {
        const bool valid = r < static_cast<int>(list.size());
        const bool current = (r == 0);

        QString bp, addr, bytes, instr;
        bool has_bp = false;
        if (valid) {
            const auto& d = list[static_cast<size_t>(r)];
            row_addresses_[static_cast<size_t>(r)] = d.address;
            has_bp = dbg.hasBreakpoint(d.address);
            bp = has_bp ? QStringLiteral("●") : QString();
            addr = QStringLiteral("$") + hexStr(d.address, 4);
            bytes = QString::fromStdString(d.hex_bytes);
            instr = QString::fromStdString(d.disassembly);
        }

        const QString texts[4] = {bp, addr, bytes, instr};
        for (int c = 0; c < 4; ++c) {
            QTableWidgetItem* item = disasm_table_->item(r, c);
            item->setText(texts[c]);
            if (current) {
                item->setBackground(QBrush(QColor(QStringLiteral("#FFF3B0"))));
                item->setForeground(QBrush(Qt::black));
            } else {
                item->setBackground(QBrush());
                item->setForeground(QBrush());
            }
        }
        if (has_bp) {
            disasm_table_->item(r, 0)->setForeground(QBrush(QColor(QStringLiteral("#c62828"))));
        }
    }
}

void MainWindow::refreshEvents() {
    const auto& events = controller_->debugger().securityBus().logger().events();
    const quint64 signature =
        events.empty() ? 0
                       : (static_cast<quint64>(events.size()) << 48) ^ (static_cast<quint64>(events.back().cycle) << 16) ^
                             events.back().target_address;
    if (signature == events_signature_) {
        return;
    }
    events_signature_ = signature;

    events_table_->setRowCount(static_cast<int>(events.size()));
    const QBrush red(QColor(QStringLiteral("#c62828")));
    for (int r = 0; r < static_cast<int>(events.size()); ++r) {
        const SecurityViolationEvent& e = events[static_cast<size_t>(r)];
        const QString cells[6] = {
            QString::number(static_cast<qulonglong>(e.cycle)),
            QString::fromLatin1(accessText(e.operation)),
            QStringLiteral("$") + hexStr(e.target_address, 4),
            QString::fromLatin1(modeText(e.mode)),
            QStringLiteral("$") + hexStr(e.instruction_pc, 4),
            QString::fromStdString(e.reason)};
        for (int c = 0; c < 6; ++c) {
            QTableWidgetItem* item = makeItem(cells[c]);
            item->setForeground(red);
            events_table_->setItem(r, c, item);
        }
    }
    events_table_->resizeColumnsToContents();
    events_table_->horizontalHeader()->setStretchLastSection(true);
}

void MainWindow::refreshTrace() {
    const auto& trace = controller_->debugger().traceHistory();
    const quint64 signature =
        trace.empty() ? 0 : (static_cast<quint64>(trace.size()) << 48) ^ trace.back().step_number;
    if (signature == trace_signature_) {
        return;
    }
    trace_signature_ = signature;

    const int shown = qMin(static_cast<int>(trace.size()), 200);
    trace_table_->setRowCount(shown);
    for (int r = 0; r < shown; ++r) { // Más reciente primero
        const TraceEntry& t = trace[trace.size() - 1 - static_cast<size_t>(r)];
        const QString cells[5] = {
            QString::number(static_cast<qulonglong>(t.step_number)),
            QStringLiteral("$") + hexStr(t.pc, 4),
            QString::fromStdString(t.instruction),
            QString::fromLatin1(modeText(t.mode)),
            QString::number(static_cast<qulonglong>(t.cycles))};
        const bool violation = t.instruction.find("[VIOLACION]") != std::string::npos;
        for (int c = 0; c < 5; ++c) {
            QTableWidgetItem* item = makeItem(cells[c], c == 2);
            if (violation) {
                item->setForeground(QBrush(QColor(QStringLiteral("#c62828"))));
            }
            trace_table_->setItem(r, c, item);
        }
    }
    trace_table_->resizeColumnsToContents();
    trace_table_->horizontalHeader()->setStretchLastSection(true);
}

void MainWindow::refreshStatus() {
    status_label_->setText(QStringLiteral("%1 — %2").arg(controller_->executionState(), controller_->statusMessage()));
}

// ---------------------------------------------------------------------------------------
// Interacción
// ---------------------------------------------------------------------------------------

void MainWindow::scrollMemoryToPc() {
    const uint16_t pc = controller_->debugger().cpu().registers().PC;
    const QModelIndex index = memory_model_->index(static_cast<int>(pc / MemoryModel::kBytesPerRow),
                                                   static_cast<int>(pc % MemoryModel::kBytesPerRow));
    memory_view_->scrollTo(index, QAbstractItemView::PositionAtTop);
}

void MainWindow::onDisassemblyDoubleClicked(int row, int /*column*/) {
    if (row < 0 || row >= static_cast<int>(row_addresses_.size())) {
        return;
    }
    controller_->toggleBreakpoint(row_addresses_[static_cast<size_t>(row)]);
}

void MainWindow::onGotoAddress() {
    QString text = goto_edit_->text().trimmed();
    if (text.startsWith(QLatin1Char('$'))) {
        text.remove(0, 1);
    }
    bool ok = false;
    const uint value = text.toUInt(&ok, 16);
    if (!ok || value > 0xFFFF) {
        return;
    }
    const QModelIndex index = memory_model_->index(static_cast<int>(value / MemoryModel::kBytesPerRow),
                                                   static_cast<int>(value % MemoryModel::kBytesPerRow));
    memory_view_->scrollTo(index, QAbstractItemView::PositionAtCenter);
    memory_view_->setCurrentIndex(index);
}
