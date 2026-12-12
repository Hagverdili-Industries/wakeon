#pragma once

#include "Device.h"

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>

namespace WakeOn {

class RemotePowerManager : public QObject {
    Q_OBJECT
public:
    explicit RemotePowerManager(QObject *parent = nullptr);
    ~RemotePowerManager() override;

    // Locate the system OpenSSH client binary on Linux or Windows.
    static QString findSshExecutable();

    // Override SSH binary path (primarily for deterministic unit testing).
    void setSshExecutableOverride(const QString &path);
    QString sshExecutable() const;

    // Expand leading ~/ or file:// URL for cross-platform SSH private key paths.
    static QString expandKeyPath(const QString &rawPath);

    // Default remote shell command for PowerOff, Sleep, or Reboot on "linux" vs "windows".
    static QString defaultCommandForAction(PowerAction action, const QString &targetOs);
    static QString resolveCommandForDevice(const Device &device, PowerAction action);
    static QString actionDisplayName(PowerAction action);

    // Build argument list passed to `ssh` (exposed for unit testing).
    static QStringList buildSshArguments(const QString &host,
                                         quint16 port,
                                         const QString &user,
                                         const QString &expandedKeyPath,
                                         const QString &remoteCommand);

    // Asynchronously execute PowerOff, Sleep, or Reboot over SSH.
    void executePowerAction(const Device &device, PowerAction action, int timeoutMs = 12000);

    // Asynchronously test SSH key authentication & connectivity ("echo wakeon-ssh-ok").
    void testConnection(const QString &requestId,
                        const QString &host,
                        quint16 port,
                        const QString &user,
                        const QString &keyPath,
                        int timeoutMs = 10000);

    bool isBusy(const QString &deviceId) const;
    void cancelAll();

signals:
    void powerActionFinished(const QString &deviceId,
                             PowerAction action,
                             bool success,
                             const QString &message);

    void connectionTestFinished(const QString &requestId,
                                bool success,
                                const QString &message);

private:
    static bool validateSshEndpoint(const QString &host,
                                    const QString &user,
                                    const QString &rawKeyPath,
                                    QString *expandedKeyOut,
                                    QString *errorOut);
    static QString summarizeSshError(int exitCode, const QString &stdErr, const QString &stdOut);

    QString m_sshOverride;
    QHash<QString, QObject *> m_activeJobs;
};

} // namespace WakeOn
