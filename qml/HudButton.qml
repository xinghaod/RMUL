import QtQuick

// UC 风格按钮：切角 + 顶部高光条 + 悬停/按下反馈
Item {
    id: root

    property string text: ""
    property color accent: "#4D8CFF"
    property bool enabled: true
    property bool twoLine: false

    signal clicked()

    implicitWidth: 160
    implicitHeight: 44
    opacity: root.enabled ? 1.0 : 0.45

    readonly property bool hovered: hoverArea.containsMouse
    readonly property bool pressed: hoverArea.pressed

    // 切角背景
    Canvas {
        id: bg
        anchors.fill: parent
        onPaint: {
            var ctx = getContext("2d")
            var cut = 8
            ctx.clearRect(0, 0, width, height)
            ctx.beginPath()
            ctx.moveTo(cut, 0)
            ctx.lineTo(width, 0)
            ctx.lineTo(width, height - cut)
            ctx.lineTo(width - cut, height)
            ctx.lineTo(0, height)
            ctx.lineTo(0, cut)
            ctx.closePath()
            ctx.fillStyle = root.pressed ? "rgba(10, 24, 40, 0.95)"
                                         : (root.hovered ? "rgba(12, 28, 46, 0.92)"
                                                         : "rgba(7, 16, 26, 0.85)")
            ctx.fill()
            ctx.lineWidth = 1.2
            ctx.strokeStyle = root.enabled
                ? "rgba(" + Math.round(root.accent.r * 255) + ","
                  + Math.round(root.accent.g * 255) + ","
                  + Math.round(root.accent.b * 255) + ",0.85)"
                : "rgba(90, 110, 130, 0.45)"
            ctx.stroke()
        }
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
    }

    onHoveredChanged: bg.requestPaint()
    onPressedChanged: bg.requestPaint()
    onEnabledChanged: bg.requestPaint()

    // 顶部高光
    Rectangle {
        anchors.left: parent.left
        anchors.leftMargin: 8
        anchors.top: parent.top
        width: parent.width - 16
        height: 2
        radius: 1
        color: root.accent
        opacity: root.enabled ? (root.hovered ? 1.0 : 0.75) : 0.3
    }

    Text {
        anchors.centerIn: parent
        width: parent.width - 16
        text: root.text
        color: root.enabled ? "#E6EDF5" : "#5A6B7C"
        font.pixelSize: 12
        font.bold: true
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        wrapMode: root.twoLine ? Text.WordWrap : Text.NoWrap
        elide: root.twoLine ? Text.ElideNone : Text.ElideRight
    }

    MouseArea {
        id: hoverArea
        anchors.fill: parent
        hoverEnabled: true
        enabled: root.enabled
        cursorShape: root.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
        onClicked: root.clicked()
    }
}
