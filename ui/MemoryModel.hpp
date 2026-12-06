#pragma once
#include <QAbstractTableModel>
#include <QColor>
#include <cstdint>

class EmulatorController;

// Modelo de solo lectura de los 64 KB: 4096 filas x (16 bytes + columna ASCII).
// Lee con peek() (sin efectos en los contadores del bus) y colorea según la política de la MPU.
class MemoryModel : public QAbstractTableModel {
    Q_OBJECT
public:
    static constexpr int kBytesPerRow = 16;
    static constexpr int kRows = 65536 / kBytesPerRow;

    explicit MemoryModel(const EmulatorController* controller, QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    int columnCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

    void refresh(); // Notifica a la vista que el contenido pudo cambiar

private:
    QColor regionColor(uint16_t address) const;
    QString permissionText(uint16_t address) const;

    const EmulatorController* controller_;
};
