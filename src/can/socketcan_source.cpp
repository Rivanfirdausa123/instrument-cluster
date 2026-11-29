#include "can/socketcan_source.h"

#include <QSocketNotifier>

#include <algorithm>
#include <cerrno>
#include <cstring>

#include <linux/can.h>
#include <linux/can/raw.h>
#include <net/if.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

namespace {

// Upper bound per wake-up so a flooded bus cannot starve the UI thread.
constexpr int kMaxFramesPerRead = 512;

}  // namespace

SocketCanSource::SocketCanSource(QObject* parent)
    : CanSource(parent)
{
}

SocketCanSource::~SocketCanSource()
{
    close();
}

bool SocketCanSource::fail(const QString& what)
{
    setError(QStringLiteral("%1: %2").arg(what, QString::fromLocal8Bit(std::strerror(errno))));
    close();
    return false;
}

bool SocketCanSource::open(const QString& interfaceName)
{
    close();

    const QByteArray name = interfaceName.toLocal8Bit();
    if (name.isEmpty() || name.size() >= IFNAMSIZ) {
        setError(QStringLiteral("invalid interface name \"%1\"").arg(interfaceName));
        return false;
    }

    fd_ = ::socket(PF_CAN, SOCK_RAW | SOCK_NONBLOCK | SOCK_CLOEXEC, CAN_RAW);
    if (fd_ < 0) {
        return fail(QStringLiteral("socket"));
    }

    // Ask for CAN FD frames too. Older kernels refuse, which is fine.
    const int enable = 1;
    ::setsockopt(fd_, SOL_CAN_RAW, CAN_RAW_FD_FRAMES, &enable, sizeof enable);

    ifreq ifr {};
    std::memcpy(ifr.ifr_name, name.constData(), static_cast<std::size_t>(name.size()));
    if (::ioctl(fd_, SIOCGIFINDEX, &ifr) < 0) {
        return fail(interfaceName);
    }

    sockaddr_can addr {};
    addr.can_family = AF_CAN;
    addr.can_ifindex = ifr.ifr_ifindex;
    if (::bind(fd_, reinterpret_cast<sockaddr*>(&addr), sizeof addr) < 0) {
        return fail(QStringLiteral("bind %1").arg(interfaceName));
    }

    notifier_ = new QSocketNotifier(fd_, QSocketNotifier::Read, this);
    connect(notifier_, &QSocketNotifier::activated, this, &SocketCanSource::readPending);
    setError({});
    return true;
}

void SocketCanSource::close()
{
    if (notifier_) {
        notifier_->setEnabled(false);
        notifier_->deleteLater();
        notifier_ = nullptr;
    }
    if (fd_ >= 0) {
        ::close(fd_);
        fd_ = -1;
    }
}

void SocketCanSource::readPending()
{
    canfd_frame frame {};

    for (int i = 0; i < kMaxFramesPerRead && fd_ >= 0; ++i) {
        const ssize_t n = ::read(fd_, &frame, sizeof frame);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                return;
            }
            const QString reason = QString::fromLocal8Bit(std::strerror(errno));
            setError(reason);
            close();
            Q_EMIT connectionLost(reason);
            return;
        }
        if (n != static_cast<ssize_t>(CAN_MTU) && n != static_cast<ssize_t>(CANFD_MTU)) {
            continue;
        }
        if (frame.can_id & (CAN_ERR_FLAG | CAN_RTR_FLAG)) {
            continue;
        }

        const bool extended = (frame.can_id & CAN_EFF_FLAG) != 0;
        const quint32 id = frame.can_id & (extended ? CAN_EFF_MASK : CAN_SFF_MASK);
        const int length = std::min<int>(frame.len, CANFD_MAX_DLEN);
        Q_EMIT frameReceived(id, extended, QByteArray(reinterpret_cast<const char*>(frame.data), length));
    }
}
