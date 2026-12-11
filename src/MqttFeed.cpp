// SPDX-License-Identifier: MIT
#include "MqttFeed.h"
#include "UlMatch.h"
#include "robomaster.pb.h"

#include <QDebug>
#include <QDateTime>
#include <QMetaObject>
#include <thread>

extern "C" {
#include <MQTTClient.h>
}

namespace {

const QStringList kSubscribeTopics = {
    QStringLiteral("Event"),
    QStringLiteral("GameStatus"),
    QStringLiteral("RobotPosition"),
    QStringLiteral("RobotStaticStatus"),
    QStringLiteral("RobotDynamicStatus"),
    QStringLiteral("Buff"),
    QStringLiteral("PenaltyInfo"),
    QStringLiteral("SentryCtrlResult"),
    QStringLiteral("MapClickInfo"),
    QStringLiteral("RobotInjuryStat"),
    QStringLiteral("RobotRespawnStatus"),
};

} // namespace

MqttFeed::MqttFeed(UlMatch *match, QObject *parent) : QObject(parent), m_match(match)
{
    m_drainTimer.setInterval(10);
    connect(&m_drainTimer, &QTimer::timeout, this, &MqttFeed::drainQueue);
    m_drainTimer.start();

    // 链路诊断：每秒统计一次消息速率
    m_statsTimer.setInterval(1000);
    connect(&m_statsTimer, &QTimer::timeout, this, [this]() {
        m_msgRate = m_msgCount;
        m_msgCount = 0;
        emit statsChanged();
    });
    m_statsTimer.start();

    m_reconnectTimer.setInterval(3000);
    connect(&m_reconnectTimer, &QTimer::timeout, this, [this]() {
        if (!m_connected && !m_connecting && !m_uri.isEmpty())
            connectInBackground();
    });
}

MqttFeed::~MqttFeed()
{
    if (m_client) {
        auto *c = static_cast<MQTTClient *>(m_client);
        MQTTClient_disconnect(*c, 1000);
        MQTTClient_destroy(c);
        delete c;
        m_client = nullptr;
    }
}

int MqttFeed::lastMsgAgeMs() const
{
    if (m_lastMsgMs <= 0)
        return -1;
    return static_cast<int>(QDateTime::currentMSecsSinceEpoch() - m_lastMsgMs);
}

bool MqttFeed::start(const QString &uri, const QString &clientId)
{
    m_uri = uri;
    m_clientId = clientId;
    connectInBackground();
    return m_connected;
}

