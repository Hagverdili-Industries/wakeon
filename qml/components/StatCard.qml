import QtQuick
import QtQuick.Layouts
import WakeOn

Rectangle {
    id: root

    required property string label
    required property int value
    required property color accentColor
    property bool active: false

    signal clicked()

    Layout.fillWidth: true
    implicitHeight: 68
    radius: Theme.radiusMd
    color: active ? Qt.alpha(accentColor, Theme.darkMode ? 0.16 : 0.10)
                  : (mouseArea.containsMouse ? Theme.bgSurfaceHover : Theme.bgSurface)
    border.width: active ? 1.5 : 1
    border.color: active ? accentColor : Theme.borderSubtle

    Behavior on color { ColorAnimation { duration: 130 } }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        spacing: 12

        Rectangle {
            Layout.preferredWidth: 4
            Layout.preferredHeight: 34
            radius: 2
            color: root.accentColor
            opacity: root.active ? 1.0 : 0.75
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2

            Text {
                text: root.label
                color: Theme.textSecondary
                font.pixelSize: 12
                font.weight: Font.Medium
            }

            Text {
                text: root.value.toString()
                color: Theme.textPrimary
                font.pixelSize: 22
                font.weight: Font.Bold
            }
        }
    }

    MouseArea {
        id: mouseArea
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }
}
