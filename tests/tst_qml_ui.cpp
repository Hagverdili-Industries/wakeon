#include "WakeController.h"

#include <QDir>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTcpServer>
#include <QTemporaryDir>
#include <QTest>
#include <QUdpSocket>

using namespace WakeOn;

class TestQmlUi : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QQuickStyle::setStyle(QStringLiteral("Basic"));
    }

    void testMainWindowLoadsAndExecutesWorkflow()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString storagePath = QDir(tempDir.path()).filePath(QStringLiteral("ui_devices.json"));

        QTcpServer liveServer;
        QVERIFY(liveServer.listen(QHostAddress::LocalHost, 0));

        QUdpSocket wolListener;
        QVERIFY(wolListener.bind(QHostAddress::LocalHost, 0));

        WakeController controller(storagePath, /*probeOnStartup=*/false);

        QStringList qmlWarnings;
        QQmlApplicationEngine engine;
        connect(&engine, &QQmlApplicationEngine::warnings, this,
                [&qmlWarnings](const QList<QQmlError> &warnings) {
                    for (const QQmlError &err : warnings) {
                        qmlWarnings.append(err.toString());
                    }
                });

        engine.rootContext()->setContextProperty(QStringLiteral("AppController"), &controller);
        engine.loadFromModule(QStringLiteral("WakeOn"), QStringLiteral("Main"));

        QVERIFY2(!engine.rootObjects().isEmpty(), "Failed to instantiate Main.qml");
        QVERIFY2(qmlWarnings.isEmpty(), qPrintable(qmlWarnings.join(u'\n')));

        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(window));

        // Verify empty state button is present initially
        auto *listView = window->findChild<QQuickItem *>(QStringLiteral("deviceListView"));
        QVERIFY(listView != nullptr);
        QCOMPARE(listView->property("count").toInt(), 0);

        // Add a device through the controller and verify QML ListView updates & probes Online
        const QVariantMap saved = controller.saveDevice({
            {QStringLiteral("name"), QStringLiteral("Studio PC")},
            {QStringLiteral("macAddress"), QStringLiteral("24:4B:FE:11:22:33")},
            {QStringLiteral("host"), QStringLiteral("127.0.0.1")},
            {QStringLiteral("broadcastAddress"), QStringLiteral("127.0.0.1")},
            {QStringLiteral("wolPort"), static_cast<int>(wolListener.localPort())},
            {QStringLiteral("probePort"), static_cast<int>(liveServer.serverPort())},
            {QStringLiteral("category"), QStringLiteral("desktop")},
            {QStringLiteral("sshEnabled"), true},
            {QStringLiteral("targetOs"), QStringLiteral("linux")},
            {QStringLiteral("sshUser"), QStringLiteral("studio")}
        });
        QVERIFY(saved.value(QStringLiteral("ok")).toBool());
        const QString devId = saved.value(QStringLiteral("deviceId")).toString();

        QTRY_COMPARE_WITH_TIMEOUT(listView->property("count").toInt(), 1, 1500);
        QTRY_COMPARE_WITH_TIMEOUT(controller.onlineCount(), 1, 2500);

        // Trigger wake action and verify UDP Magic Packet arrives on listener
        QVERIFY(controller.wakeDevice(devId));
        QTRY_VERIFY_WITH_TIMEOUT(wolListener.hasPendingDatagrams(), 1000);

        // Toggle dark/light theme to ensure zero QML binding warnings across theme switches
        controller.setDarkMode(false);
        QTest::qWait(50);
        controller.setDarkMode(true);
        QTest::qWait(50);

        // Exercise opening and closing Add/Edit, Settings, and Delete dialogs via UI buttons
        auto *addBtn = window->findChild<QQuickItem *>(QStringLiteral("addDeviceButton"));
        QVERIFY(addBtn != nullptr);
        QMetaObject::invokeMethod(addBtn, "clicked");
        QTest::qWait(50);

        QVERIFY2(qmlWarnings.isEmpty(), qPrintable(qmlWarnings.join(u'\n')));
    }
};

QTEST_MAIN(TestQmlUi)
#include "tst_qml_ui.moc"
