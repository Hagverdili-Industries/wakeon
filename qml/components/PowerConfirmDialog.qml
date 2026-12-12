import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import WakeOn

Dialog {
    id: powerDlg

    property string targetDeviceId: ""
    property string targetDeviceName: ""
    property string actionType: "poweroff" // "poweroff", "sleep", "reboot"

    signal confirmed(string deviceId, string actionType)

    function promptAction(id, deviceName, action) {
        targetDeviceId = id
        targetDeviceName = deviceName
        actionType = action || "poweroff"
        open()
    }

    readonly property string actionTitle: {
        if (actionType === "sleep") return "Put Device to Sleep?"
        if (actionType === "reboot") return "Reboot Device?"
        return "Power Off Device?"
    }

    readonly property string actionDescription: {
        if (actionType === "sleep") {
            return "Suspend \"" + targetDeviceName + "\" over SSH? It will enter low-power sleep and can be woken back up anytime with WakeOn."
        }
        if (actionType === "reboot") {
            return "Restart \"" + targetDeviceName + "\" over SSH? WakeOn will monitor its status until it comes back Online."
        }
        return "Shut down \"" + targetDeviceName + "\" over SSH? Make sure any unsaved work on that machine has been saved first."
    }

    readonly property string confirmLabel: {
        if (actionType === "sleep") return "Put to Sleep"
        if (actionType === "reboot") return "Reboot Now"
        return "Power Off"
    }

    readonly property color confirmColor: {
        if (actionType === "sleep") return Theme.accent
        if (actionType === "reboot") return Theme.waking
        return Theme.danger
    }

    modal: true
    anchors.centerIn: Overlay.overlay
    width: 430
    padding: 24
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    Overlay.modal: Rectangle {
        color: Theme.bgOverlay
    }

    background: Rectangle {
        radius: Theme.radiusLg
        color: Theme.bgSurface
        border.width: 1
        border.color: Theme.borderStrong
    }

    contentItem: ColumnLayout {
        spacing: 16

        Text {
            text: powerDlg.actionTitle
            color: Theme.textPrimary
            font.pixelSize: 18
            font.weight: Font.Bold
        }

        Text {
            Layout.fillWidth: true
            text: powerDlg.actionDescription
            color: Theme.textSecondary
            font.pixelSize: 13
            wrapMode: Text.WordWrap
            lineHeight: 1.3
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Item { Layout.fillWidth: true }

            Button {
                id: cancelBtn
                implicitHeight: 38
                implicitWidth: 94
                hoverEnabled: true
                onClicked: powerDlg.close()

                background: Rectangle {
                    radius: Theme.radiusSm
                    color: cancelBtn.hovered ? Theme.bgSurfaceHover : Theme.bgChip
                    border.width: 1
                    border.color: Theme.borderSubtle
                }
                contentItem: Text {
                    text: "Cancel"
                    color: Theme.textSecondary
                    font.pixelSize: 13
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }

            Button {
                id: confirmBtn
                objectName: "confirmPowerActionButton"
                implicitHeight: 38
                implicitWidth: 126
                hoverEnabled: true
                onClicked: {
                    const id = powerDlg.targetDeviceId
                    const act = powerDlg.actionType
                    powerDlg.close()
                    powerDlg.confirmed(id, act)
                }

                background: Rectangle {
                    radius: Theme.radiusSm
                    color: confirmBtn.hovered ? Qt.lighter(powerDlg.confirmColor, 1.1) : powerDlg.confirmColor
                }
                contentItem: Text {
                    text: powerDlg.confirmLabel
                    color: "#FFFFFF"
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
    }
}
