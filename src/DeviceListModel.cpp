#include "DeviceListModel.h"

#include <QLocale>

namespace WakeOn {

DeviceListModel::DeviceListModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int DeviceListModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return m_devices.size();
}

QVariant DeviceListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_devices.size()) {
        return {};
    }

    const Device &d = m_devices.at(index.row());

    switch (role) {
    case IdRole:
        return d.id;
    case NameRole:
        return d.name;
    case MacAddressRole:
        return d.macAddress;
    case HostRole:
        return d.host;
    case BroadcastAddressRole:
        return d.broadcastAddress;
    case WolPortRole:
        return static_cast<int>(d.wolPort);
    case ProbePortRole:
        return static_cast<int>(d.probePort);
    case SecureOnRole:
        return d.secureOnPassword;
    case CategoryRole:
        return d.category;
    case NotesRole:
        return d.notes;
    case FavoriteRole:
        return d.favorite;
    case SshEnabledRole:
        return d.sshEnabled && !d.sshUser.isEmpty();
    case TargetOsRole:
        return d.targetOs;
    case SshUserRole:
        return d.sshUser;
    case SshPortRole:
        return static_cast<int>(d.sshPort);
    case StatusRole:
        return static_cast<int>(d.status);
    case StatusTextRole:
        return Device::statusToString(d.status);
    case IsOnlineRole:
        return d.status == DeviceStatus::Online;
    case IsOfflineRole:
        return d.status == DeviceStatus::Offline;
    case IsBusyRole:
        return d.status == DeviceStatus::Checking
            || d.status == DeviceStatus::Waking
            || d.status == DeviceStatus::ShuttingDown;
    case LatencyMsRole:
        return d.latencyMs;
    case LastSeenTextRole:
        return formatRelativeTime(d.lastSeen);
    case StatusDetailRole:
        return d.statusDetail;
    default:
        return {};
    }
}

QHash<int, QByteArray> DeviceListModel::roleNames() const
{
    return {
        {IdRole, "deviceId"},
        {NameRole, "name"},
        {MacAddressRole, "macAddress"},
        {HostRole, "host"},
        {BroadcastAddressRole, "broadcastAddress"},
        {WolPortRole, "wolPort"},
        {ProbePortRole, "probePort"},
        {SecureOnRole, "secureOnPassword"},
        {CategoryRole, "category"},
        {NotesRole, "notes"},
        {FavoriteRole, "favorite"},
        {SshEnabledRole, "sshEnabled"},
        {TargetOsRole, "targetOs"},
        {SshUserRole, "sshUser"},
        {SshPortRole, "sshPort"},
        {StatusRole, "status"},
        {StatusTextRole, "statusText"},
        {IsOnlineRole, "isOnline"},
        {IsOfflineRole, "isOffline"},
        {IsBusyRole, "isBusy"},
        {LatencyMsRole, "latencyMs"},
        {LastSeenTextRole, "lastSeenText"},
        {StatusDetailRole, "statusDetail"}
    };
}

int DeviceListModel::onlineCount() const
{
    int count = 0;
    for (const Device &d : m_devices) {
        if (d.status == DeviceStatus::Online) {
            ++count;
        }
    }
    return count;
}

int DeviceListModel::offlineCount() const
{
    int count = 0;
    for (const Device &d : m_devices) {
        if (d.status == DeviceStatus::Offline) {
            ++count;
        }
    }
    return count;
}

int DeviceListModel::busyCount() const
{
    int count = 0;
    for (const Device &d : m_devices) {
        if (d.status == DeviceStatus::Checking
            || d.status == DeviceStatus::Waking
            || d.status == DeviceStatus::ShuttingDown) {
            ++count;
        }
    }
    return count;
}

const QVector<Device> &DeviceListModel::devices() const
{
    return m_devices;
}

void DeviceListModel::setDevices(const QVector<Device> &devices)
{
    beginResetModel();
    m_devices = devices;
    endResetModel();
    emit countsChanged();
}

int DeviceListModel::indexOfId(const QString &id) const
{
    for (int i = 0; i < m_devices.size(); ++i) {
        if (m_devices.at(i).id == id) {
            return i;
        }
    }
    return -1;
}