void MqttFeed::connectInBackground()
{
    if (m_connected || m_connecting)
        return;
    m_connecting = true;

    const QString uri = m_uri;
    const QString clientId = m_clientId;
    std::thread([this, uri, clientId]() {
        auto *client = new MQTTClient;
        int rc = MQTTClient_create(client, uri.toUtf8().constData(),
                                   clientId.toUtf8().constData(),
                                   MQTTCLIENT_PERSISTENCE_NONE, nullptr);
        if (rc == MQTTCLIENT_SUCCESS) {
            // paho 要求回调必须在 connect 之前注册，否则订阅会永久阻塞
            MQTTClient_setCallbacks(
                *client, this,
                // 连接丢失
                [](void *ctx, char *cause) {
                    auto *self = static_cast<MqttFeed *>(ctx);
                    if (cause) {
                        qInfo() << "[mqtt] lost:" << cause;
                        MQTTClient_free(cause);
                    }
                    QMetaObject::invokeMethod(self, [self]() {
                        if (!self->m_connected)
                            return;
                        self->m_connected = false;
                        emit self->connectionChanged(false);
                        // 断线后继续尝试重连
                        self->m_reconnectTimer.start();
                    }, Qt::QueuedConnection);
                },
                // 收到消息
                [](void *ctx, char *topicName, int topicLen, MQTTClient_message *msg) {
                    auto *self = static_cast<MqttFeed *>(ctx);
                    const QString topic = topicLen > 0
                        ? QString::fromUtf8(topicName, topicLen)
                        : QString::fromUtf8(topicName);
                    const QByteArray payload(static_cast<const char *>(msg->payload),
                                             msg->payloadlen);
                    MQTTClient_freeMessage(&msg);
                    MQTTClient_free(topicName);
                    self->m_lastMsgMs = QDateTime::currentMSecsSinceEpoch();
                    ++self->m_msgCount;
                    self->enqueueMessage(topic, payload);
                    return 1;
                },
                nullptr);

            MQTTClient_connectOptions opts = MQTTClient_connectOptions_initializer;
            opts.keepAliveInterval = 20;
            opts.cleansession = 1;
            opts.connectTimeout = 2;      // 后台线程阻塞 2 秒，不影响 UI
            rc = MQTTClient_connect(*client, &opts);
        }

        QMetaObject::invokeMethod(this, [this, client, rc, uri]() {
            m_connecting = false;
            if (rc != MQTTCLIENT_SUCCESS) {
                m_lastError = QStringLiteral("connect failed rc=%1").arg(rc);
                qWarning() << "[mqtt]" << m_lastError << m_uri;
                MQTTClient_destroy(client);
                delete client;
                m_reconnectTimer.start();
                emit connectionChanged(false);   // 首次就连不上也要让界面知道
                return;
            }
            m_client = client;
            m_connected = true;
            m_reconnectTimer.stop();
            qInfo() << "[mqtt] connected" << uri << "as" << m_clientId;

            for (const QString &topic : kSubscribeTopics)
                MQTTClient_subscribe(*client, topic.toUtf8().constData(), 1);
            emit connectionChanged(true);
        }, Qt::QueuedConnection);
    }).detach();
}

bool MqttFeed::publish(const QString &topic, const QByteArray &payload)
{
    if (!m_client || !m_connected)
        return false;
    auto *c = static_cast<MQTTClient *>(m_client);
    MQTTClient_deliveryToken token = 0;
    const int rc = MQTTClient_publish(*c, topic.toUtf8().constData(),
                                      payload.size(), payload.constData(), 1, 0, &token);
    if (rc == MQTTCLIENT_SUCCESS) {
        ++m_sentCommands;
        emit sentCommandsChanged();
        return true;
    }
    return false;
}

// ---------------------------------------------------------------- 下发指令

bool MqttFeed::sendKeyboardMouseControl(int mouseX, int mouseY, bool leftDown,
                                        bool rightDown, bool keyboardValue,
                                        bool useMouse, bool useKeyboard)
{
    robomaster::KeyboardMouseControl msg;
    msg.set_mouse_x(mouseX);
    msg.set_mouse_y(mouseY);
    msg.set_mouse_z(0);
    msg.set_left_button_down(leftDown);
    msg.set_right_button_down(rightDown);
    msg.set_keyboard_value(keyboardValue ? 1u : 0u);
    msg.set_mid_button_down(false);
    Q_UNUSED(useMouse)
    Q_UNUSED(useKeyboard)
    return publish(QStringLiteral("KeyboardMouseControl"),
                   QByteArray::fromStdString(msg.SerializeAsString()));
}

bool MqttFeed::sendCommonCommand(int commandId, int param)
{
    robomaster::CommonCommand msg;
    msg.set_cmd_type(static_cast<uint32_t>(commandId));
    msg.set_param(static_cast<uint32_t>(param));
    return publish(QStringLiteral("CommonCommand"),
                   QByteArray::fromStdString(msg.SerializeAsString()));
}

bool MqttFeed::sendMapClickCmd(int mode, int type, int enemyId, float x, float y, int ascii)
{
    robomaster::MapClickCmd msg;
    msg.set_is_send_all(1);
    msg.set_mode(static_cast<uint32_t>(qBound(1, mode, 4)));
    msg.set_type(static_cast<uint32_t>(qBound(1, type, 2)));
    msg.set_enemy_id(static_cast<uint32_t>(qMax(0, enemyId)));
    msg.set_ascii(static_cast<uint32_t>(qMax(0, ascii)));
    msg.set_map_x(x);
    msg.set_map_y(y);
    return publish(QStringLiteral("MapClickCmd"),
                   QByteArray::fromStdString(msg.SerializeAsString()));
}

