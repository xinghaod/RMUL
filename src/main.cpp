// SPDX-License-Identifier: MIT
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlEngine>
#include <QImage>
#include <QQuickStyle>
#include <QDebug>
#include <QDateTime>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>

#include "UlMatch.h"
#include "ProtocolFeed.h"
#include "InputController.h"
#include "VideoReceiver.h"
#include "VideoItem.h"
#include "MqttFeed.h"
#include "CustomControllerLink.h"

static void fileLogger(QtMsgType type, const QMessageLogContext &, const QString &msg)
{
    QFile f(QStringLiteral("qml_log.txt"));
    if (f.open(QIODevice::WriteOnly | QIODevice::Append)) {
        f.write(QDateTime::currentDateTime().toString("hh:mm:ss ").toUtf8());
        f.write(msg.toUtf8());
        f.write("\n");
    }
}

int main(int argc, char *argv[])
{
    qInstallMessageHandler(fileLogger);
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("RMUL2027Client"));

    QQuickStyle::setStyle(QStringLiteral("Basic"));

    UlMatch match;
    match.setObjectName(QStringLiteral("ulMatch"));

    // 模式：--live 或 RM_UL_MODE=live 走实机；默认演示
    bool liveMode = false;
    for (int i = 1; i < argc; ++i) {
        if (QString::fromLocal8Bit(argv[i]) == QStringLiteral("--live"))
            liveMode = true;
    }
    if (qEnvironmentVariableIsSet("RM_UL_MODE"))
        liveMode = (qEnvironmentVariable("RM_UL_MODE").compare(
                        QStringLiteral("live"), Qt::CaseInsensitive) == 0);
    match.setDemoMode(!liveMode);

    // 赛制：--duel 或 RM_UL_MATCH=duel 走步兵对抗赛（1v1，5m x 5m）
    bool duelMode = false;
    for (int i = 1; i < argc; ++i) {
        if (QString::fromLocal8Bit(argv[i]) == QStringLiteral("--duel"))
            duelMode = true;
    }
    if (qEnvironmentVariableIsSet("RM_UL_MATCH"))
        duelMode = (qEnvironmentVariable("RM_UL_MATCH").compare(
                        QStringLiteral("duel"), Qt::CaseInsensitive) == 0);
    match.setDuelMode(duelMode);
    // 预置性能体系（可选）：RM_UL_PERF="shooter,chassis"，1=冷却优先/1=血量优先
    if (qEnvironmentVariableIsSet("RM_UL_PERF")) {
        const QStringList parts = qEnvironmentVariable("RM_UL_PERF").split(',');
        if (parts.size() == 2)
            match.selectPerformance(parts[0].toInt(), parts[1].toInt());
    }

    qInfo() << "[mode] 最终模式 =" << (liveMode ? "live" : "demo")
            << "/" << (duelMode ? "1v1" : "3v3");

    // 官方通道：MQTT（tcp://host:3333，protobuf）
    MqttFeed mqtt(&match);
    {
        const QString uri = qEnvironmentVariableIsSet("RM_UL_MQTT_URI")
            ? qEnvironmentVariable("RM_UL_MQTT_URI")
            : QStringLiteral("tcp://127.0.0.1:3333");
        const QString clientId = qEnvironmentVariableIsSet("RM_UL_MQTT_CLIENT_ID")
            ? qEnvironmentVariable("RM_UL_MQTT_CLIENT_ID")
            : QStringLiteral("rmul2027_client");
        // 连接状态 → 比赛状态机（断线清同步标记，重连等首帧）
    QObject::connect(&mqtt, &MqttFeed::connectionChanged,
                     [&match](bool online) { match.setFeedOnline(online); });

    mqtt.start(uri, clientId);
    }

    // 调试用 UDP 裸帧通道（仅当显式设置 RM_UL_UDP_PORT 时启用）
    ProtocolFeed feed(&match);
    if (qEnvironmentVariableIsSet("RM_UL_UDP_PORT")) {
        feed.start(static_cast<quint16>(qEnvironmentVariableIntValue("RM_UL_UDP_PORT")));
        qInfo() << "[feed] UDP 调试通道已启用";
    } else {
        qInfo() << "[feed] UDP 通道未启用（设 RM_UL_UDP_PORT 可开启模拟喂包）";
    }

    // 自定义控制器链路：固定 50 Hz 双向通信（UDP）
    CustomControllerLink ctrl(&match);
    {
        const QString host = qEnvironmentVariableIsSet("RM_UL_CTRL_HOST")
            ? qEnvironmentVariable("RM_UL_CTRL_HOST")
            : QStringLiteral("127.0.0.1");
        const quint16 port = static_cast<quint16>(
            qEnvironmentVariableIsSet("RM_UL_CTRL_PORT")
                ? qEnvironmentVariableIntValue("RM_UL_CTRL_PORT") : 9001);
        const quint16 localPort = static_cast<quint16>(
            qEnvironmentVariableIsSet("RM_UL_CTRL_LOCAL_PORT")
                ? qEnvironmentVariableIntValue("RM_UL_CTRL_LOCAL_PORT") : 9000);
        const int hz = qEnvironmentVariableIsSet("RM_UL_CTRL_HZ")
            ? qEnvironmentVariableIntValue("RM_UL_CTRL_HZ") : 50;
        ctrl.setMqtt(&mqtt);

        // RM_UL_CTRL_IFACE=serial 时走 USB 虚拟串口，否则走 UDP
        const QString iface = qEnvironmentVariableIsSet("RM_UL_CTRL_IFACE")
            ? qEnvironmentVariable("RM_UL_CTRL_IFACE").toLower()
            : QStringLiteral("udp");
        if (iface == QStringLiteral("serial")) {
            const QString com = qEnvironmentVariableIsSet("RM_UL_CTRL_SERIAL")
                ? qEnvironmentVariable("RM_UL_CTRL_SERIAL")
                : QStringLiteral("COM3");
            const int baud = qEnvironmentVariableIsSet("RM_UL_CTRL_BAUD")
                ? qEnvironmentVariableIntValue("RM_UL_CTRL_BAUD") : 115200;
            ctrl.startSerial(com, baud, hz);
        } else {
            ctrl.start(host, port, localPort, hz);
        }
    }

    InputController input(&match);

    VideoReceiver video;
    video.start(static_cast<quint16>(qEnvironmentVariableIntValue("RM_UL_VIDEO_PORT") > 0
                                     ? qEnvironmentVariableIntValue("RM_UL_VIDEO_PORT") : 3334));
    qmlRegisterType<VideoItem>("RMUL.Video", 1, 0, "VideoItem");

    // ---------------- 可配置队名（rmul_config.json / 环境变量） ----------------
    // 优先级：环境变量 > rmul_config.json > 默认值
    QString teamRedName = QStringLiteral("红方战队");
    QString teamBlueName = QStringLiteral("蓝方战队");
    int roundNo = 1;
    int roundTotal = 1;
    {
        QFile cfg(QStringLiteral("rmul_config.json"));
        if (cfg.open(QIODevice::ReadOnly)) {
            const auto doc = QJsonDocument::fromJson(cfg.readAll());
            const auto obj = doc.object();
            teamRedName = obj.value(QStringLiteral("redTeamName")).toString(teamRedName);
            teamBlueName = obj.value(QStringLiteral("blueTeamName")).toString(teamBlueName);
            roundNo = obj.value(QStringLiteral("round")).toInt(roundNo);
            roundTotal = obj.value(QStringLiteral("totalRounds")).toInt(roundTotal);
        }
        if (qEnvironmentVariableIsSet("RM_UL_RED_TEAM"))
            teamRedName = qEnvironmentVariable("RM_UL_RED_TEAM");
        if (qEnvironmentVariableIsSet("RM_UL_BLUE_TEAM"))
            teamBlueName = qEnvironmentVariable("RM_UL_BLUE_TEAM");
        if (qEnvironmentVariableIsSet("RM_UL_ROUND"))
            roundNo = qEnvironmentVariableIntValue("RM_UL_ROUND");
        if (qEnvironmentVariableIsSet("RM_UL_ROUND_TOTAL"))
            roundTotal = qEnvironmentVariableIntValue("RM_UL_ROUND_TOTAL");
        roundNo = qBound(1, roundNo, qMax(1, roundTotal));
        qInfo() << "[config] teams:" << teamRedName << "vs" << teamBlueName
                << " round:" << roundNo << "/" << roundTotal;
    }

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("match"), &match);
    engine.rootContext()->setContextProperty(QStringLiteral("feed"), &feed);
    engine.rootContext()->setContextProperty(QStringLiteral("input"), &input);
    engine.rootContext()->setContextProperty(QStringLiteral("video"), &video);
    engine.rootContext()->setContextProperty(QStringLiteral("mqtt"), &mqtt);
    engine.rootContext()->setContextProperty(QStringLiteral("ctrlLink"), &ctrl);

    // 键鼠真实下行
    input.setMqtt(&mqtt);

    // 下行指令：UlMatch 的请求信号 → MQTT 发布
    QObject::connect(&match, &UlMatch::exchangeRequested, &mqtt,
                     [&mqtt](int kind, int count) {
                         // CommonCommand：17mm 兑换=1，42mm 兑换=2
                         mqtt.sendCommonCommand(kind == 0 ? 1 : 2, count);
                     });
    QObject::connect(&match, &UlMatch::mapClickRequested, &mqtt,
                     [&mqtt](int mode, int type, int enemyId, float x, float y) {
                         mqtt.sendMapClickCmd(mode, type, enemyId, x, y);
                     });
    QObject::connect(&match, &UlMatch::sentryCtrlRequested, &mqtt,
                     [&mqtt](int cmd) { mqtt.sendSentryCtrlCommand(cmd); });
    engine.rootContext()->setContextProperty(QStringLiteral("teamRed"), teamRedName);
    engine.rootContext()->setContextProperty(QStringLiteral("teamBlue"), teamBlueName);
    engine.rootContext()->setContextProperty(QStringLiteral("roundNo"), roundNo);
    engine.rootContext()->setContextProperty(QStringLiteral("roundTotal"), roundTotal);
    engine.loadFromModule("RMUL", "Main");

    if (engine.rootObjects().isEmpty()) {
        qWarning() << "[startup] QML load failed";
        return -1;
    }

    return app.exec();
}
