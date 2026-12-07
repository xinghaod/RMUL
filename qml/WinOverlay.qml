import QtQuick

import QtQuick.Layouts
import QtQuick.Controls.Basic

// 结束提示：显示胜负原因 + 规则依据
Item {
    id: root
    visible: match.finished

    // 对抗赛血量（用于结算显示）
    readonly property real duelRedHp: (match && match.allyRobots.length > 0)
                                      ? Number(match.allyRobots[0].hp || 0) : 0
    readonly property real duelBlueHp: (match && match.enemyRobots.length > 0)
                                       ? Number(match.enemyRobots[0].hp || 0) : 0

    Rectangle {
        anchors.fill: parent
        color: "#F2070B12"
    }

    HudPanel {
        anchors.centerIn: parent
        width: Math.min(parent.width * 0.6, 760)
        height: 280
        title: "比赛结束"
        eyebrow: "RESULT"
        accent: "#FFB13B"

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 28
            anchors.topMargin: 52
            spacing: 14

            Text {
                Layout.alignment: Qt.AlignHCenter
                text: match.winnerText
                color: "#FFFFFF"
                font.pixelSize: 30
                font.bold: true
            }

            Text {
                Layout.alignment: Qt.AlignHCenter
                text: match.duelMode
                      ? ("剩余血量  红 " + Math.round(duelRedHp) + "  :  "
                         + Math.round(duelBlueHp) + " 蓝")
                      : ("红 " + match.degreeRed + "  :  " + match.degreeBlue + " 蓝")
                color: "#9FB2C6"
                font.pixelSize: 20
            }

            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignHCenter
                text: match.duelMode
                      ? "判定依据：一方血量归零即负；时间耗尽比剩余血量"
                      : "判定依据：控制度归零即负；时间耗尽比控制度 → 全队伤害 → 剩余血量"
                color: "#6F8296"
                font.pixelSize: 13
            }

            HudButton {
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: 180
                Layout.preferredHeight: 42
                accent: "#4D8CFF"
                text: "重新开始（R）"
                onClicked: match.reset()
            }
        }
    }
}
