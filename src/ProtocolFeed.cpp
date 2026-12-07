// SPDX-License-Identifier: MIT
#include "ProtocolFeed.h"
#include "UlMatch.h"

#include <QDebug>
#include <cstring>

namespace {

constexpr quint8 kSof = 0xA5;

quint8 crc8(const quint8 *data, int len)
{
    quint8 crc = 0xFF;
    for (int i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b)
            crc = (crc & 0x80) ? static_cast<quint8>((crc << 1) ^ 0x31)
                               : static_cast<quint8>(crc << 1);
    }
    return crc;
}

quint16 crc16(const quint8 *data, int len)
{
    quint16 crc = 0xFFFF;
    for (int i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b)
            crc = (crc & 0x0001) ? static_cast<quint16>((crc >> 1) ^ 0x8408)
                                 : static_cast<quint16>(crc >> 1);
    }
    return crc;
}

quint16 rd16(const QByteArray &d, int off)
{
    if (off + 2 > d.size())
        return 0;
    return static_cast<quint16>(static_cast<quint8>(d[off]) |
                                (static_cast<quint8>(d[off + 1]) << 8));
}

} // namespace

ProtocolFeed::ProtocolFeed(UlMatch *match, QObject *parent)
    : QObject(parent), m_match(match)
{
    connect(&m_socket, &QUdpSocket::readyRead, this, &ProtocolFeed::onReadyRead);
}

QString ProtocolFeed::sourceText() const
{
    return m_live ? QStringLiteral("实时数据") : QStringLiteral("演示数据");
}

void ProtocolFeed::start(quint16 port)
{
    const bool ok = m_socket.bind(QHostAddress::AnyIPv4, port,
                                  QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint);
    qInfo() << "[feed] bind udp port" << port << (ok ? "ok" : "FAILED")
            << m_socket.errorString();
}

void ProtocolFeed::setLive(bool on)
{
    if (m_live == on)
        return;
    m_live = on;
    emit liveChanged();
}

void ProtocolFeed::onReadyRead()
{
    while (m_socket.hasPendingDatagrams()) {
        QByteArray buf;
        buf.resize(static_cast<int>(m_socket.pendingDatagramSize()));
        m_socket.readDatagram(buf.data(), buf.size());
        qInfo() << "[rx] bytes" << buf.size();
        handleFrame(buf);
    }
}

void ProtocolFeed::handleFrame(const QByteArray &frame)
{
    if (frame.size() < 9)
        return;
    const auto *p = reinterpret_cast<const quint8 *>(frame.constData());
    if (p[0] != kSof)
        return;

    // data_length 从 seq 开始计数：seq(1)+CRC8(1)+cmd_id(2)+data(n) = n + 4
    const quint16 dataLen = static_cast<quint16>(p[1] | (p[2] << 8));
    const int total = 3 + dataLen + 2;
    if (frame.size() < total)
        return;

    // 帧头 CRC8：前 5 字节中，CRC8 在第 5 字节
    if (crc8(p, 4) != p[4]) {
        qInfo() << "[rx] crc8 fail calc" << crc8(p, 4) << "recv" << p[4];
        return;
    }

    // 整帧 CRC16：前面 total-2 字节，低字节在前
    const quint16 crcCalc = crc16(p, total - 2);
    const quint16 crcRecv = static_cast<quint16>(p[total - 2] | (p[total - 1] << 8));
    if (crcCalc != crcRecv)
        return;

    const quint16 cmdId = static_cast<quint16>(p[5] | (p[6] << 8));
    const int bodyLen = dataLen - 4;
    if (bodyLen < 0)
        return;
        const QByteArray data = frame.mid(7, bodyLen);

    ++m_packets;
    if (!m_live)
        setLive(true);
    else if (m_packets % 50 == 0)
        emit liveChanged();

    switch (cmdId) {
    case 0x0001: handleGameStatus(data); break;
    case 0x0002: handleGameResult(data); break;
    case 0x0003: handleGameRobotHp(data); break;
    case 0x0101: handleEventData(data); break;
    case 0x0201: handleRobotStatus(data, true); break;    // 机器人状态（热量/功率/弹速）
    case 0x0202: handleRobotStatus(data, false); break;   // 缓冲能量 / 两路热量
    case 0x0204: handleBuffs(data); break;                // 增益
    case 0x0206: handleHit(data); break;                  // 命中事件
    case 0x0207: handleShoot(data); break;                // 实时射击
    case 0x0208: handleAmmoGold(data); break;             // 允许发弹量 + 金币
    case 0x0209: handleRfidBits(data); break;             // 增益点 RFID
    case 0x020B: handleGroundPosition(data); break;       // 地面机器人位置
    case 0x020C: handleRadarProgress(data); break;        // 雷达标记进度
    case 0x020D: handleSentryDecision(data); break;       // 哨兵自主决策
    case 0x020E: handleRadarDecision(data); break;        // 雷达自主决策
    case 0x0104: handlePenalty(data); break;              // 判罚警告
    case 0x0305: handleRobotPositions(data); break;
    default: break;
    }
}


