#include "HostProber.h"

#include <QElapsedTimer>
#include <QHostInfo>
#include <QNetworkInterface>
#include <QPointer>
#include <QProcess>
#include <QTcpSocket>
#include <QTimer>
#include <QVector>

namespace WakeOn {

class HostProber::ProbeSession : public QObject {
public:
    ProbeSession(const QString &id,
                 const QString &hostInput,
                 quint16 explicitPort,
                 int timeout,
                 HostProber *owner)
        : QObject(owner)
        , deviceId(id)
        , rawHost(hostInput.trimmed())
        , probePort(explicitPort)
        , timeoutMs(qBound(300, timeout, 10000))
        , prober(owner)
    {
    }

    ~ProbeSession() override
    {
        cleanup();
    }

    void start()
    {
        timer.start();

        if (rawHost.isEmpty()) {
            finish(false, -1, QStringLiteral("No IP or hostname configured"));
            return;
        }

        // Global watchdog timer so a probe always completes within bounded time
        watchdog = new QTimer(this);
        watchdog->setSingleShot(true);
        connect(watchdog, &QTimer::timeout, this, [this]() {
            finish(false, -1, QStringLiteral("Request timed out"));
        });
        watchdog->start(timeoutMs + 750);

        QHostAddress parsedIp;
        if (parsedIp.setAddress(rawHost)) {
            startNetworkProbes(parsedIp);
            return;
        }

        // Asynchronous DNS / mDNS hostname resolution
        QPointer<ProbeSession> guard(this);
        dnsLookupId = QHostInfo::lookupHost(rawHost, this, [guard](const QHostInfo &info) {
            if (!guard || guard->completed) {
                return;
            }
            guard->dnsLookupId = -1;
            if (info.error() != QHostInfo::NoError || info.addresses().isEmpty()) {
                guard->finish(false, -1, info.errorString().isEmpty()
                                  ? QStringLiteral("Host not found")
                                  : info.errorString());
                return;
            }

            // Prefer IPv4 address if available, otherwise take first address
            QHostAddress chosen = info.addresses().first();
            for (const QHostAddress &addr : info.addresses()) {
                if (addr.protocol() == QAbstractSocket::IPv4Protocol) {
                    chosen = addr;
                    break;
                }
            }
            guard->startNetworkProbes(chosen);
        });
    }

    void cleanup()
    {
        if (dnsLookupId >= 0) {
            QHostInfo::abortHostLookup(dnsLookupId);
            dnsLookupId = -1;
        }
        if (watchdog) {
            watchdog->stop();
        }
        if (pingProcess) {
            pingProcess->disconnect(this);
            if (pingProcess->state() != QProcess::NotRunning) {
                pingProcess->kill();
                pingProcess->waitForFinished(50);
            }
        }
        for (QTcpSocket *sock : std::as_const(tcpSockets)) {
            if (sock) {
                sock->disconnect(this);
                sock->abort();
            }
        }
        tcpSockets.clear();
    }

private:
    void startNetworkProbes(const QHostAddress &targetAddr)
    {
        if (completed) {
            return;
        }

        const bool localOrLoopback = HostProber::isDirectlyAttachedAddress(targetAddr);
        const QString ipString = targetAddr.toString();

        // 1. Launch System ICMP Ping asynchronously
        startPingProbe(targetAddr, ipString);

        // 2. Launch Asynchronous TCP Reachability Probes
        QVector<quint16> ports;
        if (probePort > 0) {
            ports.append(probePort);
        } else {
            ports = {445, 3389, 22, 80};
        }

        for (const quint16 port : std::as_const(ports)) {
            startTcpProbe(targetAddr, port, localOrLoopback || (probePort > 0));
        }

        checkAllFailed();
    }

