import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import WakeOn

Dialog {
    id: dlg

    property var controller: null
    property string editingDeviceId: ""
    property bool showAdvanced: false
    property bool showCustomPowerCommands: false
    property bool showArpDrawer: false
    property var arpNeighbors: []
    property string errorMessage: ""

    // Form state properties
    property string selectedCategory: "desktop"
    property bool pinFavorite: false
    property bool sshEnabledState: false
    property string selectedTargetOs: "linux"

    // Live SSH test feedback inside dialog
    property bool testingSsh: false
    property bool sshTestSuccess: false
    property string sshTestMessage: ""

    readonly property bool isEditMode: editingDeviceId.length > 0

    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(560, (parent ? parent.width : 800) - 36)
    padding: 0
    closePolicy: Popup.CloseOnEscape

    Connections {
        target: dlg.controller
        enabled: dlg.visible
        function onSshTestFinished(success, message) {
            dlg.testingSsh = false
            dlg.sshTestSuccess = success
            dlg.sshTestMessage = message
        }
    }

    FileDialog {
        id: sshKeyFileDialog
        title: "Select SSH Private Key"
        fileMode: FileDialog.OpenFile
        nameFilters: ["All files (*)"]
        onAccepted: {
            if (dlg.controller) {
                sshKeyInput.text = dlg.controller.urlToLocalPath(selectedFile)
            }
        }
    }

    function resetTransientMessages() {
        errorMessage = ""
        testingSsh = false
        sshTestSuccess = false
        sshTestMessage = ""
    }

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

        sshEnabledState = false
        selectedTargetOs = "linux"
        sshUserInput.text = ""
        sshPortInput.text = "22"
        sshKeyInput.text = ""
        customShutdownInput.text = ""
        customSleepInput.text = ""
        customRebootInput.text = ""
        showCustomPowerCommands = false

        showAdvanced = false
        showArpDrawer = false
        resetTransientMessages()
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

        sshEnabledState = Boolean(deviceMap.sshEnabled)
        selectedTargetOs = deviceMap.targetOs || "linux"
        sshUserInput.text = deviceMap.sshUser || ""
        sshPortInput.text = (deviceMap.sshPort !== undefined ? deviceMap.sshPort : 22).toString()
        sshKeyInput.text = deviceMap.sshKeyPath || ""
        customShutdownInput.text = deviceMap.customShutdownCommand || ""
        customSleepInput.text = deviceMap.customSleepCommand || ""
        customRebootInput.text = deviceMap.customRebootCommand || ""
        showCustomPowerCommands = (customShutdownInput.text.length > 0
                                   || customSleepInput.text.length > 0
                                   || customRebootInput.text.length > 0)

        showAdvanced = (broadcastInput.text !== "255.255.255.255"
                        || wolPortInput.text !== "9"
                        || probePortInput.text !== "0"
                        || secureOnInput.text.length > 0)
        showArpDrawer = false
        resetTransientMessages()
        open()
        nameInput.forceActiveFocus()
    }

    function openForConfigureSsh(deviceMap) {
        openForEdit(deviceMap)
        sshEnabledState = true
        sshUserInput.forceActiveFocus()
    }

    function runSshTest() {
        if (!controller)
            return
        testingSsh = true
        sshTestMessage = ""
        controller.testSshConnection({
            host: hostInput.text,
            sshPort: parseInt(sshPortInput.text || "22", 10),
            sshUser: sshUserInput.text,
            sshKeyPath: sshKeyInput.text
        })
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
            favorite: pinFavorite,
            sshEnabled: sshEnabledState,
            targetOs: selectedTargetOs,
            sshUser: sshUserInput.text,
            sshPort: parseInt(sshPortInput.text || "22", 10),
            sshKeyPath: sshKeyInput.text,
            customShutdownCommand: customShutdownInput.text,
            customSleepCommand: customSleepInput.text,
            customRebootCommand: customRebootInput.text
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
                        text: "Configure Wake-on-LAN, online status checks, and optional SSH power control"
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
            Layout.maximumHeight: 500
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
                            onAccepted: {
                                if (!dlg.sshEnabledState)
                                    dlg.submitForm()
                                else
                                    sshUserInput.forceActiveFocus()
                            }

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

                // =========================================================================
                // Remote Power Control (SSH: Power Off, Sleep, Reboot)
                // =========================================================================
                Rectangle {
                    Layout.fillWidth: true
                    Layout.leftMargin: 24
                    Layout.rightMargin: 24
                    implicitHeight: sshCol.implicitHeight + 24
                    radius: Theme.radiusMd
                    color: Theme.bgSurfaceElevated
                    border.width: 1
                    border.color: dlg.sshEnabledState ? Qt.alpha(Theme.accent, 0.45) : Theme.borderSubtle

                    ColumnLayout {
                        id: sshCol
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 10

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Text {
                                    text: "Remote Power Off / Sleep / Reboot (SSH)"
                                    color: Theme.textPrimary
                                    font.pixelSize: 13
                                    font.weight: Font.DemiBold
                                }
                                Text {
                                    text: "Control power when Online using SSH key authentication"
                                    color: Theme.textMuted
                                    font.pixelSize: 11
                                }
                            }

                            Switch {
                                id: sshSwitch
                                objectName: "sshEnableSwitch"
                                checked: dlg.sshEnabledState
                                onToggled: dlg.sshEnabledState = checked
                            }
                        }

                        ColumnLayout {
                            visible: dlg.sshEnabledState
                            Layout.fillWidth: true
                            spacing: 10

                            // Target OS Pills (Linux vs Windows 10/11 OpenSSH)
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                Text {
                                    text: "Target OS:"
                                    color: Theme.textSecondary
                                    font.pixelSize: 12
                                    font.weight: Font.Medium
                                }

                                Repeater {
                                    model: [
                                        { key: "linux",   label: "Linux / macOS" },
                                        { key: "windows", label: "Windows 10 / 11" }
                                    ]

                                    delegate: Rectangle {
                                        required property var modelData
                                        readonly property bool activeOs: dlg.selectedTargetOs === modelData.key
                                        Layout.fillWidth: true
                                        implicitHeight: 30
                                        radius: Theme.radiusSm
                                        color: activeOs ? Theme.accentSoft : Theme.bgInput
                                        border.width: 1
                                        border.color: activeOs ? Theme.accent : Theme.borderSubtle

                                        Text {
                                            anchors.centerIn: parent
                                            text: modelData.label
                                            color: parent.activeOs ? Theme.accent : Theme.textSecondary
                                            font.pixelSize: 12
                                            font.weight: parent.activeOs ? Font.DemiBold : Font.Normal
                                        }

                                        MouseArea {
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: dlg.selectedTargetOs = modelData.key
                                        }
                                    }
                                }
                            }

                            // SSH Username + SSH Port
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 4
                                    Text {
                                        text: "SSH Username *"
                                        color: Theme.textSecondary
                                        font.pixelSize: 11
                                        font.weight: Font.DemiBold
                                    }
                                    TextField {
                                        id: sshUserInput
                                        objectName: "sshUserInput"
                                        Layout.fillWidth: true
                                        implicitHeight: 34
                                        placeholderText: "e.g. ubuntu or administrator"
                                        placeholderTextColor: Theme.textMuted
                                        color: Theme.textPrimary
                                        font.family: Theme.monoFont
                                        font.pixelSize: 12
                                        selectByMouse: true
                                        background: Rectangle {
                                            radius: Theme.radiusSm
                                            color: Theme.bgInput
                                            border.width: 1
                                            border.color: sshUserInput.activeFocus ? Theme.borderFocus : Theme.borderSubtle
                                        }
                                    }
                                }

                                ColumnLayout {
                                    Layout.preferredWidth: 100
                                    spacing: 4
                                    Text {
                                        text: "SSH Port"
                                        color: Theme.textSecondary
                                        font.pixelSize: 11
                                        font.weight: Font.DemiBold
                                    }
                                    TextField {
                                        id: sshPortInput
                                        Layout.fillWidth: true
                                        implicitHeight: 34
                                        placeholderText: "22"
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
                                            border.color: sshPortInput.activeFocus ? Theme.borderFocus : Theme.borderSubtle
                                        }
                                    }
                                }
                            }

                            // SSH Key Path + Browse + Test SSH Button
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 4

                                Text {
                                    text: "SSH Private Key (optional — leave blank for default ~/.ssh key or ssh-agent)"
                                    color: Theme.textSecondary
                                    font.pixelSize: 11
                                    font.weight: Font.DemiBold
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8

                                    TextField {
                                        id: sshKeyInput
                                        Layout.fillWidth: true
                                        implicitHeight: 34
                                        placeholderText: "~/.ssh/id_ed25519 (or automatic)"
                                        placeholderTextColor: Theme.textMuted
                                        color: Theme.textPrimary
                                        font.family: Theme.monoFont
                                        font.pixelSize: 12
                                        selectByMouse: true
                                        background: Rectangle {
                                            radius: Theme.radiusSm
                                            color: Theme.bgInput
                                            border.width: 1
                                            border.color: sshKeyInput.activeFocus ? Theme.borderFocus : Theme.borderSubtle
                                        }
                                    }

                                    Button {
                                        id: browseKeyBtn
                                        implicitHeight: 34
                                        implicitWidth: 74
                                        hoverEnabled: true
                                        onClicked: sshKeyFileDialog.open()

                                        background: Rectangle {
                                            radius: Theme.radiusSm
                                            color: browseKeyBtn.hovered ? Theme.bgSurfaceHover : Theme.bgChip
                                            border.width: 1
                                            border.color: Theme.borderSubtle
                                        }
                                        contentItem: Text {
                                            text: "Browse…"
                                            color: Theme.textPrimary
                                            font.pixelSize: 12
                                            horizontalAlignment: Text.AlignHCenter
                                            verticalAlignment: Text.AlignVCenter
                                        }
                                    }

                                    Button {
                                        id: testSshBtn
                                        implicitHeight: 34
                                        implicitWidth: 88
                                        enabled: !dlg.testingSsh
                                        hoverEnabled: true
                                        onClicked: dlg.runSshTest()

                                        background: Rectangle {
                                            radius: Theme.radiusSm
                                            color: testSshBtn.hovered ? Theme.accentSoft : Theme.bgChip
                                            border.width: 1
                                            border.color: Theme.accent
                                        }
                                        contentItem: Text {
                                            text: dlg.testingSsh ? "Testing…" : "Test SSH"
                                            color: Theme.accent
                                            font.pixelSize: 12
                                            font.weight: Font.DemiBold
                                            horizontalAlignment: Text.AlignHCenter
                                            verticalAlignment: Text.AlignVCenter
                                        }
                                    }
                                }
                            }

                            // Inline SSH Test Result Banner
                            Rectangle {
                                visible: dlg.sshTestMessage.length > 0
                                Layout.fillWidth: true
                                implicitHeight: sshTestText.implicitHeight + 14
                                radius: Theme.radiusSm
                                color: dlg.sshTestSuccess ? Theme.onlineSoft : Theme.wakingSoft
                                border.width: 1
                                border.color: Qt.alpha(dlg.sshTestSuccess ? Theme.online : Theme.waking, 0.45)

                                Text {
                                    id: sshTestText
                                    anchors.fill: parent
                                    anchors.margins: 7
                                    text: (dlg.sshTestSuccess ? "✓ " : "⚠ ") + dlg.sshTestMessage
                                    color: dlg.sshTestSuccess ? Theme.online : Theme.waking
                                    font.pixelSize: 11
                                    wrapMode: Text.WordWrap
                                }
                            }

                            // Optional Custom Power Command Overrides
                            Text {
                                text: (dlg.showCustomPowerCommands ? "▾ " : "▸ ") + "Custom Power Commands (Optional)"
                                color: Theme.accent
                                font.pixelSize: 11
                                font.weight: Font.DemiBold

                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: dlg.showCustomPowerCommands = !dlg.showCustomPowerCommands
                                }
                            }

                            ColumnLayout {
                                visible: dlg.showCustomPowerCommands
                                Layout.fillWidth: true
                                spacing: 6

                                TextField {
                                    id: customShutdownInput
                                    Layout.fillWidth: true
                                    implicitHeight: 32
                                    placeholderText: "Power Off: " + (dlg.controller ? dlg.controller.defaultPowerCommand("poweroff", dlg.selectedTargetOs) : "")
                                    placeholderTextColor: Theme.textMuted
                                    color: Theme.textPrimary
                                    font.family: Theme.monoFont
                                    font.pixelSize: 11
                                    selectByMouse: true
                                    background: Rectangle {
                                        radius: Theme.radiusSm
                                        color: Theme.bgInput
                                        border.width: 1
                                        border.color: customShutdownInput.activeFocus ? Theme.borderFocus : Theme.borderSubtle
                                    }
                                }

                                TextField {
                                    id: customSleepInput
                                    Layout.fillWidth: true
                                    implicitHeight: 32
                                    placeholderText: "Sleep: " + (dlg.controller ? dlg.controller.defaultPowerCommand("sleep", dlg.selectedTargetOs) : "")
                                    placeholderTextColor: Theme.textMuted
                                    color: Theme.textPrimary
                                    font.family: Theme.monoFont
                                    font.pixelSize: 11
                                    selectByMouse: true
                                    background: Rectangle {
                                        radius: Theme.radiusSm
                                        color: Theme.bgInput
                                        border.width: 1
                                        border.color: customSleepInput.activeFocus ? Theme.borderFocus : Theme.borderSubtle
                                    }
                                }

                                TextField {
                                    id: customRebootInput
                                    Layout.fillWidth: true
                                    implicitHeight: 32
                                    placeholderText: "Reboot: " + (dlg.controller ? dlg.controller.defaultPowerCommand("reboot", dlg.selectedTargetOs) : "")
                                    placeholderTextColor: Theme.textMuted
                                    color: Theme.textPrimary
                                    font.family: Theme.monoFont
                                    font.pixelSize: 11
                                    selectByMouse: true
                                    background: Rectangle {
                                        radius: Theme.radiusSm
                                        color: Theme.bgInput
                                        border.width: 1
                                        border.color: customRebootInput.activeFocus ? Theme.borderFocus : Theme.borderSubtle
                                    }
                                }
                            }
                        }
                    }
                }

                // Collapsible Advanced WoL & Probing Toggle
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
