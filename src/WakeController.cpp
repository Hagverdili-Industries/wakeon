#include "WakeController.h"
#include "ArpScanner.h"

#include <QClipboard>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHostAddress>
#include <QSaveFile>
#include <QUuid>

namespace WakeOn {

WakeController::WakeController(const QString &customStoragePath,
                               bool probeOnStartup,
                               QObject *parent)
    : QObject(parent)
    , m_storage(customStoragePath)
    , m_listModel(this)
    , m_filterModel(this)
    , m_wolSender(this)
    , m_prober(this)
    , m_powerManager(this)
    , m_settings(QStringLiteral("WakeOn"), QStringLiteral("WakeOn"))
{
    m_filterModel.setSourceModel(&m_listModel);

    // Load persisted user preferences
    m_darkMode = m_settings.value(QStringLiteral("ui/darkMode"), true).toBool();
    m_autoRefreshEnabled = m_settings.value(QStringLiteral("probe/autoRefresh"), true).toBool();
    m_pollIntervalSeconds = qBound(5, m_settings.value(QStringLiteral("probe/intervalSec"), 20).toInt(), 300);
    m_defaultBroadcast = m_settings.value(QStringLiteral("wol/defaultBroadcast"),
                                          QStringLiteral("255.255.255.255")).toString();
    m_defaultWolPort = qBound(1, m_settings.value(QStringLiteral("wol/defaultPort"), 9).toInt(), 65535);

    connect(&m_listModel, &DeviceListModel::countsChanged, this, [this]() {
        emit countsChanged();
        emit refreshingChanged();
    });
    connect(&m_filterModel, &DeviceFilterModel::searchTextChanged, this, &WakeController::filterChanged);
    connect(&m_filterModel, &DeviceFilterModel::statusFilterChanged, this, &WakeController::filterChanged);
    connect(&m_prober, &HostProber::probeFinished, this, &WakeController::onProbeFinished);
    connect(&m_powerManager, &RemotePowerManager::powerActionFinished,
            this, &WakeController::onPowerActionFinished);
    connect(&m_powerManager, &RemotePowerManager::connectionTestFinished,
            this, [this](const QString &, bool ok, const QString &msg) {
                emit sshTestFinished(ok, msg);
            });

    // Load persisted devices from disk
    QString loadError;
    const QVector<Device> loaded = m_storage.load(&loadError);
    m_listModel.setDevices(loaded);

    // Configure periodic status check timer
    connect(&m_periodicRefreshTimer, &QTimer::timeout, this, &WakeController::refreshAll);
    updateAutoRefreshTimer();

    // Configure fast 2.5-second polling timer used during Wake, Power Off, Sleep, and Reboot transitions
    m_transitionPollTimer.setInterval(2500);
    connect(&m_transitionPollTimer, &QTimer::timeout, this, &WakeController::onTransitionPollTick);

    if (!loadError.isEmpty()) {
        QTimer::singleShot(250, this, [this, loadError]() {
            emit toastRequested(loadError, QStringLiteral("warning"));
        });
    }

    // Automatically check Online/Offline state for all remembered devices when app opens
    if (probeOnStartup && m_listModel.rowCount() > 0) {
        QTimer::singleShot(50, this, &WakeController::refreshAll);
    }
}

DeviceFilterModel *WakeController::devicesModel()
{
    return &m_filterModel;
}

DeviceListModel *WakeController::sourceModel()
{
    return &m_listModel;
}

RemotePowerManager *WakeController::powerManager()
{
    return &m_powerManager;
}

int WakeController::totalCount() const
{
    return m_listModel.rowCount();
}

int WakeController::onlineCount() const
{
    return m_listModel.onlineCount();
}

int WakeController::offlineCount() const
{
    return m_listModel.offlineCount();
}

bool WakeController::isRefreshing() const
{
    return m_listModel.busyCount() > 0 || m_prober.activeProbeCount() > 0;
}

QString WakeController::searchText() const
{
    return m_filterModel.searchText();
}

void WakeController::setSearchText(const QString &text)
{
    m_filterModel.setSearchText(text);
}

QString WakeController::statusFilter() const
{
    return m_filterModel.statusFilter();
}

void WakeController::setStatusFilter(const QString &filter)
{
    m_filterModel.setStatusFilter(filter);
}

bool WakeController::darkMode() const
{
    return m_darkMode;
}

void WakeController::setDarkMode(bool enabled)
{
    if (m_darkMode == enabled) {
        return;
    }
    m_darkMode = enabled;
    m_settings.setValue(QStringLiteral("ui/darkMode"), m_darkMode);
    emit settingsChanged();
}

bool WakeController::autoRefreshEnabled() const
{
    return m_autoRefreshEnabled;
}

void WakeController::setAutoRefreshEnabled(bool enabled)
{
    if (m_autoRefreshEnabled == enabled) {
        return;
    }
    m_autoRefreshEnabled = enabled;
    m_settings.setValue(QStringLiteral("probe/autoRefresh"), m_autoRefreshEnabled);
    updateAutoRefreshTimer();
    emit settingsChanged();
}

int WakeController::pollIntervalSeconds() const
{
    return m_pollIntervalSeconds;
}

void WakeController::setPollIntervalSeconds(int seconds)
{
    const int clamped = qBound(5, seconds, 300);
    if (m_pollIntervalSeconds == clamped) {
        return;
    }
    m_pollIntervalSeconds = clamped;
    m_settings.setValue(QStringLiteral("probe/intervalSec"), m_pollIntervalSeconds);
    updateAutoRefreshTimer();
    emit settingsChanged();
}

QString WakeController::defaultBroadcast() const
{
    return m_defaultBroadcast;
}

void WakeController::setDefaultBroadcast(const QString &address)
{
    const QString trimmed = address.trimmed().isEmpty()
        ? QStringLiteral("255.255.255.255")
        : address.trimmed();
    QHostAddress addr;
    if (!addr.setAddress(trimmed)) {
        emit toastRequested(QStringLiteral("Invalid default broadcast IP address."), QStringLiteral("error"));
        return;
    }
    if (m_defaultBroadcast == trimmed) {
        return;
    }
    m_defaultBroadcast = trimmed;
    m_settings.setValue(QStringLiteral("wol/defaultBroadcast"), m_defaultBroadcast);
    emit settingsChanged();
}

int WakeController::defaultWolPort() const
{
    return m_defaultWolPort;
}

void WakeController::setDefaultWolPort(int port)
{
    const int clamped = qBound(1, port, 65535);
    if (m_defaultWolPort == clamped) {
        return;
    }
    m_defaultWolPort = clamped;
    m_settings.setValue(QStringLiteral("wol/defaultPort"), m_defaultWolPort);
    emit settingsChanged();
}

QString WakeController::storageFilePath() const
{
    return m_storage.filePath();
}

QVariantMap WakeController::saveDevice(const QVariantMap &fields)
{
    auto fail = [](const QString &err) -> QVariantMap {
        return {
            {QStringLiteral("ok"), false},
            {QStringLiteral("error"), err}
        };
    };

    const QString id = fields.value(QStringLiteral("deviceId")).toString().trimmed();
    const QString name = fields.value(QStringLiteral("name")).toString().trimmed();
    const QString rawMac = fields.value(QStringLiteral("macAddress")).toString().trimmed();
    const QString host = fields.value(QStringLiteral("host")).toString().trimmed();
    QString broadcast = fields.value(QStringLiteral("broadcastAddress")).toString().trimmed();
    const int wolPort = fields.value(QStringLiteral("wolPort"), m_defaultWolPort).toInt();
    const int probePort = fields.value(QStringLiteral("probePort"), 0).toInt();
    const QString secureOn = fields.value(QStringLiteral("secureOnPassword")).toString().trimmed();
    const QString category = fields.value(QStringLiteral("category"), QStringLiteral("desktop")).toString().trimmed();
    const QString notes = fields.value(QStringLiteral("notes")).toString().trimmed();
    const bool favorite = fields.value(QStringLiteral("favorite"), false).toBool();

    // Remote Power (SSH) settings
    const bool sshEnabled = fields.value(QStringLiteral("sshEnabled"), false).toBool();
    const QString targetOsRaw = fields.value(QStringLiteral("targetOs"), QStringLiteral("linux")).toString().trimmed().toLower();
    const QString targetOs = (targetOsRaw == QStringLiteral("windows")) ? QStringLiteral("windows") : QStringLiteral("linux");
    const QString sshUser = fields.value(QStringLiteral("sshUser")).toString().trimmed();
    const int sshPort = fields.value(QStringLiteral("sshPort"), 22).toInt();
    const QString sshKeyPath = fields.value(QStringLiteral("sshKeyPath")).toString().trimmed();
    const QString customShutdownCmd = fields.value(QStringLiteral("customShutdownCommand")).toString().trimmed();
    const QString customSleepCmd = fields.value(QStringLiteral("customSleepCommand")).toString().trimmed();
    const QString customRebootCmd = fields.value(QStringLiteral("customRebootCommand")).toString().trimmed();

    if (name.isEmpty()) {
        return fail(QStringLiteral("Please enter a device name."));
    }

    const QString normalizedMac = WolSender::normalizeMacAddress(rawMac);
    if (normalizedMac.isEmpty()) {
        return fail(QStringLiteral("Invalid MAC address. Expected 12 hex digits (e.g. AA:BB:CC:DD:EE:FF)."));
    }

    if (host.isEmpty()) {
        return fail(QStringLiteral("Please enter the device's IP address or hostname so WakeOn can check Online/Offline status."));
    }
    if (host.contains(u' ') || host.startsWith(u'-')) {
        return fail(QStringLiteral("Invalid hostname or IP address."));
    }

    if (broadcast.isEmpty()) {
        broadcast = m_defaultBroadcast;
    }
    QHostAddress bcastAddr;
    if (!bcastAddr.setAddress(broadcast)) {
        return fail(QStringLiteral("Invalid broadcast IP address (use 255.255.255.255 or your subnet broadcast like 192.168.1.255)."));
    }

    if (wolPort < 1 || wolPort > 65535) {
        return fail(QStringLiteral("Wake-on-LAN UDP port must be between 1 and 65535 (usually 9 or 7)."));
    }

    if (probePort < 0 || probePort > 65535) {
        return fail(QStringLiteral("Status TCP port must be 0 (auto) or between 1 and 65535."));
    }

    if (!WolSender::parseSecureOnPassword(secureOn).has_value()) {
        return fail(QStringLiteral("SecureOn password must be empty, 8 hex digits, 12 hex digits, or an IPv4 address."));
    }

    if (sshEnabled) {
        if (sshUser.isEmpty()) {
            return fail(QStringLiteral("Please enter an SSH username (or turn off SSH Power Control)."));
        }
        if (sshUser.contains(u' ') || sshUser.startsWith(u'-')) {
            return fail(QStringLiteral("SSH username cannot contain spaces or start with '-'."));
        }
        if (sshPort < 1 || sshPort > 65535) {
            return fail(QStringLiteral("SSH port must be between 1 and 65535 (default 22)."));
        }
        if (!sshKeyPath.isEmpty()) {
            const QString expandedKey = RemotePowerManager::expandKeyPath(sshKeyPath);
            if (!QFileInfo::exists(expandedKey)) {
                return fail(QStringLiteral("SSH private key file was not found: %1").arg(expandedKey));
            }
        }
    }

    // Prevent accidental duplicate MAC address across distinct entries
    const int existingMacIdx = m_listModel.indexOfMac(normalizedMac);
    if (existingMacIdx >= 0) {
        const Device &existing = m_listModel.devices().at(existingMacIdx);
        if (id.isEmpty() || existing.id != id) {
            return fail(QStringLiteral("A device with MAC %1 already exists (%2).")
                            .arg(normalizedMac, existing.name));
        }
    }

    Device dev;
    dev.id = id.isEmpty() ? QUuid::createUuid().toString(QUuid::WithoutBraces) : id;
    dev.name = name;
    dev.macAddress = normalizedMac;
    dev.host = host;
    dev.broadcastAddress = broadcast;
    dev.wolPort = static_cast<quint16>(wolPort);
    dev.probePort = static_cast<quint16>(probePort);
    dev.secureOnPassword = secureOn;
    dev.category = category.isEmpty() ? QStringLiteral("desktop") : category;
    dev.notes = notes;
    dev.favorite = favorite;

    dev.sshEnabled = sshEnabled;
    dev.targetOs = targetOs;
    dev.sshUser = sshUser;
    dev.sshPort = static_cast<quint16>(qBound(1, sshPort, 65535));
    dev.sshKeyPath = sshKeyPath;
    dev.customShutdownCommand = customShutdownCmd;
    dev.customSleepCommand = customSleepCmd;
    dev.customRebootCommand = customRebootCmd;

    const bool isNew = id.isEmpty();
    if (isNew) {
        m_listModel.addDevice(dev);
    } else {
        if (!m_listModel.updateDevice(dev)) {
            return fail(QStringLiteral("Device no longer exists."));
        }
    }

    persistDevices();
    refreshDevice(dev.id);

    emit toastRequested(isNew
                            ? QStringLiteral("Added \"%1\" and checking online status…").arg(dev.name)
                            : QStringLiteral("Updated \"%1\".").arg(dev.name),
                        QStringLiteral("success"));

    return {
        {QStringLiteral("ok"), true},
        {QStringLiteral("deviceId"), dev.id}
    };
}

bool WakeController::removeDevice(const QString &deviceId)
{
    const auto existing = m_listModel.deviceById(deviceId);
    if (!existing.has_value()) {
        return false;
    }

    m_wakingDeadlines.remove(deviceId);
    m_stoppingWatches.remove(deviceId);
    if (!m_listModel.removeDevice(deviceId)) {
        return false;
    }

    persistDevices();
    emit toastRequested(QStringLiteral("Removed \"%1\".").arg(existing->name), QStringLiteral("info"));
    return true;
}

void WakeController::toggleFavorite(const QString &deviceId)
{
    if (m_listModel.toggleFavorite(deviceId)) {
        persistDevices();
    }
}

QVariantMap WakeController::getDevice(const QString &deviceId) const
{
    const auto devOpt = m_listModel.deviceById(deviceId);
    if (!devOpt.has_value()) {
        return {};
    }

    const Device &d = *devOpt;
    return {
        {QStringLiteral("deviceId"), d.id},
        {QStringLiteral("name"), d.name},
        {QStringLiteral("macAddress"), d.macAddress},
        {QStringLiteral("host"), d.host},
        {QStringLiteral("broadcastAddress"), d.broadcastAddress},
        {QStringLiteral("wolPort"), static_cast<int>(d.wolPort)},
        {QStringLiteral("probePort"), static_cast<int>(d.probePort)},
        {QStringLiteral("secureOnPassword"), d.secureOnPassword},
        {QStringLiteral("category"), d.category},
        {QStringLiteral("notes"), d.notes},
        {QStringLiteral("favorite"), d.favorite},
        {QStringLiteral("sshEnabled"), d.sshEnabled},
        {QStringLiteral("targetOs"), d.targetOs},
        {QStringLiteral("sshUser"), d.sshUser},
        {QStringLiteral("sshPort"), static_cast<int>(d.sshPort)},
        {QStringLiteral("sshKeyPath"), d.sshKeyPath},
        {QStringLiteral("customShutdownCommand"), d.customShutdownCommand},
        {QStringLiteral("customSleepCommand"), d.customSleepCommand},
        {QStringLiteral("customRebootCommand"), d.customRebootCommand}
    };
}

bool WakeController::wakeDevice(const QString &deviceId)
{
    const auto devOpt = m_listModel.deviceById(deviceId);
    if (!devOpt.has_value()) {
        emit toastRequested(QStringLiteral("Device not found."), QStringLiteral("error"));
        return false;
    }

    const Device &dev = *devOpt;
    const WolSendResult res = m_wolSender.sendWakePacket(
        dev.macAddress,
        dev.broadcastAddress,
        dev.wolPort,
        dev.secureOnPassword);

    if (!res.success) {
        emit toastRequested(res.message, QStringLiteral("error"));
        return false;
    }

    m_stoppingWatches.remove(deviceId);
    m_listModel.markDeviceWoken(deviceId);
    persistDevices();

    if (dev.status != DeviceStatus::Online) {
        m_listModel.setDeviceStatus(deviceId,
                                    DeviceStatus::Waking,
                                    -1,
                                    QStringLiteral("Magic packet sent; waiting for host to come online…"));
        m_wakingDeadlines.insert(deviceId, QDateTime::currentDateTimeUtc().addSecs(75));
        ensureTransitionPollActive();
    }

    emit toastRequested(QStringLiteral("Magic Packet sent to %1 (%2)")
                            .arg(dev.name, dev.macAddress),
                        QStringLiteral("success"));
    return true;
}

int WakeController::wakeAllOffline()
{
    int wokenCount = 0;
    const QVector<Device> snapshot = m_listModel.devices();
    for (const Device &dev : snapshot) {
        if (dev.status != DeviceStatus::Online && dev.status != DeviceStatus::ShuttingDown) {
            const WolSendResult res = m_wolSender.sendWakePacket(
                dev.macAddress,
                dev.broadcastAddress,
                dev.wolPort,
                dev.secureOnPassword);
            if (res.success) {
                ++wokenCount;
                m_listModel.markDeviceWoken(dev.id);
                m_listModel.setDeviceStatus(dev.id,
                                            DeviceStatus::Waking,
                                            -1,
                                            QStringLiteral("Magic packet sent; waiting for host…"));
                m_wakingDeadlines.insert(dev.id, QDateTime::currentDateTimeUtc().addSecs(75));
            }
        }
    }

    if (wokenCount > 0) {
        persistDevices();
        ensureTransitionPollActive();
        emit toastRequested(QStringLiteral("Sent Magic Packets to %1 offline device%2.")
                                .arg(wokenCount)
                                .arg(wokenCount == 1 ? QString() : QStringLiteral("s")),
                            QStringLiteral("success"));
    } else {
        emit toastRequested(QStringLiteral("All devices are already online."), QStringLiteral("info"));
    }

    return wokenCount;
}

PowerAction WakeController::parsePowerAction(const QString &actionType)
{
    const QString key = actionType.trimmed().toLower();
    if (key == QStringLiteral("sleep") || key == QStringLiteral("suspend")) {
        return PowerAction::Sleep;
    }
    if (key == QStringLiteral("reboot") || key == QStringLiteral("restart")) {
        return PowerAction::Reboot;
    }
    return PowerAction::PowerOff;
}

bool WakeController::triggerPowerAction(const QString &deviceId, const QString &actionType)
{
    const auto devOpt = m_listModel.deviceById(deviceId);
    if (!devOpt.has_value()) {
        emit toastRequested(QStringLiteral("Device not found."), QStringLiteral("error"));
        return false;
    }

    const Device &dev = *devOpt;
    if (!dev.sshEnabled || dev.sshUser.trimmed().isEmpty()) {
        emit toastRequested(
            QStringLiteral("Configure SSH username in Edit Device to use remote Power Off / Sleep / Reboot."),
            QStringLiteral("warning"));
        return false;
    }

    if (m_powerManager.isBusy(deviceId)) {
        return false;
    }

    const PowerAction action = parsePowerAction(actionType);
    m_wakingDeadlines.remove(deviceId);
    m_listModel.setDeviceStatus(
        deviceId,
        DeviceStatus::ShuttingDown,
        dev.latencyMs,
        QStringLiteral("Sending %1 via SSH…").arg(RemotePowerManager::actionDisplayName(action)));

    m_powerManager.executePowerAction(dev, action);
    return true;
}

void WakeController::testSshConnection(const QVariantMap &fields)
{
    const QString host = fields.value(QStringLiteral("host")).toString().trimmed();
    const int port = qBound(1, fields.value(QStringLiteral("sshPort"), 22).toInt(), 65535);
    const QString user = fields.value(QStringLiteral("sshUser")).toString().trimmed();
    const QString keyPath = fields.value(QStringLiteral("sshKeyPath")).toString().trimmed();

    m_powerManager.testConnection(QStringLiteral("dialog"), host, static_cast<quint16>(port), user, keyPath);
}

QString WakeController::defaultPowerCommand(const QString &actionType, const QString &targetOs) const
{
    return RemotePowerManager::defaultCommandForAction(parsePowerAction(actionType), targetOs);
}

QString WakeController::urlToLocalPath(const QUrl &url) const
{
    return url.isLocalFile() ? url.toLocalFile() : url.toString();
}

void WakeController::refreshDevice(const QString &deviceId)
{
    const auto devOpt = m_listModel.deviceById(deviceId);
    if (!devOpt.has_value()) {
        return;
    }

    const Device &dev = *devOpt;
    if (dev.host.trimmed().isEmpty()) {
        m_listModel.setDeviceStatus(deviceId,
                                    DeviceStatus::Unknown,
                                    -1,
                                    QStringLiteral("No IP address or hostname configured"));
        return;
    }

    if (!m_wakingDeadlines.contains(deviceId) && !m_stoppingWatches.contains(deviceId)) {
        m_listModel.setDeviceStatus(deviceId,
                                    DeviceStatus::Checking,
                                    dev.latencyMs,
                                    QStringLiteral("Checking reachability…"));
    }

    m_prober.probeHost(deviceId, dev.host, dev.probePort, 1500);
    emit refreshingChanged();
}

void WakeController::refreshAll()
{
    const QVector<Device> snapshot = m_listModel.devices();
    for (const Device &dev : snapshot) {
        refreshDevice(dev.id);
    }
}

bool WakeController::isValidMac(const QString &mac) const
{
    return WolSender::isValidMacAddress(mac);
}

QString WakeController::normalizeMac(const QString &mac) const
{
    return WolSender::normalizeMacAddress(mac);
}

QVariantList WakeController::scanLanNeighbors() const
{
    return ArpScanner::readNeighbors();
}

void WakeController::copyToClipboard(const QString &text, const QString &label)
{
    if (QClipboard *cb = QGuiApplication::clipboard()) {
        cb->setText(text);
        const QString msg = label.isEmpty()
            ? QStringLiteral("Copied to clipboard.")
            : QStringLiteral("Copied %1 to clipboard.").arg(label);
        emit toastRequested(msg, QStringLiteral("info"));
    }
}

bool WakeController::exportDevices(const QUrl &fileUrl)
{
    const QString localPath = fileUrl.isLocalFile() ? fileUrl.toLocalFile() : fileUrl.toString();
    if (localPath.trimmed().isEmpty()) {
        return false;
    }

    QSaveFile out(localPath);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        emit toastRequested(QStringLiteral("Export failed: %1").arg(out.errorString()),
                            QStringLiteral("error"));
        return false;
    }

