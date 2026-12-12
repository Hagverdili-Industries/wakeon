#pragma once

#include "Device.h"

#include <QString>
#include <QVector>

namespace WakeOn {

class DeviceStorage {
public:
    explicit DeviceStorage(const QString &customFilePath = QString());

    QString filePath() const;

    QVector<Device> load(QString *errorOut = nullptr) const;
    bool save(const QVector<Device> &devices, QString *errorOut = nullptr) const;

    static QVector<Device> parseJsonBytes(const QByteArray &jsonBytes, QString *errorOut = nullptr);
    static QByteArray serializeToJsonBytes(const QVector<Device> &devices);

private:
    QString m_filePath;
};

} // namespace WakeOn
