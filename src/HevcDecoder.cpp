// SPDX-License-Identifier: MIT
#include "HevcDecoder.h"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavutil/imgutils.h>
#include <libavutil/buffer.h>
#include <libavutil/hwcontext.h>
#include <libswscale/swscale.h>
}

#include <QDebug>
#include <QThread>

namespace {
/// 硬件解码时选择 D3D11 像素格式；不支持就退回软解格式
AVPixelFormat hwGetFormat(AVCodecContext *ctx, const AVPixelFormat *pixFmts)
{
    for (const AVPixelFormat *p = pixFmts; *p != AV_PIX_FMT_NONE; ++p) {
        if (*p == AV_PIX_FMT_D3D11)
            return *p;
    }
    for (const AVPixelFormat *p = pixFmts; *p != AV_PIX_FMT_NONE; ++p) {
        if (*p != AV_PIX_FMT_D3D11)
            return *p;
    }
    return AV_PIX_FMT_NONE;
}
} // namespace

HevcDecoder::HevcDecoder(QObject *parent) : QObject(parent) {}

HevcDecoder::~HevcDecoder()
{
    if (m_sws)
        sws_freeContext(m_sws);
    if (m_frame)
        av_frame_free(&m_frame);
    if (m_pkt)
        av_packet_free(&m_pkt);
    if (m_parser)
        av_parser_close(m_parser);
    if (m_swFrame)
        av_frame_free(&m_swFrame);
    if (m_ctx)
        avcodec_free_context(&m_ctx);
    if (m_hwDevice)
        av_buffer_unref(&m_hwDevice);
}

bool HevcDecoder::init()
{
    // 优先 HEVC，失败再试 H.264
    if (!openCodec(AV_CODEC_ID_HEVC) && !openCodec(AV_CODEC_ID_H264)) {
        qWarning() << "[video] 没有可用的 HEVC/H.264 解码器";
        return false;
    }
    return true;
}

bool HevcDecoder::openCodec(int codecId)
{
    const AVCodec *codec = avcodec_find_decoder(static_cast<AVCodecID>(codecId));
    if (!codec)
        return false;

    reset();

    m_ctx = avcodec_alloc_context3(codec);
    if (!m_ctx)
        return false;

    m_ctx->thread_count = 2;
    m_ctx->flags |= AV_CODEC_FLAG_LOW_DELAY;   // 图传是低延迟流

    if (avcodec_open2(m_ctx, codec, nullptr) < 0) {
        avcodec_free_context(&m_ctx);
        return false;
    }

    // 默认软解（稳定）；需要硬解时设 RM_UL_HW_DECODE=1
    // 说明：D3D11VA 对不完整的访问单元兼容性差，实测自定义裸流会掉帧
    if (qEnvironmentVariableIsSet("RM_UL_HW_DECODE")) {
        if (!tryEnableHwAccel())
            qInfo() << "[video] 硬解不可用，回退软解";
        else
            qInfo() << "[video] 已按 RM_UL_HW_DECODE 启用硬解";
    } else {
        qInfo() << "[video] 软解模式（设 RM_UL_HW_DECODE=1 可启用 D3D11VA）";
    }

    m_parser = av_parser_init(static_cast<AVCodecID>(codecId));
    m_frame = av_frame_alloc();
    m_pkt = av_packet_alloc();
    m_codecId = codecId;
    qInfo() << "[video] 解码器就绪:" << codec->name;
    return true;
}

bool HevcDecoder::tryEnableHwAccel()
{
    if (!m_ctx || m_hw || !m_allowHw)
        return m_hw;

    // D3D11VA：Windows 上最省 CPU 的硬解路径
    int err = av_hwdevice_ctx_create(&m_hwDevice, AV_HWDEVICE_TYPE_D3D11VA,
                                     nullptr, nullptr, 0);
    if (err < 0) {
        qInfo() << "[video] D3D11VA 不可用（" << err << "），使用软解";
        return false;
    }

    m_ctx->hw_device_ctx = av_buffer_ref(m_hwDevice);
    m_ctx->get_format = hwGetFormat;
    m_swFrame = av_frame_alloc();
    m_hw = true;
    qInfo() << "[video] D3D11VA 硬解已启用";
    return true;
}

void HevcDecoder::reset()
{
    if (m_sws) {
        sws_freeContext(m_sws);
        m_sws = nullptr;
    }
    m_width = m_height = 0;
}