    const QByteArray payload = DeviceStorage::serializeToJsonBytes(m_listModel.devices());
    if (out.write(payload) != payload.size() || !out.commit()) {
        emit toastRequested(QStringLiteral("Export failed while writing file."),
                            QStringLiteral("error"));
        return false;
    }

    emit toastRequested(QStringLiteral("Exported %1 device(s) to %2.")
                            .arg(m_listModel.rowCount())
                            .arg(localPath),
                        QStringLiteral("success"));
    return true;
}

QVariantMap WakeController::importDevices(const QUrl &fileUrl)
{
    const QString localPath = fileUrl.isLocalFile() ? fileUrl.toLocalFile() : fileUrl.toString();
    QFile in(localPath);
    if (!in.open(QIODevice::ReadOnly)) {
        const QString err = QStringLiteral("Could not open %1: %2").arg(localPath, in.errorString());
        emit toastRequested(err, QStringLiteral("error"));
        return {{QStringLiteral("ok"), false}, {QStringLiteral("error"), err}};
    }

    QString parseError;
    const QVector<Device> imported = DeviceStorage::parseJsonBytes(in.readAll(), &parseError);
    if (!parseError.isEmpty()) {
        emit toastRequested(parseError, QStringLiteral("error"));
        return {{QStringLiteral("ok"), false}, {QStringLiteral("error"), parseError}};
    }

    int added = 0;
    int updated = 0;
    for (Device dev : imported) {
        const int existingMacIdx = m_listModel.indexOfMac(dev.macAddress);
        if (existingMacIdx >= 0) {
            dev.id = m_listModel.devices().at(existingMacIdx).id;
            m_listModel.updateDevice(dev);
            ++updated;
        } else {
            if (m_listModel.indexOfId(dev.id) >= 0 || dev.id.isEmpty()) {
                dev.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
            }
            m_listModel.addDevice(dev);
            ++added;
        }
    }

    persistDevices();
    refreshAll();

    const QString summary = QStringLiteral("Imported %1 new, %2 updated device(s).")
                                .arg(added)
                                .arg(updated);
    emit toastRequested(summary, QStringLiteral("success"));
    return {
        {QStringLiteral("ok"), true},
        {QStringLiteral("added"), added},
        {QStringLiteral("updated"), updated}
    };
}

