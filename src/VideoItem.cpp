// SPDX-License-Identifier: MIT
#include "VideoItem.h"

#include <QPainter>
#include <QMutexLocker>

VideoItem::VideoItem(QQuickItem *parent) : QQuickPaintedItem(parent)
{
    setRenderTarget(QQuickPaintedItem::FramebufferObject);
    // 避免每帧重建 FBO（窗口尺寸不变时复用），显著降低卡顿
    setPerformanceHint(QQuickPaintedItem::FastFBOResizing, true);
}

void VideoItem::setFrame(const QImage &image)
{
    {
        QMutexLocker locker(&m_mutex);
        m_image = image;
    }
    update();
    emit frameChanged();
}

void VideoItem::paint(QPainter *painter)
{
    QImage img;
    {
        QMutexLocker locker(&m_mutex);
        img = m_image;
    }
    if (img.isNull())
        return;

    // 等比裁剪铺满（图传是 16:9，窗口比例可能不同）
    const QSizeF target = size();
    const QSizeF src = img.size();
    const qreal scale = qMax(target.width() / src.width(), target.height() / src.height());
    const QSizeF scaled = src * scale;
    const QRectF targetRect((target.width() - scaled.width()) / 2.0,
                            (target.height() - scaled.height()) / 2.0,
                            scaled.width(), scaled.height());
    // 缩放用快速插值，1080p 每帧做高质量重采样会明显掉帧
    painter->setRenderHint(QPainter::SmoothPixmapTransform, false);
    if (qEnvironmentVariableIsSet("RM_UL_VIDEO_DEBUG")) {
        static int dbgPaint = 0;
        if ((++dbgPaint % 60) == 1)
            qInfo() << "[vdbg] paint" << img.width() << "x" << img.height();
    }
    painter->drawImage(targetRect, img);
}
