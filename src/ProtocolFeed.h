// SPDX-License-Identifier: MIT
/**
 * @file ProtocolFeed.h
 * @brief RMUL 2027 3v3 客户端的数据源：接收裁判系统 UDP 帧并解析需要的命令。
 *
 * 帧格式（2027 通信协议 V1.0.0）：
 *   SOF(0xA5) | data_length(2) | seq(1) | CRC8(1) | cmd_id(2) | data | CRC16(2)
 *   data_length 包含 CRC8 自身，不包含帧头 5 字节与 CRC16 2 字节。
 *
 * 本客户端只解析 3 条关键命令：
 *   0x0003 机器人血量（含双方控制度）  24 B
 *   0x0101 场地事件（含高地增益点激活） 8 B
 *   0x0305 小地图机器人坐标            48 B
 */

#ifndef PROTOCOLFEED_H
#define PROTOCOLFEED_H

#include <QObject>
#include <QUdpSocket>
#include <QElapsedTimer>

class UlMatch;

class ProtocolFeed : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool live READ live NOTIFY liveChanged)
    Q_PROPERTY(int packetCount READ packetCount NOTIFY liveChanged)
    Q_PROPERTY(QString sourceText READ sourceText NOTIFY liveChanged)

public:
    explicit ProtocolFeed(UlMatch *match, QObject *parent = nullptr);

    bool live() const { return m_live; }
    int packetCount() const { return m_packets; }
    QString sourceText() const;

    Q_INVOKABLE void start(quint16 port);

signals:
    void liveChanged();

private slots:
    void onReadyRead();

private:
    void handleFrame(const QByteArray &frame);
    void handleGameStatus(const QByteArray &data);      // 0x0001
    void handleGameResult(const QByteArray &data);      // 0x0002
    void handleGameRobotHp(const QByteArray &data);
    void handleEventData(const QByteArray &data);
    void handleRobotStatus(const QByteArray &data, bool isInfantry);
    void handleBuffs(const QByteArray &data);      // 0x0204
    void handleHit(const QByteArray &data);        // 0x0206
    void handleShoot(const QByteArray &data);      // 0x0207
    void handleAmmoGold(const QByteArray &data);   // 0x0208
    void handleGroundPosition(const QByteArray &data); // 0x020B
    void handleRadarProgress(const QByteArray &data);  // 0x020C
    void handleSentryDecision(const QByteArray &data); // 0x020D
    void handleRadarDecision(const QByteArray &data);  // 0x020E
    void handlePenalty(const QByteArray &data);        // 0x0104
    void handleRfidBits(const QByteArray &data);   // 0x0209
    void handleRobotPositions(const QByteArray &data);
    void setLive(bool on);

    UlMatch *m_match = nullptr;
    QUdpSocket m_socket;
    bool m_live = false;
    int m_packets = 0;
};

#endif // PROTOCOLFEED_H
