#include "ArpScanner.h"
#include "WolSender.h"

#include <QFile>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QVariantMap>

namespace WakeOn {

namespace {

bool isUsableUnicastEntry(const QString &ipStr, const QString &normalizedMac)
{
    if (normalizedMac.isEmpty() || normalizedMac == QStringLiteral("FF:FF:FF:FF:FF:FF")) {
        return false;
    }

    QHostAddress addr;
    if (!addr.setAddress(ipStr) || addr.protocol() != QAbstractSocket::IPv4Protocol) {
        return false;
    }

    if (addr.isLoopback() || addr.isMulticast() || addr.isBroadcast()) {
        return false;
    }

    // Filter 224.0.0.0/4 multicast & 255.255.255.255
    const quint32 ipv4 = addr.toIPv4Address();
    const quint8 firstOctet = static_cast<quint8>((ipv4 >> 24) & 0xFF);
    if (firstOctet >= 224 || firstOctet == 0) {
        return false;
    }

    // Filter IEEE 802.3 IPv4 multicast MACs (01:00:5E:xx:xx:xx)
    if (normalizedMac.startsWith(QStringLiteral("01:00:5E:"))) {
        return false;
    }

    return true;
}

QString guessSubnetBroadcastForIp(const QString &ipStr)
{
    QHostAddress target;
    if (!target.setAddress(ipStr)) {
        return QStringLiteral("255.255.255.255");
    }

    const auto interfaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface &iface : interfaces) {
        for (const QNetworkAddressEntry &entry : iface.addressEntries()) {
            if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol
                && entry.prefixLength() > 0
                && target.isInSubnet(entry.ip(), entry.prefixLength())
                && !entry.broadcast().isNull()) {
                return entry.broadcast().toString();
            }
        }
    }
    return QStringLiteral("255.255.255.255");
}

} // namespace

QList<ArpEntry> ArpScanner::parseLinuxProcArp(const QString &content)
{
    QList<ArpEntry> results;
    QSet<QString> seenMacs;

    const QStringList lines = content.split(u'\n', Qt::SkipEmptyParts);
    for (int i = 1; i < lines.size(); ++i) { // Skip header line
        static const QRegularExpression wsRx(QStringLiteral("\\s+"));
        const QStringList cols = lines[i].trimmed().split(wsRx, Qt::SkipEmptyParts);
        // Format: IP address | HW type | Flags | HW address | Mask | Device
        if (cols.size() < 6) {
            continue;
        }
        const QString ip = cols[0];
        const QString flags = cols[2];
        if (flags == QStringLiteral("0x0")) { // Incomplete ARP entry
            continue;
        }
        const QString mac = WolSender::normalizeMacAddress(cols[3]);
        const QString iface = cols[5];

        if (isUsableUnicastEntry(ip, mac) && !seenMacs.contains(mac)) {
            seenMacs.insert(mac);
            results.append({ip, mac, iface});
        }
    }
    return results;
}

QList<ArpEntry> ArpScanner::parseWindowsArpOutput(const QString &output)
{
    QList<ArpEntry> results;
    QSet<QString> seenMacs;
    QString currentInterface;

    static const QRegularExpression ifaceHeaderRx(
        QStringLiteral("^Interface:\\s*([0-9]+\\.[0-9]+\\.[0-9]+\\.[0-9]+)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression entryRx(
        QStringLiteral("^\\s*([0-9]+\\.[0-9]+\\.[0-9]+\\.[0-9]+)\\s+([0-9A-Fa-f]{2}(?:[:\\-][0-9A-Fa-f]{2}){5})\\s+(\\S+)"));

    const QStringList lines = output.split(u'\n', Qt::SkipEmptyParts);
    for (const QString &rawLine : lines) {
        const QString line = rawLine.trimmed();
        const auto headerMatch = ifaceHeaderRx.match(line);
        if (headerMatch.hasMatch()) {
            currentInterface = headerMatch.captured(1);
            continue;
        }

        const auto entryMatch = entryRx.match(line);
        if (entryMatch.hasMatch()) {
            const QString ip = entryMatch.captured(1);
            const QString mac = WolSender::normalizeMacAddress(entryMatch.captured(2));
            if (isUsableUnicastEntry(ip, mac) && !seenMacs.contains(mac)) {
                seenMacs.insert(mac);
                results.append({ip, mac, currentInterface});
            }
        }
    }
    return results;
}

QVariantList ArpScanner::readNeighbors()
{
    QList<ArpEntry> entries;

#if defined(Q_OS_WIN)
    QProcess proc;
    proc.start(QStringLiteral("arp"), {QStringLiteral("-a")});
    if (proc.waitForFinished(2000)) {
        const QString out = QString::fromLocal8Bit(proc.readAllStandardOutput());
        entries = parseWindowsArpOutput(out);
    }
#elif defined(Q_OS_LINUX)
    QFile procArp(QStringLiteral("/proc/net/arp"));
    if (procArp.open(QIODevice::ReadOnly | QIODevice::Text)) {
        entries = parseLinuxProcArp(QString::fromUtf8(procArp.readAll()));
    }
#else
    QProcess proc;
    proc.start(QStringLiteral("arp"), {QStringLiteral("-an")});
    if (proc.waitForFinished(2000)) {
        const QString out = QString::fromUtf8(proc.readAllStandardOutput());
        static const QRegularExpression bsdRx(
            QStringLiteral("\\(([0-9]+\\.[0-9]+\\.[0-9]+\\.[0-9]+)\\)\\s+at\\s+([0-9A-Fa-f:]+)"));
        QSet<QString> seen;
        const QStringList lines = out.split(u'\n', Qt::SkipEmptyParts);
        for (const QString &line : lines) {
            const auto m = bsdRx.match(line);
            if (m.hasMatch()) {
                const QString ip = m.captured(1);
                const QString mac = WolSender::normalizeMacAddress(m.captured(2));
                if (isUsableUnicastEntry(ip, mac) && !seen.contains(mac)) {
                    seen.insert(mac);
                    entries.append({ip, mac, QString()});
                }
            }
        }
    }
#endif

    QVariantList list;
    list.reserve(entries.size());
    for (const ArpEntry &e : std::as_const(entries)) {
        QVariantMap map;
        map[QStringLiteral("ipAddress")] = e.ipAddress;
        map[QStringLiteral("macAddress")] = e.macAddress;
        map[QStringLiteral("interfaceName")] = e.interfaceName;
        map[QStringLiteral("suggestedBroadcast")] = guessSubnetBroadcastForIp(e.ipAddress);
        list.append(map);
    }
    return list;
}

} // namespace WakeOn