    void startPingProbe(const QHostAddress &targetAddr, const QString &ipString)
    {
        pingProcess = new QProcess(this);
        ++pendingChecks;

        QStringList args;
#if defined(Q_OS_WIN)
        // Windows: ping -n 1 -w <timeout_ms> <ip>
        args << QStringLiteral("-n") << QStringLiteral("1")
             << QStringLiteral("-w") << QString::number(timeoutMs)
             << ipString;
#elif defined(Q_OS_MACOS)
        // macOS: ping -n -c 1 -W <timeout_ms> <ip>
        if (targetAddr.protocol() == QAbstractSocket::IPv6Protocol) {
            args << QStringLiteral("-n") << QStringLiteral("-c") << QStringLiteral("1") << ipString;
        } else {
            args << QStringLiteral("-n") << QStringLiteral("-c") << QStringLiteral("1")
                 << QStringLiteral("-W") << QString::number(timeoutMs)
                 << ipString;
        }
#else
        // Linux (iputils-ping / busybox): ping -n -c 1 -W <timeout_sec> <ip>
        const int waitSeconds = qMax(1, (timeoutMs + 999) / 1000);
        if (targetAddr.protocol() == QAbstractSocket::IPv6Protocol) {
            args << QStringLiteral("-6");
        }
        args << QStringLiteral("-n")
             << QStringLiteral("-c") << QStringLiteral("1")
             << QStringLiteral("-W") << QString::number(waitSeconds)
             << ipString;
#endif

        connect(pingProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError) {
            if (completed) {
                return;
            }
            if (!pingDone) {
                pingDone = true;
                --pendingChecks;
                checkAllFailed();
            }
        });

        connect(pingProcess,
                qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
                this,
                [this, targetAddr](int exitCode, QProcess::ExitStatus exitStatus) {
                    if (completed) {
                        return;
                    }
                    if (!pingDone) {
                        pingDone = true;
                        --pendingChecks;
                    }

                    bool pingSucceeded = (exitStatus == QProcess::NormalExit && exitCode == 0);
#if defined(Q_OS_WIN)
                    if (pingSucceeded) {
                        // Windows ping.exe can return exit code 0 when a gateway reports
                        // "Destination host unreachable". Real IPv4 echo replies always include "TTL=".
                        const QString output = QString::fromLocal8Bit(pingProcess->readAllStandardOutput());
                        if (targetAddr.protocol() == QAbstractSocket::IPv4Protocol) {
                            pingSucceeded = output.contains(QStringLiteral("TTL="), Qt::CaseInsensitive);
                        } else {
                            pingSucceeded = !output.contains(QStringLiteral("unreachable"), Qt::CaseInsensitive)
                                && !output.contains(QStringLiteral("timed out"), Qt::CaseInsensitive)
                                && !output.contains(QStringLiteral("failure"), Qt::CaseInsensitive);
                        }
                    }
#else
                    Q_UNUSED(targetAddr);
#endif
                    if (pingSucceeded) {
                        const int elapsed = qMax(1, static_cast<int>(timer.elapsed()));
                        finish(true, elapsed, QStringLiteral("ICMP Echo (%1 ms)").arg(elapsed));
                        return;
                    }

                    checkAllFailed();
                });

        pingProcess->start(QStringLiteral("ping"), args);
    }

