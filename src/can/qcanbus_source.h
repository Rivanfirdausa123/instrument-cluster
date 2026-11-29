#pragma once

#include "can/can_source.h"

#include <QPointer>

class QCanBusDevice;

// Frames through QtSerialBus. Useful for adapters that have a QCanBus plugin
// but no SocketCAN driver (peakcan, vectorcan, ...).
class QCanBusSource final : public CanSource {
    Q_OBJECT

public:
    explicit QCanBusSource(QString plugin, QObject* parent = nullptr);
    ~QCanBusSource() override;

    bool open(const QString& interfaceName) override;
    void close() override;
    bool isOpen() const override;

private:
    void drain();

    QString plugin_;
    QPointer<QCanBusDevice> device_;
};
