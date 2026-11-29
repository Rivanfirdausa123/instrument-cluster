#pragma once

#include "can/dbc.h"
#include "cluster/fault_list.h"

#include <QElapsedTimer>
#include <QObject>
#include <QQmlPropertyMap>
#include <QTimer>

class CanSource;

// Glue between the bus and the QML scene.
//
// Every signal in the DBC is published in `bus` under its DBC name, so QML
// reads `Vehicle.bus.EngineSpeed` directly. Signals with a value table also
// get a `<Name>Text` entry with the label. Adding a signal to the DBC is
// enough to make it visible to QML.
class Vehicle final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QQmlPropertyMap* bus READ bus CONSTANT)
    Q_PROPERTY(FaultList* faults READ faults CONSTANT)
    Q_PROPERTY(QString interfaceName READ interfaceName CONSTANT)
    Q_PROPERTY(bool online READ online NOTIFY onlineChanged)
    Q_PROPERTY(QString linkError READ linkError NOTIFY linkErrorChanged)
    Q_PROPERTY(int frameRate READ frameRate NOTIFY frameRateChanged)
    Q_PROPERTY(double tripKm READ tripKm NOTIFY tripKmChanged)

public:
    Vehicle(dbc::Database database, CanSource* source, QString interfaceName, QObject* parent = nullptr);
    ~Vehicle() override;

    void start();

    QQmlPropertyMap* bus() const { return bus_; }
    FaultList* faults() { return &faults_; }
    QString interfaceName() const { return interfaceName_; }
    bool online() const { return online_; }
    QString linkError() const { return linkError_; }
    int frameRate() const { return frameRate_; }
    double tripKm() const { return tripKm_; }

    Q_INVOKABLE void resetTrip();

    // Entry point for every received frame. Public so tests and tools can
    // feed frames without a CAN interface.
    void handleFrame(quint32 id, bool extended, const QByteArray& payload);

Q_SIGNALS:
    void onlineChanged();
    void linkErrorChanged();
    void frameRateChanged();
    void tripKmChanged();

private:
    void connectSource();
    void checkTimeout();
    void setOnline(bool online);
    void setLinkError(const QString& error);
    void publish(const QString& key, const QVariant& value);
    void resetSignals();
    void updateTrip(double speedKmh);

    dbc::Database db_;
    CanSource* source_;
    QString interfaceName_;

    QQmlPropertyMap* bus_;
    FaultList faults_;

    const dbc::Message* speedMessage_ = nullptr;
    const dbc::Signal* speedSignal_ = nullptr;
    const dbc::Message* dtcMessage_ = nullptr;

    QTimer reconnectTimer_;
    QTimer watchdog_;
    QTimer rateTimer_;
    QElapsedTimer sinceLastFrame_;
    QElapsedTimer sinceLastSpeed_;

    bool online_ = false;
    QString linkError_;
    int framesThisSecond_ = 0;
    int frameRate_ = 0;
    double tripKm_ = 0.0;
    double tripReported_ = 0.0;
};