bool HevcDecoder::restartSoftware()
{
    qInfo() << "[video] 硬件解码停滞，切回软解";
    if (m_sws) { sws_freeContext(m_sws); m_sws = nullptr; }
    if (m_swFrame) { av_frame_free(&m_swFrame); m_swFrame = nullptr; }
    if (m_parser) { av_parser_close(m_parser); m_parser = nullptr; }
    if (m_frame) { av_frame_free(&m_frame); m_frame = nullptr; }
    if (m_pkt) { av_packet_free(&m_pkt); m_pkt = nullptr; }
    if (m_ctx) { avcodec_free_context(&m_ctx); m_ctx = nullptr; }
    if (m_hwDevice) { av_buffer_unref(&m_hwDevice); m_hwDevice = nullptr; }
    m_hw = false;
    m_allowHw = false;      // 本次会话不再尝试硬解
    m_width = m_height = 0;
    return openCodec(AV_CODEC_ID_HEVC) || openCodec(AV_CODEC_ID_H264);
}

void HevcDecoder::feed(const QByteArray &data)
{
    if (!m_ctx || !m_parser || !m_pkt || data.isEmpty())
        return;

    if (qEnvironmentVariableIsSet("RM_UL_VIDEO_DEBUG")) {
        static int dbgFeed = 0;
        if ((++dbgFeed % 30) == 1)
            qInfo() << "[vdbg] feed" << data.size() << "thread" << QThread::currentThread();
    }
    const quint8 *ptr = reinterpret_cast<const quint8 *>(data.constData());
    int remaining = data.size();

    while (remaining > 0) {
        const int used = av_parser_parse2(m_parser, m_ctx, &m_pkt->data, &m_pkt->size,
                                          ptr, remaining, AV_NOPTS_VALUE, AV_NOPTS_VALUE, 0);
        if (used < 0)
            break;
        ptr += used;
        remaining -= used;

        if (m_pkt->size > 0)
            decodePacket(m_pkt);
    }
}

void HevcDecoder::decodePacket(AVPacket *pkt)
{
    if (avcodec_send_packet(m_ctx, pkt) < 0)
        return;

    while (true) {
        const int ret = avcodec_receive_frame(m_ctx, m_frame);
        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF)
            break;
        if (ret < 0)
            break;

        // 硬件帧先下载到系统内存
        AVFrame *src = m_frame;
        if (m_frame->format == AV_PIX_FMT_D3D11) {
            if (!m_swFrame)
                m_swFrame = av_frame_alloc();
            if (!m_swFrame || av_hwframe_transfer_data(m_swFrame, m_frame, 0) < 0)
                continue;
            src = m_swFrame;
        }

        const int w = src->width;
        const int h = src->height;
        if (w <= 0 || h <= 0)
            continue;

        // 解码后直接缩到不超过 1280 宽：界面显示用不到原始 1080p/4K，
        // 缩放放在这里做一次，比每帧在 GUI 线程高质量重采样便宜得多。
        const int kMaxWidth = 1280;
        int outW = w;
        int outH = h;
        if (w > kMaxWidth) {
            outW = kMaxWidth;
            outH = (h * kMaxWidth) / w;
            if (outH < 2) outH = 2;
        }

        if (!m_sws || outW != m_width || outH != m_height || w != m_srcWidth || h != m_srcHeight) {
            if (m_sws)
                sws_freeContext(m_sws);
            m_sws = sws_getContext(w, h, static_cast<AVPixelFormat>(src->format),
                                   outW, outH, AV_PIX_FMT_RGB32, SWS_FAST_BILINEAR, nullptr,
                                   nullptr, nullptr);
            m_width = outW;
            m_height = outH;
            m_srcWidth = w;
            m_srcHeight = h;
        }
        if (!m_sws)
            continue;

        if (qEnvironmentVariableIsSet("RM_UL_VIDEO_DEBUG")) {
            static int dbgDec = 0;
            if ((++dbgDec % 30) == 1)
                qInfo() << "[vdbg] out" << outW << "x" << outH << "src" << w << "x" << h;
        }
        QImage image(outW, outH, QImage::Format_RGB32);
        uint8_t *dst[4] = { image.bits(), nullptr, nullptr, nullptr };
        int dstStride[4] = { static_cast<int>(image.bytesPerLine()), 0, 0, 0 };
        sws_scale(m_sws, src->data, src->linesize, 0, h, dst, dstStride);
        emit frameReady(image);
    }
}
