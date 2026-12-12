#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace WakeOn {

Q_NAMESPACE

enum class DeviceStatus : int {
    Unknown = 0,
    Checking = 1,
    Online = 2,
    Waking = 3,
    Offline = 4,
    ShuttingDown = 5
};
Q_ENUM_NS(DeviceStatus)

enum class PowerAction : int {
    PowerOff = 0,
    Sleep = 1,
    Reboot = 2
};
Q_ENUM_NS(PowerAction)

struct Device {
    QString id;
    QString name;
    QString macAddress;
    QString host;
    QString broadcastAddress = QStringLiteral("255.255.255.255");
    quint16 wolPort = 9;
    quint16 probePort = 0; // 0 = auto (ICMP + local TCP probe)
    QString secureOnPassword;
    QString category = QStringLiteral("desktop"); // desktop, laptop, server, nas, media
    QString notes;
    bool favorite = false;

    // Remote Power Management (SSH)
    bool sshEnabled = false;
    QString targetOs = QStringLiteral("linux"); // "linux" or "windows"
    QString sshUser;
    quint16 sshPort = 22;
    QString sshKeyPath;
    QString customShutdownCommand;
    QString customSleepCommand;
    QString customRebootCommand;

    // Runtime & cached status metadata
    DeviceStatus status = DeviceStatus::Unknown;
    int latencyMs = -1;
    QDateTime lastSeen;
    QDateTime lastWoken;
    QString statusDetail;

    QJsonObject toJson() const;
    static Device fromJson(const QJsonObject &obj);

    static QString statusToString(DeviceStatus status);
};

} // namespace WakeOn
