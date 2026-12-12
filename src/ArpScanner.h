#pragma once

#include <QVariantList>
#include <QString>

namespace WakeOn {

struct ArpEntry {
    QString ipAddress;
    QString macAddress;
    QString interfaceName;
};

class ArpScanner {
public:
    // Reads the OS ARP / neighbor table (Linux /proc/net/arp + `ip neigh`, Windows `arp -a`)
    // and returns discovered unicast LAN neighbors as a QVariantList of QVariantMaps
    // ({ ipAddress, macAddress, interfaceName, suggestedBroadcast }).
    static QVariantList readNeighbors();

    // Pure parser helper exposed for unit testing across both Linux and Windows formats.
    static QList<ArpEntry> parseLinuxProcArp(const QString &content);
    static QList<ArpEntry> parseWindowsArpOutput(const QString &output);
};

} // namespace WakeOn
