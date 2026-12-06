#include "MemoryModel.hpp"
#include "application/EmulatorController.hpp"
#include <QBrush>
#include <QFont>
#include <QFontDatabase>

using namespace secure6502;

MemoryModel::MemoryModel(const EmulatorController* controller, QObject* parent)
    : QAbstractTableModel(parent), controller_(controller) {}

int MemoryModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : kRows;
}

int MemoryModel::columnCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : kBytesPerRow + 1; // 16 bytes + ASCII
}

void MemoryModel::refresh() {
    emit dataChanged(index(0, 0), index(kRows - 1, kBytesPerRow));
}

QColor MemoryModel::regionColor(uint16_t address) const {
    const Debugger& dbg = controller_->debugger();
    if (dbg.memory().getRegionType(address) == MemoryRegionType::UNMAPPED) {
        return QColor(QStringLiteral("#D0D0D0"));
    }
    const RegionPermissions perms = dbg.securityBus().memoryProtection().getPagePermissions(address);
    if (perms.user_perms == Permission::NONE) {
        return QColor(QStringLiteral("#FFE2A8")); // Solo supervisor
    }
    if (perms.user_perms & Permission::EXEC) {
        return QColor(QStringLiteral("#C4DCFF")); // Código de usuario
    }
    return QColor(QStringLiteral("#CDEBC5"));     // Datos de usuario
}

QString MemoryModel::permissionText(uint16_t address) const {
    const RegionPermissions perms =
        controller_->debugger().securityBus().memoryProtection().getPagePermissions(address);
    auto fmt = [](uint8_t p) {
        QString s;
        s += (p & Permission::READ)  ? QLatin1Char('R') : QLatin1Char('-');
        s += (p & Permission::WRITE) ? QLatin1Char('W') : QLatin1Char('-');
        s += (p & Permission::EXEC)  ? QLatin1Char('X') : QLatin1Char('-');
        return s;
    };
    return QStringLiteral("USER %1 | SUPERVISOR %2").arg(fmt(perms.user_perms), fmt(perms.supervisor_perms));
}

QVariant MemoryModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid()) {
        return QVariant();
    }
    const Debugger& dbg = controller_->debugger();
    const int row = index.row();
    const int col = index.column();

    // Columna ASCII
    if (col == kBytesPerRow) {
        if (role == Qt::DisplayRole) {
            QString text;
            for (int i = 0; i < kBytesPerRow; ++i) {
                const uint8_t b = dbg.memory().peek(static_cast<uint16_t>(row * kBytesPerRow + i));
                text += (b >= 0x20 && b < 0x7F) ? QChar(b) : QLatin1Char('.');
            }
            return text;
        }
        if (role == Qt::FontRole) {
            return QFontDatabase::systemFont(QFontDatabase::FixedFont);
        }
        return QVariant();
    }

    const uint16_t address = static_cast<uint16_t>(row * kBytesPerRow + col);
    const bool is_pc = (address == dbg.cpu().registers().PC);
    const auto& violation = dbg.lastViolation();
    const bool is_violation_target = violation.has_value() && violation->target_address == address;

    switch (role) {
        case Qt::DisplayRole: {
            const uint value = static_cast<uint>(dbg.memory().peek(address));
            return QString::number(value, 16).rightJustified(2, QLatin1Char('0')).toUpper();
        }
        case Qt::BackgroundRole:
            if (is_violation_target) return QBrush(QColor(QStringLiteral("#FF8A80")));
            if (is_pc)               return QBrush(QColor(QStringLiteral("#FFEB3B")));
            return QBrush(regionColor(address));
        case Qt::ForegroundRole:
            return QBrush(Qt::black);
        case Qt::FontRole: {
            QFont font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
            font.setBold(is_pc || is_violation_target);
            return font;
        }
        case Qt::TextAlignmentRole:
            return int(Qt::AlignCenter);
        case Qt::ToolTipRole: {
            QString tip = QStringLiteral("$%1  —  %2")
                              .arg(QString::number(address, 16).rightJustified(4, QLatin1Char('0')).toUpper(),
                                   permissionText(address));
            if (is_pc) tip += QStringLiteral("\nPC (siguiente instrucción)");
            if (is_violation_target) tip += QStringLiteral("\nObjetivo de la última violación");
            return tip;
        }
        default:
            return QVariant();
    }
}

QVariant MemoryModel::headerData(int section, Qt::Orientation orientation, int role) const {
    if (role != Qt::DisplayRole) {
        return QVariant();
    }
    if (orientation == Qt::Horizontal) {
        if (section == kBytesPerRow) return QStringLiteral("ASCII");
        return QString::number(section, 16).toUpper();
    }
    return QString::number(section * kBytesPerRow, 16).rightJustified(4, QLatin1Char('0')).toUpper();
}