void WakeController::onPowerActionFinished(const QString &deviceId,
                                           PowerAction action,
                                           bool success,
                                           const QString &message)
{
    if (!success) {
        m_stoppingWatches.remove(deviceId);
        emit toastRequested(message, QStringLiteral("error"));
        refreshDevice(deviceId);
        return;
    }

    emit toastRequested(message, QStringLiteral("success"));

    StoppingWatch watch;
    watch.deadlineUtc = QDateTime::currentDateTimeUtc().addSecs(60);
    watch.isReboot = (action == PowerAction::Reboot);
    m_stoppingWatches.insert(deviceId, watch);

    m_listModel.setDeviceStatus(
        deviceId,
        DeviceStatus::ShuttingDown,
        -1,
        action == PowerAction::Reboot
            ? QStringLiteral("Waiting for device to restart…")
            : QStringLiteral("Waiting for device to go offline…"));

    ensureTransitionPollActive();
    // Kick off an immediate status check 1.5s after SSH returns
    QTimer::singleShot(1500, this, [this, deviceId]() {
        if (m_stoppingWatches.contains(deviceId) && !m_prober.isProbing(deviceId)) {
            const auto devOpt = m_listModel.deviceById(deviceId);
            if (devOpt.has_value() && !devOpt->host.isEmpty()) {
                m_prober.probeHost(deviceId, devOpt->host, devOpt->probePort, 1200);
            }
        }
    });
}

