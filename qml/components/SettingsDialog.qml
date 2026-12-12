import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import WakeOn

Dialog {
    id: settingsDlg

    required property var controller

    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(500, (parent ? parent.width : 800) - 36)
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

    FileDialog {
        id: exportFileDialog
        title: "Export Saved Devices to JSON"
        fileMode: FileDialog.SaveFile
        nameFilters: ["JSON files (*.json)"]
        defaultSuffix: "json"
        onAccepted: {
            if (settingsDlg.controller)
                settingsDlg.controller.exportDevices(selectedFile)
        }
    }

    FileDialog {
        id: importFileDialog
        title: "Import Devices from JSON"
        fileMode: FileDialog.OpenFile
        nameFilters: ["JSON files (*.json)", "All files (*)"]
        onAccepted: {
            if (settingsDlg.controller)
                settingsDlg.controller.importDevices(selectedFile)
        }
    }

    contentItem: ColumnLayout {
        spacing: 18

        RowLayout {
            Layout.fillWidth: true
            Text {
                text: "Preferences & Backup"
                color: Theme.textPrimary
                font.pixelSize: 18
                font.weight: Font.Bold
            }
            Item { Layout.fillWidth: true }
            Button {
                implicitWidth: 30
                implicitHeight: 30
                onClicked: settingsDlg.close()
                background: Rectangle {
                    radius: 6
                    color: parent.hovered ? Theme.bgSurfaceHover : "transparent"
                }
                contentItem: Text {
                    text: "✕"
                    color: Theme.textSecondary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }

        // Theme switch
        RowLayout {
            Layout.fillWidth: true
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Text {
                    text: "Dark Appearance"
                    color: Theme.textPrimary
                    font.pixelSize: 14
                    font.weight: Font.Medium
                }
                Text {
                    text: "Use sleek dark slate palette"
                    color: Theme.textMuted
                    font.pixelSize: 12
                }
            }
            Switch {
                checked: settingsDlg.controller ? settingsDlg.controller.darkMode : true
                onToggled: {
                    if (settingsDlg.controller)
                        settingsDlg.controller.darkMode = checked
                }
            }
        }

        // Auto status polling switch
        RowLayout {
            Layout.fillWidth: true
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Text {
                    text: "Automatic Online/Offline Monitoring"
                    color: Theme.textPrimary
                    font.pixelSize: 14
                    font.weight: Font.Medium
                }
                Text {
                    text: "Check all remembered devices on launch and periodically"
                    color: Theme.textMuted
                    font.pixelSize: 12
                }
            }
            Switch {
                checked: settingsDlg.controller ? settingsDlg.controller.autoRefreshEnabled : true
                onToggled: {
                    if (settingsDlg.controller)
                        settingsDlg.controller.autoRefreshEnabled = checked
                }
            }
        }

        // Poll interval
        RowLayout {
            Layout.fillWidth: true
            opacity: (settingsDlg.controller && settingsDlg.controller.autoRefreshEnabled) ? 1.0 : 0.5
            Text {
                text: "Refresh Interval (seconds)"
                color: Theme.textSecondary
                font.pixelSize: 13
                Layout.fillWidth: true
            }
            SpinBox {
                from: 5
                to: 300
                stepSize: 5
                editable: true
                value: settingsDlg.controller ? settingsDlg.controller.pollIntervalSeconds : 20
                onValueModified: {
                    if (settingsDlg.controller)
                        settingsDlg.controller.pollIntervalSeconds = value
                }
            }
        }

        // Default WoL Broadcast & Port
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 4
                Text {
                    text: "Default Broadcast Address"
                    color: Theme.textSecondary
                    font.pixelSize: 12
                }
                TextField {
                    id: defBcastField
                    Layout.fillWidth: true
                    implicitHeight: 34
                    text: settingsDlg.controller ? settingsDlg.controller.defaultBroadcast : "255.255.255.255"
                    color: Theme.textPrimary
                    font.family: Theme.monoFont
                    font.pixelSize: 12
                    selectByMouse: true
                    onEditingFinished: {
                        if (settingsDlg.controller)
                            settingsDlg.controller.defaultBroadcast = text
                    }
                    background: Rectangle {
                        radius: Theme.radiusSm
                        color: Theme.bgInput
                        border.width: 1
                        border.color: defBcastField.activeFocus ? Theme.borderFocus : Theme.borderSubtle
                    }
                }
            }

            ColumnLayout {
                Layout.preferredWidth: 120
                spacing: 4
                Text {
                    text: "Default WoL Port"
                    color: Theme.textSecondary
                    font.pixelSize: 12
                }
                TextField {
                    id: defPortField
                    Layout.fillWidth: true
                    implicitHeight: 34
                    text: settingsDlg.controller ? settingsDlg.controller.defaultWolPort.toString() : "9"
                    color: Theme.textPrimary
                    font.family: Theme.monoFont
                    font.pixelSize: 12
                    validator: IntValidator { bottom: 1; top: 65535 }
                    selectByMouse: true
                    onEditingFinished: {
                        if (settingsDlg.controller)
                            settingsDlg.controller.defaultWolPort = parseInt(text || "9", 10)
                    }
                    background: Rectangle {
                        radius: Theme.radiusSm
                        color: Theme.bgInput
                        border.width: 1
                        border.color: defPortField.activeFocus ? Theme.borderFocus : Theme.borderSubtle
                    }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: Theme.borderSubtle
        }

        // Storage info + Backup Import/Export
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 8

            Text {
                text: "Device Storage & Cross-Platform Backup"
                color: Theme.textPrimary
                font.pixelSize: 13
                font.weight: Font.DemiBold
            }

            Text {
                Layout.fillWidth: true
                text: settingsDlg.controller ? settingsDlg.controller.storageFilePath : ""
                color: Theme.textMuted
                font.family: Theme.monoFont
                font.pixelSize: 11
                elide: Text.ElideMiddle
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 10

                Button {
                    id: importBtn
                    implicitHeight: 34
                    implicitWidth: 130
                    hoverEnabled: true
                    onClicked: importFileDialog.open()

                    background: Rectangle {
                        radius: Theme.radiusSm
                        color: importBtn.hovered ? Theme.bgSurfaceHover : Theme.bgChip
                        border.width: 1
                        border.color: Theme.borderSubtle
                    }
                    contentItem: Text {
                        text: "Import JSON…"
                        color: Theme.textPrimary
                        font.pixelSize: 12
                        font.weight: Font.Medium
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                Button {
                    id: exportBtn
                    implicitHeight: 34
                    implicitWidth: 130
                    hoverEnabled: true
                    onClicked: exportFileDialog.open()

                    background: Rectangle {
                        radius: Theme.radiusSm
                        color: exportBtn.hovered ? Theme.bgSurfaceHover : Theme.bgChip
                        border.width: 1
                        border.color: Theme.borderSubtle
                    }
                    contentItem: Text {
                        text: "Export JSON…"
                        color: Theme.textPrimary
                        font.pixelSize: 12
                        font.weight: Font.Medium
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                Item { Layout.fillWidth: true }

                Button {
                    id: doneBtn
                    implicitHeight: 34
                    implicitWidth: 88
                    hoverEnabled: true
                    onClicked: settingsDlg.close()

                    background: Rectangle {
                        radius: Theme.radiusSm
                        color: doneBtn.hovered ? Theme.accentHover : Theme.accent
                    }
                    contentItem: Text {
                        text: "Done"
                        color: "#FFFFFF"
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }
        }
    }
}
