import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import WakeOn

Dialog {
    id: dlg

    property var controller: null
    property string editingDeviceId: ""
    property bool showAdvanced: false
    property bool showArpDrawer: false
    property var arpNeighbors: []
    property string errorMessage: ""

    readonly property bool isEditMode: editingDeviceId.length > 0

    // Form state properties
    property string selectedCategory: "desktop"
    property bool pinFavorite: false

    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(540, (parent ? parent.width : 800) - 36)
    padding: 0
    closePolicy: Popup.CloseOnEscape

    function openForCreate() {
        editingDeviceId = ""
        nameInput.text = ""
        macInput.text = ""
        hostInput.text = ""
        broadcastInput.text = controller ? controller.defaultBroadcast : "255.255.255.255"
        wolPortInput.text = controller ? controller.defaultWolPort.toString() : "9"
        probePortInput.text = "0"
        secureOnInput.text = ""
        notesInput.text = ""
        selectedCategory = "desktop"
        pinFavorite = false
        showAdvanced = false
        showArpDrawer = false
        errorMessage = ""
        open()
        nameInput.forceActiveFocus()
    }

    function openForEdit(deviceMap) {
        editingDeviceId = deviceMap.deviceId || ""
        nameInput.text = deviceMap.name || ""
        macInput.text = deviceMap.macAddress || ""
        hostInput.text = deviceMap.host || ""
        broadcastInput.text = deviceMap.broadcastAddress || "255.255.255.255"
        wolPortInput.text = (deviceMap.wolPort !== undefined ? deviceMap.wolPort : 9).toString()
        probePortInput.text = (deviceMap.probePort !== undefined ? deviceMap.probePort : 0).toString()
        secureOnInput.text = deviceMap.secureOnPassword || ""
        notesInput.text = deviceMap.notes || ""
        selectedCategory = deviceMap.category || "desktop"
        pinFavorite = Boolean(deviceMap.favorite)
        showAdvanced = (broadcastInput.text !== "255.255.255.255"
                        || wolPortInput.text !== "9"
                        || probePortInput.text !== "0"
                        || secureOnInput.text.length > 0)
        showArpDrawer = false
        errorMessage = ""
        open()
        nameInput.forceActiveFocus()
    }

    function submitForm() {
        if (!controller)
            return

        const res = controller.saveDevice({
            deviceId: editingDeviceId,
            name: nameInput.text,
            macAddress: macInput.text,
            host: hostInput.text,
            broadcastAddress: broadcastInput.text,
            wolPort: parseInt(wolPortInput.text || "9", 10),
            probePort: parseInt(probePortInput.text || "0", 10),
            secureOnPassword: secureOnInput.text,
            category: selectedCategory,
            notes: notesInput.text,
            favorite: pinFavorite
        })

        if (res.ok) {
            close()
        } else {
            errorMessage = res.error || "Please check the entered fields."
        }
    }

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
        spacing: 0

        // Dialog Header
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 62
            color: "transparent"

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 24
                anchors.rightMargin: 20

                ColumnLayout {
                    spacing: 2
                    Text {
                        text: dlg.isEditMode ? "Edit Device" : "Add New Device"
                        color: Theme.textPrimary
                        font.pixelSize: 18
                        font.weight: Font.Bold
                    }
                    Text {
                        text: "Configure MAC address for Wake-on-LAN and IP/host for status checks"
                        color: Theme.textSecondary
                        font.pixelSize: 12
                    }
                }

                Item { Layout.fillWidth: true }

                Button {
                    id: discoverBtn
                    visible: !dlg.isEditMode
                    implicitHeight: 32
                    implicitWidth: discoverText.implicitWidth + 24
                    hoverEnabled: true
                    onClicked: {
                        if (!dlg.showArpDrawer && dlg.controller) {
                            dlg.arpNeighbors = dlg.controller.scanLanNeighbors()
                        }
                        dlg.showArpDrawer = !dlg.showArpDrawer
                    }

                    background: Rectangle {
                        radius: Theme.radiusSm
                        color: discoverBtn.hovered ? Theme.accentSoft : Theme.bgChip
                        border.width: 1
                        border.color: dlg.showArpDrawer ? Theme.accent : Theme.borderSubtle
                    }

                    contentItem: Text {
                        id: discoverText
                        text: dlg.showArpDrawer ? "Hide LAN List" : "Pick from LAN"
                        color: Theme.accent
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }

            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: 1
                color: Theme.borderSubtle
            }
        }

        // Scrollable Body
        ScrollView {
            Layout.fillWidth: true
            Layout.maximumHeight: 470
            clip: true
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

            ColumnLayout {
                width: dlg.width
                spacing: 14

                Item { height: 4 }

                // Optional ARP Neighbor Quick-Picker Drawer
                Rectangle {
                    visible: dlg.showArpDrawer
                    Layout.fillWidth: true
                    Layout.leftMargin: 24
                    Layout.rightMargin: 24
                    implicitHeight: arpCol.implicitHeight + 20
                    radius: Theme.radiusMd
                    color: Theme.bgInput
                    border.width: 1
                    border.color: Theme.borderSubtle

                    ColumnLayout {
                        id: arpCol
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 6

                        Text {
                            text: dlg.arpNeighbors.length > 0
                                  ? "Discovered LAN Neighbors (click to autofill IP & MAC):"
                                  : "No active LAN neighbors currently in OS ARP cache."
                            color: Theme.textSecondary
                            font.pixelSize: 12
                            font.weight: Font.Medium
                        }

                        Repeater {
                            model: dlg.arpNeighbors
                            delegate: Rectangle {
                                required property var modelData
                                Layout.fillWidth: true
                                implicitHeight: 30
                                radius: 6
                                color: arpItemArea.containsMouse ? Theme.bgSurfaceHover : "transparent"

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 8
                                    anchors.rightMargin: 8
                                    spacing: 10

                                    Text {
                                        text: modelData.ipAddress
                                        color: Theme.textPrimary
                                        font.family: Theme.monoFont
                                        font.pixelSize: 12
                                        Layout.preferredWidth: 125
                                    }
                                    Text {
                                        text: modelData.macAddress
                                        color: Theme.accent
                                        font.family: Theme.monoFont
                                        font.pixelSize: 12
                                    }
                                    Item { Layout.fillWidth: true }
                                    Text {
                                        text: modelData.interfaceName || ""
                                        color: Theme.textMuted
                                        font.pixelSize: 11
                                    }
                                }

                                MouseArea {
                                    id: arpItemArea
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        hostInput.text = modelData.ipAddress
                                        macInput.text = modelData.macAddress
                                        if (modelData.suggestedBroadcast)
                                            broadcastInput.text = modelData.suggestedBroadcast
                                        if (nameInput.text.trim().length === 0)
                                            nameInput.text = "Host " + modelData.ipAddress
                                        dlg.showArpDrawer = false
                                    }
                                }
                            }
                        }
                    }
                }

                // Error Banner
                Rectangle {
                    visible: dlg.errorMessage.length > 0
                    Layout.fillWidth: true
                    Layout.leftMargin: 24
                    Layout.rightMargin: 24
                    implicitHeight: errLabel.implicitHeight + 18
                    radius: Theme.radiusSm
                    color: Theme.dangerSoft
                    border.width: 1
                    border.color: Qt.alpha(Theme.danger, 0.5)

                    Text {
                        id: errLabel
                        anchors.fill: parent
                        anchors.margins: 9
                        text: dlg.errorMessage
                        color: Theme.danger
                        font.pixelSize: 12
                        wrapMode: Text.WordWrap
                    }
                }

                // Device Name
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 24
                    Layout.rightMargin: 24
                    spacing: 5

                    Text {
                        text: "Device Name *"
                        color: Theme.textSecondary
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                    }

                    TextField {
                        id: nameInput
                        objectName: "deviceNameInput"
                        Layout.fillWidth: true
                        implicitHeight: 38
                        placeholderText: "e.g. Office Workstation, Gaming PC, Home NAS"
                        placeholderTextColor: Theme.textMuted
                        color: Theme.textPrimary
                        font.pixelSize: 13
                        selectByMouse: true
                        onAccepted: macInput.forceActiveFocus()

                        background: Rectangle {
                            radius: Theme.radiusSm
                            color: Theme.bgInput
                            border.width: nameInput.activeFocus ? 1.5 : 1
                            border.color: nameInput.activeFocus ? Theme.borderFocus : Theme.borderSubtle
                        }
                    }
                }

                // Category Selector Pills
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 24
                    Layout.rightMargin: 24
                    spacing: 6

                    Text {
                        text: "Device Type"
                        color: Theme.textSecondary
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Repeater {
                            model: [
                                { key: "desktop", label: "Desktop" },
                                { key: "laptop",  label: "Laptop" },
                                { key: "server",  label: "Server" },
                                { key: "nas",     label: "NAS" },
                                { key: "media",   label: "Media" }
                            ]

                            delegate: Rectangle {
                                required property var modelData
                                readonly property bool isSelected: dlg.selectedCategory === modelData.key
                                Layout.fillWidth: true
                                implicitHeight: 32
                                radius: Theme.radiusSm
                                color: isSelected ? Theme.accentSoft : Theme.bgInput
                                border.width: 1
                                border.color: isSelected ? Theme.accent : Theme.borderSubtle

                                Text {
                                    anchors.centerIn: parent
                                    text: modelData.label
                                    color: parent.isSelected ? Theme.accent : Theme.textSecondary
                                    font.pixelSize: 12
                                    font.weight: parent.isSelected ? Font.DemiBold : Font.Normal
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: dlg.selectedCategory = modelData.key
                                }
                            }
                        }
                    }
                }

                // MAC Address + IP/Hostname side-by-side
                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 24
                    Layout.rightMargin: 24
                    spacing: 12

                    // MAC Address
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        spacing: 5

                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: "MAC Address *"
                                color: Theme.textSecondary
                                font.pixelSize: 12
                                font.weight: Font.DemiBold
                            }
                            Item { Layout.fillWidth: true }
                            Text {
                                visible: macInput.text.trim().length > 0
                                readonly property bool valid: dlg.controller
                                                              ? dlg.controller.isValidMac(macInput.text)
                                                              : false
                                text: valid ? "✓ Valid" : "Invalid format"
                                color: valid ? Theme.online : Theme.waking
                                font.pixelSize: 11
                                font.weight: Font.DemiBold
                            }
                        }

                        TextField {
                            id: macInput
                            objectName: "deviceMacInput"
                            Layout.fillWidth: true
                            implicitHeight: 38
                            placeholderText: "AA:BB:CC:DD:EE:FF"
                            placeholderTextColor: Theme.textMuted
                            color: Theme.textPrimary
                            font.family: Theme.monoFont
                            font.pixelSize: 13
                            selectByMouse: true
                            onEditingFinished: {
                                if (dlg.controller && dlg.controller.isValidMac(text)) {
                                    text = dlg.controller.normalizeMac(text)
                                }
                            }
                            onAccepted: hostInput.forceActiveFocus()

                            background: Rectangle {
                                radius: Theme.radiusSm
                                color: Theme.bgInput
                                border.width: macInput.activeFocus ? 1.5 : 1
                                border.color: macInput.activeFocus ? Theme.borderFocus : Theme.borderSubtle
                            }
                        }
                    }

                    // IP Address or Hostname
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        spacing: 5

                        Text {
                            text: "IP Address or Hostname *"
                            color: Theme.textSecondary
                            font.pixelSize: 12
                            font.weight: Font.DemiBold
                        }

                        TextField {
                            id: hostInput
                            objectName: "deviceHostInput"
                            Layout.fillWidth: true
                            implicitHeight: 38
                            placeholderText: "192.168.1.50 or pc.local"
                            placeholderTextColor: Theme.textMuted
                            color: Theme.textPrimary
                            font.family: Theme.monoFont
                            font.pixelSize: 13
                            selectByMouse: true
                            onAccepted: dlg.submitForm()

                            background: Rectangle {
                                radius: Theme.radiusSm
                                color: Theme.bgInput
                                border.width: hostInput.activeFocus ? 1.5 : 1
                                border.color: hostInput.activeFocus ? Theme.borderFocus : Theme.borderSubtle
                            }
                        }
                    }
                }

                // Notes + Favorite row
                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 24
                    Layout.rightMargin: 24
                    spacing: 12

                    TextField {
                        id: notesInput
                        Layout.fillWidth: true
                        implicitHeight: 36
                        placeholderText: "Optional note (e.g. Bedroom Ethernet, Main Server)"
                        placeholderTextColor: Theme.textMuted
                        color: Theme.textPrimary
                        font.pixelSize: 12
                        selectByMouse: true

                        background: Rectangle {
                            radius: Theme.radiusSm
                            color: Theme.bgInput
                            border.width: notesInput.activeFocus ? 1.5 : 1
                            border.color: notesInput.activeFocus ? Theme.borderFocus : Theme.borderSubtle
                        }
                    }

                    Rectangle {
                        implicitHeight: 36
                        implicitWidth: favToggleRow.implicitWidth + 20
                        radius: Theme.radiusSm
                        color: dlg.pinFavorite ? Qt.alpha(Theme.favorite, 0.16) : Theme.bgInput
                        border.width: 1
                        border.color: dlg.pinFavorite ? Theme.favorite : Theme.borderSubtle

                        RowLayout {
                            id: favToggleRow
                            anchors.centerIn: parent
                            spacing: 6
                            Text {
                                text: dlg.pinFavorite ? "★" : "☆"
                                color: dlg.pinFavorite ? Theme.favorite : Theme.textMuted
                                font.pixelSize: 14
                            }
                            Text {
                                text: "Pin"
                                color: Theme.textPrimary
                                font.pixelSize: 12
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: dlg.pinFavorite = !dlg.pinFavorite
                        }
                    }
                }

                // Collapsible Advanced Toggle
                Rectangle {
                    Layout.fillWidth: true
                    Layout.leftMargin: 24
                    Layout.rightMargin: 24
                    implicitHeight: 30
                    color: "transparent"

                    RowLayout {
                        anchors.fill: parent
                        spacing: 6

                        Text {
                            text: (dlg.showAdvanced ? "▾ " : "▸ ") + "Advanced WoL & Probing Options"
                            color: Theme.accent
                            font.pixelSize: 12
                            font.weight: Font.DemiBold
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            height: 1
                            color: Theme.borderSubtle
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: dlg.showAdvanced = !dlg.showAdvanced
                    }
                }

                // Advanced Fields Grid
                GridLayout {
                    visible: dlg.showAdvanced
                    Layout.fillWidth: true
                    Layout.leftMargin: 24
                    Layout.rightMargin: 24
                    columns: 2
                    columnSpacing: 12
                    rowSpacing: 10

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Text {
                            text: "Broadcast IP"
                            color: Theme.textSecondary
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                        }
                        TextField {
                            id: broadcastInput
                            Layout.fillWidth: true
                            implicitHeight: 34
                            placeholderText: "255.255.255.255"
                            placeholderTextColor: Theme.textMuted
                            color: Theme.textPrimary
                            font.family: Theme.monoFont
                            font.pixelSize: 12
                            selectByMouse: true
                            background: Rectangle {
                                radius: Theme.radiusSm
                                color: Theme.bgInput
                                border.width: 1
                                border.color: broadcastInput.activeFocus ? Theme.borderFocus : Theme.borderSubtle
                            }
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Text {
                            text: "WoL UDP Port"
                            color: Theme.textSecondary
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                        }
                        TextField {
                            id: wolPortInput
                            Layout.fillWidth: true
                            implicitHeight: 34
                            placeholderText: "9"
                            placeholderTextColor: Theme.textMuted
                            color: Theme.textPrimary
                            font.family: Theme.monoFont
                            font.pixelSize: 12
                            validator: IntValidator { bottom: 1; top: 65535 }
                            selectByMouse: true
                            background: Rectangle {
                                radius: Theme.radiusSm
                                color: Theme.bgInput
                                border.width: 1
                                border.color: wolPortInput.activeFocus ? Theme.borderFocus : Theme.borderSubtle
                            }
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Text {
                            text: "Status TCP Port (0 = Auto ICMP/TCP)"
                            color: Theme.textSecondary
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                        }
                        TextField {
                            id: probePortInput
                            Layout.fillWidth: true
                            implicitHeight: 34
                            placeholderText: "0"
                            placeholderTextColor: Theme.textMuted
                            color: Theme.textPrimary
                            font.family: Theme.monoFont
                            font.pixelSize: 12
                            validator: IntValidator { bottom: 0; top: 65535 }
                            selectByMouse: true
                            background: Rectangle {
                                radius: Theme.radiusSm
                                color: Theme.bgInput
                                border.width: 1
                                border.color: probePortInput.activeFocus ? Theme.borderFocus : Theme.borderSubtle
                            }
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Text {
                            text: "SecureOn Password (optional hex)"
                            color: Theme.textSecondary
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                        }
                        TextField {
                            id: secureOnInput
                            Layout.fillWidth: true
                            implicitHeight: 34
                            placeholderText: "None"
                            placeholderTextColor: Theme.textMuted
                            color: Theme.textPrimary
                            font.family: Theme.monoFont
                            font.pixelSize: 12
                            selectByMouse: true
                            background: Rectangle {
                                radius: Theme.radiusSm
                                color: Theme.bgInput
                                border.width: 1
                                border.color: secureOnInput.activeFocus ? Theme.borderFocus : Theme.borderSubtle
                            }
                        }
                    }
                }

                Item { height: 6 }
            }
        }

        // Dialog Footer
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 62
            color: "transparent"

            Rectangle {
                anchors.top: parent.top
                width: parent.width
                height: 1
                color: Theme.borderSubtle
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 24
                anchors.rightMargin: 24
                spacing: 10

                Item { Layout.fillWidth: true }

                Button {
                    id: cancelBtn
                    implicitHeight: 38
                    implicitWidth: 96
                    hoverEnabled: true
                    onClicked: dlg.close()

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
                        font.weight: Font.Medium
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                Button {
                    id: saveBtn
                    objectName: "saveDeviceButton"
                    implicitHeight: 38
                    implicitWidth: 132
                    hoverEnabled: true
                    onClicked: dlg.submitForm()

                    background: Rectangle {
                        radius: Theme.radiusSm
                        color: saveBtn.hovered ? Theme.accentHover : Theme.accent
                    }
                    contentItem: Text {
                        text: dlg.isEditMode ? "Save Changes" : "Add Device"
                        color: Theme.textOnAccent
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }
        }
    }
}
