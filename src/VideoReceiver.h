// SPDX-License-Identifier: MIT
/**
 * @file VideoReceiver.h
 * @brief RMUL 图传接收：UDP 收裸流帧（8 字节头 + Annex-B 数据），交给解码器。
 */

#ifndef VIDEORECEIVER_H
#define VIDEORECEIVER_H

#include <QObject>
#include <QUdpSocket>
#include <QHash>
#include <QMap>
#include <QTimer>

class HevcDecoder;

class VideoReceiver : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool receiving READ receiving NOTIFY statusChanged)
    Q_PROPERTY(int frames READ frames NOTIFY statusChanged)
    Q_PROPERTY(double fps READ fps NOTIFY statusChanged)
    Q_PROPERTY(int cpuPercent READ cpuPercent NOTIFY statusChanged)
    Q_PROPERTY(int latencyMs READ latencyMsSmooth NOTIFY statusChanged)
    Q_PROPERTY(int droppedFrames READ droppedFrames NOTIFY statusChanged)
    Q_PROPERTY(QString codecText READ codecText NOTIFY statusChanged)

public:
    explicit VideoReceiver(QObject *parent = nullptr);
    ~VideoReceiver() override;

    Q_INVOKABLE bool start(quint16 port = 3334);
    bool receiving() const { return m_receiving; }
    int frames() const { return m_frames; }
    double fps() const { return m_fps; }
    int droppedFrames() const { return m_dropped; }
    QString codecText() const { return m_codecText; }
    int cpuPercent() const { return m_cpuPercent; }
    int latencyMs() const { return m_latencyMs; }
    int latencyMsSmooth() const { return m_latencyMsSmooth; }

    HevcDecoder *decoder() const { return m_decoder; }

signals:
    void statusChanged();
    void frameReady(const QImage &image);


private slots:
    void onReadyRead();

private:
    /// 一帧图传的拼装状态（8 字节头：帧号 / 分片序号 / 帧总字节）
    struct FrameAssembly {
        quint32 totalBytes = 0;
        quint32 received = 0;
        QMap<quint16, QByteArray> fragments;
    };

    QUdpSocket m_socket;
    HevcDecoder *m_decoder = nullptr;
    int m_dropped = 0;
    QString m_codecText = QStringLiteral("-");
    void handleImage(const QImage &img);
    QByteArray m_buffer;
    QHash<quint16, FrameAssembly> m_pending;
    quint16 m_lastFedFrame = 0;
    bool m_receiving = false;
    int m_frames = 0;
    quint16 m_lastSeq = 0;
    QTimer m_statTimer;
    int m_framesSinceTick = 0;
    int m_latencyMsSmooth = 0;
    double m_latencySmooth = 0.0;
    double m_fps = 0.0;
    int m_cpuPercent = 0;
    int m_latencyMs = 0;
    int m_lastStatFrames = 0;
    int m_stallSeconds = 0;
    qint64 m_frameStartMs = 0;
    qint64 m_lastCpuSampleMs = 0;
    quint64 m_lastCpuTimeMs = 0;
    bool m_hasSeq = false;
};

#endif // VIDEORECEIVER_H
