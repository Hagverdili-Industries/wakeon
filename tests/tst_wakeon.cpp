#include "ArpScanner.h"
#include "DeviceFilterModel.h"
#include "DeviceListModel.h"
#include "DeviceStorage.h"
#include "HostProber.h"
#include "WakeController.h"
#include "WolSender.h"

#include <QDir>
#include <QHostAddress>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTemporaryDir>
#include <QTest>
#include <QUdpSocket>

using namespace WakeOn;

class TestWakeOn : public QObject {
    Q_OBJECT

private slots:
    void testMacParsingAndNormalization()
    {
        QCOMPARE(WolSender::normalizeMacAddress(QStringLiteral("aa:bb:cc:dd:ee:ff")),
                 QStringLiteral("AA:BB:CC:DD:EE:FF"));
        QCOMPARE(WolSender::normalizeMacAddress(QStringLiteral("01-23-45-67-89-ab")),
                 QStringLiteral("01:23:45:67:89:AB"));
        QCOMPARE(WolSender::normalizeMacAddress(QStringLiteral("aabb.ccdd.eeff")),
                 QStringLiteral("AA:BB:CC:DD:EE:FF"));
        QCOMPARE(WolSender::normalizeMacAddress(QStringLiteral("AABBCCDDEEFF")),
                 QStringLiteral("AA:BB:CC:DD:EE:FF"));

        // Reject malformed or all-zero MAC addresses
        QVERIFY(!WolSender::isValidMacAddress(QString()));
        QVERIFY(!WolSender::isValidMacAddress(QStringLiteral("00:00:00:00:00:00")));
        QVERIFY(!WolSender::isValidMacAddress(QStringLiteral("AA:BB:CC:DD:EE")));
        QVERIFY(!WolSender::isValidMacAddress(QStringLiteral("AA:BB:CC:DD:EE:GG")));
        QVERIFY(!WolSender::isValidMacAddress(QStringLiteral("A:BB:CC:DD:EE:FF")));
    }

    void testMagicPacketAndSecureOn()
    {
        const auto packetOpt = WolSender::buildMagicPacket(QStringLiteral("12:34:56:78:9A:BC"));
        QVERIFY(packetOpt.has_value());
        const QByteArray &pkt = *packetOpt;
        QCOMPARE(pkt.size(), 102);

        // First 6 bytes must be 0xFF
        QCOMPARE(pkt.left(6), QByteArray(6, static_cast<char>(0xFF)));

        // Followed by 16 repetitions of 12:34:56:78:9A:BC
        const QByteArray expectedMac = QByteArray::fromHex("123456789ABC");
        for (int i = 0; i < 16; ++i) {
            QCOMPARE(pkt.mid(6 + i * 6, 6), expectedMac);
        }

        // With 6-byte SecureOn password -> 108 bytes
        const auto secure6 = WolSender::buildMagicPacket(
            QStringLiteral("12:34:56:78:9A:BC"),
            QStringLiteral("DE:AD:BE:EF:01:02"));
        QVERIFY(secure6.has_value());
        QCOMPARE(secure6->size(), 108);
        QCOMPARE(secure6->right(6), QByteArray::fromHex("DEADBEEF0102"));

        // With 4-byte IPv4 SecureOn password -> 106 bytes
        const auto secure4 = WolSender::buildMagicPacket(
            QStringLiteral("12:34:56:78:9A:BC"),
            QStringLiteral("192.168.1.42"));
        QVERIFY(secure4.has_value());
        QCOMPARE(secure4->size(), 106);
        QCOMPARE(secure4->right(4), QByteArray::fromHex("C0A8012A"));

        // Invalid SecureOn password rejected
        QVERIFY(!WolSender::buildMagicPacket(
                     QStringLiteral("12:34:56:78:9A:BC"),
                     QStringLiteral("123"))
                     .has_value());
    }

