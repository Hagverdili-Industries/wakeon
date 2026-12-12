#include "DeviceStorage.h"
#include "WolSender.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

namespace WakeOn {

DeviceStorage::DeviceStorage(const QString &customFilePath)
{
    if (!customFilePath.trimmed().isEmpty()) {
        m_filePath = customFilePath.trimmed();
    } else {
        const QString appDataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        m_filePath = QDir(appDataDir).filePath(QStringLiteral("devices.json"));
    }
}

QString DeviceStorage::filePath() const
{
    return m_filePath;
}

QVector<Device> DeviceStorage::load(QString *errorOut) const
{
    QFile file(m_filePath);
    if (!file.exists()) {
        return {};
    }

    if (!file.open(QIODevice::ReadOnly)) {
        if (errorOut) {
            *errorOut = QStringLiteral("Could not open %1: %2").arg(m_filePath, file.errorString());
        }
        return {};
    }

    return parseJsonBytes(file.readAll(), errorOut);
}

bool DeviceStorage::save(const QVector<Device> &devices, QString *errorOut) const
{
    const QFileInfo info(m_filePath);
    QDir dir = info.dir();
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        if (errorOut) {
            *errorOut = QStringLiteral("Could not create storage directory: %1").arg(dir.absolutePath());
        }
        return false;
    }

    QSaveFile saveFile(m_filePath);
    if (!saveFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (errorOut) {
            *errorOut = QStringLiteral("Could not write %1: %2").arg(m_filePath, saveFile.errorString());
        }
        return false;
    }

    const QByteArray payload = serializeToJsonBytes(devices);
    if (saveFile.write(payload) != payload.size()) {
        if (errorOut) {
            *errorOut = QStringLiteral("Short write while saving %1").arg(m_filePath);
        }
        saveFile.cancelWriting();
        return false;
    }

    if (!saveFile.commit()) {
        if (errorOut) {
            *errorOut = QStringLiteral("Failed to commit %1: %2").arg(m_filePath, saveFile.errorString());
        }
        return false;
    }

    return true;
}

QVector<Device> DeviceStorage::parseJsonBytes(const QByteArray &jsonBytes, QString *errorOut)
{
    if (jsonBytes.trimmed().isEmpty()) {
        return {};
    }

    QJsonParseError parseErr;
    const QJsonDocument doc = QJsonDocument::fromJson(jsonBytes, &parseErr);
    if (parseErr.error != QJsonParseError::NoError) {
        if (errorOut) {
            *errorOut = QStringLiteral("JSON parse error: %1").arg(parseErr.errorString());
        }
        return {};
    }

    QJsonArray arr;
    if (doc.isObject()) {
        arr = doc.object().value(QStringLiteral("devices")).toArray();
    } else if (doc.isArray()) {
        arr = doc.array();
    } else {
        if (errorOut) {
            *errorOut = QStringLiteral("Unexpected JSON root structure.");
        }
        return {};
    }

    QVector<Device> devices;
    devices.reserve(arr.size());
    for (const QJsonValue &val : std::as_const(arr)) {
        if (!val.isObject()) {
            continue;
        }
        Device dev = Device::fromJson(val.toObject());
        const QString normalizedMac = WolSender::normalizeMacAddress(dev.macAddress);
        if (dev.name.isEmpty() || normalizedMac.isEmpty()) {
            continue;
        }
        dev.macAddress = normalizedMac;
        devices.append(dev);
    }

    return devices;
}

QByteArray DeviceStorage::serializeToJsonBytes(const QVector<Device> &devices)
{
    QJsonArray arr;
    for (const Device &dev : devices) {
        arr.append(dev.toJson());
    }

    QJsonObject root;
    root[QStringLiteral("version")] = 1;
    root[QStringLiteral("devices")] = arr;

    return QJsonDocument(root).toJson(QJsonDocument::Indented);
}

} // namespace WakeOn