void WakeController::onProbeFinished(const QString &deviceId,
                                     bool online,
                                     int latencyMs,
                                     const QString &detail)
{
    const auto devOpt = m_listModel.deviceById(deviceId);
    if (!devOpt.has_value()) {
        emit refreshingChanged();
        return;
    }

    const QDateTime nowUtc = QDateTime::currentDateTimeUtc();

    // 1. Check if we are watching this device shut down / sleep / reboot
    if (m_stoppingWatches.contains(deviceId)) {
        const StoppingWatch watch = m_stoppingWatches.value(deviceId);
        if (!online) {
            m_stoppingWatches.remove(deviceId);
            if (watch.isReboot) {
                // Host went down for reboot; now switch to Waking watch until it comes back Online!
                m_wakingDeadlines.insert(deviceId, nowUtc.addSecs(90));
                m_listModel.setDeviceStatus(deviceId,
                                            DeviceStatus::Waking,
                                            -1,
                                            QStringLiteral("Rebooting; waiting for host to come back online…"));
                ensureTransitionPollActive();
            } else {
                m_listModel.setDeviceStatus(deviceId, DeviceStatus::Offline, -1, detail);
                emit toastRequested(QStringLiteral("%1 is now Offline.").arg(devOpt->name),
                                    QStringLiteral("info"));
            }
            emit refreshingChanged();
            return;
        }

        if (nowUtc < watch.deadlineUtc) {
            // Still closing services before going offline
            m_listModel.setDeviceStatus(deviceId,
                                        DeviceStatus::ShuttingDown,
                                        latencyMs,
                                        watch.isReboot
                                            ? QStringLiteral("Rebooting…")
                                            : QStringLiteral("Shutting down…"));
            emit refreshingChanged();
            return;
        }

        // Deadline expired while still online
        m_stoppingWatches.remove(deviceId);
        m_listModel.setDeviceStatus(deviceId, DeviceStatus::Online, latencyMs, detail);
        emit refreshingChanged();
        return;
    }

    // 2. Normal & Post-Wake / Post-Reboot handling
    const bool wasWaking = m_wakingDeadlines.contains(deviceId);

    if (online) {
        m_wakingDeadlines.remove(deviceId);
        const bool newlyOnlineAfterWake = wasWaking && (devOpt->status != DeviceStatus::Online);
        m_listModel.setDeviceStatus(deviceId, DeviceStatus::Online, latencyMs, detail);
        persistDevices(); // Persist updated lastSeen timestamp
        if (newlyOnlineAfterWake) {
            emit toastRequested(QStringLiteral("%1 is now Online!").arg(devOpt->name),
                                QStringLiteral("success"));
        }
    } else {
        if (wasWaking && nowUtc < m_wakingDeadlines.value(deviceId)) {
            m_listModel.setDeviceStatus(deviceId,
                                        DeviceStatus::Waking,
                                        -1,
                                        QStringLiteral("Waiting for device to boot…"));
        } else {
            m_wakingDeadlines.remove(deviceId);
            m_listModel.setDeviceStatus(deviceId, DeviceStatus::Offline, -1, detail);
        }
    }

    if (m_wakingDeadlines.isEmpty() && m_stoppingWatches.isEmpty()) {
        m_transitionPollTimer.stop();
    }
    emit refreshingChanged();
}

