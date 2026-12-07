// SPDX-License-Identifier: MIT
#include "InputController.h"
#include "MqttFeed.h"
#include <QDateTime>
#include "UlMatch.h"

#include <QCursor>
#include <QtMath>

#ifdef Q_OS_WIN
#  include <windows.h>
#endif

InputController::InputController(UlMatch *match, QObject *parent)
    : QObject(parent), m_match(match)
{
    m_timer.setInterval(13);   // ≈75 Hz
    connect(&m_timer, &QTimer::timeout, this, &InputController::poll);
    m_timer.start();
}

void InputController::setOperatorView(bool on)
{
    if (m_operatorView == on)
        return;
    m_operatorView = on;
    m_cursorValid = false;
    emit operatorViewChanged();
}

void InputController::setSensitivity(double v)
{
    const double clamped = qBound(0.2, v, 1.5);
    if (qFuzzyCompare(clamped, m_sensitivity))
        return;
    m_sensitivity = clamped;
    emit settingsChanged();
}

void InputController::setInvertY(bool v)
{
    if (m_invertY == v)
        return;
    m_invertY = v;
    emit settingsChanged();
}

void InputController::setMaxDelta(int v)
{
    const int clamped = qBound(10, v, 120);
    if (m_maxDelta == clamped)
        return;
    m_maxDelta = clamped;
    emit settingsChanged();
}

void InputController::poll()
{
    if (!m_match)
        return;

    // ---- 键盘：WASD / 方向键 ----
    int mask = 0;
#ifdef Q_OS_WIN
    const auto down = [](int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
    if (down('W') || down(VK_UP))    mask |= 1;   // 北
    if (down('S') || down(VK_DOWN))  mask |= 2;   // 南
    if (down('A') || down(VK_LEFT))  mask |= 4;   // 西
    if (down('D') || down(VK_RIGHT)) mask |= 8;   // 东
#endif
    // 数字键 1/3/7 切换控制目标
    static int lastSlotKey = 0;
    int slotKey = 0;
#ifdef Q_OS_WIN
    if (down('1') || down(VK_NUMPAD1)) slotKey = 1;
    else if (down('3') || down(VK_NUMPAD3)) slotKey = 3;
    else if (down('7') || down(VK_NUMPAD7)) slotKey = 7;
#endif
    if (slotKey != 0 && slotKey != lastSlotKey)
        m_match->setControlledSlot(slotKey);
    lastSlotKey = slotKey;

    if (mask != m_lastMask) {
        m_lastMask = mask;
        m_match->setDriveMask(mask);
    }

    // ---- 鼠标：云台 ----
    if (m_operatorView) {
        const QPoint pos = QCursor::pos();
        if (!m_cursorValid) {
            m_lastCursor = pos;
            m_cursorValid = true;
        } else {
            int dx = pos.x() - m_lastCursor.x();
            int dy = pos.y() - m_lastCursor.y();
            m_lastCursor = pos;
            if (m_invertY)
                dy = -dy;
            dx = qBound(-m_maxDelta, qRound(dx * m_sensitivity), m_maxDelta);
            dy = qBound(-m_maxDelta, qRound(dy * m_sensitivity), m_maxDelta);
            m_lastSentDx = dx;
            m_lastSentDy = dy;
            if (dx != 0 || dy != 0)
                m_match->applyGimbalDelta(dx, dy);
        }
    } else {
        m_cursorValid = false;
    }

    // ---- 左键：开火 ----
#ifdef Q_OS_WIN
    const bool fire = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
    if (fire != m_firing) {
        m_firing = fire;
        emit firingChanged();
    }
    if (m_firing)
        m_match->fireOnce(0.013);

    // ---- 真实下行：KeyboardMouseControl（30 Hz 节流）----
    if (m_mqtt) {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (now - m_lastKbmSentMs >= 33) {
            m_lastKbmSentMs = now;
            m_mqtt->sendKeyboardMouseControl(m_lastSentDx, m_lastSentDy,
                                             m_firing, false,
                                             mask != 0,
                                             m_operatorView, mask != 0);
            // 增量只发一次，避免云台持续漂移
            m_lastSentDx = 0;
            m_lastSentDy = 0;
        }
    }
#endif
}
