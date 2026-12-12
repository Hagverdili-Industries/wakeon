#include "WolSender.h"

#include <QNetworkInterface>
#include <QRegularExpression>
#include <QSet>
#include <QUdpSocket>

namespace WakeOn {

namespace {

QString stripSeparators(const QString &input)
{
    QString cleaned;
    cleaned.reserve(input.size());
    for (const QChar ch : input.trimmed()) {
        if (ch == u':' || ch == u'-' || ch == u'.' || ch == u' ') {
            continue;
        }
        cleaned.append(ch);
    }
    return cleaned;
}

bool isHexOnly(const QString &str)
{
    for (const QChar ch : str) {
        const bool isHex = (ch >= u'0' && ch <= u'9')
            || (ch >= u'a' && ch <= u'f')
            || (ch >= u'A' && ch <= u'F');
        if (!isHex) {
            return false;
        }
    }
    return !str.isEmpty();
}

} // namespace

WolSender::WolSender(QObject *parent)
    : QObject(parent)
{
}

std::optional<QByteArray> WolSender::parseMacAddress(const QString &mac)
{
    const QString trimmed = mac.trimmed();
    if (trimmed.isEmpty()) {
        return std::nullopt;
    }

    // Reject uneven grouping if separators are used (e.g., "A:BB:CC:DD:EE:FF")
    static const QRegularExpression colonOrHyphenRx(
        QStringLiteral("^[0-9A-Fa-f]{2}([:\\-][0-9A-Fa-f]{2}){5}$"));
    static const QRegularExpression dotQuadRx(
        QStringLiteral("^[0-9A-Fa-f]{4}(\\.[0-9A-Fa-f]{4}){2}$"));
    static const QRegularExpression rawHexRx(
        QStringLiteral("^[0-9A-Fa-f]{12}$"));

    if (!colonOrHyphenRx.match(trimmed).hasMatch()
        && !dotQuadRx.match(trimmed).hasMatch()
        && !rawHexRx.match(trimmed).hasMatch()) {
        return std::nullopt;
    }

    const QString hex = stripSeparators(trimmed);
    if (hex.size() != 12 || !isHexOnly(hex)) {
        return std::nullopt;
    }

    const QByteArray bytes = QByteArray::fromHex(hex.toLatin1());
    if (bytes.size() != 6) {
        return std::nullopt;
    }

    // Reject all-zero MAC
    if (bytes == QByteArray(6, '\0')) {
        return std::nullopt;
    }

    return bytes;
}

QString WolSender::normalizeMacAddress(const QString &mac)
{
    const auto parsed = parseMacAddress(mac);
    if (!parsed.has_value()) {
        return QString();
    }

    const QByteArray hex = parsed->toHex().toUpper();
    QStringList parts;
    parts.reserve(6);
    for (int i = 0; i < 12; i += 2) {
        parts.append(QString::fromLatin1(hex.mid(i, 2)));
    }
    return parts.join(u':');
}

bool WolSender::isValidMacAddress(const QString &mac)
{
    return parseMacAddress(mac).has_value();
}

std::optional<QByteArray> WolSender::parseSecureOnPassword(const QString &password)
{
    const QString trimmed = password.trimmed();
    if (trimmed.isEmpty()) {
        return QByteArray();
    }

    // Check IPv4 4-byte notation (e.g. 192.168.1.1)
    QHostAddress ipv4;
    if (trimmed.contains(u'.') && ipv4.setAddress(trimmed)
        && ipv4.protocol() == QAbstractSocket::IPv4Protocol) {
        const quint32 addr = ipv4.toIPv4Address();
        QByteArray out(4, '\0');
        out[0] = static_cast<char>((addr >> 24) & 0xFF);
        out[1] = static_cast<char>((addr >> 16) & 0xFF);
        out[2] = static_cast<char>((addr >> 8) & 0xFF);
        out[3] = static_cast<char>(addr & 0xFF);
        return out;
    }

    const QString cleaned = stripSeparators(trimmed);
    if ((cleaned.size() == 8 || cleaned.size() == 12) && isHexOnly(cleaned)) {
        return QByteArray::fromHex(cleaned.toLatin1());
    }

    return std::nullopt;
}

std::optional<QByteArray> WolSender::buildMagicPacket(const QString &mac,
                                                      const QString &secureOnPassword)
{
    const auto macBytes = parseMacAddress(mac);
    if (!macBytes.has_value()) {
        return std::nullopt;
    }

    const auto secureBytes = parseSecureOnPassword(secureOnPassword);
    if (!secureBytes.has_value()) {
        return std::nullopt;
    }

    QByteArray packet;
    packet.reserve(102 + secureBytes->size());

    // Synchronization stream: 6 bytes of 0xFF
    packet.append(6, static_cast<char>(0xFF));

    // Target MAC repeated 16 times (96 bytes)
    for (int i = 0; i < 16; ++i) {
        packet.append(*macBytes);
    }

    // Optional SecureOn password (4 or 6 bytes)
    if (!secureBytes->isEmpty()) {
        packet.append(*secureBytes);
    }

    return packet;
}

WolSendResult WolSender::sendWakePacket(const QString &mac,
                                        const QString &broadcastAddress,
                                        quint16 port,
                                        const QString &secureOnPassword,
                                        int burstCount) const
{
    WolSendResult result;

    if (!isValidMacAddress(mac)) {
        result.message = QStringLiteral("Invalid MAC address format.");
        return result;
    }

    const auto packetOpt = buildMagicPacket(mac, secureOnPassword);
    if (!packetOpt.has_value()) {
        result.message = QStringLiteral("Invalid SecureOn password (must be 8 or 12 hex digits, or an IPv4 address).");
        return result;
    }

    const QByteArray &packet = *packetOpt;
    const quint16 targetPort = (port == 0) ? 9 : port;
    const int bursts = qBound(1, burstCount, 5);

    const QString trimmedBcast = broadcastAddress.trimmed();
    QHostAddress requestedTarget;
    if (trimmedBcast.isEmpty()) {
        requestedTarget = QHostAddress(QHostAddress::Broadcast);
    } else if (!requestedTarget.setAddress(trimmedBcast)) {
        result.message = QStringLiteral("Invalid broadcast IP address: %1").arg(trimmedBcast);
        return result;
    }

    struct RouteTarget {
        QHostAddress bindIp;      // null if unbound default route
        QHostAddress destAddress; // subnet broadcast or 255.255.255.255
        QString label;
    };

    QList<RouteTarget> targets;
    QSet<QString> dedupKeys;

    auto addTarget = [&](const QHostAddress &bindIp, const QHostAddress &dest, const QString &label) {
        const QString key = bindIp.toString() + QStringLiteral("->") + dest.toString();
        if (!dedupKeys.contains(key)) {
            dedupKeys.insert(key);
            targets.append({bindIp, dest, label});
        }
    };

    const bool isGlobalBroadcast = (requestedTarget == QHostAddress(QHostAddress::Broadcast));

    if (isGlobalBroadcast) {
        // Enumerate all up, running, non-loopback IPv4 interfaces so multi-NIC Windows & Linux
        // machines reach physical LAN segments even when VPN/WSL/Docker adapters exist.
        const auto interfaces = QNetworkInterface::allInterfaces();
        for (const QNetworkInterface &iface : interfaces) {
            const auto flags = iface.flags();
            if (!flags.testFlag(QNetworkInterface::IsUp)
                || !flags.testFlag(QNetworkInterface::IsRunning)
                || flags.testFlag(QNetworkInterface::IsLoopBack)) {
                continue;
            }

            for (const QNetworkAddressEntry &entry : iface.addressEntries()) {
                if (entry.ip().protocol() != QAbstractSocket::IPv4Protocol) {
                    continue;
                }
                if (!entry.broadcast().isNull()) {
                    addTarget(entry.ip(),
                              entry.broadcast(),
                              QStringLiteral("%1 (%2)").arg(iface.humanReadableName(),
                                                            entry.broadcast().toString()));
                }
                if (flags.testFlag(QNetworkInterface::CanBroadcast)) {
                    addTarget(entry.ip(),
                              QHostAddress(QHostAddress::Broadcast),
                              QStringLiteral("%1 (255.255.255.255)").arg(iface.humanReadableName()));
                }
            }
        }
    }

    // Always also include the unbound socket send to the requested target as fallback/explicit route
    addTarget(QHostAddress(), requestedTarget, requestedTarget.toString());

    QString lastSocketError;

    for (const RouteTarget &target : targets) {
        QUdpSocket socket;
        bool boundOk = true;
        if (!target.bindIp.isNull()) {
            boundOk = socket.bind(target.bindIp, 0, QAbstractSocket::ShareAddress);
        }
        if (!boundOk) {
            lastSocketError = socket.errorString();
            continue;
        }

        // Note: Qt automatically enables SO_BROADCAST on QUdpSocket when sending to broadcast
        // addresses, and we also send to directed subnet broadcasts.
        bool endpointSucceeded = false;
        for (int b = 0; b < bursts; ++b) {
            const qint64 written = socket.writeDatagram(packet, target.destAddress, targetPort);
            if (written == packet.size()) {
                ++result.datagramsSent;
                endpointSucceeded = true;
            } else {
                lastSocketError = socket.errorString();
            }
        }

        if (endpointSucceeded) {
            ++result.endpointsReached;
            result.targetDetails.append(target.label);
        }
    }

    result.success = (result.datagramsSent > 0);
    if (result.success) {
        result.message = QStringLiteral("Sent Magic Packet to %1 on UDP port %2 (%3 route%4).")
                             .arg(normalizeMacAddress(mac))
                             .arg(targetPort)
                             .arg(result.endpointsReached)
                             .arg(result.endpointsReached == 1 ? QString() : QStringLiteral("s"));
    } else {
        result.message = QStringLiteral("Failed to send Magic Packet: %1")
                             .arg(lastSocketError.isEmpty() ? QStringLiteral("No reachable network interface")
                                                            : lastSocketError);
    }

    return result;
}

} // namespace WakeOn
