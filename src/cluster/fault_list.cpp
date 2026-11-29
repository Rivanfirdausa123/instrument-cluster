#include "cluster/fault_list.h"

#include <QHash>

#include <algorithm>

int FaultList::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(entries_.size());
}

QVariant FaultList::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() >= entries_.size()) {
        return {};
    }
    const Entry& e = entries_[index.row()];
    switch (role) {
    case CodeRole:
        return formatCode(e.code);
    case DescriptionRole:
        return describe(formatCode(e.code));
    case StatusRole:
        switch (e.status) {
        case Pending:
            return QStringLiteral("pending");
        case Active:
            return QStringLiteral("active");
        case Stored:
            return QStringLiteral("stored");
        default:
            return QStringLiteral("none");
        }
    case ActiveRole:
        return e.status == Active;
    default:
        return {};
    }
}

QHash<int, QByteArray> FaultList::roleNames() const
{
    return {
        {CodeRole, "code"},
        {DescriptionRole, "description"},
        {StatusRole, "status"},
        {ActiveRole, "active"},
    };
}

int FaultList::activeCount() const
{
    return static_cast<int>(std::count_if(entries_.begin(), entries_.end(),
                                          [](const Entry& e) { return e.status == Active; }));
}

void FaultList::clear()
{
    if (entries_.isEmpty()) {
        return;
    }
    beginResetModel();
    entries_.clear();
    endResetModel();
    Q_EMIT countChanged();
}

void FaultList::truncate(int count)
{
    const auto firstStale = std::find_if(entries_.begin(), entries_.end(),
                                         [count](const Entry& e) { return e.index >= count; });
    const int from = static_cast<int>(firstStale - entries_.begin());
    if (from >= entries_.size()) {
        return;
    }
    beginRemoveRows({}, from, static_cast<int>(entries_.size()) - 1);
    entries_.erase(firstStale, entries_.end());
    endRemoveRows();
    Q_EMIT countChanged();
}

void FaultList::report(int count, int index, quint16 code, int status)
{
    if (count <= 0) {
        clear();
        return;
    }
    truncate(count);
    if (index >= count) {
        return;
    }

    const auto pos = std::lower_bound(entries_.begin(), entries_.end(), index,
                                      [](const Entry& e, int i) { return e.index < i; });
    const int row = static_cast<int>(pos - entries_.begin());

    if (status == None) {
        if (pos != entries_.end() && pos->index == index) {
            beginRemoveRows({}, row, row);
            entries_.erase(pos);
            endRemoveRows();
            Q_EMIT countChanged();
        }
        return;
    }

    if (pos != entries_.end() && pos->index == index) {
        if (pos->code == code && pos->status == status) {
            return;
        }
        const bool activeChanged = (pos->status == Active) != (status == Active);
        pos->code = code;
        pos->status = status;
        const QModelIndex changed = createIndex(row, 0);
        Q_EMIT dataChanged(changed, changed);
        if (activeChanged) {
            Q_EMIT countChanged();
        }
        return;
    }

    beginInsertRows({}, row, row);
    entries_.insert(pos, Entry {index, code, status});
    endInsertRows();
    Q_EMIT countChanged();
}

QString FaultList::formatCode(quint16 code)
{
    static const char systems[] = {'P', 'C', 'B', 'U'};
    return QStringLiteral("%1%2%3")
        .arg(QLatin1Char(systems[(code >> 14) & 0x3]))
        .arg((code >> 12) & 0x3)
        .arg(code & 0x0FFF, 3, 16, QLatin1Char('0'))
        .toUpper();
}

QString FaultList::describe(const QString& code)
{
    // Generic SAE descriptions for the codes the simulator can raise, plus a
    // few common ones that show up in real logs.
    static const QHash<QString, QString> known = {
        {QStringLiteral("P0101"), QStringLiteral("Mass air flow sensor range/performance")},
        {QStringLiteral("P0128"), QStringLiteral("Coolant below thermostat regulating temperature")},
        {QStringLiteral("P0171"), QStringLiteral("System too lean, bank 1")},
        {QStringLiteral("P0217"), QStringLiteral("Engine coolant over temperature")},
        {QStringLiteral("P0300"), QStringLiteral("Random or multiple cylinder misfire")},
        {QStringLiteral("P0301"), QStringLiteral("Cylinder 1 misfire detected")},
        {QStringLiteral("P0420"), QStringLiteral("Catalyst efficiency below threshold, bank 1")},
        {QStringLiteral("P0455"), QStringLiteral("Evaporative emission system leak (large)")},
        {QStringLiteral("P0520"), QStringLiteral("Oil pressure sensor/switch circuit")},
        {QStringLiteral("P0524"), QStringLiteral("Engine oil pressure too low")},
        {QStringLiteral("P0562"), QStringLiteral("System voltage low")},
        {QStringLiteral("P0700"), QStringLiteral("Transmission control system malfunction")},
        {QStringLiteral("C0035"), QStringLiteral("Left front wheel speed sensor circuit")},
        {QStringLiteral("C0040"), QStringLiteral("Right front wheel speed sensor circuit")},
        {QStringLiteral("B1318"), QStringLiteral("Battery voltage low")},
        {QStringLiteral("U0100"), QStringLiteral("Lost communication with ECM/PCM")},
        {QStringLiteral("U0121"), QStringLiteral("Lost communication with ABS module")},
    };
    return known.value(code, QStringLiteral("Manufacturer specific fault"));
}
