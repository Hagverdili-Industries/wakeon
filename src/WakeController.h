#pragma once

#include "DeviceFilterModel.h"
#include "DeviceListModel.h"
#include "DeviceStorage.h"
#include "HostProber.h"
#include "RemotePowerManager.h"
#include "WolSender.h"

#include <QDateTime>
#include <QHash>
#include <QObject>
#include <QSettings>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

namespace WakeOn {

class WakeController : public QObject {
    Q_OBJECT
    Q_PROPERTY(DeviceFilterModel *devicesModel READ devicesModel CONSTANT)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY countsChanged)
    Q_PROPERTY(int onlineCount READ onlineCount NOTIFY countsChanged)
    Q_PROPERTY(int offlineCount READ offlineCount NOTIFY countsChanged)
    Q_PROPERTY(bool isRefreshing READ isRefreshing NOTIFY refreshingChanged)
    Q_PROPERTY(QString searchText READ searchText WRITE setSearchText NOTIFY filterChanged)
    Q_PROPERTY(QString statusFilter READ statusFilter WRITE setStatusFilter NOTIFY filterChanged)
    Q_PROPERTY(bool darkMode READ darkMode WRITE setDarkMode NOTIFY settingsChanged)
    Q_PROPERTY(bool autoRefreshEnabled READ autoRefreshEnabled WRITE setAutoRefreshEnabled NOTIFY settingsChanged)
    Q_PROPERTY(int pollIntervalSeconds READ pollIntervalSeconds WRITE setPollIntervalSeconds NOTIFY settingsChanged)
    Q_PROPERTY(QString defaultBroadcast READ defaultBroadcast WRITE setDefaultBroadcast NOTIFY settingsChanged)
    Q_PROPERTY(int defaultWolPort READ defaultWolPort WRITE setDefaultWolPort NOTIFY settingsChanged)
    Q_PROPERTY(QString storageFilePath READ storageFilePath CONSTANT)

public:
    explicit WakeController(const QString &customStoragePath = QString(),
                            bool probeOnStartup = true,
                            QObject *parent = nullptr);

    DeviceFilterModel *devicesModel();
    DeviceListModel *sourceModel();
    RemotePowerManager *powerManager();

    int totalCount() const;
    int onlineCount() const;
    int offlineCount() const;
    bool isRefreshing() const;

    QString searchText() const;
    void setSearchText(const QString &text);

    QString statusFilter() const;
    void setStatusFilter(const QString &filter);

    bool darkMode() const;
    void setDarkMode(bool enabled);

    bool autoRefreshEnabled() const;
    void setAutoRefreshEnabled(bool enabled);

    int pollIntervalSeconds() const;
    void setPollIntervalSeconds(int seconds);

    QString defaultBroadcast() const;
    void setDefaultBroadcast(const QString &address);

    int defaultWolPort() const;
    void setDefaultWolPort(int port);

    QString storageFilePath() const;

    // QML Actions
    Q_INVOKABLE QVariantMap saveDevice(const QVariantMap &fields);
    Q_INVOKABLE bool removeDevice(const QString &deviceId);
    Q_INVOKABLE void toggleFavorite(const QString &deviceId);
    Q_INVOKABLE QVariantMap getDevice(const QString &deviceId) const;

    Q_INVOKABLE bool wakeDevice(const QString &deviceId);
    Q_INVOKABLE int wakeAllOffline();

    // Remote Power Actions ("poweroff", "sleep", "reboot")
    Q_INVOKABLE bool triggerPowerAction(const QString &deviceId, const QString &actionType);
    Q_INVOKABLE void testSshConnection(const QVariantMap &fields);
    Q_INVOKABLE QString defaultPowerCommand(const QString &actionType, const QString &targetOs) const;
    Q_INVOKABLE QString urlToLocalPath(const QUrl &url) const;

    Q_INVOKABLE void refreshDevice(const QString &deviceId);
    Q_INVOKABLE void refreshAll();

    Q_INVOKABLE bool isValidMac(const QString &mac) const;
    Q_INVOKABLE QString normalizeMac(const QString &mac) const;
    Q_INVOKABLE QVariantList scanLanNeighbors() const;
    Q_INVOKABLE void copyToClipboard(const QString &text, const QString &label = QString());

    Q_INVOKABLE bool exportDevices(const QUrl &fileUrl);
    Q_INVOKABLE QVariantMap importDevices(const QUrl &fileUrl);

signals:
    void countsChanged();
    void refreshingChanged();
    void filterChanged();
    void settingsChanged();
    void toastRequested(const QString &message, const QString &kind);
    void sshTestFinished(bool success, const QString &message);

private:
    struct StoppingWatch {
        QDateTime deadlineUtc;
        bool isReboot = false;
    };

    static PowerAction parsePowerAction(const QString &actionType);

    void onProbeFinished(const QString &deviceId,
                         bool online,
                         int latencyMs,
                         const QString &detail);
    void onPowerActionFinished(const QString &deviceId,
                               PowerAction action,
                               bool success,
                               const QString &message);
    void persistDevices();
    void updateAutoRefreshTimer();
    void ensureTransitionPollActive();
    void onTransitionPollTick();

    DeviceStorage m_storage;
    DeviceListModel m_listModel;
    DeviceFilterModel m_filterModel;
    WolSender m_wolSender;
    HostProber m_prober;
    RemotePowerManager m_powerManager;
    QSettings m_settings;

    QTimer m_periodicRefreshTimer;
    QTimer m_transitionPollTimer;
    // Maps deviceId -> deadline UTC timestamp while waiting for a newly woken machine to boot
    QHash<QString, QDateTime> m_wakingDeadlines;
    // Maps deviceId -> watch metadata while waiting for a machine to power off / sleep / reboot
    QHash<QString, StoppingWatch> m_stoppingWatches;

    bool m_darkMode = true;
    bool m_autoRefreshEnabled = true;
    int m_pollIntervalSeconds = 20;
    QString m_defaultBroadcast = QStringLiteral("255.255.255.255");
    int m_defaultWolPort = 9;
};

} // namespace WakeOn
