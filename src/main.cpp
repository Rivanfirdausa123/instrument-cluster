#include "can/dbc.h"
#include "can/socketcan_source.h"
#include "cluster/vehicle.h"

#ifdef CLUSTER_HAVE_QTSERIALBUS
#include "can/qcanbus_source.h"
#endif

#include <QCommandLineParser>
#include <QFile>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlPropertyMap>
#include <QQuickWindow>
#include <QSurfaceFormat>
#include <QtQml>

#include <cstdio>
#include <optional>

namespace {

std::optional<dbc::Database> loadDatabase(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        std::fprintf(stderr, "cannot open %s: %s\n", qPrintable(path), qPrintable(file.errorString()));
        return std::nullopt;
    }
    std::string error;
    auto db = dbc::Database::parse(file.readAll().toStdString(), &error);
    if (!db) {
        std::fprintf(stderr, "%s: %s\n", qPrintable(path), error.c_str());
    }
    return db;
}

}  // namespace

int main(int argc, char* argv[])
{
    // Shapes (dial arcs, lamp symbols) are only smooth with multisampling.
    QSurfaceFormat format = QSurfaceFormat::defaultFormat();
    format.setSamples(4);
    QSurfaceFormat::setDefaultFormat(format);

    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("cluster"));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("Instrument Cluster"));
    QGuiApplication::setApplicationVersion(QStringLiteral(CLUSTER_VERSION));

    QCommandLineParser args;
    args.setApplicationDescription(QStringLiteral("Qt Quick instrument cluster fed from SocketCAN."));
    args.addHelpOption();
    args.addVersionOption();

    const QCommandLineOption interfaceOption({QStringLiteral("i"), QStringLiteral("interface")},
                                             QStringLiteral("CAN interface to listen on."),
                                             QStringLiteral("name"), QStringLiteral("vcan0"));
    const QCommandLineOption dbcOption({QStringLiteral("d"), QStringLiteral("dbc")},
                                       QStringLiteral("DBC file describing the bus. Defaults to the built-in one."),
                                       QStringLiteral("file"), QStringLiteral(":/dbc/cluster.dbc"));
    const QCommandLineOption pluginOption(
        QStringLiteral("plugin"),
        QStringLiteral("Read through a QtSerialBus plugin (socketcan, peakcan, ...) instead of a raw socket."),
        QStringLiteral("name"));
    const QCommandLineOption fullscreenOption({QStringLiteral("f"), QStringLiteral("fullscreen")},
                                              QStringLiteral("Start full screen."));
    const QCommandLineOption noSweepOption(QStringLiteral("no-sweep"),
                                           QStringLiteral("Skip the needle sweep and lamp check at start."));
    args.addOptions({interfaceOption, dbcOption, pluginOption, fullscreenOption, noSweepOption});
    args.process(app);

    auto db = loadDatabase(args.value(dbcOption));
    if (!db) {
        return 1;
    }

    CanSource* source = nullptr;
    if (args.isSet(pluginOption)) {
#ifdef CLUSTER_HAVE_QTSERIALBUS
        source = new QCanBusSource(args.value(pluginOption));
#else
        std::fprintf(stderr, "this build has no QtSerialBus support, --plugin is not available\n");
        return 1;
#endif
    } else {
        source = new SocketCanSource;
    }

    Vehicle vehicle(std::move(*db), source, args.value(interfaceOption));
    qmlRegisterSingletonInstance("Cluster", 1, 0, "Vehicle", &vehicle);
    qmlRegisterUncreatableType<FaultList>("Cluster", 1, 0, "FaultList", QStringLiteral("owned by Vehicle"));

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("startupSweep"), !args.isSet(noSweepOption));
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreated, &app,
        [](QObject* object, const QUrl&) {
            if (!object) {
                QCoreApplication::exit(1);
            }
        },
        Qt::QueuedConnection);
    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        return 1;
    }

    if (args.isSet(fullscreenOption)) {
        if (auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst())) {
            window->showFullScreen();
        }
    }

    vehicle.start();
    return QGuiApplication::exec();
}