void ProtocolFeed::handleGameStatus(const QByteArray &data)
{
    if (data.size() < 3)
        return;
    const quint8 typeProgress = static_cast<quint8>(data[0]);
    const int gameType = typeProgress & 0x0F;
    const int phase = (typeProgress >> 4) & 0x0F;
    const quint16 remain = rd16(data, 1);

    // 只接受 UL 3v3（4）与步兵对抗（5）
    if (gameType != 4 && gameType != 5)
        return;

    m_match->applyGameStatus(phase, remain);
}

void ProtocolFeed::handleGameResult(const QByteArray &data)
{
    if (data.size() < 1)
        return;
    const int winner = static_cast<quint8>(data[0]);
    m_match->applyGameResult(winner);
}

void ProtocolFeed::handleGameRobotHp(const QByteArray &data)
{
    if (data.size() < 24)
        return;
    // 0x0003 24 B：己方 1/3/4/7 血量、伤害差、前哨/基地、双方控制度
    const quint16 hp1 = rd16(data, 0);
    const quint16 hp3 = rd16(data, 4);
    const quint16 hp4 = rd16(data, 6);
    const quint16 hp7 = rd16(data, 10);
    const quint16 allyDegree = rd16(data, 20);
    const quint16 enemyDegree = rd16(data, 22);

    const qint16 damageDiff = static_cast<qint16>(rd16(data, 8));
    m_match->applyDamageDiff(damageDiff);
    m_match->applyAllyHp(hp1, hp3, hp7);
    m_match->applyDegree(allyDegree, enemyDegree);
    Q_UNUSED(hp4)
}



void ProtocolFeed::handleBuffs(const QByteArray &data)
{
    // 0x0204 7 B：recovery(1) cooling(2) defence(1) vulnerability(1) attack(2)
    if (data.size() < 7)
        return;
    const int recovery = static_cast<quint8>(data[0]);
    const int cooling = rd16(data, 1);
    const int defence = static_cast<quint8>(data[3]);
    const int vulnerability = static_cast<quint8>(data[4]);
    const int attack = rd16(data, 5);
    qInfo() << "[buff] rec" << recovery << "cool" << cooling << "def" << defence
            << "atk" << attack;
    m_match->applyBuffs(recovery, cooling, defence, vulnerability, attack);
}

void ProtocolFeed::handleRfidBits(const QByteArray &data)
{
    // 0x0209：前 4 字节为增益点 RFID 位图
    if (data.size() < 4)
        return;
    const quint32 bits = static_cast<quint32>(rd16(data, 0)) |
                         (static_cast<quint32>(rd16(data, 2)) << 16);
    qInfo() << "[rfid]" << Qt::hex << bits;
    m_match->applyRfidBits(bits);
}

void ProtocolFeed::handleRobotStatus(const QByteArray &data, bool isInfantry201)
{
    // 2027 协议：
    // 0x0201（17 B）0 id,1 level,2 当前血量,4 血量上限,6 热量冷却值,
    //                8 热量上限,10 底盘功率上限,12 弹速(float),16 电源输出
    // 0x0202（14 B）0..7 保留,8 缓冲能量,10 17mm 热量,12 42mm 热量
    if (isInfantry201) {
        if (data.size() < 17)
            return;
        const int cooling = rd16(data, 6);
        const int heatLimit = rd16(data, 8);
        const quint16 powerCap = rd16(data, 10);
        float speed = 0.0f;
        memcpy(&speed, data.constData() + 12, sizeof(float));
        m_match->applyShooterInfo(cooling, heatLimit, powerCap, speed);
    } else {
        if (data.size() < 14)
            return;
        const int bufferEnergy = rd16(data, 8);
        const int heat17 = rd16(data, 10);
        const int heat42 = rd16(data, 12);
        m_match->applyPowerHeat(bufferEnergy, heat17, heat42);
    }
}

void ProtocolFeed::handleAmmoGold(const QByteArray &data)
{
    // 0x0208（8 B）：17mm 允许发弹量, 42mm 允许发弹量, 剩余金币, 堡垒储备
    if (data.size() < 8)
        return;
    m_match->applyAmmoGold(rd16(data, 0), rd16(data, 2), rd16(data, 4), rd16(data, 6));
}

void ProtocolFeed::handleGroundPosition(const QByteArray &data)
{
    // 0x020B：己方 1/3 号位置各 float x、y（m）
    if (data.size() < 24)
        return;
    auto f32 = [&data](int off) {
        float v = 0.0f;
        memcpy(&v, data.constData() + off, sizeof(float));
        return v;
    };
    m_match->applyGroundPositions(QPointF(f32(0), f32(4)), QPointF(f32(16), f32(20)));
}

