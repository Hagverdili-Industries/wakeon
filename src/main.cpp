#include "WakeController.h"

#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("WakeOn"));
    app.setOrganizationDomain(QStringLiteral("wakeon.io"));
    app.setApplicationName(QStringLiteral("WakeOn"));
    app.setApplicationDisplayName(QStringLiteral("WakeOn"));
    app.setApplicationVersion(QStringLiteral("1.0.0"));
    app.setWindowIcon(QIcon(QStringLiteral(":/qt/qml/WakeOn/resources/icons/wakeon.svg")));

    // Basic style provides clean, consistent cross-platform primitives across Linux & Windows
    // so our custom QML theme renders identically on every OS.
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    WakeOn::WakeController controller;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("AppController"), &controller);

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);

    engine.loadFromModule(QStringLiteral("WakeOn"), QStringLiteral("Main"));

    return app.exec();
}
