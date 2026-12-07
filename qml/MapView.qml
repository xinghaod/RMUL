import QtQuick
import QtQuick.Shapes

// 12×8 m 场地：官方俯视图 + 三个控制区 + 双方机器人
Item {
    id: root
    focus: true
    clip: true
    implicitWidth: 640
    implicitHeight: 427

    // 键盘：WASD 驱动己方 3 号步兵
    Keys.onPressed: (e) => {
        if (e.isAutoRepeat) return
        let m = match.prevMask || 0
        if (e.key === Qt.Key_W) m |= 1
        if (e.key === Qt.Key_S) m |= 2
        if (e.key === Qt.Key_A) m |= 4
        if (e.key === Qt.Key_D) m |= 8
        match.prevMask = m
        match.setDriveMask(m)
        e.accepted = true
    }
    Keys.onReleased: (e) => {
        if (e.isAutoRepeat) return
        let m = match.prevMask || 0
        if (e.key === Qt.Key_W) m &= ~1
        if (e.key === Qt.Key_S) m &= ~2
        if (e.key === Qt.Key_A) m &= ~4
        if (e.key === Qt.Key_D) m &= ~8
        match.prevMask = m
        match.setDriveMask(m)
        e.accepted = true
    }

    Rectangle {
        anchors.fill: parent
        color: "#0B1220"
        radius: 4
        border.color: "#1B2A3A"
    }

    // 场地按 12:8 比例居中
    Item {
        id: field
        anchors.centerIn: parent
        width: Math.min(parent.width - 16, (parent.height - 16) * 1.5)
        height: width / 1.5

        Image {
            anchors.fill: parent
            source: "qrc:/RMUL/assets/field_3v3.png"
            fillMode: Image.PreserveAspectFit
        }

        // 控制区
        Repeater {
            model: match.areas

            Item {
                id: areaItem
                x: modelData.x0 * field.width
                y: (1 - modelData.y1) * field.height
                width: (modelData.x1 - modelData.x0) * field.width
                height: (modelData.y1 - modelData.y0) * field.height

                Rectangle {
                    anchors.fill: parent
                    color: modelData.controller === 0 ? "#33E03B3B"
                         : (modelData.controller === 1 ? "#334D8CFF" : "#228899AA")
                    border.width: 2
                    border.color: modelData.controller === 0 ? "#E03B3B"
                                : (modelData.controller === 1 ? "#4D8CFF" : "#8899AA")
                    radius: 3
                }

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.top: parent.top
                    anchors.topMargin: 6
                    text: modelData.name
                    color: "#FFFFFF"
                    font.pixelSize: 12
                    font.bold: true
                    style: Text.Outline
                    styleColor: "#000000"
                }

                // 归属状态
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.top: parent.top
                    anchors.topMargin: 24
                    text: modelData.controller === 0 ? "红方控制"
                        : (modelData.controller === 1 ? "蓝方控制" : "中立")
                    color: modelData.controller === 0 ? "#FF6B6B"
                         : (modelData.controller === 1 ? "#66CCFF" : "#9FB2C6")
                    font.pixelSize: 10
                    style: Text.Outline
                    styleColor: "#000000"
                }

                // 红方占领进度（左半边）
                Rectangle {
                    anchors.left: parent.left
                    anchors.bottom: parent.bottom
                    anchors.leftMargin: 6
                    anchors.bottomMargin: 8
                    width: (parent.width - 16) / 2
                    height: 8
                    radius: 3
                    color: "#22101820"

                    Rectangle {
                        height: parent.height
                        radius: 3
                        color: "#E03B3B"
                        width: parent.width * Math.min(1, Number(modelData.progressRed || 0))
                    }

                    Text {
                        anchors.centerIn: parent
                        text: "红 " + Math.round(Number(modelData.progressRed || 0) * 5) + "/5"
                        color: "#FFFFFF"
                        font.pixelSize: 9
                        style: Text.Outline
                        styleColor: "#000000"
                    }
                }

                // 蓝方占领进度（右半边）
                Rectangle {
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.rightMargin: 6
                    anchors.bottomMargin: 8
                    width: (parent.width - 16) / 2
                    height: 8
                    radius: 3
                    color: "#22101820"

                    Rectangle {
                        anchors.right: parent.right
                        height: parent.height
                        radius: 3
                        color: "#4D8CFF"
                        width: parent.width * Math.min(1, Number(modelData.progressBlue || 0))
                    }

                    Text {
                        anchors.centerIn: parent
                        text: "蓝 " + Math.round(Number(modelData.progressBlue || 0) * 5) + "/5"
                        color: "#FFFFFF"
                        font.pixelSize: 9
                        style: Text.Outline
                        styleColor: "#000000"
                    }
                }
            }
        }

        // 一方机器人
        Repeater {
            model: match.allyRobots

            Item {
                id: allyMarker
                x: modelData.x * field.width
                y: (1 - modelData.y) * field.height
                width: 1
                height: 1

                // 5 Hz 数据插值：收到新坐标后用 180 ms 滑过去
                Behavior on x { NumberAnimation { duration: 180; easing.type: Easing.Linear } }
                Behavior on y { NumberAnimation { duration: 180; easing.type: Easing.Linear } }

                Rectangle {
                    width: 30
                    height: 30
                    radius: 15
                    anchors.centerIn: parent
                    color: "#E03B3B"
                    border.width: 2
                    border.color: "#FFD166"

                    Text {
                        anchors.centerIn: parent
                        text: modelData.slot
                        color: "#FFFFFF"
                        font.pixelSize: 13
                        font.bold: true
                    }
                }
            }
        }

        // 敌方机器人
        Repeater {
            model: match.enemyRobots

            Item {
                id: enemyMarker
                x: modelData.x * field.width
                y: (1 - modelData.y) * field.height
                width: 1
                height: 1

                Behavior on x { NumberAnimation { duration: 180; easing.type: Easing.Linear } }
                Behavior on y { NumberAnimation { duration: 180; easing.type: Easing.Linear } }

                Rectangle {
                    width: 28
                    height: 28
                    radius: 14
                    anchors.centerIn: parent
                    color: "#00000000"
                    border.width: 2
                    border.color: "#4D8CFF"

                    Text {
                        anchors.centerIn: parent
                        text: modelData.slot
                        color: "#9FD0FF"
                        font.pixelSize: 12
                        font.bold: true
                    }
                }
            }
        }

        // 点击下达目标点
        MouseArea {
            anchors.fill: parent
            onClicked: (m) => {
                root.forceActiveFocus()
                match.setTargetX((m.x / field.width) * match.fieldWidth)
            }
        }
    }
}