int DeviceListModel::indexOfMac(const QString &normalizedMac) const
{
    for (int i = 0; i < m_devices.size(); ++i) {
        if (m_devices.at(i).macAddress.compare(normalizedMac, Qt::CaseInsensitive) == 0) {
            return i;
        }
    }
    return -1;
}

std::optional<Device> DeviceListModel::deviceById(const QString &id) const
{
    const int idx = indexOfId(id);
    if (idx < 0) {
        return std::nullopt;
    }
    return m_devices.at(idx);
}

void DeviceListModel::addDevice(const Device &device)
{
    const int row = m_devices.size();
    beginInsertRows(QModelIndex(), row, row);
    m_devices.append(device);
    endInsertRows();
    emit countsChanged();
}

bool DeviceListModel::updateDevice(const Device &device)
{
    const int row = indexOfId(device.id);
    if (row < 0) {
        return false;
    }

    Device updated = device;
    // Preserve runtime status timestamps unless host changed
    const Device &prev = m_devices.at(row);
    if (!updated.lastSeen.isValid()) {
        updated.lastSeen = prev.lastSeen;
    }
    if (!updated.lastWoken.isValid()) {
        updated.lastWoken = prev.lastWoken;
    }
    if (prev.host == updated.host && prev.probePort == updated.probePort) {
        updated.status = prev.status;
        updated.latencyMs = prev.latencyMs;
        updated.statusDetail = prev.statusDetail;
    }

    m_devices[row] = updated;
    const QModelIndex idx = index(row, 0);
    emit dataChanged(idx, idx);
    emit countsChanged();
    return true;
}

bool DeviceListModel::removeDevice(const QString &id)
{
    const int row = indexOfId(id);
    if (row < 0) {
        return false;
    }
    beginRemoveRows(QModelIndex(), row, row);
    m_devices.removeAt(row);
    endRemoveRows();
    emit countsChanged();
    return true;
}

bool DeviceListModel::toggleFavorite(const QString &id)
{
    const int row = indexOfId(id);
    if (row < 0) {
        return false;
    }
    m_devices[row].favorite = !m_devices[row].favorite;
    const QModelIndex idx = index(row, 0);
    emit dataChanged(idx, idx, {FavoriteRole});
    return true;
}

bool DeviceListModel::setDeviceStatus(const QString &id,
                                     DeviceStatus status,
                                     int latencyMs,
                                     const QString &detail)
{
    const int row = indexOfId(id);
    if (row < 0) {
        return false;
    }

    Device &dev = m_devices[row];
    const DeviceStatus oldStatus = dev.status;
    dev.status = status;
    dev.latencyMs = latencyMs;
    dev.statusDetail = detail;

    if (status == DeviceStatus::Online) {
        dev.lastSeen = QDateTime::currentDateTime();
    }

    const QModelIndex idx = index(row, 0);
    emit dataChanged(idx, idx, {
        StatusRole,
        StatusTextRole,
        IsOnlineRole,
        IsOfflineRole,
        IsBusyRole,
        LatencyMsRole,
        LastSeenTextRole,
        StatusDetailRole
    });

    if (oldStatus != status) {
        emit countsChanged();
    }
    return true;
}

bool DeviceListModel::markDeviceWoken(const QString &id)
{
    const int row = indexOfId(id);
    if (row < 0) {
        return false;
    }
    m_devices[row].lastWoken = QDateTime::currentDateTime();
    return true;
}

QString DeviceListModel::formatRelativeTime(const QDateTime &dt)
{
    if (!dt.isValid()) {
        return QStringLiteral("Never");
    }

    const qint64 secs = dt.secsTo(QDateTime::currentDateTime());
    if (secs < 10) {
        return QStringLiteral("Just now");
    }
    if (secs < 60) {
        return QStringLiteral("%1s ago").arg(secs);
    }
    if (secs < 3600) {
        return QStringLiteral("%1m ago").arg(secs / 60);
    }
    if (secs < 86400) {
        return QStringLiteral("%1h ago").arg(secs / 3600);
    }
    return QLocale().toString(dt, QLocale::ShortFormat);
}

} // namespace WakeOn
