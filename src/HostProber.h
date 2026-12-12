#pragma once

#include <QHash>
#include <QHostAddress>
#include <QObject>
#include <QString>

namespace WakeOn {

class HostProber : public QObject {
    Q_OBJECT
public:
    explicit HostProber(QObject *parent = nullptr);
    ~HostProber() override;

    // Starts an asynchronous reachability probe for `host` (IPv4, IPv6, or hostname).
    // If `tcpPort` > 0, probes that specific TCP port alongside ICMP ping.
    // If `tcpPort` == 0, probes ICMP ping alongside common LAN ports (22, 80, 445, 3389).
    void probeHost(const QString &deviceId,
                   const QString &host,
                   quint16 tcpPort = 0,
                   int timeoutMs = 1500);

    bool isProbing(const QString &deviceId) const;
    int activeProbeCount() const;
    void cancelAll();

    // Returns true if `address` belongs to loopback or an up local IPv4/IPv6 subnet.
    static bool isDirectlyAttachedAddress(const QHostAddress &address);

signals:
    void probeFinished(const QString &deviceId,
                       bool online,
                       int latencyMs,
                       const QString &detail);

private:
    class ProbeSession;
    QHash<QString, ProbeSession *> m_sessions;
};

} // namespace WakeOn
