import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import WakeOn

Dialog {
    id: confirmDlg

    property string targetDeviceId: ""
    property string targetDeviceName: ""

    signal confirmed(string deviceId)

    function promptDelete(id, deviceName) {
        targetDeviceId = id
        targetDeviceName = deviceName
        open()
    }

    modal: true
    anchors.centerIn: Overlay.overlay
    width: 400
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
            text: "Remove Device?"
            color: Theme.textPrimary
            font.pixelSize: 18
            font.weight: Font.Bold
        }

        Text {
            Layout.fillWidth: true
            text: "Are you sure you want to remove \"" + confirmDlg.targetDeviceName + "\" from your saved devices?"
            color: Theme.textSecondary
            font.pixelSize: 13
            wrapMode: Text.WordWrap
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Item { Layout.fillWidth: true }

            Button {
                id: keepBtn
                implicitHeight: 36
                implicitWidth: 90
                hoverEnabled: true
                onClicked: confirmDlg.close()

                background: Rectangle {
                    radius: Theme.radiusSm
                    color: keepBtn.hovered ? Theme.bgSurfaceHover : Theme.bgChip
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
                id: removeBtn
                objectName: "confirmDeleteButton"
                implicitHeight: 36
                implicitWidth: 106
                hoverEnabled: true
                onClicked: {
                    const id = confirmDlg.targetDeviceId
                    confirmDlg.close()
                    confirmDlg.confirmed(id)
                }

                background: Rectangle {
                    radius: Theme.radiusSm
                    color: removeBtn.hovered ? Qt.lighter(Theme.danger, 1.1) : Theme.danger
                }
                contentItem: Text {
                    text: "Remove"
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
