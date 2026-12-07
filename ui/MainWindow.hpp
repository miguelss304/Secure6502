#pragma once
#include <QMainWindow>
#include <QtGlobal>
#include <cstdint>
#include <vector>

class EmulatorController;
class MemoryModel;
class QAction;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QTableView;
class QTableWidget;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

private slots:
    void refresh();
    void onRunningChanged(bool running);
    void onDisassemblyDoubleClicked(int row, int column);
    void onGotoAddress();

private:
    static constexpr int kRegisterCount = 5;   // A, X, Y, SP, PC
    static constexpr int kDisasmRows = 24;

    void buildToolBar();
    void buildCentral();
    void buildDocks();
    QWidget* buildRegistersPanel();
    QWidget* buildMemoryPanel();
    QWidget* buildDiagramPanel();

    void refreshRegisters();
    void refreshDisassembly();
    void refreshEvents();
    void refreshTrace();
    void refreshStatus();
    void scrollMemoryToPc();

    EmulatorController* controller_;
    MemoryModel* memory_model_;

    // Barra de herramientas
    QAction* run_action_ = nullptr;
    QAction* step_action_ = nullptr;
    QAction* reset_action_ = nullptr;
    QComboBox* scenario_combo_ = nullptr;
    QComboBox* speed_combo_ = nullptr;
    QComboBox* policy_combo_ = nullptr;
    QCheckBox* security_check_ = nullptr;

    // Panel de CPU
    QLabel* mode_badge_ = nullptr;
    QLabel* reg_value_[kRegisterCount] = {};
    QLabel* flag_label_[8] = {};
    QLabel* cycles_label_ = nullptr;
    QLabel* violations_label_ = nullptr;

    // Desensamblador
    QTableWidget* disasm_table_ = nullptr;
    std::vector<uint16_t> row_addresses_;

    // Memoria
    QTableView* memory_view_ = nullptr;
    QLineEdit* goto_edit_ = nullptr;

    // Seguridad y traza
    QTableWidget* events_table_ = nullptr;
    QTableWidget* trace_table_ = nullptr;
    quint64 events_signature_ = 0;
    quint64 trace_signature_ = 0;

    QLabel* status_label_ = nullptr;
};
