#pragma once

#include <QAbstractListModel>
#include <QVector>

// Trouble codes reported on DIAG_DTC, one row per code.
class FaultList final : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(int activeCount READ activeCount NOTIFY countChanged)

public:
    enum Status { None = 0, Pending = 1, Active = 2, Stored = 3 };

    enum Role {
        CodeRole = Qt::UserRole + 1,
        DescriptionRole,
        StatusRole,
        ActiveRole,
    };

    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int activeCount() const;

    // One DIAG_DTC frame: entry `index` of `count`. A count of zero clears
    // the list, a smaller count drops the entries past it.
    void report(int count, int index, quint16 code, int status);
    void clear();

    // "P0217" style text for a two-byte SAE J2012 code.
    static QString formatCode(quint16 code);
    static QString describe(const QString& code);

Q_SIGNALS:
    void countChanged();

private:
    struct Entry {
        int index;
        quint16 code;
        int status;
    };

    void truncate(int count);

    QVector<Entry> entries_;  // kept sorted by index
};
