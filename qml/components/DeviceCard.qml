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
    required property int status
    required property string statusText
    required property bool isOnline
    required property bool isBusy
    required property int latencyMs
    required property string lastSeenText
    required property string statusDetail

    signal wakeClicked(string id)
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

            // Bottom row: Host/IP chip, MAC chip, Port, Last Seen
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

                // Last seen / notes info text
                Text {
                    height: 24
                    verticalAlignment: Text.AlignVCenter
                    text: {
                        let parts = []
                        parts.push("UDP :" + card.wolPort)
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

            // Primary Wake-on-LAN Power Button
            Button {
                id: wakeBtn
                objectName: "wakeButton_" + card.name
                implicitHeight: 38
                implicitWidth: 112
                hoverEnabled: true

                onClicked: card.wakeClicked(card.deviceId)

                background: Rectangle {
                    radius: Theme.radiusSm
                    color: {
                        if (card.isOnline) {
                            return wakeBtn.hovered ? Theme.bgSurfaceHover : Theme.bgChip
                        }
                        if (wakeBtn.down) {
                            return Qt.darker(Theme.online, 1.15)
                        }
                        return wakeBtn.hovered ? Qt.lighter(Theme.online, 1.1) : Theme.online
                    }
                    border.width: card.isOnline ? 1 : 0
                    border.color: Theme.borderStrong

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
                        property color strokeCol: card.isOnline ? Theme.textPrimary : Theme.textOnAccent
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
                        text: card.status === 3 ? "Wake Again"
                                                : (card.isOnline ? "Send WoL" : "Turn On")
                        color: card.isOnline ? Theme.textPrimary : Theme.textOnAccent
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                    }
                }

                ToolTip.visible: hovered
                ToolTip.delay: 450
                ToolTip.text: "Broadcast Wake-on-LAN Magic Packet to " + card.macAddress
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
