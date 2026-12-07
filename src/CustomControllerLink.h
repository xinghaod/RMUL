// SPDX-License-Identifier: MIT
/**
 * @file CustomControllerLink.h
 * @brief 自定义控制器链路：固定 50 Hz 与自制操作设备双向通信。
 *
 * 上行（控制器 -> 客户端）：UDP 数据报
 *   - 若为 8 字节控制帧：[0]='R' [1]='C' [2..3]=dx(int16,LE) [4..5]=dy(int16,LE)
 *     [6]=按键位(bit0 左键 bit1 右键 bit2 W bit3 S bit4 A bit5 D) [7]=保留
 *     → 转成官方 KeyboardMouseControl
 *   - 其他长度 <=60 字节：原样作为 CustomControl 数据发往赛事引擎
 *
 * 下行（客户端 -> 控制器）：每 20 ms 发一次 12 字节状态帧
 *   [0]='R' [1]='S' [2..3]=序号 [4..5]=自身血量 [6..7]=热量
 *   [8]=当前弹量 [9]=控制度 [10..11]=毫秒时间戳低 16 位
 */
#ifndef CUSTOMCONTROLLERLINK_H
#define CUSTOMCONTROLLERLINK_H

#include <QObject>
#include <QUdpSocket>
#include <QSerialPort>
#include <QTimer>
#include <QElapsedTimer>

class UlMatch;
class MqttFeed;

class CustomControllerLink : public QObject
{
    Q_OBJECT

    Q_PROPERTY(double sendHz MEMBER m_sendHz NOTIFY statsChanged)
    Q_PROPERTY(double recvHz MEMBER m_recvHz NOTIFY statsChanged)
    Q_PROPERTY(int recvCount MEMBER m_recvCount NOTIFY statsChanged)
    Q_PROPERTY(int latencyMs MEMBER m_latencyMs NOTIFY statsChanged)

public:
    CustomControllerLink(UlMatch *match, QObject *parent = nullptr);
    ~CustomControllerLink() override;

    /// UDP：host/port 为控制器地址，localPort 为本地监听端口
    bool start(const QString &host, quint16 port, quint16 localPort, int hz = 50);
    /// 串口：USB 虚拟串口（COMx），50 Hz 收发
    bool startSerial(const QString &portName, int baud, int hz = 50);
    void setMqtt(MqttFeed *mqtt) { m_mqtt = mqtt; }
    bool isRunning() const { return m_socket.state() == QAbstractSocket::BoundState; }

signals:
    void statsChanged();

private slots:
    void onTick();
    void onReadyRead();

private:
    void applyControlFrame(const QByteArray &data);

    UlMatch *m_match = nullptr;
    MqttFeed *m_mqtt = nullptr;
    QUdpSocket m_socket;
    QSerialPort m_serial;
    bool m_useSerial = false;
    QByteArray m_rxBuffer;
    void parseSerialBuffer();
    QTimer m_timer;
    QHostAddress m_peer;
    quint16 m_peerPort = 0;

    quint16 m_seq = 0;
    quint16 m_lastSeq = 0;
    bool m_hasLastSeq = false;
    int m_sendCount = 0;
    int m_recvCount = 0;
    int m_sendCountWindow = 0;
    int m_recvCountWindow = 0;
    int m_latencyMs = 0;
    double m_sendHz = 0.0;
    double m_recvHz = 0.0;
    QElapsedTimer m_windowClock;
    QTimer m_statTimer;
};

#endif // CUSTOMCONTROLLERLINK_H
