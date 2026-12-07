import QtQuick
import QtQuick.Layouts

// 赛前性能体系选择：底盘（血量/功率）+ 发射机构（冷却/爆发）
// 规则默认：血量优先 + 冷却优先；确认后本局不可更改
Item {
    id: root
    anchors.fill: parent
    visible: false
    z: 1500

    property int shooter: 1      // 1=冷却优先 2=爆发优先
    property int chassis: 1      // 1=血量优先 2=功率优先

    signal confirmed(int shooter, int chassis)

    // 遮罩
    Rectangle {
        anchors.fill: parent
        color: "#CC05080D"
    }

    Rectangle {
        anchors.centerIn: parent
        width: 580
        height: 400
        radius: 6
        color: "#0B1220"
        border.width: 1
        border.color: "#2E4A66"

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 22
            spacing: 14

            // 标题
            RowLayout {
                Layout.fillWidth: true

                Rectangle { width: 3; height: 18; color: "#FFB13B" }

                Text {
                    text: "性能体系选择"
                    color: "#E8EFF6"
                    font.pixelSize: 17
                    font.bold: true
                }

                Item { Layout.fillWidth: true }

                Text {
                    text: "准备阶段 · 确认后本局不可更改"
                    color: "#8FA3B8"
                    font.pixelSize: 11
                }
            }

            Rectangle { Layout.fillWidth: true; height: 1; color: "#1B2A3A" }

            // 底盘
            Text {
                text: "底盘"
                color: "#9CC0FF"
                font.pixelSize: 13
                font.bold: true
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                Repeater {
                    model: [
                        { v: 1, t: "血量优先", d: "350 血 · 75W" },
                        { v: 2, t: "功率优先", d: "300 血 · 90W" }
                    ]

                    Rectangle {
                        required property var modelData
                        Layout.fillWidth: true
                        height: 62
                        radius: 5
                        color: root.chassis === modelData.v ? "#14283C" : "#0E1723"
                        border.width: root.chassis === modelData.v ? 2 : 1
                        border.color: root.chassis === modelData.v ? "#4D8CFF" : "#1F3247"

                        Column {
                            anchors.centerIn: parent
                            spacing: 6
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: modelData.t
                                color: root.chassis === modelData.v ? "#DCEBFF" : "#9FB2C6"
                                font.pixelSize: 14
                                font.bold: true
                            }
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: modelData.d
                                color: "#7E93A8"
                                font.pixelSize: 11
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.chassis = modelData.v
                        }
                    }
                }
            }

            // 发射机构
            Text {
                text: "发射机构"
                color: "#FFC46B"
                font.pixelSize: 13
                font.bold: true
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                Repeater {
                    model: [
                        { v: 1, t: "冷却优先", d: "热量 88 · 冷却 24/s" },
                        { v: 2, t: "爆发优先", d: "热量 230 · 冷却 14/s" }
                    ]

                    Rectangle {
                        required property var modelData
                        Layout.fillWidth: true
                        height: 62
                        radius: 5
                        color: root.shooter === modelData.v ? "#2E2413" : "#0E1723"
                        border.width: root.shooter === modelData.v ? 2 : 1
                        border.color: root.shooter === modelData.v ? "#FFB13B" : "#1F3247"

                        Column {
                            anchors.centerIn: parent
                            spacing: 6
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: modelData.t
                                color: root.shooter === modelData.v ? "#FFE7B0" : "#9FB2C6"
                                font.pixelSize: 14
                                font.bold: true
                            }
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: modelData.d
                                color: "#7E93A8"
                                font.pixelSize: 11
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.shooter = modelData.v
                        }
                    }
                }
            }

            Item { Layout.fillHeight: true }

            // 确认
            Rectangle {
                Layout.alignment: Qt.AlignHCenter
                width: 200
                height: 38
                radius: 5
                color: confirmArea.containsMouse ? "#1B4A2E" : "#143A24"
                border.width: 1
                border.color: "#3E9E63"

                Text {
                    anchors.centerIn: parent
                    text: "确认选择"
                    color: "#CFF5E0"
                    font.pixelSize: 14
                    font.bold: true
                }

                MouseArea {
                    id: confirmArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.confirmed(root.shooter, root.chassis)
                }
            }
        }
    }
}