    void testUdpMagicPacketDelivery()
    {
        QUdpSocket listener;
        QVERIFY(listener.bind(QHostAddress::LocalHost, 0));
        const quint16 listeningPort = listener.localPort();
        QVERIFY(listeningPort > 0);

        WolSender sender;
        const WolSendResult res = sender.sendWakePacket(
            QStringLiteral("AA-11-BB-22-CC-33"),
            QStringLiteral("127.0.0.1"),
            listeningPort,
            QString(),
            2);

        QVERIFY(res.success);
        QCOMPARE(res.datagramsSent, 2);

        QTRY_VERIFY_WITH_TIMEOUT(listener.hasPendingDatagrams(), 1000);
        QByteArray received;
        received.resize(static_cast<int>(listener.pendingDatagramSize()));
        listener.readDatagram(received.data(), received.size());

        const auto expected = WolSender::buildMagicPacket(QStringLiteral("AA:11:BB:22:CC:33"));
        QVERIFY(expected.has_value());
        QCOMPARE(received, *expected);
    }

    void testHostProberOnlineAndOffline()
    {
        // Spin up an ephemeral TCP server on 127.0.0.1 to guarantee deterministic Online detection
        // even inside unprivileged sandboxes where raw ICMP sockets may be restricted.
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        const quint16 livePort = server.serverPort();

        HostProber prober;
        QSignalSpy spy(&prober, &HostProber::probeFinished);

        prober.probeHost(QStringLiteral("dev-online"), QStringLiteral("127.0.0.1"), livePort, 1000);
        QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 2000);

        const QList<QVariant> onlineArgs = spy.takeFirst();
        QCOMPARE(onlineArgs.at(0).toString(), QStringLiteral("dev-online"));
        QCOMPARE(onlineArgs.at(1).toBool(), true);
        QVERIFY(onlineArgs.at(2).toInt() >= 1);

