// SPDX-License-Identifier: MIT
/**
 * @file HevcDecoder.h
 * @brief RMUL 图传解码：FFmpeg 软解 H.265/H.264 Annex-B 裸流，输出 QImage。
 */

#ifndef HEVCDECODER_H
#define HEVCDECODER_H

#include <QImage>
#include <QObject>

struct AVCodecContext;
struct AVCodecParserContext;
struct AVFrame;
struct AVPacket;
struct SwsContext;
struct AVBufferRef;

class HevcDecoder : public QObject
{
    Q_OBJECT

public:
    explicit HevcDecoder(QObject *parent = nullptr);
    ~HevcDecoder() override;

    bool init();
    /// 送入一段 Annex-B 数据（可以是一个或多个 NAL）
    void feed(const QByteArray &data);
    void reset();
    /// 硬件解码卡住时切回软解（重建解码器）
    bool restartSoftware();
    bool isHardware() const { return m_hw; }

signals:
    void frameReady(const QImage &image);

private:
    bool openCodec(int codecId);
    bool tryEnableHwAccel();
    void decodePacket(AVPacket *pkt);

    AVCodecContext *m_ctx = nullptr;
    AVCodecParserContext *m_parser = nullptr;
    AVFrame *m_frame = nullptr;
    AVPacket *m_pkt = nullptr;
    SwsContext *m_sws = nullptr;
    AVBufferRef *m_hwDevice = nullptr;
    AVFrame *m_swFrame = nullptr;
    bool m_hw = false;
    bool m_allowHw = true;
    int m_srcWidth = 0;
    int m_srcHeight = 0;
    int m_width = 0;
    int m_height = 0;
    int m_codecId = -1;
};

#endif // HEVCDECODER_H
