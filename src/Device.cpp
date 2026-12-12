#include "Device.h"

#include <QUuid>

namespace WakeOn {

QJsonObject Device::toJson() const
{
    QJsonObject obj;
    obj[QStringLiteral("id")] = id;
    obj[QStringLiteral("name")] = name;
    obj[QStringLiteral("macAddress")] = macAddress;
    obj[QStringLiteral("host")] = host;
    obj[QStringLiteral("broadcastAddress")] = broadcastAddress;
    obj[QStringLiteral("wolPort")] = static_cast<int>(wolPort);
    obj[QStringLiteral("probePort")] = static_cast<int>(probePort);
    obj[QStringLiteral("secureOnPassword")] = secureOnPassword;
    obj[QStringLiteral("category")] = category;
    obj[QStringLiteral("notes")] = notes;
    obj[QStringLiteral("favorite")] = favorite;
    if (lastSeen.isValid()) {
        obj[QStringLiteral("lastSeen")] = lastSeen.toUTC().toString(Qt::ISODate);
    }
    if (lastWoken.isValid()) {
        obj[QStringLiteral("lastWoken")] = lastWoken.toUTC().toString(Qt::ISODate);
    }
    return obj;
}

Device Device::fromJson(const QJsonObject &obj)
{
    Device d;
    d.id = obj.value(QStringLiteral("id")).toString().trimmed();
    if (d.id.isEmpty()) {
        d.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    }
    d.name = obj.value(QStringLiteral("name")).toString().trimmed();
    d.macAddress = obj.value(QStringLiteral("macAddress")).toString().trimmed();
    d.host = obj.value(QStringLiteral("host")).toString().trimmed();

    const QString bcast = obj.value(QStringLiteral("broadcastAddress")).toString().trimmed();
    d.broadcastAddress = bcast.isEmpty() ? QStringLiteral("255.255.255.255") : bcast;

    const int wolPortVal = obj.value(QStringLiteral("wolPort")).toInt(9);
    d.wolPort = (wolPortVal > 0 && wolPortVal <= 65535) ? static_cast<quint16>(wolPortVal) : 9;

    const int probePortVal = obj.value(QStringLiteral("probePort")).toInt(0);
    d.probePort = (probePortVal >= 0 && probePortVal <= 65535) ? static_cast<quint16>(probePortVal) : 0;

    d.secureOnPassword = obj.value(QStringLiteral("secureOnPassword")).toString().trimmed();

    const QString cat = obj.value(QStringLiteral("category")).toString().trimmed().toLower();
    d.category = cat.isEmpty() ? QStringLiteral("desktop") : cat;

    d.notes = obj.value(QStringLiteral("notes")).toString().trimmed();
    d.favorite = obj.value(QStringLiteral("favorite")).toBool(false);

    const QString lastSeenStr = obj.value(QStringLiteral("lastSeen")).toString();
    if (!lastSeenStr.isEmpty()) {
        d.lastSeen = QDateTime::fromString(lastSeenStr, Qt::ISODate).toLocalTime();
    }

    const QString lastWokenStr = obj.value(QStringLiteral("lastWoken")).toString();
    if (!lastWokenStr.isEmpty()) {
        d.lastWoken = QDateTime::fromString(lastWokenStr, Qt::ISODate).toLocalTime();
    }

    return d;
}

QString Device::statusToString(DeviceStatus status)
{
    switch (status) {
    case DeviceStatus::Online:
        return QStringLiteral("Online");
    case DeviceStatus::Offline:
        return QStringLiteral("Offline");
    case DeviceStatus::Checking:
        return QStringLiteral("Checking");
    case DeviceStatus::Waking:
        return QStringLiteral("Waking");
    case DeviceStatus::Unknown:
    default:
        return QStringLiteral("Unknown");
    }
}

} // namespace WakeOn
