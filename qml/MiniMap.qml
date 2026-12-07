import QtQuick
import QtQuick.Layouts

// 操作手小地图：12×8 场地缩略 + 控制区 + 双方机器人
Item {
    id: root
    // 场地长宽比：3v3 12x8 = 1.5；步兵对抗赛 5x5 = 1.0
    readonly property real aspect: match.duelMode ? 1.0 : 1.5

    Rectangle {
        anchors.fill: parent
        color: "#CC070C12"
        radius: 4
        border.width: 1
        border.color: "#1B2A3A"
    }

    Item {
        id: field
        anchors.centerIn: parent
        width: Math.min(parent.width - 12, (parent.height - 12) * aspect)
        height: width / aspect

        Image {
            anchors.fill: parent
            visible: !match.duelMode
            source: "qrc:/RMUL/assets/field_3v3.png"
            fillMode: Image.PreserveAspectFit
            opacity: 0.75
        }

        // 步兵对抗赛场地：5m x 5m（按规则图 4-1：对角启动区 + 中央两块斜向掩体）
        Item {
            anchors.fill: parent
            visible: match.duelMode

            // 场地底色 + 外框
            Rectangle {
                anchors.fill: parent
                color: "#20242A"
                border.width: 3
                border.color: "#3A3F46"
            }

            // 红方启动区：左上角（黄线标出）
            Rectangle {
                x: parent.width * 0.06
                y: parent.height * 0.06
                width: parent.width * 0.22
                height: 2
                color: "#E8D44D"
            }
            Rectangle {
                x: parent.width * 0.06
                y: parent.height * 0.06
                width: 2
                height: parent.height * 0.22
                color: "#E8D44D"
            }

            // 蓝方启动区：右下角
            Rectangle {
                x: parent.width * 0.72
                y: parent.height * 0.94
                width: parent.width * 0.22
                height: 2
                color: "#E8D44D"
            }
            Rectangle {
                x: parent.width * 0.94
                y: parent.height * 0.72
                width: 2
                height: parent.height * 0.22
                color: "#E8D44D"
            }

            // 中央两块斜向掩体（与 C++ 碰撞数据同源）
            Canvas {
                id: coverCanvas
                anchors.fill: parent

                Connections {
                    target: match
                    function onChanged() { coverCanvas.requestPaint() }
                }
                Component.onCompleted: requestPaint()
                onWidthChanged: requestPaint()
                onHeightChanged: requestPaint()

                onPaint: {
                    var ctx = getContext("2d")
                    ctx.reset()
                    if (!match.duelMode)
                        return
                    var covers = match.duelCovers
                    for (var i = 0; i < covers.length; ++i) {
                        var cv = covers[i]
                        var a = cv.ang * Math.PI / 180.0
                        var ca = Math.cos(a), sa = Math.sin(a)
                        var pts = [[-cv.hl, -cv.ht], [cv.hl, -cv.ht],
                                   [cv.hl, cv.ht], [-cv.hl, cv.ht]]
                        ctx.beginPath()
                        for (var k = 0; k < 4; ++k) {
                            var lx = pts[k][0], ly = pts[k][1]
                            var wx = cv.cx + lx * ca - ly * sa
                            var wy = cv.cy + lx * sa + ly * ca
                            var sx = wx / match.fieldWidth * width
                            var sy = (1 - wy / match.fieldHeight) * height
                            if (k === 0) ctx.moveTo(sx, sy)
                            else ctx.lineTo(sx, sy)
                        }
                        ctx.closePath()
                        ctx.fillStyle = "#6E7378"
                        ctx.fill()
                        ctx.strokeStyle = "#8A9099"
                        ctx.lineWidth = 1
                        ctx.stroke()
                    }
                }
            }

        }

        // 控制区
        Repeater {
            model: match.areas

            Rectangle {
                visible: !match.duelMode
                x: modelData.x0 * field.width
                y: (1 - modelData.y1) * field.height
                width: (modelData.x1 - modelData.x0) * field.width
                height: (modelData.y1 - modelData.y0) * field.height
                color: "transparent"
                border.width: 1
                border.color: modelData.controller === 0 ? "#E03B3B"
                            : (modelData.controller === 1 ? "#4D8CFF" : "#8899AA")
                opacity: 0.9
            }
        }

        // 己方
        Repeater {
            model: match.allyRobots

            Rectangle {
                width: 12
                height: 12
                radius: 6
                color: modelData.alive ? "#E03B3B" : "#3A4A5A"
                border.width: 1
                border.color: "#FFD166"
                x: modelData.x * field.width - 6
                y: (1 - modelData.y) * field.height - 6
            }
        }

        // 敌方
        Repeater {
            model: match.enemyRobots

            Rectangle {
                width: 11
                height: 11
                radius: 6
                color: "#00000000"
                border.width: 1.5
                border.color: "#4D8CFF"
                x: modelData.x * field.width - 5
                y: (1 - modelData.y) * field.height - 5
            }
        }
    }
}