bool MqttFeed::sendSentryCtrlCommand(int commandId)
{
    if (commandId < 1 || commandId > 12)
        return false;
    robomaster::SentryCtrlCommand msg;
    msg.set_command_id(static_cast<uint32_t>(commandId));
    return publish(QStringLiteral("SentryCtrlCommand"),
                   QByteArray::fromStdString(msg.SerializeAsString()));
}

bool MqttFeed::sendRuneActivate(bool activate)
{
    robomaster::RuneActivateCommand msg;
    msg.set_activate(activate ? 1u : 0u);
    return publish(QStringLiteral("RuneActivateCommand"),
                   QByteArray::fromStdString(msg.SerializeAsString()));
}

bool MqttFeed::sendDartCommand(int targetId, bool open, bool launchConfirm)
{
    robomaster::DartCommand msg;
    msg.set_target_id(static_cast<uint32_t>(qMax(0, targetId)));
    msg.set_open(open);
    msg.set_launch_confirm(launchConfirm);
    return publish(QStringLiteral("DartCommand"),
                   QByteArray::fromStdString(msg.SerializeAsString()));
}

bool MqttFeed::sendRobotPerformanceSelection(int shooter, int chassis, int sentryControl)
{
    robomaster::RobotPerformanceSelectionCommand msg;
    msg.set_shooter(static_cast<uint32_t>(qMax(0, shooter)));
    msg.set_chassis(static_cast<uint32_t>(qMax(0, chassis)));
    msg.set_sentry_control(static_cast<uint32_t>(qMax(0, sentryControl)));
    return publish(QStringLiteral("RobotPerformanceSelectionCommand"),
                   QByteArray::fromStdString(msg.SerializeAsString()));
}

bool MqttFeed::sendAssemblyCommand(int commandId, int param)
{
    robomaster::AssemblyCommand msg;
    msg.set_operation(static_cast<uint32_t>(qMax(0, commandId)));
    msg.set_difficulty(static_cast<uint32_t>(qMax(0, param)));
    return publish(QStringLiteral("AssemblyCommand"),
                   QByteArray::fromStdString(msg.SerializeAsString()));
}

bool MqttFeed::sendCustomControl(const QByteArray &data)
{
    robomaster::CustomControl msg;
    msg.set_data(data.toStdString());
    return publish(QStringLiteral("CustomControl"),
                   QByteArray::fromStdString(msg.SerializeAsString()));
}

// ---------------------------------------------------------------- 上行解析


void MqttFeed::enqueueMessage(const QString &topic, const QByteArray &payload)
{
    QMutexLocker locker(&m_queueMutex);
    if (m_queue.size() > 256)
        m_queue.clear();              // 防止积压
    m_queue.enqueue({topic, payload});
}

void MqttFeed::drainQueue()
{
    QVector<PendingMessage> batch;
    {
        QMutexLocker locker(&m_queueMutex);
        while (!m_queue.isEmpty())
            batch.append(m_queue.dequeue());
    }
    for (const PendingMessage &m : batch)
        onMessage(m.topic, m.payload);
}

