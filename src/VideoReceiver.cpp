// SPDX-License-Identifier: MIT
#include "VideoReceiver.h"
#include "HevcDecoder.h"

#include <QDebug>
#include <QNetworkDatagram>
#include <QDateTime>

#ifdef Q_OS_WIN
#include <windows.h>
/// 返回本进程累计 CPU 时间（毫秒）
static quint64 processCpuMs()
{
    FILETIME create, exit, kernel, user;
    if (!GetProcessTimes(GetCurrentProcess(), &create, &exit, &kernel, &user))
        return 0;
    ULARGE_INTEGER k, u;
    k.LowPart = kernel.dwLowDateTime;  k.HighPart = kernel.dwHighDateTime;
    u.LowPart = user.dwLowDateTime;    u.HighPart = user.dwHighDateTime;
    return (k.QuadPart + u.QuadPart) / 10000ULL;
}
#endif

namespace {
constexpr int kHeaderSize = 8;   // RM 图传 UDP 头：8 字节

/// 判断缓冲区里是否出现新的访问单元起始（AUD 或 VPS/SPS/IDR）
bool hasAnnexBStart(const QByteArray &buf)
{
    if (buf.size() < 5)
        return false;
    for (int i = 0; i + 3 < buf.size(); ++i) {
        if (static_cast<quint8>(buf[i]) == 0 && static_cast<quint8>(buf[i + 1]) == 0 &&
            static_cast<quint8>(buf[i + 2]) == 1) {
            return true;
        }
    }
    return false;
}
} // namespace

void VideoReceiver::handleImage(const QImage &img)
{
    ++m_frames;
    ++m_framesSinceTick;
    if (m_frameStartMs > 0)
        m_latencyMs = static_cast<int>(QDateTime::currentMSecsSinceEpoch() - m_frameStartMs);
    emit frameReady(img);
    if (!m_receiving) {
        m_receiving = true;
        emit statusChanged();
    }
}

VideoReceiver::VideoReceiver(QObject *parent) : QObject(parent)
{
    m_decoder = new HevcDecoder(this);
    connect(m_decoder, &HevcDecoder::frameReady, this, [this](const QImage &img) {
        if (m_codecText == QStringLiteral("-") || m_codecText == QStringLiteral("MJPEG"))
            m_codecText = QStringLiteral("H.264/H.265");
        handleImage(img);
    });
    connect(&m_socket, &QUdpSocket::readyRead, this, &VideoReceiver::onReadyRead);

    // 每 250 ms 采样一次，帧率/延迟做指数滑动平均，避免出现瞬时 0
    m_statTimer.setInterval(250);
    connect(&m_statTimer, &QTimer::timeout, this, [this]() {
        constexpr double kSlow = 0.35;   // 新值权重
        const double instantFps = m_framesSinceTick * 4.0;   // 250 ms → 每秒
        m_fps = m_fps <= 0.0 ? instantFps
                             : (m_fps * (1.0 - kSlow) + instantFps * kSlow);
        m_framesSinceTick = 0;

        if (m_latencyMs > 0) {
            m_latencySmooth = m_latencySmooth <= 0.0
                ? static_cast<double>(m_latencyMs)
                : (m_latencySmooth * (1.0 - kSlow) + m_latencyMs * kSlow);
        }
        m_latencyMsSmooth = static_cast<int>(m_latencySmooth + 0.5);

#ifdef Q_OS_WIN
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const quint64 cpu = processCpuMs();
        if (m_lastCpuSampleMs > 0) {
            const double elapsed = static_cast<double>(now - m_lastCpuSampleMs);
            const double used = static_cast<double>(cpu - m_lastCpuTimeMs);
            if (elapsed > 0) {
                const int instant = static_cast<int>(used * 100.0 / elapsed + 0.5);
                m_cpuPercent = m_cpuPercent == 0 ? instant
                                                 : (m_cpuPercent * 3 + instant) / 4;
            }
        }
        m_lastCpuSampleMs = now;
        m_lastCpuTimeMs = cpu;
#endif
        // 硬解停滞保护：有帧历史但连续 3 秒没有新帧 → 回退软解
        if (m_frames == m_lastStatFrames && m_frames > 0 && m_decoder->isHardware()) {
            if (++m_stallSeconds >= 3) {
                m_stallSeconds = 0;
                m_decoder->restartSoftware();
                m_pending.clear();
            }
        } else {
            m_stallSeconds = 0;
        }
        m_lastStatFrames = m_frames;

        emit statusChanged();
    });
    m_statTimer.start();

}

