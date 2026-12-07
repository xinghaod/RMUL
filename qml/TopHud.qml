import QtQuick
import QtQuick.Layouts

// 顶部标头：对齐 UC 客户端 TopInfoBar 的翼形条与排版
// 左翼 = 红方控制度，右翼 = 蓝方控制度，中央 = 回合 / 时间 / 控制区
Item {
    id: root
    implicitWidth: 1000
    implicitHeight: 150

    // 对抗赛血量
    readonly property real duelRedHp: (match && match.allyRobots.length > 0)
                                      ? Number(match.allyRobots[0].hp || 0) : 0
    readonly property real duelBlueHp: (match && match.enemyRobots.length > 0)
                                       ? Number(match.enemyRobots[0].hp || 0) : 0
    readonly property real degreeRed: match ? match.degreeRed : 0
    readonly property real degreeBlue: match ? match.degreeBlue : 0
    readonly property real degreeMax: match ? Math.max(1, match.degreeMax) : 600
    readonly property real redRatio: Math.max(0, Math.min(1, degreeRed / degreeMax))
    readonly property real blueRatio: Math.max(0, Math.min(1, degreeBlue / degreeMax))

    // 控制区归属计数
    readonly property int redAreas: {
        var n = 0, list = match ? (match.areas || []) : []
        for (var i = 0; i < list.length; ++i) if (list[i].controller === 0) n++
        return n
    }
    readonly property int blueAreas: {
        var n = 0, list = match ? (match.areas || []) : []
        for (var i = 0; i < list.length; ++i) if (list[i].controller === 1) n++
        return n
    }

    // 背景
    Rectangle {
        anchors.fill: parent
        color: "#0A0F18"
    }

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#00000000" }
            GradientStop { position: 0.7; color: "#00000000" }
            GradientStop { position: 1.0; color: "#0A0F18" }
        }
    }

    // 顶部渐变线
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: 2
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#66E03B3B" }
            GradientStop { position: 0.5; color: "#332D6BFF" }
            GradientStop { position: 1.0; color: "#664D8CFF" }
        }
    }

    // ---------------- 左翼（红方） ----------------
    Item {
        anchors.left: parent.left
        anchors.leftMargin: 14
        anchors.top: parent.top
        anchors.topMargin: 10
        width: parent.width * 0.5 - 190
        height: 96

        // 队名 + 队标
        Row {
            id: redHead
            anchors.left: parent.left
            anchors.top: parent.top
            spacing: 8

            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: typeof teamRed !== "undefined" ? teamRed : "红方战队"
                color: "#FFFFFF"
                font.pixelSize: 20
                font.bold: true
                style: Text.Outline
                styleColor: "#000000"
            }

            Rectangle {
                width: 30; height: 30; radius: 15
                color: "#E03B3B"
                border.width: 2
                border.color: "#FF8A8A"

                Text {
                    anchors.centerIn: parent
                    text: "R"
                    color: "#FFFFFF"
                    font.pixelSize: 15
                    font.bold: true
                }
            }
        }

        // 翼形控制度条
        Canvas {
            id: redWing
        visible: !match.duelMode
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: redHead.bottom
            anchors.topMargin: 8
            height: 34
            onPaint: {
                var ctx = getContext("2d")
                ctx.clearRect(0, 0, width, height)
                var r = root.redRatio

                // 底槽
                ctx.beginPath()
                ctx.moveTo(0, 4)
                ctx.lineTo(width, 12)
                ctx.lineTo(width, height - 12)
                ctx.lineTo(0, height - 4)
                ctx.closePath()
                ctx.fillStyle = "rgba(60, 20, 22, 0.85)"
                ctx.fill()

                // 已占部分
                ctx.save()
                ctx.clip()
                var g = ctx.createLinearGradient(0, 0, width, 0)
                g.addColorStop(0.0, "#FFC24D")
                g.addColorStop(0.55, "#FF7A3B")
                g.addColorStop(1.0, "#E03B3B")
                ctx.fillStyle = g
                ctx.fillRect(0, 0, width * r, height)
                ctx.restore()

                // 边框
                ctx.beginPath()
                ctx.moveTo(0, 4)
                ctx.lineTo(width, 12)
                ctx.lineTo(width, height - 12)
                ctx.lineTo(0, height - 4)
                ctx.closePath()
                ctx.lineWidth = 1.2
                ctx.strokeStyle = "rgba(255, 120, 110, 0.75)"
                ctx.stroke()
            }
            Connections {
                target: root
                function onRedRatioChanged() { redWing.requestPaint() }
            }
            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()
        }

        // 控制度数值
        Text {
            anchors.left: parent.left
            anchors.leftMargin: 16
            anchors.verticalCenter: redWing.verticalCenter
            text: Math.round(root.degreeRed)
        visible: !match.duelMode
            color: "#FFFFFF"
            font.pixelSize: 20
            font.bold: true
            style: Text.Outline
            styleColor: "#3A0A0A"
        }

        // 金币
        Row {
            visible: !match.duelMode
            anchors.left: parent.left
            anchors.top: redWing.bottom
            anchors.topMargin: 4
            spacing: 5

            Rectangle {
                width: 14; height: 14; radius: 7
                color: "#FFD166"
                Text {
                    anchors.centerIn: parent
                    text: "$"
                    color: "#3A2A00"
                    font.pixelSize: 9
                    font.bold: true
                }
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: String(match ? match.goldRed : 0)
                color: "#FFD166"
                font.pixelSize: 12
                font.bold: true
            }
        }
    }

    // ---------------- 右翼（蓝方） ----------------
    Item {
        anchors.right: parent.right
        anchors.rightMargin: 14
        anchors.top: parent.top
        anchors.topMargin: 10
        width: parent.width * 0.5 - 190
        height: 96

        Row {
            id: blueHead
            anchors.right: parent.right
            anchors.top: parent.top
            spacing: 8

            Rectangle {
                width: 30; height: 30; radius: 15
                color: "#2D6BFF"
                border.width: 2
                border.color: "#8AB4FF"

                Text {
                    anchors.centerIn: parent
                    text: "R"
                    color: "#FFFFFF"
                    font.pixelSize: 15
                    font.bold: true
                }
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: typeof teamBlue !== "undefined" ? teamBlue : "蓝方战队"
                color: "#FFFFFF"
                font.pixelSize: 20
                font.bold: true
                style: Text.Outline
                styleColor: "#000000"
            }
        }

        Canvas {
            id: blueWing
        visible: !match.duelMode
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: blueHead.bottom
            anchors.topMargin: 8
            height: 34
            onPaint: {
                var ctx = getContext("2d")
                ctx.clearRect(0, 0, width, height)
                var r = root.blueRatio

                ctx.beginPath()
                ctx.moveTo(0, 12)
                ctx.lineTo(width, 4)
                ctx.lineTo(width, height - 4)
                ctx.lineTo(0, height - 12)
                ctx.closePath()
                ctx.fillStyle = "rgba(18, 30, 52, 0.85)"
                ctx.fill()

                ctx.save()
                ctx.clip()
                var g = ctx.createLinearGradient(0, 0, width, 0)
                g.addColorStop(0.0, "#2D6BFF")
                g.addColorStop(0.45, "#2D8CFF")
                g.addColorStop(1.0, "#4DC3FF")
                ctx.fillStyle = g
                var used = width * r
                ctx.fillRect(width - used, 0, used, height)
                ctx.restore()

                ctx.beginPath()
                ctx.moveTo(0, 12)
                ctx.lineTo(width, 4)
                ctx.lineTo(width, height - 4)
                ctx.lineTo(0, height - 12)
                ctx.closePath()
                ctx.lineWidth = 1.2
                ctx.strokeStyle = "rgba(120, 180, 255, 0.75)"
                ctx.stroke()
            }
            Connections {
                target: root
                function onBlueRatioChanged() { blueWing.requestPaint() }
            }
            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()
        }

        Text {
            anchors.right: parent.right
            anchors.rightMargin: 16
            anchors.verticalCenter: blueWing.verticalCenter
            text: Math.round(root.degreeBlue)
        visible: !match.duelMode
            color: "#FFFFFF"
            font.pixelSize: 20
            font.bold: true
            style: Text.Outline
            styleColor: "#0A1A33"
        }

        Row {
            visible: !match.duelMode
            anchors.right: parent.right
            anchors.top: blueWing.bottom
            anchors.topMargin: 4
            spacing: 5

            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: String(match ? match.goldBlue : 0)
                color: "#FFD166"
                font.pixelSize: 12
                font.bold: true
            }
            Rectangle {
                width: 14; height: 14; radius: 7
                color: "#FFD166"
                Text {
                    anchors.centerIn: parent
                    text: "$"
                    color: "#3A2A00"
                    font.pixelSize: 9
                    font.bold: true
                }
            }
        }
    }

    // ---------------- 中央 ----------------
    Column {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: 8
        spacing: 2

        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            width: 132
            height: 24
            radius: 3
            color: "#B30F1926"
            border.width: 1
            border.color: "#22384F"

            Text {
                anchors.centerIn: parent
                text: match.duelMode
                      ? "1v1 步兵对抗赛"
                      : ("Round " + (typeof roundNo !== "undefined" ? roundNo : (match ? match.round : 1))
                         + " / " + (typeof roundTotal !== "undefined" ? roundTotal : 1))
                color: "#8FA8C0"
                font.pixelSize: 11
            }
        }

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: match ? match.timeText : "0:00"
            color: "#FFFFFF"
            font.pixelSize: 34
            font.bold: true
            style: Text.Outline
            styleColor: "#000000"
        }

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: "控制度  " + Math.round(root.degreeRed) + " : " + Math.round(root.degreeBlue)
        visible: !match.duelMode
            color: "#FFD166"
            font.pixelSize: 12
            font.bold: true
            style: Text.Outline
            styleColor: "#000000"
        }

        Row {
            visible: !match.duelMode
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 10
            topPadding: 2

            Repeater {
                model: match ? match.areas : []

                Row {
                    spacing: 4

                    Rectangle {
                        width: 7; height: 7; radius: 1
                        anchors.verticalCenter: parent.verticalCenter
                        color: modelData.controller === 0 ? "#FF4D4F"
                             : (modelData.controller === 1 ? "#4D8CFF" : "#5A6B7D")
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.name.replace("高地", "") + " "
                              + (modelData.controller === 0 ? "红"
                                 : (modelData.controller === 1 ? "蓝" : "中立"))
                        color: "#B9CBDB"
                        font.pixelSize: 11
                        style: Text.Outline
                        styleColor: "#000000"
                    }
                }
            }
        }
    }

    // 步兵对抗赛：记分牌（红方血量 — 蓝方血量）
    Item {
        id: duelHpRow
        visible: match.duelMode
        anchors.top: parent.top
        anchors.topMargin: 96
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(parent.width * 0.72, 900)
        height: 40

        Row {
            anchors.fill: parent
            spacing: 12

            // 红方
            Text {
                text: "红方"
                color: "#FF8A8A"
                font.pixelSize: 13
                font.bold: true
                anchors.verticalCenter: parent.verticalCenter
            }

            Rectangle {
                width: (parent.width - 220) / 2
                height: 16
                radius: 8
                color: "#1B2530"
                border.width: 1
                border.color: "#3A2020"
                anchors.verticalCenter: parent.verticalCenter

                Rectangle {
                    height: parent.height
                    radius: 8
                    color: "#E03B3B"
                    width: parent.width * Math.max(0, Math.min(1, duelRedHp / 350))
                }

                Text {
                    anchors.centerIn: parent
                    text: Math.round(duelRedHp) + " / 350"
                    color: "#FFFFFF"
                    font.pixelSize: 11
                    font.bold: true
                    style: Text.Outline
                    styleColor: "#000000"
                }
            }

            // 中间 VS
            Text {
                text: "VS"
                color: "#6F8296"
                font.pixelSize: 12
                font.bold: true
                anchors.verticalCenter: parent.verticalCenter
            }

            // 蓝方
            Rectangle {
                width: (parent.width - 220) / 2
                height: 16
                radius: 8
                color: "#1B2530"
                border.width: 1
                border.color: "#1E2C44"
                anchors.verticalCenter: parent.verticalCenter

                Rectangle {
                    height: parent.height
                    radius: 8
                    color: "#4D8CFF"
                    width: parent.width * Math.max(0, Math.min(1, duelBlueHp / 350))
                }

                Text {
                    anchors.centerIn: parent
                    text: Math.round(duelBlueHp) + " / 350"
                    color: "#FFFFFF"
                    font.pixelSize: 11
                    font.bold: true
                    style: Text.Outline
                    styleColor: "#000000"
                }
            }

            Text {
                text: "蓝方"
                color: "#9CC0FF"
                font.pixelSize: 13
                font.bold: true
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }

    // 演示 / 实机模式徽标（对抗赛放左上，3v3 放右侧）
    Rectangle {
        anchors.top: parent.top
        anchors.topMargin: 56
        x: match.duelMode ? 16 : (parent.width - width - 200)
        width: modeLabel.implicitWidth + 14
        height: 20
        radius: 10
        color: match.demoMode ? "#4D3A12" : "#123A22"
        border.width: 1
        border.color: match.demoMode ? "#E0A03B" : "#5FD3A0"

        Text {
            id: modeLabel
            anchors.centerIn: parent
            text: "模式：" + match.modeText + (match.duelMode ? " · 1v1" : " · 3v3")
            color: match.demoMode ? "#FFD166" : "#8FFFC4"
            font.pixelSize: 10
            font.bold: true
        }
    }


    // 雷达决策 / 雷达标记（0x020C / 0x020E）
    Row {
        id: radarChip
        visible: match.radarBits > 0 || match.radarDoubleVuln > 0 || match.radarEncrypt > 0
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: match.duelMode ? 132 : 132
        spacing: 10

        Text {
            visible: match.radarDoubleVuln > 0
            text: "雷达：双倍易伤"
            color: "#FF9F43"
            font.pixelSize: 11
            font.bold: true
        }

        Text {
            visible: match.radarEncrypt > 0
            text: "加密等级 " + match.radarEncrypt
            color: "#9CC0FF"
            font.pixelSize: 11
            font.bold: true
        }

        Text {
            visible: match.radarBits > 0
            text: "标记 " + match.radarBits
            color: "#7FD4FF"
            font.pixelSize: 11
        }
    }

    // 服务器连接状态：断开 / 同步中（正常时不显示）
    Rectangle {
        id: feedChip
        visible: !match.demoMode && (!match.feedOnline || !match.dataSynced)
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: 148
        width: feedLabel.implicitWidth + 18
        height: 20
        radius: 10
        color: match.feedOnline ? "#3A2E12" : "#3A1414"
        border.width: 1
        border.color: match.feedOnline ? "#E0A03B" : "#FF6B6B"

        Text {
            id: feedLabel
            anchors.centerIn: parent
            text: match.feedOnline ? "同步中…" : "服务器断开 · 重连中"
            color: match.feedOnline ? "#FFD166" : "#FFB3B3"
            font.pixelSize: 10
            font.bold: true
        }
    }
}