void MqttFeed::onMessage(const QString &topic, const QByteArray &payload)
{
    qInfo() << "[mqtt] <<" << topic << payload.size() << "bytes";
    emit topicReceived(topic, payload.size());

    if (topic == QStringLiteral("Event"))
        handleEvent(payload);
    else if (topic == QStringLiteral("RobotPosition"))
        handleRobotPosition(payload);
    else if (topic == QStringLiteral("RobotStaticStatus"))
        handleRobotStatic(payload);
    else if (topic == QStringLiteral("RobotDynamicStatus"))
        handleRobotDynamic(payload);
    else if (topic == QStringLiteral("Buff"))
        handleBuff(payload);
    else if (topic == QStringLiteral("PenaltyInfo"))
        handlePenalty(payload);
    else if (topic == QStringLiteral("SentryCtrlResult"))
        handleSentryCtrlResult(payload);
    else if (topic == QStringLiteral("MapClickInfo"))
        handleMapClickInfo(payload);
    else if (topic == QStringLiteral("GameStatus"))
        handleGameStatus(payload);
}

void MqttFeed::handleEvent(const QByteArray &payload)
{
    robomaster::Event msg;
    if (!msg.ParseFromArray(payload.constData(), payload.size()))
        return;
    m_match->applyServerEvent(msg.event_id(), QString::fromStdString(msg.param()));
}

void MqttFeed::handleRobotPosition(const QByteArray &payload)
{
    robomaster::RobotPosition msg;
    if (!msg.ParseFromArray(payload.constData(), payload.size()))
        return;
    m_match->applySingleRobotPosition(static_cast<int>(msg.robot_id()),
                                      QPointF(msg.x(), msg.y()), msg.yaw());
}

void MqttFeed::handleRobotStatic(const QByteArray &payload)
{
    robomaster::RobotStaticStatus msg;
    if (!msg.ParseFromArray(payload.constData(), payload.size()))
        return;
    m_match->applyRobotStatic(static_cast<int>(msg.robot_id()),
                              static_cast<int>(msg.max_health()),
                              static_cast<int>(msg.max_heat()),
                              static_cast<int>(msg.alive_state()));
}

void MqttFeed::handleRobotDynamic(const QByteArray &payload)
{
    robomaster::RobotDynamicStatus msg;
    if (!msg.ParseFromArray(payload.constData(), payload.size()))
        return;
    m_match->applyRobotDynamic(static_cast<int>(msg.current_health()),
                               static_cast<int>(msg.current_heat()),
                               static_cast<int>(msg.current_buffer_energy()),
                               static_cast<int>(msg.remaining_ammo()));
}

void MqttFeed::handleBuff(const QByteArray &payload)
{
    robomaster::Buff msg;
    if (!msg.ParseFromArray(payload.constData(), payload.size()))
        return;
    Q_UNUSED(msg)
}

void MqttFeed::handlePenalty(const QByteArray &payload)
{
    robomaster::PenaltyInfo msg;
    if (!msg.ParseFromArray(payload.constData(), payload.size()))
        return;
    m_match->applyPenalty(static_cast<int>(msg.penalty_type()),
                          static_cast<int>(msg.total_penalty_num()),
                          static_cast<int>(msg.penalty_effect_sec()));
}

void MqttFeed::handleSentryCtrlResult(const QByteArray &payload)
{
    robomaster::SentryCtrlResult msg;
    if (!msg.ParseFromArray(payload.constData(), payload.size()))
        return;
    m_match->applySentryCtrlResult(static_cast<int>(msg.command_id()),
                                   static_cast<int>(msg.result_code()));
}

void MqttFeed::handleMapClickInfo(const QByteArray &payload)
{
    robomaster::MapClickInfo msg;
    if (!msg.ParseFromArray(payload.constData(), payload.size()))
        return;
    m_match->applyMapClickInfo(static_cast<int>(msg.mode()), static_cast<int>(msg.type()),
                               static_cast<int>(msg.enemy_id()), msg.map_x(), msg.map_y());
}

void MqttFeed::handleGameStatus(const QByteArray &payload)
{
    robomaster::GameStatus msg;
    if (!msg.ParseFromArray(payload.constData(), payload.size()))
        return;
    m_match->applyGameStatusMsg(static_cast<int>(msg.current_stage()),
                                static_cast<int>(msg.stage_countdown_sec()),
                                msg.is_paused(),
                                static_cast<int>(msg.game_result()));
}

