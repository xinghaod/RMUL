// SPDX-License-Identifier: MIT
#include "CustomControllerLink.h"

#include "MqttFeed.h"
#include "UlMatch.h"

#include <QDateTime>
#include <QDebug>
#include <QNetworkDatagram>

namespace {
constexpr quint8 kMagicCtrl = 'C';
constexpr quint8 kMagicState = 'S';
}

CustomControllerLink::CustomControllerLink(UlMatch *match, QObject *parent)
    : QObject(parent), m_match(match)
{
    connect(&m_timer, &QTimer::timeout, this, &CustomControllerLink::onTick);
    connect(&m_socket, &QUdpSocket::readyRead, this, &CustomControllerLink::onReadyRead);

    // 每秒统计一次实际收发频率
    m_statTimer.setInterval(1000);
    connect(&m_statTimer, &QTimer::timeout, this, [this]() {
        m_sendHz = static_cast<double>(m_sendCountWindow) * 1000.0 / m_windowClock.restart();
        m_recvHz = static_cast<double>(m_recvCountWindow) * 1000.0 / 1000.0;
        m_sendCountWindow = 0;
        m_recvCountWindow = 0;
        if (qEnvironmentVariableIsSet("RM_UL_CTRL_DEBUG"))
            qInfo() << "[ctrl] tx" << m_sendHz << "Hz  rx" << m_recvHz
                    << "Hz  total_rx" << m_recvCount;
        emit statsChanged();
    });
    m_windowClock.start();
    m_statTimer.start();
}

CustomControllerLink::~CustomControllerLink()
{
    m_socket.close();
    if (m_serial.isOpen())
        m_serial.close();
}

bool CustomControllerLink::start(const QString &host, quint16 port, quint16 localPort, int hz)
{
    m_peer = QHostAddress(host);
    m_peerPort = port;

    if (!m_socket.bind(QHostAddress::AnyIPv4, localPort,
                       QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint)) {
        qWarning() << "[ctrl] bind 失败" << localPort << m_socket.errorString();
        return false;
    }

    const int interval = qBound(5, 1000 / qMax(1, hz), 200);   // 50 Hz -> 20 ms
    m_timer.setInterval(interval);
    m_timer.start();

    qInfo() << "[ctrl] 自定义控制器链路已启动 -> " << host << port
            << "本地" << localPort << "频率" << (1000 / interval) << "Hz";
    return true;
}

bool CustomControllerLink::startSerial(const QString &portName, int baud, int hz)
{
    m_useSerial = true;
    m_serial.setPortName(portName);
    m_serial.setBaudRate(baud);
    m_serial.setDataBits(QSerialPort::Data8);
    m_serial.setParity(QSerialPort::NoParity);
    m_serial.setStopBits(QSerialPort::OneStop);
    m_serial.setFlowControl(QSerialPort::NoFlowControl);

    if (!m_serial.open(QIODevice::ReadWrite)) {
        qWarning() << "[ctrl] 串口打开失败" << portName << m_serial.errorString();
        return false;
    }

    connect(&m_serial, &QSerialPort::readyRead, this, [this]() {
        m_rxBuffer.append(m_serial.readAll());
        parseSerialBuffer();
    });

    const int interval = qBound(5, 1000 / qMax(1, hz), 200);
    m_timer.setInterval(interval);
    m_timer.start();

    qInfo() << "[ctrl] 自定义控制器链路（串口）" << portName << baud
            << "频率" << (1000 / interval) << "Hz";
    return true;
}

void CustomControllerLink::parseSerialBuffer()
{
    // 帧格式：0xAA 0x55 | len(1) | payload(len) | sum8(1)
    while (m_rxBuffer.size() >= 4) {
        if (static_cast<quint8>(m_rxBuffer[0]) != 0xAA
            || static_cast<quint8>(m_rxBuffer[1]) != 0x55) {
            m_rxBuffer.remove(0, 1);
            continue;
        }
        const int len = static_cast<quint8>(m_rxBuffer[2]);
        if (len <= 0 || len > 60) {
            m_rxBuffer.remove(0, 1);
            continue;
        }
        if (m_rxBuffer.size() < 3 + len + 1)
            return;   // 等后续字节

        const QByteArray payload = m_rxBuffer.mid(3, len);
        const quint8 sum = static_cast<quint8>(m_rxBuffer[3 + len]);
        quint8 calc = 0;
        for (char ch : payload)
            calc = static_cast<quint8>(calc + static_cast<quint8>(ch));
        m_rxBuffer.remove(0, 3 + len + 1);
        if (calc != sum)
            continue;

        ++m_recvCount;
        ++m_recvCountWindow;

        if (payload.size() >= 8 && static_cast<quint8>(payload[0]) == 'R'
            && static_cast<quint8>(payload[1]) == kMagicCtrl) {
            applyControlFrame(payload);
        } else if (m_mqtt && payload.size() <= 60) {
            m_mqtt->sendCustomControl(payload);
        }
    }
}

