import QtQuick
import QtQuick.Window
import QtQuick.Layouts
import QtQuick.Controls.Basic

Window {
    id: win
    visible: true
    width: 1600
    height: 900
    color: "#070B12"
    title: match.duelMode ? "RMUL 2027 1v1 客户端" : "RMUL 2027 3v3 客户端"


    component DarkSlider: Slider {
        id: ctrl
        background: Rectangle {
            x: ctrl.leftPadding
            y: ctrl.topPadding + ctrl.availableHeight / 2 - height / 2
            width: ctrl.availableWidth
            height: 4
            radius: 2
            color: "#1B2530"
            Rectangle {
                width: ctrl.visualPosition * parent.width
                height: parent.height
                radius: 2
                color: "#2E6FA8"
            }
        }
        handle: Rectangle {
            x: ctrl.leftPadding + ctrl.visualPosition * (ctrl.availableWidth - width)
            y: ctrl.topPadding + ctrl.availableHeight / 2 - height / 2
            width: 14
            height: 14
            radius: 7
            color: "#7FB6E8"
            border.width: 1
            border.color: "#0B1220"
        }
    }

    Shortcut {
        sequence: "Space"
        onActivated: match.start()
    }
    Shortcut {
        sequence: "R"
        onActivated: match.reset()
    }
    Shortcut {
        sequence: "F8"
        onActivated: match.demoKillNext(1)   // 演示：击毁一台敌方机器人
    }
    Shortcut {
        sequence: "F9"
        onActivated: match.demoKillNext(0)   // 演示：击毁一台己方机器人
    }
    Shortcut {
        sequence: "M"
        onActivated: win.bigMap = !win.bigMap
    }

    property bool bigMap: false

    Component.onCompleted: {
        // 操作手视角：鼠标增量下发给服务器
        if (typeof input !== "undefined")
            input.operatorView = true
    }

    // 赛前性能体系选择（准备阶段弹一次）
    PerfSelectDialog {
        id: perfDialog
        visible: !match.perfChosen && !match.running && !match.finished

        onConfirmed: (shooter, chassis) => {
            match.selectPerformance(shooter, chassis)
            if (typeof mqtt !== "undefined" && mqtt.sendRobotPerformanceSelection)
                mqtt.sendRobotPerformanceSelection(shooter, chassis, 0)   // 哨兵固定自动
            perfDialog.visible = false
        }
    }

    // 自动化/联调自测：--perf-auto 时 3 秒后按“确认选择”同一路径提交
    Timer {
        interval: 3000
        repeat: false
        running: Qt.application.arguments.indexOf("--perf-auto") >= 0
        onTriggered: perfDialog.confirmed(2, 2)
    }

    // UL 只有操作手一台：直接加载操作手页面
    Loader {
        id: operatorLoader
        anchors.fill: parent
        active: true
        source: "OperatorView.qml"
        z: 500
    }

    WinOverlay {
        anchors.fill: parent
        z: 1200          // 结算层必须压在操作手页面之上
    }

    // ===== 大地图（M 键切换）=====
    Rectangle {
        anchors.fill: parent
        visible: win.bigMap
        color: Qt.rgba(0, 0, 0, 0.72)
        z: 900

        Rectangle {
            anchors.fill: parent
            anchors.margins: 26
            color: "#070B12"
            radius: 6
            border.width: 1
            border.color: "#2E4A66"

            MapView {
                anchors.fill: parent
                anchors.margins: 10
            }
        }

        // 关闭提示
        Rectangle {
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.rightMargin: 44
            anchors.bottomMargin: 44
            width: 150
            height: 30
            radius: 4
            color: Qt.rgba(0.04, 0.06, 0.09, 0.88)
            border.width: 1
            border.color: "#2E4A66"

            Text {
                anchors.centerIn: parent
                text: "按 M 关闭大地图"
                color: "#9FB2C6"
                font.pixelSize: 11
            }
        }
    }


    // 哨兵固定为全自动，不再弹选择框

}
