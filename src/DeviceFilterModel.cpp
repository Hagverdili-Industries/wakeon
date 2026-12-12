#include "DeviceFilterModel.h"
#include "Device.h"
#include "DeviceListModel.h"

namespace WakeOn {

DeviceFilterModel::DeviceFilterModel(QObject *parent)
    : QSortFilterProxyModel(parent)
{
    setDynamicSortFilter(true);
    sort(0, Qt::AscendingOrder);

    connect(this, &QAbstractItemModel::rowsInserted, this, &DeviceFilterModel::visibleCountChanged);
    connect(this, &QAbstractItemModel::rowsRemoved, this, &DeviceFilterModel::visibleCountChanged);
    connect(this, &QAbstractItemModel::modelReset, this, &DeviceFilterModel::visibleCountChanged);
    connect(this, &QAbstractItemModel::layoutChanged, this, &DeviceFilterModel::visibleCountChanged);
}

QString DeviceFilterModel::searchText() const
{
    return m_searchText;
}

void DeviceFilterModel::setSearchText(const QString &text)
{
    if (m_searchText == text) {
        return;
    }
    m_searchText = text;
    invalidateFilter();
    emit searchTextChanged();
    emit visibleCountChanged();
}

QString DeviceFilterModel::statusFilter() const
{
    return m_statusFilter;
}

void DeviceFilterModel::setStatusFilter(const QString &filter)
{
    const QString normalized = filter.trimmed().toLower().isEmpty()
        ? QStringLiteral("all")
        : filter.trimmed().toLower();
    if (m_statusFilter == normalized) {
        return;
    }
    m_statusFilter = normalized;
    invalidateFilter();
    emit statusFilterChanged();
    emit visibleCountChanged();
}

bool DeviceFilterModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
    const QAbstractItemModel *src = sourceModel();
    if (!src) {
        return false;
    }

    const QModelIndex idx = src->index(sourceRow, 0, sourceParent);
    const auto status = static_cast<DeviceStatus>(src->data(idx, DeviceListModel::StatusRole).toInt());
    const bool favorite = src->data(idx, DeviceListModel::FavoriteRole).toBool();

    if (m_statusFilter == QStringLiteral("online") && status != DeviceStatus::Online) {
        return false;
    }
    if (m_statusFilter == QStringLiteral("offline")
        && status != DeviceStatus::Offline
        && status != DeviceStatus::Unknown) {
        return false;
    }
    if (m_statusFilter == QStringLiteral("favorites") && !favorite) {
        return false;
    }

    const QString query = m_searchText.trimmed();
    if (query.isEmpty()) {
        return true;
    }

    const QString name = src->data(idx, DeviceListModel::NameRole).toString();
    const QString mac = src->data(idx, DeviceListModel::MacAddressRole).toString();
    const QString host = src->data(idx, DeviceListModel::HostRole).toString();
    const QString notes = src->data(idx, DeviceListModel::NotesRole).toString();
    const QString category = src->data(idx, DeviceListModel::CategoryRole).toString();

    return name.contains(query, Qt::CaseInsensitive)
        || mac.contains(query, Qt::CaseInsensitive)
        || host.contains(query, Qt::CaseInsensitive)
        || notes.contains(query, Qt::CaseInsensitive)
        || category.contains(query, Qt::CaseInsensitive);
}

bool DeviceFilterModel::lessThan(const QModelIndex &sourceLeft, const QModelIndex &sourceRight) const
{
    const QAbstractItemModel *src = sourceModel();
    if (!src) {
        return false;
    }

    // Pinned / favorite devices come first
    const bool favLeft = src->data(sourceLeft, DeviceListModel::FavoriteRole).toBool();
    const bool favRight = src->data(sourceRight, DeviceListModel::FavoriteRole).toBool();
    if (favLeft != favRight) {
        return favLeft; // true < false in ascending sort -> favorites on top
    }

    // Stable alphabetical sort by device name so cards don't jump while statuses refresh
    const QString nameLeft = src->data(sourceLeft, DeviceListModel::NameRole).toString();
    const QString nameRight = src->data(sourceRight, DeviceListModel::NameRole).toString();
    const int cmp = QString::localeAwareCompare(nameLeft, nameRight);
    if (cmp != 0) {
        return cmp < 0;
    }

    const QString idLeft = src->data(sourceLeft, DeviceListModel::IdRole).toString();
    const QString idRight = src->data(sourceRight, DeviceListModel::IdRole).toString();
    return idLeft < idRight;
}

} // namespace WakeOn
