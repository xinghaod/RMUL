// SPDX-License-Identifier: MIT
/**
 * @file VideoItem.h
 * @brief QML 里显示的图传画面（QQuickPaintedItem，绘制已解码的 QImage）。
 */

#ifndef VIDEOITEM_H
#define VIDEOITEM_H

#include <QImage>
#include <QQuickPaintedItem>
#include <QMutex>

class VideoItem : public QQuickPaintedItem
{
    Q_OBJECT

    Q_PROPERTY(bool hasFrame READ hasFrame NOTIFY frameChanged)

public:
    explicit VideoItem(QQuickItem *parent = nullptr);

    void paint(QPainter *painter) override;
    bool hasFrame() const { return !m_image.isNull(); }

public slots:
    void setFrame(const QImage &image);

signals:
    void frameChanged();

private:
    QImage m_image;
    QMutex m_mutex;
};

#endif // VIDEOITEM_H
