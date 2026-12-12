#pragma once

#include <QByteArray>
#include <QHostAddress>
#include <QObject>
#include <QString>
#include <QStringList>
#include <optional>

namespace WakeOn {

struct WolSendResult {
    bool success = false;
    int datagramsSent = 0;
    int endpointsReached = 0;
    QString message;
    QStringList targetDetails;
};

class WolSender : public QObject {
    Q_OBJECT
public:
    explicit WolSender(QObject *parent = nullptr);

    // Parses any standard MAC representation (AA:BB:CC:DD:EE:FF, AA-BB-CC-DD-EE-FF,
    // AABB.CCDD.EEFF, or 12 hex digits) into 6 raw bytes.
    static std::optional<QByteArray> parseMacAddress(const QString &mac);

    // Returns canonical uppercase colon-separated MAC ("AA:BB:CC:DD:EE:FF"), or empty if invalid.
    static QString normalizeMacAddress(const QString &mac);

    static bool isValidMacAddress(const QString &mac);

    // Parses optional SecureOn password:
    // - empty -> 0 bytes (valid)
    // - 8 hex chars or IPv4 dotted quad -> 4 bytes
    // - 12 hex chars (with optional : or -) -> 6 bytes
    // Returns std::nullopt if non-empty and malformed.
    static std::optional<QByteArray> parseSecureOnPassword(const QString &password);

    // Builds 102-byte Magic Packet (6x 0xFF + 16x 6-byte MAC) + optional 4/6-byte SecureOn suffix.
    static std::optional<QByteArray> buildMagicPacket(const QString &mac,
                                                      const QString &secureOnPassword = QString());

    // Broadcasts the Magic Packet over UDP.
    // On multi-homed hosts (Windows with Hyper-V/WSL/VPN, Linux with Docker/bridges),
    // sending solely to 255.255.255.255 on an unbound socket often exits only the default
    // gateway interface. When broadcastAddress is 255.255.255.255 (or empty), this sends
    // across every active broadcast-capable IPv4 interface (both subnet broadcast and
    // interface-bound 255.255.255.255) in addition to the default route.
    WolSendResult sendWakePacket(const QString &mac,
                                 const QString &broadcastAddress = QStringLiteral("255.255.255.255"),
                                 quint16 port = 9,
                                 const QString &secureOnPassword = QString(),
                                 int burstCount = 3) const;
};

} // namespace WakeOn
