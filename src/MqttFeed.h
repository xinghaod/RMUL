// SPDX-License-Identifier: MIT
/**
 * @file MqttFeed.h
 * @brief UL 客户端的 MQTT 通道：接官方赛事引擎服务器（tcp://host:3333）。
 *
 * - 订阅：Event / RobotPosition / RobotStaticStatus / RobotDynamicStatus / Buff /
 *         PenaltyInfo / SentryCtrlResult / MapClickInfo 等
 * - 发布：KeyboardMouseControl / CommonCommand / MapClickCmd / SentryCtrlCommand 等
 */

#ifndef MQTTFEED_H
#define MQTTFEED_H

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <atomic>
#include <QQueue>
#include <QMutex>

class UlMatch;

class MqttFeed : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool connected READ isConnected NOTIFY connectionChanged)
    Q_PROPERTY(int sentCommands READ sentCommands NOTIFY sentCommandsChanged)
    Q_PROPERTY(int msgRate READ msgRate NOTIFY statsChanged)
    Q_PROPERTY(int lastMsgAgeMs READ lastMsgAgeMs NOTIFY statsChanged)

public:
    explicit MqttFeed(UlMatch *match, QObject *parent = nullptr);
    ~MqttFeed() override;

    bool start(const QString &uri, const QString &clientId);
    bool isConnected() const { return m_connected; }
    int sentCommands() const { return m_sentCommands; }
    int msgRate() const { return m_msgRate; }
    int lastMsgAgeMs() const;
    QString lastError() const { return m_lastError; }

    /// 发布一条 protobuf 消息到指定 topic
    bool publish(const QString &topic, const QByteArray &payload);

    // ---- 下行指令（2027 协议） ----
    bool sendKeyboardMouseControl(int mouseX, int mouseY,
                                  bool leftDown, bool rightDown,
                                  bool keyboardValue,
                                  bool useMouse, bool useKeyboard);
    bool sendCommonCommand(int commandId, int param = 0);
    bool sendMapClickCmd(int mode, int type, int enemyId, float x, float y, int ascii = 0);
    bool sendSentryCtrlCommand(int commandId);
    bool sendRuneActivate(bool activate);
    bool sendDartCommand(int targetId, bool open, bool launchConfirm);
    bool sendRobotPerformanceSelection(int shooter, int chassis, int sentryControl);
    bool sendAssemblyCommand(int commandId, int param);
    bool sendCustomControl(const QByteArray &data);

signals:
    void connectionChanged(bool connected);
    void sentCommandsChanged();
    void statsChanged();
    void topicReceived(const QString &topic, int bytes);

private:
    void onMessage(const QString &topic, const QByteArray &payload);
    /// paho 回调线程仅入队，主线程定时取出处理（避免跨线程直接调用）
    void enqueueMessage(const QString &topic, const QByteArray &payload);
    void drainQueue();

    struct PendingMessage {
        QString topic;
        QByteArray payload;
    };
    QQueue<PendingMessage> m_queue;
    QMutex m_queueMutex;
    QTimer m_drainTimer;
    void handleEvent(const QByteArray &payload);
    void handleRobotPosition(const QByteArray &payload);
    void handleRobotStatic(const QByteArray &payload);
    void handleRobotDynamic(const QByteArray &payload);
    void handleBuff(const QByteArray &payload);
    void handlePenalty(const QByteArray &payload);
    void handleSentryCtrlResult(const QByteArray &payload);
    void handleMapClickInfo(const QByteArray &payload);
    void handleGameStatus(const QByteArray &payload);

    UlMatch *m_match = nullptr;
    void *m_client = nullptr;        // MQTTClient
    bool m_connected = false;
    int m_sentCommands = 0;
    QTimer m_statsTimer;
    int m_msgRate = 0;
    int m_msgCount = 0;
    qint64 m_lastMsgMs = 0;
    bool m_connecting = false;      // 正在后台连接，避免阻塞 UI 线程
    void connectInBackground();
    QString m_lastError;
    QTimer m_reconnectTimer;
    QString m_uri;
    QString m_clientId;
};

#endif // MQTTFEED_H