VideoReceiver::~VideoReceiver() = default;


bool VideoReceiver::start(quint16 port)
{
    if (!m_decoder->init()) {
        qWarning() << "[video] 解码器初始化失败";
        return false;
    }
    const bool ok = m_socket.bind(QHostAddress::AnyIPv4, port,
                                  QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint);
    qInfo() << "[video] bind udp" << port << (ok ? "ok" : m_socket.errorString());
    return ok;
}

void VideoReceiver::onReadyRead()
{
    while (m_socket.hasPendingDatagrams()) {
        const QNetworkDatagram dg = m_socket.receiveDatagram();
        const QByteArray data = dg.data();
        if (data.size() <= kHeaderSize)
            continue;

        // 协议规定头部大端
        const auto rd16 = [&data](int off) {
            return static_cast<quint16>((static_cast<quint8>(data[off]) << 8) |
                                        static_cast<quint8>(data[off + 1]));
        };
        const auto rd32 = [&data](int off) {
            return static_cast<quint32>((static_cast<quint32>(static_cast<quint8>(data[off])) << 24) |
                                        (static_cast<quint32>(static_cast<quint8>(data[off + 1])) << 16) |
                                        (static_cast<quint32>(static_cast<quint8>(data[off + 2])) << 8) |
                                        static_cast<quint8>(data[off + 3]));
        };

        // 8 字节头：帧号(2) 分片序号(2) 帧总字节(4)
        const quint16 frameNo = rd16(0);
        const quint16 fragIdx = rd16(2);
        const quint32 total = rd32(4);
        const QByteArray payload = data.mid(kHeaderSize);
        if (total == 0 || total > (4u * 1024u * 1024u))
            continue;

        FrameAssembly &fa = m_pending[frameNo];
        fa.totalBytes = total;
        if (!fa.fragments.contains(fragIdx)) {
            fa.fragments.insert(fragIdx, payload);
            fa.received += static_cast<quint32>(payload.size());
        }

        // 收满一帧才送解码器，保证是完整的访问单元（硬解必需）
        if (fa.received >= fa.totalBytes) {
            QByteArray frame;
            frame.reserve(static_cast<int>(fa.totalBytes));
            for (auto it = fa.fragments.constBegin(); it != fa.fragments.constEnd(); ++it)
                frame.append(it.value());
            m_pending.remove(frameNo);

            // 工业相机常见：整帧 JPEG（MJPEG），直接解图
            const bool isJpeg = frame.size() > 3
                && static_cast<quint8>(frame[0]) == 0xFF
                && static_cast<quint8>(frame[1]) == 0xD8;
            if (isJpeg) {
                m_frameStartMs = QDateTime::currentMSecsSinceEpoch();
                QImage img;
                if (img.loadFromData(frame, "JPG")) {
                    m_codecText = QStringLiteral("MJPEG");
                    static bool logged = false;
                    if (!logged) {
                        logged = true;
                        qInfo() << "[video] MJPEG 解码成功" << img.width() << "x" << img.height();
                    }
                    handleImage(img);
                } else {
                    ++m_dropped;
                }
            } else if (hasAnnexBStart(frame)) {
                m_frameStartMs = QDateTime::currentMSecsSinceEpoch();
                if (qEnvironmentVariableIsSet("RM_UL_VIDEO_DEBUG")) {
                    static int dbgFed = 0;
                    if ((++dbgFed % 30) == 1)
                        qInfo() << "[vdbg] recv frame" << frameNo << "bytes" << frame.size();
                }
                m_decoder->feed(frame);
                m_lastFedFrame = frameNo;
            }
        }

        // 丢弃积压的旧帧，避免长期占用内存
        if (m_pending.size() > 4) {
            m_dropped += m_pending.size() - 4;
            QList<quint16> keys = m_pending.keys();
            std::sort(keys.begin(), keys.end());
            for (int i = 0; i < keys.size() - 4; ++i)
                m_pending.remove(keys.at(i));
        }
    }
}