        // Unresolvable / invalid hostname must report Offline
        prober.probeHost(QStringLiteral("dev-offline"),
                         QStringLiteral("nonexistent-host-wakeon-test.invalid"),
                         0,
                         800);
        QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 3000);
        const QList<QVariant> offlineArgs = spy.takeFirst();
        QCOMPARE(offlineArgs.at(0).toString(), QStringLiteral("dev-offline"));
        QCOMPARE(offlineArgs.at(1).toBool(), false);
    }

    void testArpParsersLinuxAndWindows()
    {
        const QString linuxArp = QStringLiteral(
            "IP address       HW type     Flags       HW address            Mask     Device\n"
            "192.168.1.10     0x1         0x2         aa:bb:cc:11:22:33     *        eth0\n"
            "192.168.1.99     0x1         0x0         00:00:00:00:00:00     *        eth0\n"
            "224.0.0.251      0x1         0x2         01:00:5e:00:00:fb     *        eth0\n");

        const auto linuxEntries = ArpScanner::parseLinuxProcArp(linuxArp);
        QCOMPARE(linuxEntries.size(), 1);
        QCOMPARE(linuxEntries.first().ipAddress, QStringLiteral("192.168.1.10"));
        QCOMPARE(linuxEntries.first().macAddress, QStringLiteral("AA:BB:CC:11:22:33"));
        QCOMPARE(linuxEntries.first().interfaceName, QStringLiteral("eth0"));

        const QString windowsArp = QStringLiteral(
            "\r\nInterface: 192.168.1.5 --- 0x7\r\n"
            "  Internet Address      Physical Address      Type\r\n"
            "  192.168.1.42          d4-5d-64-a1-b2-c3     dynamic\r\n"
            "  192.168.1.255         ff-ff-ff-ff-ff-ff     static\r\n"
            "  224.0.0.22            01-00-5e-00-00-16     static\r\n");

        const auto winEntries = ArpScanner::parseWindowsArpOutput(windowsArp);
        QCOMPARE(winEntries.size(), 1);
        QCOMPARE(winEntries.first().ipAddress, QStringLiteral("192.168.1.42"));
        QCOMPARE(winEntries.first().macAddress, QStringLiteral("D4:5D:64:A1:B2:C3"));
        QCOMPARE(winEntries.first().interfaceName, QStringLiteral("192.168.1.5"));
    }

    void testPersistenceAndStartupStatusCheck()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString storagePath = QDir(tempDir.path()).filePath(QStringLiteral("devices.json"));

        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        const int livePort = static_cast<int>(server.serverPort());

        QString savedId;

        // Session 1: Add two devices and close the app
        {
            WakeController controller(storagePath, /*probeOnStartup=*/false);
            QCOMPARE(controller.totalCount(), 0);

            const QVariantMap addOnline = controller.saveDevice({
                {QStringLiteral("name"), QStringLiteral("Workstation")},
                {QStringLiteral("macAddress"), QStringLiteral("10-20-30-40-50-60")},
                {QStringLiteral("host"), QStringLiteral("127.0.0.1")},
                {QStringLiteral("probePort"), livePort},
                {QStringLiteral("category"), QStringLiteral("desktop")},
                {QStringLiteral("favorite"), true}
            });
            QVERIFY2(addOnline.value(QStringLiteral("ok")).toBool(),
                     qPrintable(addOnline.value(QStringLiteral("error")).toString()));
            savedId = addOnline.value(QStringLiteral("deviceId")).toString();
            QVERIFY(!savedId.isEmpty());

            const QVariantMap addOffline = controller.saveDevice({
                {QStringLiteral("name"), QStringLiteral("Sleeping NAS")},
                {QStringLiteral("macAddress"), QStringLiteral("AA:BB:CC:DD:EE:01")},
                {QStringLiteral("host"), QStringLiteral("offline-nas.invalid")},
                {QStringLiteral("category"), QStringLiteral("nas")}
            });
            QVERIFY(addOffline.value(QStringLiteral("ok")).toBool());

            // Duplicate MAC validation check
            const QVariantMap dup = controller.saveDevice({
                {QStringLiteral("name"), QStringLiteral("Duplicate")},
                {QStringLiteral("macAddress"), QStringLiteral("10:20:30:40:50:60")},
                {QStringLiteral("host"), QStringLiteral("192.168.1.77")}
            });
            QVERIFY(!dup.value(QStringLiteral("ok")).toBool());
            QCOMPARE(controller.totalCount(), 2);
        }

        // Session 2: Reopen app — devices must be remembered and automatically probed for Online/Offline
        {
            WakeController reopened(storagePath, /*probeOnStartup=*/true);
            QCOMPARE(reopened.totalCount(), 2);

            QTRY_COMPARE_WITH_TIMEOUT(reopened.onlineCount(), 1, 3500);
            QTRY_COMPARE_WITH_TIMEOUT(reopened.offlineCount(), 1, 3500);

            // Verify search & status filtering
            reopened.setStatusFilter(QStringLiteral("online"));
            QCOMPARE(reopened.devicesModel()->rowCount(), 1);
            reopened.setStatusFilter(QStringLiteral("offline"));
            QCOMPARE(reopened.devicesModel()->rowCount(), 1);
            reopened.setStatusFilter(QStringLiteral("all"));
            reopened.setSearchText(QStringLiteral("NAS"));
            QCOMPARE(reopened.devicesModel()->rowCount(), 1);
            reopened.setSearchText(QString());
            QCOMPARE(reopened.devicesModel()->rowCount(), 2);

            // Verify deletion persists
            QVERIFY(reopened.removeDevice(savedId));
            QCOMPARE(reopened.totalCount(), 1);
        }

        // Session 3: Confirm deletion persisted
        {
            WakeController afterDelete(storagePath, /*probeOnStartup=*/false);
            QCOMPARE(afterDelete.totalCount(), 1);
        }
    }
};

QTEST_GUILESS_MAIN(TestWakeOn)
#include "tst_wakeon.moc"
