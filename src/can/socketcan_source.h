#pragma once

#include "can/can_source.h"

class QSocketNotifier;

// Reads frames from a Linux CAN_RAW socket. Classic and CAN FD frames are
// accepted; error and remote frames are dropped.
class SocketCanSource final : public CanSource {
    Q_OBJECT

public:
    explicit SocketCanSource(QObject* parent = nullptr);
    ~SocketCanSource() override;

    bool open(const QString& interfaceName) override;
    void close() override;
    bool isOpen() const override { return fd_ >= 0; }

private:
    void readPending();
    bool fail(const QString& what);

    int fd_ = -1;
    QSocketNotifier* notifier_ = nullptr;
};
