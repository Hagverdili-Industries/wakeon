#pragma once

#include "Device.h"

#include <QAbstractListModel>
#include <QVector>
#include <optional>

namespace WakeOn {

class DeviceListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int totalCount READ rowCount NOTIFY countsChanged)
    Q_PROPERTY(int onlineCount READ onlineCount NOTIFY countsChanged)
    Q_PROPERTY(int offlineCount READ offlineCount NOTIFY countsChanged)
    Q_PROPERTY(int busyCount READ busyCount NOTIFY countsChanged)

public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        NameRole,
        MacAddressRole,
        HostRole,
        BroadcastAddressRole,
        WolPortRole,
        ProbePortRole,
        SecureOnRole,
        CategoryRole,
        NotesRole,
        FavoriteRole,
        SshEnabledRole,
        TargetOsRole,
        SshUserRole,
        SshPortRole,
        StatusRole,
        StatusTextRole,
        IsOnlineRole,
        IsOfflineRole,
        IsBusyRole,
        LatencyMsRole,
        LastSeenTextRole,
        StatusDetailRole
    };
    Q_ENUM(Roles)

    explicit DeviceListModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int onlineCount() const;
    int offlineCount() const;
    int busyCount() const;

    const QVector<Device> &devices() const;
    void setDevices(const QVector<Device> &devices);

    int indexOfId(const QString &id) const;
    int indexOfMac(const QString &normalizedMac) const;
    std::optional<Device> deviceById(const QString &id) const;

    void addDevice(const Device &device);
    bool updateDevice(const Device &device);
    bool removeDevice(const QString &id);
    bool toggleFavorite(const QString &id);

    bool setDeviceStatus(const QString &id,
                         DeviceStatus status,
                         int latencyMs = -1,
                         const QString &detail = QString());
    bool markDeviceWoken(const QString &id);

signals:
    void countsChanged();

private:
    static QString formatRelativeTime(const QDateTime &dt);
    QVector<Device> m_devices;
};

} // namespace WakeOn
