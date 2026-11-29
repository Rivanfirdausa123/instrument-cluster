#include "can/qcanbus_source.h"

#include <QCanBus>
#include <QCanBusDevice>
#include <QCanBusFrame>

QCanBusSource::QCanBusSource(QString plugin, QObject* parent)
    : CanSource(parent)
    , plugin_(std::move(plugin))
{
}

QCanBusSource::~QCanBusSource()
{
    close();
}

bool QCanBusSource::open(const QString& interfaceName)
{
    close();

    QString error;
    QCanBusDevice* device = QCanBus::instance()->createDevice(plugin_, interfaceName, &error);
    if (!device) {
        setError(error.isEmpty() ? QStringLiteral("no QCanBus plugin \"%1\"").arg(plugin_) : error);
        return false;
    }
    device->setParent(this);

    connect(device, &QCanBusDevice::framesReceived, this, &QCanBusSource::drain);
    connect(device, &QCanBusDevice::errorOccurred, this, [this, device](QCanBusDevice::CanBusError e) {
        if (e == QCanBusDevice::ConnectionError && device == device_) {
            const QString reason = device->errorString();
            setError(reason);
            close();
            Q_EMIT connectionLost(reason);
        }
    });

    if (!device->connectDevice()) {
        setError(device->errorString());
        device->deleteLater();
        return false;
    }

    device_ = device;
    setError({});
    return true;
}

void QCanBusSource::close()
{
    if (!device_) {
        return;
    }
    QCanBusDevice* device = device_;
    device_ = nullptr;
    device->disconnect(this);
    device->disconnectDevice();
    device->deleteLater();
}

bool QCanBusSource::isOpen() const
{
    return device_ && device_->state() == QCanBusDevice::ConnectedState;
}

void QCanBusSource::drain()
{
    while (device_ && device_->framesAvailable() > 0) {
        const QCanBusFrame frame = device_->readFrame();
        if (!frame.isValid() || frame.frameType() != QCanBusFrame::DataFrame) {
            continue;
        }
        Q_EMIT frameReceived(frame.frameId(), frame.hasExtendedFrameFormat(), frame.payload());
    }
}
