import QtQuick
import QtQuick.Layouts
import WakeOn

Rectangle {
    id: root

    // Matches WakeOn::DeviceStatus enum:
    // 0 = Unknown, 1 = Checking, 2 = Online, 3 = Waking, 4 = Offline, 5 = ShuttingDown
    required property int status
    required property string statusText
    property int latencyMs: -1

    readonly property bool isAnimated: status === 1 || status === 3 || status === 5

    readonly property color fgColor: {
        switch (status) {
        case 2: return Theme.online
        case 3: return Theme.waking
        case 5: return Theme.offline
        case 1: return Theme.checking
        case 4: return Theme.offline
        default: return Theme.textMuted
        }
    }

    readonly property color bgColor: {
        switch (status) {
        case 2: return Theme.onlineSoft
        case 3: return Theme.wakingSoft
        case 5: return Theme.offlineSoft
        case 1: return Theme.checkingSoft
        case 4: return Theme.offlineSoft
        default: return Theme.bgChip
        }
    }

    implicitHeight: 26
    implicitWidth: badgeRow.implicitWidth + 20
    radius: 13
    color: bgColor
    border.width: 1
    border.color: Qt.alpha(fgColor, 0.35)

    RowLayout {
        id: badgeRow
        anchors.centerIn: parent
        spacing: 7

        Item {
            Layout.preferredWidth: 10
            Layout.preferredHeight: 10

            // Outer pulse halo when Online, Checking, Waking, or ShuttingDown
            Rectangle {
                id: halo
                anchors.centerIn: parent
                width: 10
                height: 10
                radius: 5
                color: root.fgColor
                opacity: root.status === 2 ? 0.28 : 0.0
                visible: root.status === 2 || root.isAnimated

                SequentialAnimation on scale {
                    running: root.isAnimated
                    loops: Animation.Infinite
                    NumberAnimation { from: 0.9; to: 1.85; duration: 750; easing.type: Easing.OutQuad }
                    NumberAnimation { from: 1.85; to: 0.9; duration: 750; easing.type: Easing.InQuad }
                }
                SequentialAnimation on opacity {
                    running: root.isAnimated
                    loops: Animation.Infinite
                    NumberAnimation { from: 0.55; to: 0.05; duration: 750 }
                    NumberAnimation { from: 0.05; to: 0.55; duration: 750 }
                }
            }

            Rectangle {
                anchors.centerIn: parent
                width: 7
                height: 7
                radius: 3.5
                color: root.fgColor
            }
        }

        Text {
            text: {
                if (root.status === 5) return "Stopping…"
                if (root.status === 3) return "Waking…"
                if (root.status === 1) return "Checking…"
                if (root.status === 2 && root.latencyMs > 0)
                    return root.statusText + " · " + root.latencyMs + " ms"
                return root.statusText
            }
            color: root.fgColor
            font.pixelSize: 12
            font.weight: Font.DemiBold
        }
    }
}
