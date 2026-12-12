import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import WakeOn
import "components"

ApplicationWindow {
    id: window

    width: 1000
    height: 680
    minimumWidth: 740
    minimumHeight: 500
    visible: true
    title: "WakeOn — Wake-on-LAN Manager"
    color: Theme.bgWindow

    Binding {
        target: Theme
        property: "darkMode"
        value: AppController.darkMode
    }

    Connections {
        target: AppController
        function onToastRequested(message, kind) {
            toastBanner.show(message, kind)
        }
    }

    // Keyboard shortcuts for fast desktop workflow on Linux & Windows
    Shortcut {
        sequence: StandardKey.New
        onActivated: deviceDialog.openForCreate()
    }
    Shortcut {
        sequence: StandardKey.Find
        onActivated: searchField.forceActiveFocus()
    }
    Shortcut {
        sequences: ["F5", "Ctrl+R"]
        onActivated: AppController.refreshAll()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Top Navigation & Action Header
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 74
            color: Theme.bgHeader

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 28
                anchors.rightMargin: 28
                spacing: 14

                // Brand Logo Badge
                Rectangle {
                    width: 42
                    height: 42
                    radius: 12
                    color: Theme.accentSoft
                    border.width: 1
                    border.color: Qt.alpha(Theme.accent, 0.4)

                    Image {
                        anchors.centerIn: parent
                        width: 28
                        height: 28
                        source: "qrc:/qt/qml/WakeOn/resources/icons/wakeon.svg"
                        sourceSize: Qt.size(56, 56)
                    }
                }

                ColumnLayout {
                    spacing: 1
                    Text {
                        text: "WakeOn"
                        color: Theme.textPrimary
                        font.pixelSize: 20
                        font.weight: Font.Bold
                    }
                    Text {
                        text: AppController.isRefreshing
                              ? "Checking network status…"
                              : (AppController.totalCount === 0
                                 ? "Wake-on-LAN Device Manager"
                                 : AppController.onlineCount + " of " + AppController.totalCount + " online")
                        color: Theme.textSecondary
                        font.pixelSize: 12
                    }
                }

                Item { Layout.fillWidth: true }

                // Wake All Offline Button
                Button {
                    id: wakeAllBtn
                    visible: AppController.totalCount > 1 && AppController.offlineCount > 0
                    implicitHeight: 38
                    implicitWidth: wakeAllLabel.implicitWidth + 28
                    hoverEnabled: true
                    onClicked: AppController.wakeAllOffline()

                    background: Rectangle {
                        radius: Theme.radiusSm
                        color: wakeAllBtn.hovered ? Theme.onlineSoft : Theme.bgChip
                        border.width: 1
                        border.color: Qt.alpha(Theme.online, 0.4)
                    }
                    contentItem: Text {
                        id: wakeAllLabel
                        text: "⚡ Wake All Offline (" + AppController.offlineCount + ")"
                        color: Theme.online
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                // Refresh All Button
                Button {
                    id: refreshAllBtn
                    objectName: "refreshAllButton"
                    implicitHeight: 38
                    implicitWidth: refreshRow.implicitWidth + 26
                    hoverEnabled: true
                    onClicked: AppController.refreshAll()

                    background: Rectangle {
                        radius: Theme.radiusSm
                        color: refreshAllBtn.hovered ? Theme.bgSurfaceHover : Theme.bgChip
                        border.width: 1
                        border.color: Theme.borderSubtle
                    }

                    contentItem: RowLayout {
                        id: refreshRow
                        anchors.centerIn: parent
                        spacing: 6

                        Text {
                            text: "↻"
                            color: Theme.textPrimary
                            font.pixelSize: 15
                            font.weight: Font.Bold
                        }
                        Text {
                            text: AppController.isRefreshing ? "Checking…" : "Refresh"
                            color: Theme.textPrimary
                            font.pixelSize: 13
                            font.weight: Font.Medium
                        }
                    }

                    ToolTip.visible: hovered
                    ToolTip.delay: 400
                    ToolTip.text: "Probe Online/Offline status for all devices (F5)"
                }

                // Settings Button
                Button {
                    id: settingsBtn
                    implicitWidth: 38
                    implicitHeight: 38
                    hoverEnabled: true
                    onClicked: settingsDialog.open()

                    background: Rectangle {
                        radius: Theme.radiusSm
                        color: settingsBtn.hovered ? Theme.bgSurfaceHover : Theme.bgChip
                        border.width: 1
                        border.color: Theme.borderSubtle
                    }
                    contentItem: Text {
                        text: "⚙"
                        color: Theme.textSecondary
                        font.pixelSize: 16
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    ToolTip.visible: hovered
                    ToolTip.delay: 400
                    ToolTip.text: "Preferences & JSON Backup"
                }

                // Primary Add Device Button
                Button {
                    id: addDeviceBtn
                    objectName: "addDeviceButton"
                    implicitHeight: 38
                    implicitWidth: 134
                    hoverEnabled: true
                    onClicked: deviceDialog.openForCreate()

                    background: Rectangle {
                        radius: Theme.radiusSm
                        color: addDeviceBtn.hovered ? Theme.accentHover : Theme.accent
                    }
                    contentItem: Text {
                        text: "+ Add Device"
                        color: Theme.textOnAccent
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    ToolTip.visible: hovered
                    ToolTip.delay: 400
                    ToolTip.text: "Add a new computer or device (Ctrl+N)"
                }
            }

            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: 1
                color: Theme.borderSubtle
            }
        }

        // Main Workspace Area
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 28
            Layout.rightMargin: 28
            Layout.topMargin: 20
            Layout.bottomMargin: 20
            spacing: 16

            // Summary Stat Filter Cards
            RowLayout {
                Layout.fillWidth: true
                spacing: 14

                StatCard {
                    label: "All Devices"
                    value: AppController.totalCount
                    accentColor: Theme.accent
                    active: AppController.statusFilter === "all"
                    onClicked: AppController.statusFilter = "all"
                }

                StatCard {
                    label: "Online"
                    value: AppController.onlineCount
                    accentColor: Theme.online
                    active: AppController.statusFilter === "online"
                    onClicked: AppController.statusFilter = (AppController.statusFilter === "online" ? "all" : "online")
                }

                StatCard {
                    label: "Offline"
                    value: AppController.offlineCount
                    accentColor: Theme.offline
                    active: AppController.statusFilter === "offline"
                    onClicked: AppController.statusFilter = (AppController.statusFilter === "offline" ? "all" : "offline")
                }
            }

            // Search & Filter Toolbar
            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                visible: AppController.totalCount > 0

                // Search input
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 38
                    radius: Theme.radiusSm
                    color: Theme.bgSurface
                    border.width: searchField.activeFocus ? 1.5 : 1
                    border.color: searchField.activeFocus ? Theme.borderFocus : Theme.borderSubtle

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 10
                        spacing: 8

                        Text {
                            text: "⌕"
                            color: Theme.textMuted
                            font.pixelSize: 16
                        }

                        TextField {
                            id: searchField
                            objectName: "searchField"
                            Layout.fillWidth: true
                            placeholderText: "Filter by name, IP/hostname, MAC address, or note… (Ctrl+F)"
                            placeholderTextColor: Theme.textMuted
                            color: Theme.textPrimary
                            font.pixelSize: 13
                            selectByMouse: true
                            text: AppController.searchText
                            onTextEdited: AppController.searchText = text
                            background: Item {}
                        }

                        Button {
                            visible: searchField.text.length > 0
                            implicitWidth: 22
                            implicitHeight: 22
                            onClicked: {
                                searchField.text = ""
                                AppController.searchText = ""
                            }
                            background: Rectangle {
                                radius: 11
                                color: Theme.bgChip
                            }
                            contentItem: Text {
                                text: "✕"
                                color: Theme.textSecondary
                                font.pixelSize: 10
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                        }
                    }
                }

                // Filter Pills
                Repeater {
                    model: [
                        { key: "all",       label: "All" },
                        { key: "online",    label: "Online" },
                        { key: "offline",   label: "Offline" },
                        { key: "favorites", label: "★ Pinned" }
                    ]

                    delegate: Button {
                        required property var modelData
                        readonly property bool selected: AppController.statusFilter === modelData.key
                        implicitHeight: 38
                        implicitWidth: pillText.implicitWidth + 28
                        hoverEnabled: true
                        onClicked: AppController.statusFilter = modelData.key

                        background: Rectangle {
                            radius: Theme.radiusSm
                            color: parent.selected ? Theme.accentSoft
                                                   : (parent.hovered ? Theme.bgSurfaceHover : Theme.bgSurface)
                            border.width: 1
                            border.color: parent.selected ? Theme.accent : Theme.borderSubtle
                        }
                        contentItem: Text {
                            id: pillText
                            text: parent.modelData.label
                            color: parent.selected ? Theme.accent : Theme.textSecondary
                            font.pixelSize: 12
                            font.weight: parent.selected ? Font.DemiBold : Font.Medium
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                }
            }

            // Device List or Empty State
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                ListView {
                    id: deviceListView
                    objectName: "deviceListView"
                    anchors.fill: parent
                    visible: count > 0
                    clip: true
                    spacing: 10
                    model: AppController.devicesModel

                    ScrollBar.vertical: ScrollBar {
                        policy: ScrollBar.AsNeeded
                    }

                    add: Transition {
                        NumberAnimation { properties: "opacity"; from: 0; to: 1; duration: 180 }
                    }
                    displaced: Transition {
                        NumberAnimation { properties: "x,y"; duration: 180; easing.type: Easing.OutCubic }
                    }

                    delegate: DeviceCard {
                        width: deviceListView.width

                        onWakeClicked: function(id) {
                            AppController.wakeDevice(id)
                        }
                        onPowerActionRequested: function(id, devName, actionType) {
                            powerConfirmDialog.promptAction(id, devName, actionType)
                        }
                        onConfigureSshRequested: function(id) {
                            deviceDialog.openForConfigureSsh(AppController.getDevice(id))
                        }
                        onRefreshClicked: function(id) {
                            AppController.refreshDevice(id)
                        }
                        onEditClicked: function(id) {
                            deviceDialog.openForEdit(AppController.getDevice(id))
                        }
                        onDeleteClicked: function(id, devName) {
                            deleteConfirmDialog.promptDelete(id, devName)
                        }
                        onFavoriteToggled: function(id) {
                            AppController.toggleFavorite(id)
                        }
                        onCopyRequested: function(txt, lbl) {
                            AppController.copyToClipboard(txt, lbl)
                        }
                    }
                }

                EmptyState {
                    anchors.fill: parent
                    visible: deviceListView.count === 0
                    hasAnyDevices: AppController.totalCount > 0
                    onAddDeviceRequested: deviceDialog.openForCreate()
                    onClearFiltersRequested: {
                        searchField.text = ""
                        AppController.searchText = ""
                        AppController.statusFilter = "all"
                    }
                }
            }
        }
    }

    // Floating Toast Notification
    ToastBanner {
        id: toastBanner
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 22
        z: 100
    }

    // Modals
    DeviceDialog {
        id: deviceDialog
        controller: AppController
    }

    DeleteConfirmDialog {
        id: deleteConfirmDialog
        onConfirmed: function(id) {
            AppController.removeDevice(id)
        }
    }

    PowerConfirmDialog {
        id: powerConfirmDialog
        onConfirmed: function(id, actionType) {
            AppController.triggerPowerAction(id, actionType)
        }
    }

    SettingsDialog {
        id: settingsDialog
        controller: AppController
    }
}
