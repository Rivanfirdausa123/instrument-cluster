#include "cluster/vehicle.h"

#include "can/can_source.h"


#include <algorithm>
#include <cmath>

namespace {

// No frame for this long and the cluster treats the bus as gone: gauges drop
// to zero and the "no data" message comes up.
constexpr int kBusTimeoutMs = 1000;
constexpr int kReconnectMs = 2000;

QString textKey(const std::string& signalName)
{
    return QString::fromStdString(signalName) + QStringLiteral("Text");
}

}  // namespace

Vehicle::Vehicle(dbc::Database database, CanSource* source, QString interfaceName, QObject* parent)
    : QObject(parent)
    , db_(std::move(database))
    , source_(source)
    , interfaceName_(std::move(interfaceName))
    , bus_(new QQmlPropertyMap(this))
    , faults_(this)
{
    source_->setParent(this);

    // The DTC frame feeds the fault list, speed also drives the trip meter.
    speedMessage_ = db_.find("ABS_1");
    speedSignal_ = speedMessage_ ? speedMessage_->signal("VehicleSpeed") : nullptr;
    dtcMessage_ = db_.find("DIAG_DTC");

    resetSignals();

    connect(source_, &CanSource::frameReceived, this, &Vehicle::handleFrame);
    connect(source_, &CanSource::connectionLost, this, [this](const QString& reason) {
        setLinkError(reason);
        setOnline(false);
        reconnectTimer_.start();
    });

    reconnectTimer_.setInterval(kReconnectMs);
    reconnectTimer_.setSingleShot(true);
    connect(&reconnectTimer_, &QTimer::timeout, this, &Vehicle::connectSource);

    watchdog_.setInterval(100);
    connect(&watchdog_, &QTimer::timeout, this, &Vehicle::checkTimeout);

    rateTimer_.setInterval(1000);
    connect(&rateTimer_, &QTimer::timeout, this, [this] {
        if (frameRate_ != framesThisSecond_) {
            frameRate_ = framesThisSecond_;
            Q_EMIT frameRateChanged();
        }
        framesThisSecond_ = 0;
    });
}

Vehicle::~Vehicle() = default;

void Vehicle::start()
{
    watchdog_.start();
    rateTimer_.start();
    connectSource();
}

void Vehicle::connectSource()
{
    if (source_->open(interfaceName_)) {
        setLinkError({});
        return;
    }
    // vcan0 usually does not exist yet when the cluster starts first. Keep
    // trying instead of giving up.
    setLinkError(source_->errorString());
    reconnectTimer_.start();
}

void Vehicle::handleFrame(quint32 id, bool extended, const QByteArray& payload)
{
    ++framesThisSecond_;
    sinceLastFrame_.start();
    setOnline(true);

    const dbc::Message* msg = db_.find(id, extended);
    if (!msg) {
        return;
    }

    const auto* data = reinterpret_cast<const std::uint8_t*>(payload.constData());
    const auto size = static_cast<std::size_t>(payload.size());

    if (msg == dtcMessage_) {
        int count = 0;
        int index = 0;
        int status = 0;
        quint16 code = 0;
        for (const dbc::Signal& sig : msg->signals) {
            const auto raw = sig.extract(data, size);
            if (!raw) {
                return;
            }
            if (sig.name == "DtcCount") {
                count = static_cast<int>(*raw);
            } else if (sig.name == "DtcIndex") {
                index = static_cast<int>(*raw);
            } else if (sig.name == "DtcCode") {
                code = static_cast<quint16>(*raw);
            } else if (sig.name == "DtcStatus") {
                status = static_cast<int>(*raw);
            }
        }
        faults_.report(count, index, code, status);
        return;
    }

    for (const dbc::Signal& sig : msg->signals) {
        const auto raw = sig.extract(data, size);
        if (!raw) {
            continue;
        }
        const double value = sig.scale(*raw);
        publish(QString::fromStdString(sig.name), value);
        if (!sig.valueNames.empty()) {
            const std::string* label = sig.nameOf(*raw);
            publish(textKey(sig.name), label ? QString::fromStdString(*label) : QString());
        }
        if (&sig == speedSignal_) {
            updateTrip(value);
        }
    }
}

void Vehicle::publish(const QString& key, const QVariant& value)
{
    // Skip unchanged values so bindings in QML only re-evaluate on change.
    if (bus_->value(key) != value) {
        bus_->insert(key, value);
    }
}

void Vehicle::resetSignals()
{
    for (const dbc::Message& msg : db_.messages()) {
        for (const dbc::Signal& sig : msg.signals) {
            const double idle = std::clamp(0.0, sig.minimum, std::max(sig.minimum, sig.maximum));
            publish(QString::fromStdString(sig.name), idle);
            if (!sig.valueNames.empty()) {
                publish(textKey(sig.name), QString());
            }
        }
    }
}

void Vehicle::checkTimeout()
{
    if (online_ && sinceLastFrame_.isValid() && sinceLastFrame_.elapsed() > kBusTimeoutMs) {
        setOnline(false);
    }
}

void Vehicle::setOnline(bool online)
{
    if (online_ == online) {
        return;
    }
    online_ = online;
    if (!online_) {
        resetSignals();
        faults_.clear();
        sinceLastSpeed_.invalidate();
    }
    Q_EMIT onlineChanged();
}

void Vehicle::setLinkError(const QString& error)
{
    if (linkError_ != error) {
        linkError_ = error;
        Q_EMIT linkErrorChanged();
    }
}

void Vehicle::updateTrip(double speedKmh)
{
    if (sinceLastSpeed_.isValid()) {
        const double hours = static_cast<double>(sinceLastSpeed_.restart()) / 3.6e6;
        // A gap longer than a second is a pause in the log, not driving.
        if (hours < 1.0 / 3600.0) {
            tripKm_ += std::max(0.0, speedKmh) * hours;
        }
    } else {
        sinceLastSpeed_.start();
    }

    if (std::fabs(tripKm_ - tripReported_) >= 0.01) {
        tripReported_ = tripKm_;
        Q_EMIT tripKmChanged();
    }
}

void Vehicle::resetTrip()
{
    tripKm_ = 0.0;
    tripReported_ = 0.0;
    Q_EMIT tripKmChanged();
}
