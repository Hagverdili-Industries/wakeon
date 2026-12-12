import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import WakeOn

Rectangle {
    id: card

    required property string deviceId
    required property string name
    required property string macAddress
    required property string host
    required property string broadcastAddress
    required property int wolPort
    required property int probePort
    required property string category
    required property string notes
    required property bool favorite
    required property bool sshEnabled
    required property string targetOs
    required property string sshUser
    required property int sshPort
    required property int status
    required property string statusText
    required property bool isOnline
    required property bool isBusy
    required property int latencyMs
    required property string lastSeenText
    required property string statusDetail

    signal wakeClicked(string id)
    signal powerActionRequested(string id, string deviceName, string actionType)
    signal configureSshRequested(string id)
    signal refreshClicked(string id)
    signal editClicked(string id)
    signal deleteClicked(string id, string deviceName)
    signal favoriteToggled(string id)
    signal copyRequested(string text, string label)

    implicitHeight: mainLayout.implicitHeight + 30
    radius: Theme.radiusLg
    color: cardHover.hovered ? Theme.bgSurfaceElevated : Theme.bgSurface
    border.width: 1
    border.color: isOnline ? Qt.alpha(Theme.online, 0.35)
                           : (cardHover.hovered ? Theme.borderStrong : Theme.borderSubtle)

    Behavior on color { ColorAnimation { duration: 140 } }
    Behavior on border.color { ColorAnimation { duration: 140 } }

    HoverHandler {
        id: cardHover
    }

    RowLayout {
        id: mainLayout
        anchors.fill: parent
        anchors.leftMargin: 18
        anchors.rightMargin: 18
        anchors.topMargin: 15
        anchors.bottomMargin: 15
        spacing: 16

        // Category icon
        DeviceIcon {
            category: card.category
            isOnline: card.isOnline
            Layout.alignment: Qt.AlignVCenter
        }

        // Device details column
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 7

            // Top row: Name + Favorite + Status Badge
            RowLayout {
                Layout.fillWidth: true
                spacing: 10

                Text {
                    text: card.name
                    color: Theme.textPrimary
                    font.pixelSize: 16
                    font.weight: Font.Bold
                    elide: Text.ElideRight
                    Layout.maximumWidth: 280
                }

                // Favorite pin star
                Rectangle {
                    width: 24
                    height: 24
                    radius: 6
                    color: favArea.containsMouse ? Theme.bgChip : "transparent"

                    Text {
                        anchors.centerIn: parent
                        text: card.favorite ? "★" : "☆"
                        color: card.favorite ? Theme.favorite : Theme.textMuted
                        font.pixelSize: 15
                    }

                    MouseArea {
                        id: favArea
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: card.favoriteToggled(card.deviceId)
                    }

                    ToolTip.visible: favArea.containsMouse
                    ToolTip.delay: 400
                    ToolTip.text: card.favorite ? "Unpin favorite" : "Pin to top"
                }

                StatusBadge {
                    status: card.status
                    statusText: card.statusText
                    latencyMs: card.latencyMs
                }

                Item { Layout.fillWidth: true }
            }

            // Bottom row: Host/IP chip, MAC chip, Port/SSH, Last Seen
            Flow {
                Layout.fillWidth: true
                spacing: 8

                // IP / Hostname chip
                Rectangle {
                    height: 24
                    width: hostRow.implicitWidth + 16
                    radius: 6
                    color: hostArea.containsMouse ? Theme.bgSurfaceHover : Theme.bgChip
                    border.width: 1
                    border.color: Theme.borderSubtle

                    RowLayout {
                        id: hostRow
                        anchors.centerIn: parent
                        spacing: 5

                        Text {
                            text: "IP"
                            color: Theme.textMuted
                            font.pixelSize: 10
                            font.weight: Font.Bold
                        }
                        Text {
                            text: card.host.length > 0 ? card.host : "Not set"
                            color: Theme.textPrimary
                            font.family: Theme.monoFont
                            font.pixelSize: 12
                        }
                    }

                    MouseArea {
                        id: hostArea
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            if (card.host.length > 0)
                                card.copyRequested(card.host, "host " + card.host)
                        }
                    }
                    ToolTip.visible: hostArea.containsMouse
                    ToolTip.delay: 400
                    ToolTip.text: "Click to copy IP / hostname"
                }

                // MAC Address chip
                Rectangle {
                    height: 24
                    width: macRow.implicitWidth + 16
                    radius: 6
                    color: macArea.containsMouse ? Theme.bgSurfaceHover : Theme.bgChip
                    border.width: 1
                    border.color: Theme.borderSubtle

                    RowLayout {
                        id: macRow
                        anchors.centerIn: parent
                        spacing: 5

                        Text {
                            text: "MAC"
                            color: Theme.textMuted
                            font.pixelSize: 10
                            font.weight: Font.Bold
                        }
                        Text {
                            text: card.macAddress
                            color: Theme.textSecondary
                            font.family: Theme.monoFont
                            font.pixelSize: 12
                        }
                    }

                    MouseArea {
                        id: macArea
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: card.copyRequested(card.macAddress, "MAC " + card.macAddress)
                    }
                    ToolTip.visible: macArea.containsMouse
                    ToolTip.delay: 400
                    ToolTip.text: "Click to copy MAC address"
                }

                // Last seen / SSH / notes info text
                Text {
                    height: 24
                    verticalAlignment: Text.AlignVCenter
                    text: {
                        let parts = []
                        parts.push("WoL :" + card.wolPort)
                        if (card.sshEnabled) {
                            parts.push("SSH " + card.sshUser + "@:" + card.sshPort)
                        }
                        if (card.isOnline) {
                            parts.push("Active now")
                        } else if (card.lastSeenText !== "Never") {
                            parts.push("Last seen " + card.lastSeenText)
                        }
                        if (card.notes.length > 0) {
                            parts.push(card.notes)
                        }
                        return parts.join("  ·  ")
                    }
                    color: Theme.textMuted
                    font.pixelSize: 12
                    elide: Text.ElideRight
                }
            }
        }

        // Right-side action controls
        RowLayout {
            Layout.alignment: Qt.AlignVCenter
            spacing: 8

            // Primary Action Button:
            // - When Offline / Unknown / Waking -> "Turn On" (sends WoL Magic Packet)
            // - When Online -> "Power ▾" menu (Power Off, Sleep, Reboot, or Send WoL)
            // - When Stopping (status === 5) -> "Stopping…" indicator
            Button {
                id: primaryPowerBtn
                objectName: "wakeButton_" + card.name
                implicitHeight: 38
                implicitWidth: 118
                hoverEnabled: true
                enabled: card.status !== 5

                onClicked: {
                    if (card.isOnline) {
                        powerMenu.open()
                    } else {
                        card.wakeClicked(card.deviceId)
                    }
                }

                background: Rectangle {
                    radius: Theme.radiusSm
                    color: {
                        if (card.status === 5) {
                            return Theme.offlineSoft
                        }
                        if (card.isOnline) {
                            return primaryPowerBtn.hovered ? Theme.offlineSoft : Theme.bgChip
                        }
                        if (primaryPowerBtn.down) {
                            return Qt.darker(Theme.online, 1.15)
                        }
                        return primaryPowerBtn.hovered ? Qt.lighter(Theme.online, 1.1) : Theme.online
                    }
                    border.width: (card.isOnline || card.status === 5) ? 1 : 0
                    border.color: {
                        if (card.status === 5) return Qt.alpha(Theme.offline, 0.45)
                        if (card.isOnline) {
                            return primaryPowerBtn.hovered ? Qt.alpha(Theme.offline, 0.55) : Theme.borderStrong
                        }
                        return "transparent"
                    }

                    Behavior on color { ColorAnimation { duration: 120 } }
                }

                contentItem: RowLayout {
                    spacing: 7
                    anchors.centerIn: parent

                    // Vector power glyph
                    Canvas {
                        id: pwrCanvas
                        Layout.preferredWidth: 15
                        Layout.preferredHeight: 15
                        property color strokeCol: {
                            if (card.status === 5) return Theme.offline
                            if (card.isOnline) return primaryPowerBtn.hovered ? Theme.offline : Theme.textPrimary
                            return Theme.textOnAccent
                        }
                        onStrokeColChanged: requestPaint()
                        onPaint: {
                            const ctx = getContext("2d")
                            ctx.reset()
                            ctx.strokeStyle = strokeCol
                            ctx.lineWidth = 2.0
                            ctx.lineCap = "round"
                            ctx.beginPath()
                            ctx.arc(7.5, 8.2, 5.2, -Math.PI * 0.28, Math.PI * 1.28, false)
                            ctx.stroke()
                            ctx.beginPath()
                            ctx.moveTo(7.5, 2.2)
                            ctx.lineTo(7.5, 8.0)
                            ctx.stroke()
                        }
                    }

                    Text {
                        text: {
                            if (card.status === 5) return "Stopping…"
                            if (card.status === 3) return "Wake Again"
                            if (card.isOnline) return "Power ▾"
                            return "Turn On"
                        }
                        color: {
                            if (card.status === 5) return Theme.offline
                            if (card.isOnline) return primaryPowerBtn.hovered ? Theme.offline : Theme.textPrimary
                            return Theme.textOnAccent
                        }
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                    }
                }

                ToolTip.visible: hovered && !powerMenu.visible
                ToolTip.delay: 450
                ToolTip.text: card.isOnline
                              ? (card.sshEnabled
                                 ? "Power Off, Sleep, or Reboot via SSH"
                                 : "Power options (set up SSH for remote Power Off)")
                              : ("Broadcast Wake-on-LAN Magic Packet to " + card.macAddress)

                // Dropdown Power Menu when device is Online
                Popup {
                    id: powerMenu
                    y: primaryPowerBtn.height + 6
                    x: primaryPowerBtn.width - width
                    width: 215
                    padding: 6
                    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

                    background: Rectangle {
                        radius: Theme.radiusMd
                        color: Theme.bgSurface
                        border.width: 1
                        border.color: Theme.borderStrong
                    }

                    contentItem: ColumnLayout {
                        spacing: 2

                        Repeater {
                            model: [
                                {
                                    action: "poweroff",
                                    icon: "⏻",
                                    title: card.sshEnabled ? "Power Off" : "Power Off (Set up SSH…)",
                                    tint: Theme.danger
                                },
                                {
                                    action: "sleep",
                                    icon: "☾",
                                    title: card.sshEnabled ? "Sleep / Suspend" : "Sleep (Set up SSH…)",
                                    tint: Theme.accent
                                },
                                {
                                    action: "reboot",
                                    icon: "↻",
                                    title: card.sshEnabled ? "Reboot" : "Reboot (Set up SSH…)",
                                    tint: Theme.waking
                                }
                            ]

                            delegate: Rectangle {
                                required property var modelData
                                Layout.fillWidth: true
                                implicitHeight: 34
                                radius: 7
                                color: itemArea.containsMouse ? Theme.bgSurfaceHover : "transparent"

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 10
                                    anchors.rightMargin: 10
                                    spacing: 9

                                    Text {
                                        text: modelData.icon
                                        color: modelData.tint
                                        font.pixelSize: 14
                                        font.weight: Font.Bold
                                        Layout.preferredWidth: 16
                                        horizontalAlignment: Text.AlignHCenter
                                    }
                                    Text {
                                        text: modelData.title
                                        color: Theme.textPrimary
                                        font.pixelSize: 13
                                        font.weight: Font.Medium
                                        Layout.fillWidth: true
                                    }
                                }

                                MouseArea {
                                    id: itemArea
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        powerMenu.close()
                                        if (card.sshEnabled) {
                                            card.powerActionRequested(card.deviceId, card.name, modelData.action)
                                        } else {
                                            card.configureSshRequested(card.deviceId)
                                        }
                                    }
                                }
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.topMargin: 3
                            Layout.bottomMargin: 3
                            height: 1
                            color: Theme.borderSubtle
                        }

                        // Re-send WoL Packet option
                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: 32
                            radius: 7
                            color: resendArea.containsMouse ? Theme.bgSurfaceHover : "transparent"

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 10
                                anchors.rightMargin: 10
                                spacing: 9

                                Text {
                                    text: "⚡"
                                    color: Theme.online
                                    font.pixelSize: 13
                                    Layout.preferredWidth: 16
                                    horizontalAlignment: Text.AlignHCenter
                                }
                                Text {
                                    text: "Re-send WoL Packet"
                                    color: Theme.textSecondary
                                    font.pixelSize: 12
                                    Layout.fillWidth: true
                                }
                            }

                            MouseArea {
                                id: resendArea
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    powerMenu.close()
                                    card.wakeClicked(card.deviceId)
                                }
                            }
                        }
                    }
                }
            }

            // Refresh single device status button
            Button {
                id: refreshBtn
                implicitWidth: 36
                implicitHeight: 38
                hoverEnabled: true
                onClicked: card.refreshClicked(card.deviceId)

                background: Rectangle {
                    radius: Theme.radiusSm
                    color: refreshBtn.hovered ? Theme.bgSurfaceHover : Theme.bgChip
                    border.width: 1
                    border.color: Theme.borderSubtle
                }

                contentItem: Item {
                    Text {
                        anchors.centerIn: parent
                        text: "↻"
                        color: Theme.textSecondary
                        font.pixelSize: 16
                        font.weight: Font.Bold
                        rotation: card.status === 1 ? 360 : 0
                        Behavior on rotation {
                            NumberAnimation { duration: 600; easing.type: Easing.InOutCubic }
                        }
                    }
                }

                ToolTip.visible: hovered
                ToolTip.delay: 400
                ToolTip.text: card.statusDetail.length > 0
                              ? ("Check status (" + card.statusDetail + ")")
                              : "Check Online/Offline status now"
            }

            // Edit button
            Button {
                id: editBtn
                implicitWidth: 36
                implicitHeight: 38
                hoverEnabled: true
                onClicked: card.editClicked(card.deviceId)

                background: Rectangle {
                    radius: Theme.radiusSm
                    color: editBtn.hovered ? Theme.bgSurfaceHover : Theme.bgChip
                    border.width: 1
                    border.color: Theme.borderSubtle
                }

                contentItem: Text {
                    text: "✎"
                    color: Theme.textSecondary
                    font.pixelSize: 15
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                ToolTip.visible: hovered
                ToolTip.delay: 400
                ToolTip.text: "Edit device"
            }

            // Delete button
            Button {
                id: delBtn
                implicitWidth: 36
                implicitHeight: 38
                hoverEnabled: true
                onClicked: card.deleteClicked(card.deviceId, card.name)

                background: Rectangle {
                    radius: Theme.radiusSm
                    color: delBtn.hovered ? Theme.dangerSoft : Theme.bgChip
                    border.width: 1
                    border.color: delBtn.hovered ? Qt.alpha(Theme.danger, 0.45) : Theme.borderSubtle
                }

                contentItem: Text {
                    text: "✕"
                    color: delBtn.hovered ? Theme.danger : Theme.textSecondary
                    font.pixelSize: 13
                    font.weight: Font.Bold
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                ToolTip.visible: hovered
                ToolTip.delay: 400
                ToolTip.text: "Remove device"
            }
        }
    }
}
