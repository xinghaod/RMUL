import QtQuick
import QtQuick.Layouts
import RMUL.Video 1.0

// 操作手视角：对齐 UC 客户端布局
// 图传全屏 + 顶部双方阵容 + 中央时间/控制度 + 右侧事件 + 左下自身 + 右下小地图
Item {
    id: root

    property var allyRobots: match.allyRobots
    property var enemyRobots: match.enemyRobots
    property var selfSlot: match.duelMode ? 1 : 3   // 对抗赛只有 1 号

    // ---------------- 击杀播报列表（MOBA 风格，对齐 UC）----------------
    property var killFeed: []

    function pushKillFeed(ki) {
        if (!ki || !ki.killerText)
            return
        var list = root.killFeed.slice()
        list.unshift({
            killer: String(ki.killerText || ""),
            victim: String(ki.victimText || ""),
            killerTeam: Number(ki.killerTeam || 0),
            victimTeam: Number(ki.victimTeam || 0),
            title: String(ki.title || "击败")
        })
        if (list.length > 4)
            list = list.slice(0, 4)
        root.killFeed = list
    }

    Connections {
        target: match
        function onKillInfoChanged() { root.pushKillFeed(match.killInfo) }
    }

    // 与 UC 一致：按阵营 + 机型取头像（红/蓝各一套）
    function avatarFor(slot, team) {
        var kind = Number(slot) === 1 ? "hero"
                 : (Number(slot) === 7 ? "sentry" : "infantry")
        var side = Number(team) === 1 ? "blue" : "red"
        return "qrc:/RMUL/assets/robots/" + side + "_" + kind + ".png"
    }

    function selfRobot() {
        var list = match.allyRobots || []
        for (var i = 0; i < list.length; ++i)
            if (Number(list[i].slot) === root.selfSlot) return list[i]
        return list.length > 0 ? list[0] : null
    }

    // ---------------- 图传背景 ----------------
    VideoItem {
        id: videoView
        anchors.fill: parent
        visible: typeof video !== "undefined" && video.frames > 0
    }

    Connections {
        target: typeof video !== "undefined" ? video : null
        function onFrameReady(image) { videoView.setFrame(image) }
    }

    Column {
        anchors.centerIn: parent
        visible: typeof video === "undefined" || video.frames === 0
        spacing: 6

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: "等待图传…"
            color: "#51667A"
            font.pixelSize: 20
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: "udp://0.0.0.0:3334"
            color: "#33465A"
            font.pixelSize: 12
        }
    }

    // 上下压暗，保证 HUD 可读
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#CC04070C" }
            GradientStop { position: 0.16; color: "#00000000" }
            GradientStop { position: 0.84; color: "#00000000" }
            GradientStop { position: 1.0; color: "#E604070C" }
        }
    }

    // ---------------- 顶部：与指挥屏一致的 UC 标头 ----------------
    TopHud {
        id: operatorTopHud
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 150
        z: 60
    }

    // ---------------- 左上：己方阵容 ----------------
    Row {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.leftMargin: 14
        anchors.topMargin: 162
        spacing: 8

        Repeater {
            model: root.allyRobots

            Rectangle {
                width: 132
                height: 54
                radius: 4
                color: modelData.alive ? "#CC0E1621" : "#CC2A1012"
                border.width: modelData.alive ? 1 : 2
                border.color: modelData.alive
                              ? (modelData.weak ? "#8A6A2A" : "#7A1F22")
                              : "#FF4D4F"

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 5
                    spacing: 6

                    Image {
                        Layout.preferredWidth: 44
                        Layout.preferredHeight: 40
                        fillMode: Image.PreserveAspectFit
                        opacity: modelData.alive ? 1.0 : 0.35
                        source: root.avatarFor(modelData.slot, modelData.team)
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 3

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 4

                            Text {
                                text: modelData.slot + " " + modelData.name
                                color: "#E8EFF6"
                                font.pixelSize: 11
                                font.bold: true
                            }

                            Item { Layout.fillWidth: true }

                            Text {
                                text: modelData.alive
                                      ? Math.round(modelData.hp)
                                      : ("复活 " + Math.ceil(Number(modelData.respawnLeft || 0)) + "s")
                                color: modelData.alive ? "#9FB2C6" : "#E0A03B"
                                font.pixelSize: 10
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            height: 5
                            radius: 2
                            color: "#1B2530"

                            Rectangle {
                                height: parent.height
                                radius: 2
                                color: modelData.alive ? "#E03B3B" : "#5A3030"
                                width: parent.width * Math.max(0, Math.min(1, modelData.hp / Math.max(1, modelData.maxHp)))
                            }
                        }
                    }
                }

                // 阵亡标记：红框 + 斜杠 + 阵亡
                Rectangle {
                    anchors.fill: parent
                    radius: 4
                    visible: !modelData.alive
                    color: "#66000000"

                    Rectangle {
                        anchors.centerIn: parent
                        width: parent.width * 0.9
                        height: 2
                        color: "#FF4D4F"
                        rotation: -18
                        opacity: 0.85
                    }

                    Text {
                        anchors.centerIn: parent
                        text: "阵亡"
                        color: "#FF6B6B"
                        font.pixelSize: 15
                        font.bold: true
                        style: Text.Outline
                        styleColor: "#000000"
                    }
                }
            }
        }
    }

    // ---------------- 右上：敌方阵容 ----------------
    Row {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.rightMargin: 14
        anchors.topMargin: 162
        spacing: 8
        layoutDirection: Qt.RightToLeft

        Repeater {
            model: root.enemyRobots

            Rectangle {
                width: 118
                height: 54
                radius: 4
                color: modelData.alive ? "#CC0E1621" : "#CC2A1012"
                border.width: modelData.alive ? 1 : 2
                border.color: modelData.alive ? "#1F4A7A" : "#FF4D4F"

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 5
                    spacing: 6

                    Image {
                        Layout.preferredWidth: 40
                        Layout.preferredHeight: 38
                        fillMode: Image.PreserveAspectFit
                        opacity: modelData.alive ? 0.85 : 0.3
                        source: root.avatarFor(modelData.slot, modelData.team)
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 3

                        Text {
                            text: modelData.slot + " " + modelData.name
                            color: "#E8EFF6"
                            font.pixelSize: 11
                            font.bold: true
                        }

                        Text {
                            // 对抗赛双方血量都已知，直接显示；3v3 敌方血量协议不给
                            text: !modelData.alive
                                  ? "已击毁"
                                  : (match.duelMode
                                  ? (Math.round(Number(modelData.hp || 0)) + " / "
                                     + Math.round(Number(modelData.maxHp || 350)))
                                     : "位置已知")
                            color: !modelData.alive ? "#FF6B6B"
                                   : (match.duelMode ? "#9CC0FF" : "#5C7A96")
                            font.pixelSize: 10
                            font.bold: match.duelMode || !modelData.alive
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            height: 4
                            radius: 2
                            color: "#1B2530"

                            Rectangle {
                                height: parent.height
                                radius: 2
                                color: "#4D8CFF"
                                width: match.duelMode
                                       ? parent.width * Math.max(0, Math.min(1,
                                           Number(modelData.hp || 0) / Math.max(1, Number(modelData.maxHp || 350))))
                                       : (modelData.alive ? parent.width : 0)
                            }
                        }
                    }
                }

                // 已击毁标记
                Rectangle {
                    anchors.fill: parent
                    radius: 4
                    visible: !modelData.alive
                    color: "#66000000"

                    Rectangle {
                        anchors.centerIn: parent
                        width: parent.width * 0.9
                        height: 2
                        color: "#FF4D4F"
                        rotation: -18
                        opacity: 0.85
                    }

                    Text {
                        anchors.centerIn: parent
                        text: "已击毁"
                        color: "#FF6B6B"
                        font.pixelSize: 13
                        font.bold: true
                        style: Text.Outline
                        styleColor: "#000000"
                    }
                }
            }
        }
    }


    // ---------------- 右侧：击杀播报（对齐 UC 样式）----------------
    Column {
        id: killFeedColumn
        anchors.right: parent.right
        anchors.rightMargin: 14
        anchors.top: parent.top
        anchors.topMargin: 286       // 放在敌方阵容条下方
        width: 252
        spacing: 4
        z: 60

        Repeater {
            model: root.killFeed

            Rectangle {
                required property var modelData
                width: killFeedColumn.width
                height: 26
                radius: 3
                color: "#E60B1220"
                border.width: 1
                border.color: modelData.killerTeam === 0 ? "#E03B3B" : "#4D8CFF"

                Row {
                    anchors.centerIn: parent
                    spacing: 6

                    Text {
                        text: modelData.killer
                        color: modelData.killerTeam === 0 ? "#FF6B6B" : "#6BA8FF"
                        font.pixelSize: 12
                        font.bold: true
                    }

                    Text {
                        text: "✕"
                        color: "#8FA3B8"
                        font.pixelSize: 11
                    }

                    Text {
                        text: modelData.victim
                        color: modelData.victimTeam === 0 ? "#FF6B6B" : "#6BA8FF"
                        font.pixelSize: 12
                        font.bold: true
                    }
                }
            }
        }
    }

    // ---------------- 右侧：事件播报（单栏，左侧色条，对齐 UC）----------------
    Rectangle {
        // 3v3：右侧中段；对抗赛：贴在小地图上方，形成右侧一列
        x: parent.width - width - 14
        y: match.duelMode ? (parent.height - minimapItem.height - height - 24) : 420
        width: match.duelMode ? minimapItem.width : 252
        height: match.duelMode ? 240 : Math.min(parent.height * 0.33, 300)
        radius: 4
        color: "#B3080E16"
        border.width: 1
        border.color: "#1B2A3A"

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 8
            spacing: 4

            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                Rectangle { width: 3; height: 13; color: "#FFB13B" }
                Text {
                    text: "战场事件"
                    color: "#DCE7F2"
                    font.pixelSize: 12
                    font.bold: true
                }
                Item { Layout.fillWidth: true }
                Text {
                    text: "LATEST"
                    color: "#FFB13B"
                    font.pixelSize: 9
                }
            }

            ListView {
                id: eventList
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 3
                model: match.events

                delegate: Rectangle {
                    width: eventList.width
                    height: 26
                    radius: 2
                    color: "#8C0E1621"

                    // 左侧分类色条
                    Rectangle {
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: 3
                        color: modelData.kind === "kill" ? "#FF4D4F"
                             : (modelData.kind === "area" ? "#4D8CFF"
                             : (modelData.kind === "gold" ? "#FFB13B" : "#7ED957"))
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        anchors.rightMargin: 6
                        spacing: 6

                        Text {
                            text: modelData.time
                            color: "#6F8296"
                            font.pixelSize: 9
                        }

                        Text {
                            Layout.fillWidth: true
                            text: modelData.text
                            color: modelData.kind === "kill" ? "#FFC0C0"
                                 : (modelData.kind === "area" ? "#BFD9F5"
                                 : (modelData.kind === "gold" ? "#FFE0A0" : "#C9F0D4"))
                            font.pixelSize: 10
                            elide: Text.ElideRight
                        }
                    }
                }
            }
        }
    }

    // ---------------- 左下：自身状态（UC 布局）----------------
    Rectangle {
        id: selfPanel
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.leftMargin: 14
        anchors.bottomMargin: 14
        width: 470
        height: 118
        radius: 4
        color: "#CC0B1119"
        border.width: 1
        border.color: "#22303F"

        RowLayout {
            anchors.fill: parent
            anchors.margins: 8
            spacing: 10

            // 机器人头像
            Item {
                Layout.preferredWidth: 74
                Layout.preferredHeight: 74

                Image {
                    anchors.fill: parent
                    fillMode: Image.PreserveAspectFit
                    source: root.avatarFor(root.selfSlot, 0)
                }

                Rectangle {
                    anchors.left: parent.left
                    anchors.bottom: parent.bottom
                    width: 22; height: 22; radius: 11
                    color: "#E03B3B"
                    border.width: 2
                    border.color: "#0B1220"

                    Text {
                        anchors.centerIn: parent
                        text: String(root.selfSlot)
                        color: "#FFFFFF"
                        font.pixelSize: 10
                        font.bold: true
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 4

                RowLayout {
                    Layout.fillWidth: true

                    Text {
                        text: "自身状态"
                        color: "#8FA3B8"
                        font.pixelSize: 10
                    }

                    Item { Layout.fillWidth: true }

                    Text {
                        text: match.selfPowerOff ? "底盘断电" : "已出战"
                        color: match.selfPowerOff ? "#FF5A5A" : "#7ED957"
                        font.pixelSize: 10
                        font.bold: true
                    }
                }

                // 大血条 + 数值
                Item {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 30

                    Rectangle {
                        anchors.fill: parent
                        radius: 3
                        color: "#3A1216"

                        Rectangle {
                            height: parent.height
                            radius: 3
                            color: "#E03B3B"
                            width: {
                                var r = root.selfRobot()
                                if (!r) return 0
                                return parent.width * Math.max(0, Math.min(1, Number(r.hp) / Math.max(1, Number(r.maxHp))))
                            }
                        }

                        Text {
                            anchors.centerIn: parent
                            color: "#FFFFFF"
                            font.pixelSize: 16
                            font.bold: true
                            text: {
                                var r = root.selfRobot()
                                if (!r) return "-- / --"
                                return Math.round(Number(r.hp)) + " / " + Math.round(Number(r.maxHp))
                            }
                        }
                    }
                }

                // 增益摘要（0x0204 / 0x0209）
                Text {
                    id: buffSummary
                    Layout.fillWidth: true
                    visible: text.length > 0
                    elide: Text.ElideRight
                    color: "#7ED957"
                    font.pixelSize: 10
                    text: {
                        var parts = []
                        if (match.buffAttack > 0) parts.push("攻" + match.buffAttack + "%")
                        if (match.buffDefence > 0) parts.push("防" + match.buffDefence + "%")
                        if (match.buffCooling > 0) parts.push("冷+" + match.buffCooling)
                        if (match.buffRecovery > 0) parts.push("回血" + match.buffRecovery + "%")
                        if (match.buffVulnerability > 0) parts.push("易伤" + match.buffVulnerability + "%")
                        if (match.rfidSupply) parts.push("补给区")
                        if (match.rfidCenter) parts.push("中央")
                        if (match.rfidRedHighland) parts.push("R高地")
                        if (match.rfidBlueHighland) parts.push("B高地")
                        if (match.rfidTunnel) parts.push("隧道")
                        return parts.length ? ("增益 " + parts.join(" · ")) : ""
                    }
                }

                // 热量（0x0202）
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Text {
                        text: "热量"
                        color: "#6F8296"
                        font.pixelSize: 9
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        height: 5
                        radius: 2
                        color: "#1B2530"

                        Rectangle {
                            height: parent.height
                            radius: 2
                            readonly property real hr: Math.max(0, Math.min(1,
                                Number(match.selfHeat || 0) / Math.max(1, Number(match.selfHeatLimit || 260))))
                            color: hr > 0.9 ? "#FF5A5A" : (hr > 0.7 ? "#E0A03B" : "#4FD8FF")
                            width: parent.width * hr
                        }
                    }

                    Text {
                        text: Math.round(Number(match.selfHeat || 0)) + " / " + Number(match.selfHeatLimit || 0)
                        color: "#8FA3B8"
                        font.pixelSize: 9
                    }
                }

                // 缓冲能量 + 底盘功率（0x0201）
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Text {
                        text: "能量"
                        color: "#6F8296"
                        font.pixelSize: 9
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        height: 5
                        radius: 2
                        color: "#1B2530"

                        Rectangle {
                            height: parent.height
                            radius: 2
                            color: match.selfPowerOff ? "#E0A03B" : "#5FD3A0"
                            width: parent.width * Math.max(0, Math.min(1,
                                Number(match.selfEnergy || 0) / 60))
                        }
                    }

                    Text {
                        text: match.selfPowerOff ? "断电" : (Number(match.selfEnergy || 0) + " J")
                        color: match.selfPowerOff ? "#E0A03B" : "#8FA3B8"
                        font.pixelSize: 9
                    }

                    Text {
                        text: Number(match.selfPower || 0) + " W"
                        color: "#6F8296"
                        font.pixelSize: 9
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Text {
                        text: match.duelMode
                      ? ("弹量 17mm " + match.ammo17Red)
                      : ("弹量 42mm " + match.ammo42Red + " · 17mm " + match.ammo17Red)
                        color: "#9FB2C6"
                        font.pixelSize: 10
                    }

                    // 对抗赛回血提示（4.3.1：造成伤害的 50% 回血）
                    Text {
                        id: healIndicator
                        visible: match.duelMode && match.selfHealRate > 0.5
                        text: "回血 +" + Math.round(match.selfHealRate) + "/s"
                        color: "#5FD3A0"
                        font.pixelSize: 10
                        font.bold: true
                    }

                    Item { Layout.fillWidth: true }

                    Text {
                        text: "伤害差 " + (match.damageDiff >= 0 ? "+" : "") + match.damageDiff
                        color: "#FFD166"
                        font.pixelSize: 10
                    }
                }
            }
        }
    }


    // ---------------- 右下：兑换 + 哨兵控制（原指挥屏功能并入）----------------
    Rectangle {
        id: opActionPanel
        visible: !match.duelMode
        anchors.right: parent.right
        anchors.bottom: minimapItem.top
        anchors.rightMargin: 14
        anchors.bottomMargin: 10
        width: 252
        height: opSentryOpen ? 230 : 108
        radius: 4
        color: "#CC0B1220"
        border.width: 1
        border.color: "#2E4A66"
        z: 60

        property bool opSentryOpen: false

        Column {
            anchors.fill: parent
            anchors.margins: 8
            spacing: 6

            Row {
                spacing: 6
                width: parent.width

                Rectangle {
                    width: (parent.width - 6) / 2
                    height: 28
                    radius: 3
                    color: ex17.containsMouse ? "#1B3A2A" : "#14261C"
                    border.width: 1
                    border.color: "#2E7A55"

                    Text {
                        anchors.centerIn: parent
                        text: "换 17mm ×10"
                        color: "#CFF5E0"
                        font.pixelSize: 11
                        font.bold: true
                    }

                    MouseArea {
                        id: ex17
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: match.exchangeAmmo(0, 10)
                    }
                }

                Rectangle {
                    width: (parent.width - 6) / 2
                    height: 28
                    radius: 3
                    color: ex42.containsMouse ? "#3A2E12" : "#241E10"
                    border.width: 1
                    border.color: "#7A5E22"

                    Text {
                        anchors.centerIn: parent
                        text: "换 42mm ×1"
                        color: "#FFE7B0"
                        font.pixelSize: 11
                        font.bold: true
                    }

                    MouseArea {
                        id: ex42
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: match.exchangeAmmo(1, 1)
                    }
                }
            }

            // 重装模块化 42mm 装配（3.3.6）
            Row {
                id: assemblyRow
                spacing: 6
                width: parent.width

                Repeater {
                    model: [
                        { t: "开始兑换", op: 0 },
                        { t: "确认装配", op: 1 },
                        { t: "取消装配", op: 2 }
                    ]

                    Rectangle {
                        required property var modelData
                        width: (assemblyRow.width - 12) / 3
                        height: 22
                        radius: 3
                        color: asmArea.containsMouse ? "#2A1E3A" : "#1A1426"
                        border.width: 1
                        border.color: "#6B4FA0"

                        Text {
                            anchors.centerIn: parent
                            text: modelData.t
                            color: "#D8C4FF"
                            font.pixelSize: 9
                        }

                        MouseArea {
                            id: asmArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                if (typeof mqtt !== "undefined" && mqtt.sendAssemblyCommand)
                                    mqtt.sendAssemblyCommand(modelData.op, 0)
                            }
                        }
                    }
                }
            }

            // 哨兵控制开关
            Rectangle {
                width: parent.width
                height: 28
                radius: 3
                color: sentryToggle.containsMouse ? "#16324A" : "#0E1A26"
                border.width: 1
                border.color: opActionPanel.opSentryOpen ? "#FFD166" : "#22405C"

                Text {
                    anchors.centerIn: parent
                    text: opActionPanel.opSentryOpen ? "收起哨兵控制" : "哨兵控制"
                    color: opActionPanel.opSentryOpen ? "#FFD166" : "#C6D6E6"
                    font.pixelSize: 11
                    font.bold: true
                }

                MouseArea {
                    id: sentryToggle
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: opActionPanel.opSentryOpen = !opActionPanel.opSentryOpen
                }
            }

            // 11 条指令
            Grid {
                visible: opActionPanel.opSentryOpen
                columns: 2
                spacing: 4
                width: parent.width

                Repeater {
                    model: [
                        { id: 1,  t: "补血点补弹" }, { id: 3,  t: "远程补弹" },
                        { id: 4,  t: "远程回血" },  { id: 5,  t: "确认复活" },
                        { id: 6,  t: "金币复活" },  { id: 7,  t: "进攻姿态" },
                        { id: 8,  t: "防御姿态" },  { id: 9,  t: "移动姿态" },
                        { id: 10, t: "强化进攻" },  { id: 11, t: "强化防御" },
                        { id: 12, t: "强化移动" }
                    ]

                    Rectangle {
                        required property var modelData
                        width: (opActionPanel.width - 20) / 2
                        height: 18
                        radius: 3
                        color: cmdArea.containsMouse ? "#16324A" : "#0E1A26"
                        border.width: 1
                        border.color: "#22405C"

                        Text {
                            anchors.centerIn: parent
                            text: modelData.t
                            color: "#C6D6E6"
                            font.pixelSize: 9
                        }

                        MouseArea {
                            id: cmdArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                if (typeof mqtt !== "undefined" && mqtt.sendSentryCtrlCommand)
                                    mqtt.sendSentryCtrlCommand(modelData.id)
                            }
                        }
                    }
                }
            }

            // 0x020D 哨兵决策
            Text {
                width: parent.width
                visible: opActionPanel.opSentryOpen
                text: "远程补弹 " + match.sentryRemoteAmmo + " 次 · 远程回血 " + match.sentryRemoteHeal + " 次"
                color: "#8FA3B8"
                font.pixelSize: 9
            }
        }
    }

    // ---------------- 右下：小地图 ----------------
    MiniMap {
        id: minimapItem
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: 14
        anchors.bottomMargin: 14
        width: match.duelMode ? 220 : 300
        height: match.duelMode ? 220 : 200
    }


    // ---------------- 右上：性能状态（帧率 / CPU / 延迟）----------------
    Rectangle {
        id: perfHud
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.topMargin: 222
        anchors.leftMargin: 14
        width: 460
        height: 26
        radius: 3
        color: "#B3080E16"
        border.width: 1
        border.color: "#22303F"

        Row {
            anchors.centerIn: parent
            spacing: 10

            Text {
                text: "FPS " + (typeof video !== "undefined" ? video.fps.toFixed(0) : "--")
                color: (typeof video !== "undefined" && video.fps >= 25) ? "#7ED957"
                     : (typeof video !== "undefined" && video.fps >= 10 ? "#FFD166" : "#FF6B6B")
                font.pixelSize: 11
                font.bold: true
            }

            Text {
                text: "CPU " + (typeof video !== "undefined" ? video.cpuPercent : 0) + "%"
                color: "#9FD0FF"
                font.pixelSize: 11
            }

            Text {
                text: "延迟 " + (typeof video !== "undefined" ? video.latencyMs : 0) + "ms"
                color: "#B9CBDB"
                font.pixelSize: 11
            }

            Text {
                text: (typeof video !== "undefined" ? video.codecText : "-")
                      + (typeof video !== "undefined" && video.droppedFrames > 0
                         ? (" 丢" + video.droppedFrames) : "")
                color: "#8FA3B8"
                font.pixelSize: 11
            }

            // MQTT 链路：每秒消息数 + 最近一条消息距今毫秒
            Text {
                text: "MQ " + (typeof mqtt !== "undefined" ? mqtt.msgRate : 0) + "/s"
                color: (typeof mqtt !== "undefined" && mqtt.msgRate > 0) ? "#7ED957" : "#FF6B6B"
                font.pixelSize: 11
                font.bold: true
            }

            Text {
                text: {
                    if (typeof mqtt === "undefined" || mqtt.lastMsgAgeMs < 0)
                        return "无数据"
                    return "最后 " + mqtt.lastMsgAgeMs + "ms"
                }
                color: (typeof mqtt !== "undefined" && mqtt.lastMsgAgeMs >= 0
                        && mqtt.lastMsgAgeMs < 1000) ? "#B9CBDB" : "#E0A03B"
                font.pixelSize: 11
            }
        }
    }

    // ---------------- 中央：准星 ----------------
    Item {
        anchors.centerIn: parent
        width: 46
        height: 46

        Rectangle {
            anchors.centerIn: parent
            width: 2; height: 14
            color: "#C7D6E5"
        }
        Rectangle {
            anchors.centerIn: parent
            width: 14; height: 2
            color: "#C7D6E5"
        }
        Rectangle {
            anchors.centerIn: parent
            width: 22; height: 22
            radius: 11
            color: "transparent"
            border.width: 1
            border.color: "#66C7D6E5"
        }
    }

    // ---------------- 中下：态势提示 ----------------
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 150
        width: 420
        height: 56
        radius: 4
        color: "#B3080E16"
        border.width: 1
        border.color: "#2E4A66"

        Column {
            anchors.centerIn: parent
            spacing: 3

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: match.hintText
                color: "#9FD0FF"
                font.pixelSize: 12
                font.bold: true
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "M 切换大地图"
                color: "#6F8296"
                font.pixelSize: 10
            }
        }
    }

    // ---------------- 击杀播报 ----------------
    Item {
        id: killBanner
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.verticalCenter: parent.verticalCenter
        anchors.verticalCenterOffset: -210
        width: 460
        height: 110
        visible: bannerVisible
        z: 50

        property var ki: match.killInfo
        property bool bannerVisible: false

        Timer {
            id: bannerTimer
            interval: 2600
            onTriggered: killBanner.bannerVisible = false
        }

        Connections {
            target: match
            function onKillInfoChanged() {
                killBanner.bannerVisible = true
                bannerTimer.restart()
            }
        }

        Row {
            anchors.centerIn: parent
            spacing: 20

            Item {
                width: 84; height: 84

                Rectangle {
                    anchors.fill: parent
                    radius: 42
                    color: killBanner.ki.killerTeam === 0 ? "#33E03B3B" : "#334D8CFF"
                    border.width: 3
                    border.color: killBanner.ki.killerTeam === 0 ? "#E03B3B" : "#4D8CFF"
                }

                Image {
                    anchors.fill: parent
                    anchors.margins: 6
                    fillMode: Image.PreserveAspectFit
                    source: root.avatarFor(killBanner.ki.killerSlot, killBanner.ki.killerTeam)
                }

                Rectangle {
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.rightMargin: -4
                    anchors.bottomMargin: -4
                    width: 26; height: 26; radius: 13
                    color: killBanner.ki.killerTeam === 0 ? "#E03B3B" : "#4D8CFF"
                    border.width: 2
                    border.color: "#0B1220"

                    Text {
                        anchors.centerIn: parent
                        text: killBanner.ki.killerSlot || ""
                        color: "#FFFFFF"
                        font.pixelSize: 12
                        font.bold: true
                    }
                }
            }

            Column {
                anchors.verticalCenter: parent.verticalCenter
                spacing: 2

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: killBanner.ki.title || "击败"
                    color: "#FFD166"
                    font.pixelSize: 28
                    font.bold: true
                    style: Text.Outline
                    styleColor: "#000000"
                }

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: killBanner.ki.victimText || ""
                    color: "#E8EFF6"
                    font.pixelSize: 12
                    style: Text.Outline
                    styleColor: "#000000"
                }
            }

            Item {
                width: 84; height: 84

                Rectangle {
                    anchors.fill: parent
                    radius: 42
                    color: killBanner.ki.victimTeam === 0 ? "#33E03B3B" : "#334D8CFF"
                    border.width: 3
                    border.color: killBanner.ki.victimTeam === 0 ? "#E03B3B" : "#4D8CFF"
                    opacity: 0.7
                }

                Image {
                    anchors.fill: parent
                    anchors.margins: 6
                    fillMode: Image.PreserveAspectFit
                    opacity: 0.55
                    source: root.avatarFor(killBanner.ki.victimSlot, killBanner.ki.victimTeam)
                }

                Item {
                    anchors.fill: parent
                    rotation: -45

                    Rectangle {
                        anchors.centerIn: parent
                        width: parent.width * 1.05
                        height: 8
                        radius: 4
                        color: "#E03B3B"
                    }
                }

                Rectangle {
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.rightMargin: -4
                    anchors.bottomMargin: -4
                    width: 26; height: 26; radius: 13
                    color: killBanner.ki.victimTeam === 0 ? "#E03B3B" : "#4D8CFF"
                    border.width: 2
                    border.color: "#0B1220"

                    Text {
                        anchors.centerIn: parent
                        text: killBanner.ki.victimSlot || ""
                        color: "#FFFFFF"
                        font.pixelSize: 12
                        font.bold: true
                    }
                }
            }
        }
    }

    // ---------------- 金币飘字 ----------------
    Item {
        id: goldToast
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 230
        width: 220
        height: 40
        visible: false

        property int lastGold: 0
        property bool ready: false

        function show(amount) {
            goldLabel.text = (amount >= 0 ? "+" : "") + amount + " 金币"
            visible = true
            toastTimer.restart()
            toastAnim.restart()
        }

        Connections {
            target: match
            function onChanged() {
                var g = match.goldRed
                if (!goldToast.ready) { goldToast.lastGold = g; goldToast.ready = true; return }
                if (g !== goldToast.lastGold) {
                    goldToast.show(g - goldToast.lastGold)
                    goldToast.lastGold = g
                }
            }
        }

        Timer {
            id: toastTimer
            interval: 1800
            onTriggered: goldToast.visible = false
        }

        NumberAnimation {
            id: toastAnim
            target: goldToast
            property: "opacity"
            from: 1.0
            to: 0.0
            duration: 1800
        }

        Text {
            id: goldLabel
            anchors.centerIn: parent
            color: "#FFD166"
            font.pixelSize: 22
            font.bold: true
            style: Text.Outline
            styleColor: "#000000"
        }
    }
}