void WakeController::persistDevices()
{
    QString err;
    if (!m_storage.save(m_listModel.devices(), &err)) {
        emit toastRequested(err, QStringLiteral("error"));
    }
}

void WakeController::updateAutoRefreshTimer()
{
    if (m_autoRefreshEnabled) {
        m_periodicRefreshTimer.start(m_pollIntervalSeconds * 1000);
    } else {
        m_periodicRefreshTimer.stop();
    }
}

void WakeController::ensureTransitionPollActive()
{
    if (!m_transitionPollTimer.isActive()) {
        m_transitionPollTimer.start();
    }
}

void WakeController::onTransitionPollTick()
{
    if (m_wakingDeadlines.isEmpty() && m_stoppingWatches.isEmpty()) {
        m_transitionPollTimer.stop();
        return;
    }

    const QDateTime now = QDateTime::currentDateTimeUtc();

    const QStringList wakingIds = m_wakingDeadlines.keys();
    for (const QString &id : wakingIds) {
        if (now >= m_wakingDeadlines.value(id)) {
            m_wakingDeadlines.remove(id);
        }
        if (!m_prober.isProbing(id)) {
            const auto devOpt = m_listModel.deviceById(id);
            if (devOpt.has_value() && !devOpt->host.isEmpty()) {
                m_prober.probeHost(id, devOpt->host, devOpt->probePort, 1200);
            }
        }
    }

    const QStringList stoppingIds = m_stoppingWatches.keys();
    for (const QString &id : stoppingIds) {
        if (now >= m_stoppingWatches.value(id).deadlineUtc) {
            m_stoppingWatches.remove(id);
        }
        if (!m_prober.isProbing(id)) {
            const auto devOpt = m_listModel.deviceById(id);
            if (devOpt.has_value() && !devOpt->host.isEmpty()) {
                m_prober.probeHost(id, devOpt->host, devOpt->probePort, 1200);
            }
        }
    }

    if (m_wakingDeadlines.isEmpty() && m_stoppingWatches.isEmpty()) {
        m_transitionPollTimer.stop();
    }
}

} // namespace WakeOn