    void startTcpProbe(const QHostAddress &targetAddr, quint16 port, bool acceptConnectionRefused)
    {
        auto *socket = new QTcpSocket(this);
        tcpSockets.append(socket);
        ++pendingChecks;

        auto *settled = new bool(false);
        connect(socket, &QObject::destroyed, this, [settled]() {
            delete settled;
        });

        auto markSocketDone = [this, settled]() -> bool {
            if (*settled) {
                return false;
            }
            *settled = true;
            --pendingChecks;
            return true;
        };

        connect(socket, &QTcpSocket::connected, this, [this, port, markSocketDone]() {
            if (completed) {
                return;
            }
            markSocketDone();
            const int elapsed = qMax(1, static_cast<int>(timer.elapsed()));
            finish(true, elapsed, QStringLiteral("TCP port %1 (%2 ms)").arg(port).arg(elapsed));
        });

        connect(socket, &QTcpSocket::errorOccurred, this,
                [this, port, acceptConnectionRefused, markSocketDone](QAbstractSocket::SocketError err) {
                    if (completed) {
                        return;
                    }
                    if (!markSocketDone()) {
                        return;
                    }
                    // On a directly-attached LAN subnet (or explicit user-configured port),
                    // TCP RST (ConnectionRefusedError) proves the target OS network stack is awake.
                    if (acceptConnectionRefused && err == QAbstractSocket::ConnectionRefusedError) {
                        const int elapsed = qMax(1, static_cast<int>(timer.elapsed()));
                        finish(true, elapsed, QStringLiteral("TCP response on port %1 (%2 ms)").arg(port).arg(elapsed));
                        return;
                    }
                    checkAllFailed();
                });

        // Per-socket timeout slightly shorter than session watchdog
        QTimer::singleShot(timeoutMs, socket, [this, socket, markSocketDone]() {
            if (completed) {
                return;
            }
            if (socket->state() != QAbstractSocket::ConnectedState) {
                socket->abort();
                if (markSocketDone()) {
                    checkAllFailed();
                }
            }
        });

        socket->connectToHost(targetAddr, port);
    }

    void checkAllFailed()
    {
        if (!completed && pendingChecks <= 0) {
            finish(false, -1, QStringLiteral("No response"));
        }
    }

    void finish(bool isOnline, int latency, const QString &detail)
    {
        if (completed) {
            return;
        }
        completed = true;
        cleanup();

        const QString idCopy = deviceId;
        HostProber *owner = prober;
        if (owner) {
            owner->m_sessions.remove(idCopy);
            emit owner->probeFinished(idCopy, isOnline, latency, detail);
        }
        deleteLater();
    }

    QString deviceId;
    QString rawHost;
    quint16 probePort = 0;
    int timeoutMs = 1500;
    HostProber *prober = nullptr;

    QElapsedTimer timer;
    QTimer *watchdog = nullptr;
    int dnsLookupId = -1;
    QProcess *pingProcess = nullptr;
    bool pingDone = false;
    QVector<QTcpSocket *> tcpSockets;
    int pendingChecks = 0;
    bool completed = false;
};

HostProber::HostProber(QObject *parent)
    : QObject(parent)
{
}

HostProber::~HostProber()
{
    cancelAll();
}

void HostProber::probeHost(const QString &deviceId,
                           const QString &host,
                           quint16 tcpPort,
                           int timeoutMs)
{
    if (deviceId.isEmpty()) {
        return;
    }

    // Avoid stacking duplicate concurrent probes for the same device
    if (m_sessions.contains(deviceId)) {
        return;
    }

    auto *session = new ProbeSession(deviceId, host, tcpPort, timeoutMs, this);
    m_sessions.insert(deviceId, session);
    session->start();
}

bool HostProber::isProbing(const QString &deviceId) const
{
    return m_sessions.contains(deviceId);
}

int HostProber::activeProbeCount() const
{
    return m_sessions.size();
}

void HostProber::cancelAll()
{
    const auto sessions = m_sessions.values();
    m_sessions.clear();
    for (ProbeSession *session : sessions) {
        session->cleanup();
        delete session;
    }
}

bool HostProber::isDirectlyAttachedAddress(const QHostAddress &address)
{
    if (address.isNull()) {
        return false;
    }
    if (address.isLoopback()) {
        return true;
    }

    const auto interfaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface &iface : interfaces) {
        const auto flags = iface.flags();
        if (!flags.testFlag(QNetworkInterface::IsUp)
            || !flags.testFlag(QNetworkInterface::IsRunning)) {
            continue;
        }
        for (const QNetworkAddressEntry &entry : iface.addressEntries()) {
            if (entry.ip().protocol() == address.protocol() && entry.prefixLength() > 0) {
                if (address.isInSubnet(entry.ip(), entry.prefixLength())) {
                    return true;
                }
            }
        }
    }
    return false;
}

} // namespace WakeOn