void CustomControllerLink::onTick()
{
    if (m_useSerial && !m_serial.isOpen())
        return;   // 串口未打开时不发��避免空转
    // 50 Hz 下行状态帧：让控制器拿到实时车况
    QByteArray pkt(12, 0);
    pkt[0] = 'R';
    pkt[1] = kMagicState;
    const quint16 seq = ++m_seq;
    pkt[2] = static_cast<char>(seq & 0xFF);
    pkt[3] = static_cast<char>((seq >> 8) & 0xFF);
    const int hp = m_match ? m_match->controlledHp() : 0;
    const int heat = m_match ? m_match->selfHeat() : 0;
    pkt[4] = static_cast<char>(hp & 0xFF);
    pkt[5] = static_cast<char>((hp >> 8) & 0xFF);
    pkt[6] = static_cast<char>(heat & 0xFF);
    pkt[7] = static_cast<char>((heat >> 8) & 0xFF);
    pkt[8] = static_cast<char>(m_match ? (m_match->ammo17Red() & 0xFF) : 0);
    pkt[9] = static_cast<char>(m_match ? (m_match->degreeRed() & 0xFF) : 0);
    const quint16 ms = static_cast<quint16>(QDateTime::currentMSecsSinceEpoch() & 0xFFFF);
    pkt[10] = static_cast<char>(ms & 0xFF);
    pkt[11] = static_cast<char>((ms >> 8) & 0xFF);

    if (m_useSerial) {
        QByteArray frame;
        frame.append(static_cast<char>(0xAA));
        frame.append(static_cast<char>(0x55));
        frame.append(static_cast<char>(pkt.size()));
        frame.append(pkt);
        quint8 sum = 0;
        for (char ch : pkt)
            sum = static_cast<quint8>(sum + static_cast<quint8>(ch));
        frame.append(static_cast<char>(sum));
        m_serial.write(frame);
    } else {
        m_socket.writeDatagram(pkt, m_peer, m_peerPort);
    }
    ++m_sendCount;
    ++m_sendCountWindow;
}

void CustomControllerLink::onReadyRead()
{
    while (m_socket.hasPendingDatagrams()) {
        const QNetworkDatagram dg = m_socket.receiveDatagram();
        const QByteArray data = dg.data();
        if (data.isEmpty())
            continue;

        ++m_recvCount;
        ++m_recvCountWindow;

        // 控制器回传：前两字节 'R','C' 视为控制帧
        if (data.size() >= 8 && static_cast<quint8>(data[0]) == 'R'
            && static_cast<quint8>(data[1]) == kMagicCtrl) {
            applyControlFrame(data);
            continue;
        }

        // 其他数据当作自定义数据，走官方 CustomControl（最多 60 字节）
        if (m_mqtt && data.size() <= 60) {
            m_mqtt->sendCustomControl(data);
            m_mqtt->sendKeyboardMouseControl(0, 0, false, false, false, false, false);
        }
    }
}

void CustomControllerLink::applyControlFrame(const QByteArray &data)
{
    const qint16 dx = static_cast<qint16>(static_cast<quint8>(data[2])
                                          | (static_cast<quint8>(data[3]) << 8));
    const qint16 dy = static_cast<qint16>(static_cast<quint8>(data[4])
                                          | (static_cast<quint8>(data[5]) << 8));
    const quint8 keys = static_cast<quint8>(data[6]);

    const bool left = (keys & 0x01) != 0;
    const bool right = (keys & 0x02) != 0;
    const bool keyboard = (keys & 0x3C) != 0;   // W/S/A/D

    if (m_mqtt)
        m_mqtt->sendKeyboardMouseControl(dx, dy, left, right, keyboard, true, keyboard);

    // 车体方向也喂给本地模拟，便于无服务器时验证
    if (m_match)
        m_match->applyGimbalDelta(dx, dy);
}
