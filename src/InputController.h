// SPDX-License-Identifier: MIT
/**
 * @file InputController.h
 * @brief 键鼠操作：WASD/方向键控底盘，鼠标位移控云台，左键开火。
 *
 * - 键盘用 GetAsyncKeyState 轮询，不依赖 QML 焦点；
 * - 操作手视角下隐藏光标，读 QCursor::pos() 的增量当云台输入；
 * - 灵敏度 / Y 轴反向 / 单帧限幅 与 UC 客户端保持一致的三项设置。
 */

#ifndef INPUTCONTROLLER_H
#define INPUTCONTROLLER_H

#include <QObject>
#include <QPoint>
#include <QTimer>
#include <QElapsedTimer>

class UlMatch;
class MqttFeed;

class InputController : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool operatorView MEMBER m_operatorView WRITE setOperatorView NOTIFY operatorViewChanged)
    Q_PROPERTY(double sensitivity READ sensitivity WRITE setSensitivity NOTIFY settingsChanged)
    Q_PROPERTY(bool invertY READ invertY WRITE setInvertY NOTIFY settingsChanged)
    Q_PROPERTY(int maxDelta READ maxDelta WRITE setMaxDelta NOTIFY settingsChanged)
    Q_PROPERTY(bool firing READ firing NOTIFY firingChanged)

public:
    explicit InputController(UlMatch *match, QObject *parent = nullptr);

    bool operatorView() const { return m_operatorView; }
    void setOperatorView(bool on);

    double sensitivity() const { return m_sensitivity; }
    void setSensitivity(double v);

    bool invertY() const { return m_invertY; }
    void setInvertY(bool v);

    int maxDelta() const { return m_maxDelta; }
    void setMaxDelta(int v);

    bool firing() const { return m_firing; }

    /// 真实下行通道：设置后每次轮询都会把键鼠状态发给服务器
    void setMqtt(MqttFeed *mqtt) { m_mqtt = mqtt; }

signals:
    void operatorViewChanged();
    void settingsChanged();
    void firingChanged();

private slots:
    void poll();

private:
    UlMatch *m_match = nullptr;
    MqttFeed *m_mqtt = nullptr;
    qint64 m_lastKbmSentMs = 0;
    int m_lastSentDx = 0;
    int m_lastSentDy = 0;
    QTimer m_timer;
    QPoint m_lastCursor;
    bool m_cursorValid = false;

    bool m_operatorView = false;
    double m_sensitivity = 0.85;   // 0.2 ~ 1.5
    bool m_invertY = false;
    int m_maxDelta = 60;           // 单帧最大增量
    bool m_firing = false;
    int m_lastMask = 0;
};

#endif // INPUTCONTROLLER_H
