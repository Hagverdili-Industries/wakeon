import QtQuick
import WakeOn

Rectangle {
    id: root

    property string category: "desktop"
    property bool isOnline: false
    property int boxSize: 46

    width: boxSize
    height: boxSize
    radius: Theme.radiusMd
    color: isOnline ? Theme.onlineSoft : Theme.bgChip
    border.width: 1
    border.color: isOnline ? Qt.alpha(Theme.online, 0.4) : Theme.borderSubtle

    onCategoryChanged: iconCanvas.requestPaint()
    onIsOnlineChanged: iconCanvas.requestPaint()
    Connections {
        target: Theme
        function onDarkModeChanged() { iconCanvas.requestPaint() }
    }

    Canvas {
        id: iconCanvas
        anchors.centerIn: parent
        width: 24
        height: 24

        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            ctx.strokeStyle = root.isOnline ? Theme.online : Theme.accent
            ctx.fillStyle = ctx.strokeStyle
            ctx.lineWidth = 1.9
            ctx.lineCap = "round"
            ctx.lineJoin = "round"

            const cat = (root.category || "desktop").toLowerCase()

            if (cat === "laptop") {
                // Laptop screen + base
                ctx.strokeRect(4, 5, 16, 11)
                ctx.beginPath()
                ctx.moveTo(2, 18.5)
                ctx.lineTo(22, 18.5)
                ctx.stroke()
            } else if (cat === "server") {
                // Dual rack server blades
                ctx.strokeRect(3, 4, 18, 6.5)
                ctx.strokeRect(3, 13.5, 18, 6.5)
                ctx.beginPath()
                ctx.arc(6.5, 7.25, 1.1, 0, Math.PI * 2)
                ctx.arc(6.5, 16.75, 1.1, 0, Math.PI * 2)
                ctx.fill()
            } else if (cat === "nas") {
                // NAS enclosure with vertical drive bays
                ctx.strokeRect(4, 3.5, 16, 17)
                ctx.beginPath()
                ctx.moveTo(9.3, 6.5); ctx.lineTo(9.3, 17.5)
                ctx.moveTo(14.6, 6.5); ctx.lineTo(14.6, 17.5)
                ctx.stroke()
            } else if (cat === "media") {
                // TV / Media PC with play triangle
                ctx.strokeRect(2.5, 4.5, 19, 13)
                ctx.beginPath()
                ctx.moveTo(10, 8.5)
                ctx.lineTo(15.5, 11)
                ctx.lineTo(10, 13.5)
                ctx.closePath()
                ctx.fill()
                ctx.beginPath()
                ctx.moveTo(8, 20); ctx.lineTo(16, 20)
                ctx.stroke()
            } else {
                // Desktop monitor + stand
                ctx.strokeRect(3, 4, 18, 12.5)
                ctx.beginPath()
                ctx.moveTo(12, 16.5); ctx.lineTo(12, 20)
                ctx.moveTo(8, 20); ctx.lineTo(16, 20)
                ctx.stroke()
            }
        }
    }
}