void ProtocolFeed::handleRadarProgress(const QByteArray &data)
{
    // 0x020C：雷达标记进度/易伤位（只保留原始位图供 UI 展示）
    if (data.size() < 2)
        return;
    m_match->applyRadarBits(rd16(data, 0));
}

void ProtocolFeed::handleSentryDecision(const QByteArray &data)
{
    // 0x020D：哨兵自主决策（兑换统计）
    if (data.size() < 4)
        return;
    const quint32 bits = static_cast<quint32>(rd16(data, 0)) |
                         (static_cast<quint32>(rd16(data, 2)) << 16);
    m_match->applySentryDecision(bits & 0x7FF, (bits >> 11) & 0xF, (bits >> 15) & 0xF);
}

void ProtocolFeed::handleRadarDecision(const QByteArray &data)
{
    // 0x020E：雷达自主决策（易伤/加密等级等）
    if (data.size() < 1)
        return;
    const quint8 flags = static_cast<quint8>(data[0]);
    m_match->applyRadarDecision(flags & 0x3, (flags >> 3) & 0x3, (flags >> 5) & 0x1);
}

void ProtocolFeed::handlePenalty(const QByteArray &data)
{
    // 0x0104：判罚警告（等级、原因、倒计时）
    if (data.size() < 3)
        return;
    m_match->applyPenalty(static_cast<quint8>(data[0]), static_cast<quint8>(data[1]),
                          static_cast<quint8>(data[2]));
}

void ProtocolFeed::handleHit(const QByteArray &data)
{
    // 0x0206：命中事件（0 号字节：bit0-3 模块 ID，bit4-7 扣血类型）
    if (data.size() < 3)
        return;
    const quint8 armor = static_cast<quint8>(data[0]) & 0x0F;
    const quint8 type = (static_cast<quint8>(data[0]) >> 4) & 0x0F;
    const quint16 seq = rd16(data, 1);
    m_match->applyHitEvent(armor, type, seq);
}

void ProtocolFeed::handleShoot(const QByteArray &data)
{
    // 0x0207：实时射击（弹丸类型、发射机构、射速、初速度）
    if (data.size() < 7)
        return;
    const quint8 bullet = static_cast<quint8>(data[0]);
    const quint8 mechanism = static_cast<quint8>(data[1]);
    const quint8 rate = static_cast<quint8>(data[2]);
    float speed = 0.0f;
    memcpy(&speed, data.constData() + 3, sizeof(float));
    m_match->applyShootEvent(bullet, mechanism, rate, speed);
}

void ProtocolFeed::handleEventData(const QByteArray &data)
{
    if (data.size() < 8)
        return;
    // 0x0101 8 B：event_data(4) + event_data_2(4)
    const quint32 bits = static_cast<quint32>(rd16(data, 0)) |
                         (static_cast<quint32>(rd16(data, 2)) << 16);
    const quint32 bits2 = static_cast<quint32>(rd16(data, 4)) |
                          (static_cast<quint32>(rd16(data, 6)) << 16);

    // RMUC：bit 18-19 R 中央高地、bit 20-21 B 中央高地（0 未激活 / 1 己方 / 2 对方 / 3 未控制）
    const int rHighland = (bits >> 18) & 0x3;
    const int bHighland = (bits >> 20) & 0x3;
    m_match->applyHighlandActivation(rHighland, bHighland);

    // RMUL：event_data_2
    //  bit 16-17 R 高地激活、18-19 R 高地控制
    //  bit 20-21 B 高地激活、22-23 B 高地控制
    //  bit 24-25 中央激活、 26-27 中央控制
    const int rAct = (bits2 >> 16) & 0x3;
    const int rCtrl = (bits2 >> 18) & 0x3;
    const int bAct = (bits2 >> 20) & 0x3;
    const int bCtrl = (bits2 >> 22) & 0x3;
    const int cAct = (bits2 >> 24) & 0x3;
    const int cCtrl = (bits2 >> 26) & 0x3;
    m_match->applyControlZones(rAct, rCtrl, bAct, bCtrl, cAct, cCtrl);
}

void ProtocolFeed::handleRobotPositions(const QByteArray &data)
{
    if (data.size() < 48)
        return;
    // 0x0305 48 B，单位 cm：对方 1/3/4/哨兵，己方 1/3/4/哨兵
    auto pos = [&data](int offX, int offY) {
        return QPointF(rd16(data, offX) / 100.0, rd16(data, offY) / 100.0);
    };
    m_match->applyPositions(pos(0, 2), pos(8, 10), pos(20, 22),
                            pos(24, 26), pos(32, 34), pos(44, 46));
}
