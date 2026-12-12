#include "RemotePowerManager.h"

#include <QDir>
#include <QFileInfo>
#include <QPointer>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>

namespace WakeOn {

namespace {

bool containsControlOrWhitespace(const QString &s)
{
    for (const QChar c : s) {
        if (c.isSpace() || c.category() == QChar::Other_Control) {
            return true;
        }
    }
    return false;
}

bool isDisconnectDuringShutdown(int exitCode, const QString &stderrText)
{
    if (exitCode != 255) {
        return false;
    }

    // Reject genuine pre-command connection or authentication failures
    static const QStringList fatalPatterns = {
        QStringLiteral("Permission denied"),
        QStringLiteral("Connection refused"),
        QStringLiteral("timed out"),
        QStringLiteral("No route to host"),
        QStringLiteral("Could not resolve"),
        QStringLiteral("Name or service not known"),
        QStringLiteral("Host key verification failed"),
        QStringLiteral("REMOTE HOST IDENTIFICATION HAS CHANGED"),
        QStringLiteral("Network is unreachable"),
        QStringLiteral("No such file or directory"),
        QStringLiteral("Bad configuration"),
        QStringLiteral("kex_exchange_identification"),
        QStringLiteral("invalid format"),
    };

    for (const QString &pat : fatalPatterns) {
        if (stderrText.contains(pat, Qt::CaseInsensitive)) {
            return false;
        }
    }

    // If sshd closed/dropped the socket while shutting down or suspending, exit 255 is expected.
    return stderrText.trimmed().isEmpty()
        || stderrText.contains(QStringLiteral("closed by remote host"), Qt::CaseInsensitive)
        || stderrText.contains(QStringLiteral("Connection closed"), Qt::CaseInsensitive)
        || stderrText.contains(QStringLiteral("Connection reset"), Qt::CaseInsensitive)
        || stderrText.contains(QStringLiteral("Broken pipe"), Qt::CaseInsensitive)
        || stderrText.contains(QStringLiteral("disconnect"), Qt::CaseInsensitive);
}

} // namespace

RemotePowerManager::RemotePowerManager(QObject *parent)
    : QObject(parent)
{
}

RemotePowerManager::~RemotePowerManager()
{
    cancelAll();
}

QString RemotePowerManager::findSshExecutable()
{
    const QString inPath = QStandardPaths::findExecutable(QStringLiteral("ssh"));
    if (!inPath.isEmpty()) {
        return inPath;
    }

#if defined(Q_OS_WIN)
    const QStringList winCandidates = {
        QStringLiteral("C:/Windows/System32/OpenSSH/ssh.exe"),
        QStringLiteral("C:/Windows/Sysnative/OpenSSH/ssh.exe"),
        QStringLiteral("C:/Program Files/OpenSSH/ssh.exe"),
        QStringLiteral("C:/Program Files/Git/usr/bin/ssh.exe"),
    };
    for (const QString &candidate : winCandidates) {
        if (QFileInfo::exists(candidate)) {
            return candidate;
        }
    }
#endif

    return QString();
}

void RemotePowerManager::setSshExecutableOverride(const QString &path)
{
    m_sshOverride = path.trimmed();
}

QString RemotePowerManager::sshExecutable() const
{
    if (!m_sshOverride.isEmpty()) {
        return m_sshOverride;
    }
    return findSshExecutable();
}

QString RemotePowerManager::expandKeyPath(const QString &rawPath)
{
    QString trimmed = rawPath.trimmed();
    if (trimmed.isEmpty()) {
        return QString();
    }

    if (trimmed.startsWith(QStringLiteral("file://"), Qt::CaseInsensitive)) {
        const QUrl url(trimmed);
        if (url.isLocalFile()) {
            trimmed = url.toLocalFile();
        }
    }

    if (trimmed == QStringLiteral("~")) {
        return QDir::homePath();
    }
    if (trimmed.startsWith(QStringLiteral("~/")) || trimmed.startsWith(QStringLiteral("~\\"))) {
        return QDir(QDir::homePath()).filePath(trimmed.mid(2));
    }
    return QDir::fromNativeSeparators(trimmed);
}

QString RemotePowerManager::defaultCommandForAction(PowerAction action, const QString &targetOs)
{
    const bool isWindows = (targetOs.trimmed().compare(QStringLiteral("windows"), Qt::CaseInsensitive) == 0);

    if (isWindows) {
        switch (action) {
        case PowerAction::PowerOff:
            return QStringLiteral("shutdown /s /t 0");
        case PowerAction::Sleep:
            // Uses .NET SetSuspendState('Suspend', false, false) so Windows enters S3/Modern Standby
            // Sleep rather than Hibernate even when hibernation is enabled on the host.
            return QStringLiteral(
                "powershell -NoProfile -NonInteractive -Command "
                "\"Add-Type -AssemblyName System.Windows.Forms; "
                "[System.Windows.Forms.Application]::SetSuspendState('Suspend', $false, $false)\"");
        case PowerAction::Reboot:
            return QStringLiteral("shutdown /r /t 0");
        }
    }

    // Linux / macOS / Unix target defaults (non-interactive sudo -n with polkit/root fallbacks)
    switch (action) {
    case PowerAction::PowerOff:
        return QStringLiteral("sudo -n systemctl poweroff || systemctl poweroff -i || sudo -n shutdown -h now || poweroff");
    case PowerAction::Sleep:
        return QStringLiteral("sudo -n systemctl suspend || systemctl suspend -i || sudo -n pm-suspend");
    case PowerAction::Reboot:
        return QStringLiteral("sudo -n systemctl reboot || systemctl reboot -i || sudo -n shutdown -r now || reboot");
    }

    return QString();
}

QString RemotePowerManager::resolveCommandForDevice(const Device &device, PowerAction action)
{
    switch (action) {
    case PowerAction::PowerOff:
        if (!device.customShutdownCommand.trimmed().isEmpty()) {
            return device.customShutdownCommand.trimmed();
        }
        break;
    case PowerAction::Sleep:
        if (!device.customSleepCommand.trimmed().isEmpty()) {
            return device.customSleepCommand.trimmed();
        }
        break;
    case PowerAction::Reboot:
        if (!device.customRebootCommand.trimmed().isEmpty()) {
            return device.customRebootCommand.trimmed();
        }
        break;
    }
    return defaultCommandForAction(action, device.targetOs);
}

QString RemotePowerManager::actionDisplayName(PowerAction action)
{
    switch (action) {
    case PowerAction::PowerOff:
        return QStringLiteral("Power Off");
    case PowerAction::Sleep:
        return QStringLiteral("Sleep");
    case PowerAction::Reboot:
        return QStringLiteral("Reboot");
    }
    return QStringLiteral("Power Action");
}

QStringList RemotePowerManager::buildSshArguments(const QString &host,
                                                  quint16 port,
                                                  const QString &user,
                                                  const QString &expandedKeyPath,
                                                  const QString &remoteCommand)
{
    QStringList args = {
        QStringLiteral("-o"), QStringLiteral("BatchMode=yes"),
        QStringLiteral("-o"), QStringLiteral("ConnectTimeout=6"),
        QStringLiteral("-o"), QStringLiteral("ServerAliveInterval=3"),
        QStringLiteral("-o"), QStringLiteral("ServerAliveCountMax=2"),
        QStringLiteral("-o"), QStringLiteral("StrictHostKeyChecking=accept-new"),
        QStringLiteral("-p"), QString::number(port == 0 ? 22 : port),
    };

    if (!expandedKeyPath.isEmpty()) {
        args << QStringLiteral("-i") << expandedKeyPath;
    }

    args << QStringLiteral("--")
         << QStringLiteral("%1@%2").arg(user, host)
         << remoteCommand;
    return args;
}

bool RemotePowerManager::validateSshEndpoint(const QString &host,
                                             const QString &user,
                                             const QString &rawKeyPath,
                                             QString *expandedKeyOut,
                                             QString *errorOut)
{
    const QString h = host.trimmed();
    const QString u = user.trimmed();

    if (h.isEmpty()) {
        if (errorOut) *errorOut = QStringLiteral("Device has no IP address or hostname configured.");
        return false;
    }
    if (u.isEmpty()) {
        if (errorOut) *errorOut = QStringLiteral("SSH username is required for remote power actions.");
        return false;
    }
    if (h.startsWith(u'-') || u.startsWith(u'-')
        || containsControlOrWhitespace(h) || containsControlOrWhitespace(u)) {
        if (errorOut) *errorOut = QStringLiteral("Invalid characters in SSH username or host.");
        return false;
    }

    const QString expanded = expandKeyPath(rawKeyPath);
    if (!expanded.isEmpty()) {
        const QFileInfo fi(expanded);
        if (!fi.exists() || !fi.isFile()) {
            if (errorOut) {
                *errorOut = QStringLiteral("SSH private key file not found: %1").arg(expanded);
            }
            return false;
        }
    }

    if (expandedKeyOut) {
        *expandedKeyOut = expanded;
    }
    return true;
}

QString RemotePowerManager::summarizeSshError(int exitCode,
                                              const QString &stdErr,
                                              const QString &stdOut)
{
    const QString combined = (stdErr + u'\n' + stdOut).trimmed();

    if (combined.contains(QStringLiteral("Permission denied"), Qt::CaseInsensitive)) {
        return QStringLiteral(
            "SSH key authentication rejected — ensure your SSH public key is in authorized_keys on the target PC.");
    }
    if (combined.contains(QStringLiteral("a password is required"), Qt::CaseInsensitive)
        || combined.contains(QStringLiteral("sudo:"), Qt::CaseInsensitive)
        || combined.contains(QStringLiteral("Interactive authentication required"), Qt::CaseInsensitive)) {
        return QStringLiteral(
            "SSH connected, but remote user requires passwordless power permissions (configure sudoers NOPASSWD on Linux).");
    }
    if (combined.contains(QStringLiteral("Connection refused"), Qt::CaseInsensitive)) {
        return QStringLiteral(
            "SSH connection refused — verify OpenSSH Server (sshd) is enabled and running on the target PC.");
    }
    if (combined.contains(QStringLiteral("Host key verification failed"), Qt::CaseInsensitive)) {
        return QStringLiteral(
            "SSH host key changed — check ~/.ssh/known_hosts for a conflicting entry.");
    }
    if (combined.contains(QStringLiteral("timed out"), Qt::CaseInsensitive)
        || combined.contains(QStringLiteral("No route to host"), Qt::CaseInsensitive)) {
        return QStringLiteral("SSH connection timed out — target host was unreachable.");
    }

    const QString firstLine = combined.section(u'\n', 0, 0).trimmed();
    if (!firstLine.isEmpty()) {
        return QStringLiteral("SSH error (code %1): %2").arg(exitCode).arg(firstLine);
    }
    return QStringLiteral("SSH command failed with exit code %1.").arg(exitCode);
}

void RemotePowerManager::executePowerAction(const Device &device,
                                            PowerAction action,
                                            int timeoutMs)
{
    if (device.id.isEmpty()) {
        return;
    }

    if (!device.sshEnabled) {
        emit powerActionFinished(device.id,
                                 action,
                                 false,
                                 QStringLiteral("Enable SSH Power Control in device settings first."));
        return;
    }

    const QString sshBin = sshExecutable();
    if (sshBin.isEmpty()) {
        emit powerActionFinished(device.id,
                                 action,
                                 false,
                                 QStringLiteral("OpenSSH client (ssh) was not found on this system."));
        return;
    }

    QString expandedKey;
    QString validationErr;
    if (!validateSshEndpoint(device.host, device.sshUser, device.sshKeyPath, &expandedKey, &validationErr)) {
        emit powerActionFinished(device.id, action, false, validationErr);
        return;
    }

    if (m_activeJobs.contains(device.id)) {
        return;
    }

    const QString remoteCmd = resolveCommandForDevice(device, action);
    const QStringList args = buildSshArguments(
        device.host.trimmed(),
        device.sshPort,
        device.sshUser.trimmed(),
        expandedKey,
        remoteCmd);

    auto *proc = new QProcess(this);
    m_activeJobs.insert(device.id, proc);

    auto *settled = new bool(false);
    connect(proc, &QObject::destroyed, this, [settled]() {
        delete settled;
    });

    auto *watchdog = new QTimer(proc);
    watchdog->setSingleShot(true);

    const QString devId = device.id;
    const QString devName = device.name;

    auto complete = [this, proc, watchdog, settled, devId, devName, action](bool ok, const QString &msg) {
        if (*settled) {
            return;
        }
        *settled = true;
        watchdog->stop();
        m_activeJobs.remove(devId);
        if (proc->state() != QProcess::NotRunning) {
            proc->kill();
            proc->waitForFinished(50);
        }
        emit powerActionFinished(devId, action, ok, msg);
        proc->deleteLater();
    };

    connect(watchdog, &QTimer::timeout, proc, [complete]() {
        complete(false, QStringLiteral("SSH command timed out waiting for remote host."));
    });

    connect(proc, &QProcess::errorOccurred, proc, [complete](QProcess::ProcessError err) {
        if (err == QProcess::FailedToStart) {
            complete(false, QStringLiteral("Failed to launch local OpenSSH client process."));
        }
    });

    connect(proc,
            qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
            proc,
            [proc, complete, devName, action](int exitCode, QProcess::ExitStatus status) {
                const QString stdOut = QString::fromUtf8(proc->readAllStandardOutput());
                const QString stdErr = QString::fromUtf8(proc->readAllStandardError());

                const bool ok = (status == QProcess::NormalExit)
                    && (exitCode == 0 || isDisconnectDuringShutdown(exitCode, stdErr));

                if (ok) {
                    complete(true,
                             QStringLiteral("Sent %1 command to %2 via SSH.")
                                 .arg(actionDisplayName(action), devName));
                } else {
                    complete(false, summarizeSshError(exitCode, stdErr, stdOut));
                }
            });

    watchdog->start(qBound(2000, timeoutMs, 30000));
    proc->start(sshBin, args);
}

void RemotePowerManager::testConnection(const QString &requestId,
                                        const QString &host,
                                        quint16 port,
                                        const QString &user,
                                        const QString &keyPath,
                                        int timeoutMs)
{
    const QString sshBin = sshExecutable();
    if (sshBin.isEmpty()) {
        emit connectionTestFinished(requestId,
                                    false,
                                    QStringLiteral("OpenSSH client (ssh) not found on this machine."));
        return;
    }

    QString expandedKey;
    QString validationErr;
    if (!validateSshEndpoint(host, user, keyPath, &expandedKey, &validationErr)) {
        emit connectionTestFinished(requestId, false, validationErr);
        return;
    }

    const QString jobKey = QStringLiteral("test:") + requestId;
    if (QObject *old = m_activeJobs.take(jobKey)) {
        if (auto *oldProc = qobject_cast<QProcess *>(old)) {
            oldProc->disconnect();
            oldProc->kill();
        }
        old->deleteLater();
    }

    const QStringList args = buildSshArguments(
        host.trimmed(),
        port,
        user.trimmed(),
        expandedKey,
        QStringLiteral("echo wakeon-ssh-ok"));

    auto *proc = new QProcess(this);
    m_activeJobs.insert(jobKey, proc);

    auto *settled = new bool(false);
    connect(proc, &QObject::destroyed, this, [settled]() {
        delete settled;
    });

    auto *watchdog = new QTimer(proc);
    watchdog->setSingleShot(true);

    const QString targetLabel = QStringLiteral("%1@%2").arg(user.trimmed(), host.trimmed());

    auto complete = [this, proc, watchdog, settled, jobKey, requestId](bool ok, const QString &msg) {
        if (*settled) {
            return;
        }
        *settled = true;
        watchdog->stop();
        if (m_activeJobs.value(jobKey) == proc) {
            m_activeJobs.remove(jobKey);
        }
        if (proc->state() != QProcess::NotRunning) {
            proc->kill();
            proc->waitForFinished(50);
        }
        emit connectionTestFinished(requestId, ok, msg);
        proc->deleteLater();
    };

    connect(watchdog, &QTimer::timeout, proc, [complete]() {
        complete(false, QStringLiteral("SSH connection test timed out."));
    });

    connect(proc, &QProcess::errorOccurred, proc, [complete](QProcess::ProcessError err) {
        if (err == QProcess::FailedToStart) {
            complete(false, QStringLiteral("Failed to launch OpenSSH client."));
        }
    });

    connect(proc,
            qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
            proc,
            [proc, complete, targetLabel](int exitCode, QProcess::ExitStatus status) {
                const QString stdOut = QString::fromUtf8(proc->readAllStandardOutput());
                const QString stdErr = QString::fromUtf8(proc->readAllStandardError());

                if (status == QProcess::NormalExit
                    && exitCode == 0
                    && stdOut.contains(QStringLiteral("wakeon-ssh-ok"))) {
                    complete(true, QStringLiteral("SSH connected successfully to %1.").arg(targetLabel));
                } else {
                    complete(false, summarizeSshError(exitCode, stdErr, stdOut));
                }
            });

    watchdog->start(qBound(2000, timeoutMs, 25000));
    proc->start(sshBin, args);
}

bool RemotePowerManager::isBusy(const QString &deviceId) const
{
    return m_activeJobs.contains(deviceId);
}

void RemotePowerManager::cancelAll()
{
    const auto jobs = m_activeJobs.values();
    m_activeJobs.clear();
    for (QObject *obj : jobs) {
        if (auto *proc = qobject_cast<QProcess *>(obj)) {
            proc->disconnect();
            if (proc->state() != QProcess::NotRunning) {
                proc->kill();
                proc->waitForFinished(50);
            }
        }
        delete obj;
    }
}

} // namespace WakeOn
