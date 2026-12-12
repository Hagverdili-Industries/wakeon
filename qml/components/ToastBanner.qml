import QtQuick
import QtQuick.Layouts
import WakeOn

Rectangle {
    id: toast

    property string message: ""
    property string kind: "info" // success, info, warning, error
    property bool showing: false

    readonly property color accentCol: {
        if (kind === "success") return Theme.online
        if (kind === "error") return Theme.danger
        if (kind === "warning") return Theme.waking
        return Theme.accent
    }

    function show(msg, toastKind) {
        message = msg
        kind = toastKind || "info"
        showing = true
        hideTimer.restart()
    }

    visible: opacity > 0.01
    opacity: showing ? 1.0 : 0.0
    implicitHeight: 44
    implicitWidth: Math.min(560, contentRow.implicitWidth + 36)
    radius: Theme.radiusMd
    color: Theme.darkMode ? "#1E293B" : "#0F172A"
    border.width: 1
    border.color: Qt.alpha(accentCol, 0.55)

    Behavior on opacity {
        NumberAnimation { duration: 180; easing.type: Easing.OutCubic }
    }

    Timer {
        id: hideTimer
        interval: 3800
        onTriggered: toast.showing = false
    }

    RowLayout {
        id: contentRow
        anchors.centerIn: parent
        spacing: 10

        Rectangle {
            Layout.preferredWidth: 8
            Layout.preferredHeight: 8
            radius: 4
            color: toast.accentCol
        }

        Text {
            text: toast.message
            color: "#F8FAFC"
            font.pixelSize: 13
            font.weight: Font.Medium
            elide: Text.ElideRight
            Layout.maximumWidth: 490
        }
    }

    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: toast.showing = false
    }
}
