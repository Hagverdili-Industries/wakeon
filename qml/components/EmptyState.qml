import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import WakeOn

Item {
    id: root

    property bool hasAnyDevices: false
    signal addDeviceRequested()
    signal clearFiltersRequested()

    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(420, parent.width - 48)
        spacing: 14

        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            width: 72
            height: 72
            radius: 22
            color: Theme.accentSoft
            border.width: 1
            border.color: Qt.alpha(Theme.accent, 0.35)

            Canvas {
                anchors.centerIn: parent
                width: 34
                height: 34
                property color col: Theme.accent
                onColChanged: requestPaint()
                onPaint: {
                    const ctx = getContext("2d")
                    ctx.reset()
                    ctx.strokeStyle = col
                    ctx.lineWidth = 2.6
                    ctx.lineCap = "round"
                    ctx.beginPath()
                    ctx.arc(17, 19, 11, -Math.PI * 0.28, Math.PI * 1.28, false)
                    ctx.stroke()
                    ctx.beginPath()
                    ctx.moveTo(17, 6)
                    ctx.lineTo(17, 18)
                    ctx.stroke()
                }
            }
        }

        Text {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: root.hasAnyDevices ? "No Matching Devices" : "No Devices Saved Yet"
            color: Theme.textPrimary
            font.pixelSize: 20
            font.weight: Font.Bold
        }

        Text {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: root.hasAnyDevices
                  ? "No saved devices match your current search or status filter."
                  : "Add computers, servers, or NAS devices on your network. WakeOn remembers them across restarts, checks if they're Online or Offline when opened, and wakes them with a single click."
            color: Theme.textSecondary
            font.pixelSize: 13
            lineHeight: 1.35
        }

        Item { height: 4 }

        Button {
            id: ctaBtn
            objectName: "emptyStateActionButton"
            Layout.alignment: Qt.AlignHCenter
            implicitHeight: 40
            implicitWidth: 168
            hoverEnabled: true
            onClicked: {
                if (root.hasAnyDevices)
                    root.clearFiltersRequested()
                else
                    root.addDeviceRequested()
            }

            background: Rectangle {
                radius: Theme.radiusSm
                color: ctaBtn.hovered ? Theme.accentHover : Theme.accent
            }

            contentItem: Text {
                text: root.hasAnyDevices ? "Clear Filters" : "+ Add First Device"
                color: Theme.textOnAccent
                font.pixelSize: 13
                font.weight: Font.DemiBold
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
        }
    }
}
