#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>

// A place CAN frames come from. The cluster does not care whether that is a
// raw SocketCAN socket or a QtSerialBus device.
class CanSource : public QObject {
    Q_OBJECT

public:
    using QObject::QObject;
    ~CanSource() override = default;

    virtual bool open(const QString& interfaceName) = 0;
    virtual void close() = 0;
    virtual bool isOpen() const = 0;

    QString errorString() const { return error_; }

Q_SIGNALS:
    void frameReceived(quint32 id, bool extended, const QByteArray& payload);

    // The interface went away after it had been opened, e.g. `ip link set
    // vcan0 down`.
    void connectionLost(const QString& reason);

protected:
    void setError(const QString& error) { error_ = error; }

private:
    QString error_;
};
