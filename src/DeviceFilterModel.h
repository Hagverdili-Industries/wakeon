#pragma once

#include <QSortFilterProxyModel>
#include <QString>

namespace WakeOn {

class DeviceFilterModel : public QSortFilterProxyModel {
    Q_OBJECT
    Q_PROPERTY(QString searchText READ searchText WRITE setSearchText NOTIFY searchTextChanged)
    Q_PROPERTY(QString statusFilter READ statusFilter WRITE setStatusFilter NOTIFY statusFilterChanged)
    Q_PROPERTY(int visibleCount READ rowCount NOTIFY visibleCountChanged)

public:
    explicit DeviceFilterModel(QObject *parent = nullptr);

    QString searchText() const;
    void setSearchText(const QString &text);

    QString statusFilter() const;
    void setStatusFilter(const QString &filter);

signals:
    void searchTextChanged();
    void statusFilterChanged();
    void visibleCountChanged();

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;
    bool lessThan(const QModelIndex &sourceLeft, const QModelIndex &sourceRight) const override;

private:
    QString m_searchText;
    QString m_statusFilter = QStringLiteral("all"); // all, online, offline, favorites
};

} // namespace WakeOn
