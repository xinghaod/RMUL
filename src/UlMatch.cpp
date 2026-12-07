// SPDX-License-Identifier: MIT
#include "UlMatch.h"

#include <QDateTime>
#include <QtMath>

namespace {
constexpr double kDeg = 3.14159265358979323846 / 180.0;
}

UlMatch::UlMatch(QObject *parent) : QObject(parent)
{
    initAreas();
    initRobots();
    publish();


    m_timer.setInterval(50);   // 20 Hz 推进
    connect(&m_timer, &QTimer::timeout, this, &UlMatch::onTick);
    m_timer.start();           // 未开始比赛也能先动车/调试
  // 自测：2 秒后击毁一台蓝方，观察复活读条/20% 血量/无敌/虚弱
  if (qEnvironmentVariableIsSet("RM_UL_KILL_TEST")) {
      QTimer::singleShot(2000, this, [this]() {
          for (Robot &r : m_robots) {
              if (r.team == 1 && r.alive) {
                  r.hp = 0.0;
                  r.alive = false;
                  r.deaths = 1;
                  r.respawnNeed = 5.0;
                  r.respawnProgress = 0.0;
                  qInfo() << "[kill-test] killed blue" << r.slot;
                  break;
              }
          }
      });
  }
  qInfo() << "[mode] 启动模式 =" << (m_demoMode ? "demo" : "live");

    // 调试/演示用：设 RM_UL_AUTOSTART=1 启动即开赛（计时自动走）
    if (qEnvironmentVariableIsSet("RM_UL_AUTOSTART"))
        start();
}

void UlMatch::initAreas()
{
    m_areas.clear();
    // 坐标取自官方 transfer 包（STEP R1）：内场 12×8，原点=西南角，+x 东、+y 北
    auto add = [this](const QString &id, const QString &name,
                      qreal x0, qreal y0, qreal x1, qreal y1) {
        Area a;
        a.id = id;
        a.name = name;
        a.x0 = x0; a.y0 = y0; a.x1 = x1; a.y1 = y1;
        m_areas.append(a);
    };
    add("red_highland", "红高地", 2.9, 4.2, 4.1, 5.4);
    add("center", "中央", 4.5, 2.5, 7.5, 5.5);
    add("blue_highland", "蓝高地", 7.9, 2.6, 9.1, 3.8);
}

QVariantList UlMatch::duelCovers() const
{
    QVariantList out;
    for (const Cover &cv : m_covers) {
        QVariantMap m;
        m["cx"] = cv.cx;
        m["cy"] = cv.cy;
        m["hl"] = cv.hl;
        m["ht"] = cv.ht;
        m["ang"] = cv.ang;
        out.append(m);
    }
    return out;
}

void UlMatch::resolveCovers(Robot &r) const
{
    const double radius = 0.32;   // 车体半径
    for (const Cover &cv : m_covers) {
        const double a = qDegreesToRadians(cv.ang);
        const double ca = qCos(a), sa = qSin(a);
        const double dx = r.x - cv.cx;
        const double dy = r.y - cv.cy;
        double lx = dx * ca + dy * sa;     // 沿长边
        double ly = -dx * sa + dy * ca;    // 沿厚度
        if (qAbs(lx) >= cv.hl + radius || qAbs(ly) >= cv.ht + radius)
            continue;
        // 沿穿入较浅的方向推出
        const double penX = (cv.hl + radius) - qAbs(lx);
        const double penY = (cv.ht + radius) - qAbs(ly);
        if (penX < penY)
            lx = (lx >= 0 ? 1.0 : -1.0) * (cv.hl + radius);
        else
            ly = (ly >= 0 ? 1.0 : -1.0) * (cv.ht + radius);
        r.x = cv.cx + lx * ca - ly * sa;
        r.y = cv.cy + lx * sa + ly * ca;
    }
}

bool UlMatch::losBlocked(double x0, double y0, double x1, double y1) const
{
    // 把线段两端变换到掩体本地坐标，再做 slab 检测
    for (const Cover &cv : m_covers) {
        const double a = qDegreesToRadians(cv.ang);
        const double ca = qCos(a), sa = qSin(a);
        const double dx = x0 - cv.cx, dy = y0 - cv.cy;
        const double px = dx * ca + dy * sa;
        const double py = -dx * sa + dy * ca;
        const double ex = x1 - cv.cx, ey = y1 - cv.cy;
        const double qx = ex * ca + ey * sa;
        const double qy = -ex * sa + ey * ca;

        const double dxs = qx - px;
        const double dys = qy - py;
        double tmin = 0.0, tmax = 1.0;
        bool hit = true;
        // X 轴区间
        auto clip = [&](double p, double d, double lo, double hi) -> bool {
            if (qAbs(d) < 1e-9)
                return p >= lo && p <= hi;
            double t1 = (lo - p) / d;
            double t2 = (hi - p) / d;
            if (t1 > t2) qSwap(t1, t2);
            tmin = qMax(tmin, t1);
            tmax = qMin(tmax, t2);
            return tmin <= tmax;
        };
        hit = clip(px, dxs, -cv.hl, cv.hl) && clip(py, dys, -cv.ht, cv.ht);
        if (hit && tmax >= 0.0 && tmin <= 1.0)
            return true;
    }
    return false;
}

void UlMatch::setDuelMode(bool duel)
{
    if (m_duel == duel)
        return;
    m_duel = duel;
    m_remaining = duel ? 120 : 300;
    m_covers.clear();
    if (duel) {
        // 与规则图 4-1 一致：中央两块 1.2m x 0.18m、45° 平行掩体
        Cover a; a.cx = 2.00; a.cy = 2.95; a.hl = 0.50; a.ht = 0.09; a.ang = -45.0;
        Cover b; b.cx = 3.00; b.cy = 2.05; b.hl = 0.50; b.ht = 0.09; b.ang = -45.0;
        m_covers.append(a);
        m_covers.append(b);
    }
    // 对抗赛：3 分钟准备期预装 17mm，比赛阶段固定允许发弹 200（不可增加）
    m_heatLimit = duel ? 88 : 260;
    m_ammo17 = duel ? 200 : 750;
    m_controlledSlot = duel ? 1 : 3;
    initRobots();
    reset();
    if (duel && qEnvironmentVariableIsSet("RM_UL_LOS_TEST")) {
        qInfo() << "[los] (1,4)->(4,1) blocked =" << losBlocked(1, 4, 4, 1);
        qInfo() << "[los] (2.5,4.5)->(2.5,0.5) blocked =" << losBlocked(2.5, 4.5, 2.5, 0.5);
        qInfo() << "[los] (1,1)->(4,4) blocked =" << losBlocked(1, 1, 4, 4);
        qInfo() << "[los] (0.5,4.5)->(1.5,3.5) blocked =" << losBlocked(0.5, 4.5, 1.5, 3.5);
    }
    if (duel && qEnvironmentVariableIsSet("RM_UL_COVER_TEST")
        && !m_robots.isEmpty()) {
        Robot &r = m_robots[0];
        r.x = m_covers[0].cx;
        r.y = m_covers[0].cy;
        resolveCovers(r);
        qInfo() << "[cover-test] from" << m_covers[0].cx << m_covers[0].cy
                << "-> " << r.x << r.y;
    }
    if (m_demoMode && qEnvironmentVariableIsSet("RM_UL_AUTOSTART"))
        start();
    qInfo() << "[mode]" << (duel ? "duel(1v1)" : "3v3");
}

void UlMatch::initRobots()
{
    m_robots.clear();

    if (m_duel) {
        // 步兵对抗赛：每方一台步兵，5m x 5m 场地，启动区对角
        const qreal spawn[2][2] = {{1.0, 4.0}, {4.0, 1.0}};   // 红左上 / 蓝右下
        for (int team = 0; team < 2; ++team) {
            Robot r;
            r.slot = 1;
            r.id = (team == 0) ? 1 : 101;
            r.team = team;
            r.name = QStringLiteral("步兵");
            r.maxHp = 350;
            r.hp = 350;
            r.x = spawn[team][0];
            r.y = spawn[team][1];
            r.homeX = r.x;
            r.homeY = r.y;
            r.powerCap = 75.0;
            r.yaw = (team == 0) ? 315.0 : 135.0;   // 朝向场心
            r.heatLimit = 88;                       // 对抗赛：步兵默认“冷却优先”
            m_robots.append(r);
        }
        return;
    }

    // UL 3v3：每方三台 —— 1 重装、3 步兵、7 哨兵
    struct Def { int slot; const char *name; qreal hp; };
    const Def defs[] = {
        {1, "重装", 450},
        {3, "步兵", 350},
        {7, "哨兵", 400},
    };

    for (int team = 0; team < 2; ++team) {
        qreal baseX = (team == 0) ? 1.25 : 10.75;
        qreal baseY = (team == 0) ? 6.75 : 1.25;
        int i = 0;
        for (const Def &d : defs) {
            Robot r;
            r.slot = d.slot;
            r.id = (team == 0) ? d.slot : d.slot + 100;
            r.team = team;
            r.name = QString::fromUtf8(d.name);
            r.maxHp = d.hp;
            r.hp = d.hp;
            r.x = baseX + (i - 1) * 0.9;
            r.y = baseY + (i - 1) * 0.5;
            r.homeX = r.x;
            r.homeY = r.y;
            // 底盘功率上限（UL 手册）：重装 90W、步兵 75W、哨兵 100W
            r.powerCap = (d.slot == 1) ? 90.0 : (d.slot == 7 ? 100.0 : 75.0);
            r.phase = i * 1.7 + team * 2.1;
            r.yaw = (team == 0) ? 90.0 : 270.0;
            m_robots.append(r);
            ++i;
        }
    }
}

QString UlMatch::timeText() const
{
    const int t = qMax(0, m_remaining);
    return QStringLiteral("%1:%2").arg(t / 60).arg(t % 60, 2, 10, QChar('0'));
}

QString UlMatch::hintText() const
{
    if (m_finished)
        return m_winnerText;
    if (!m_demoMode)
        return m_running ? QStringLiteral("实机模式 · 数据来自赛事引擎")
                         : QStringLiteral("实机模式 · 等待赛事引擎数据");
    if (!m_running)
        return QStringLiteral("按 空格 开始比赛");
    if (m_duel)
        return QStringLiteral("血量归零即负 · 时间耗尽比剩余血量");
    return QStringLiteral("控制度归零即负 · 时间耗尽比控制度");
}

QString UlMatch::perfText() const
{
    const QString s = (m_perfShooter == 2) ? QStringLiteral("爆发优先")
                                          : QStringLiteral("冷却优先");
    const QString ch = (m_perfChassis == 2) ? QStringLiteral("功率优先")
                                           : QStringLiteral("血量优先");
    return ch + QStringLiteral(" / ") + s;
}

void UlMatch::selectPerformance(int shooter, int chassis)
{
    m_perfShooter = (shooter == 2) ? 2 : 1;
    m_perfChassis = (chassis == 2) ? 2 : 1;
    m_perfChosen = true;

    // 演示模式：本地立即按新体系改属性；实机模式：只上报，等服务器下发 RobotStaticStatus
    if (m_demoMode) {
    for (Robot &r : m_robots) {
        if (r.team != 0 || r.slot != (m_duel ? 1 : 3))
            continue;
        if (m_perfChassis == 2) {
            r.maxHp = 300;
            r.powerCap = 90;
        } else {
            r.maxHp = 350;
            r.powerCap = 75;
        }
        r.hp = qMin(r.hp, r.maxHp);
        r.heatLimit = (m_perfShooter == 2) ? 230 : 88;
        // 本车热量上限同步（3v3 与 1v1 都用它显示）
        m_heatLimit = r.heatLimit;
        m_heat = qMin(m_heat, r.heatLimit);
    }
    }

    pushEvent(QStringLiteral("性能体系：%1").arg(perfText()), "area");
    emit perfChanged();
    publish();
    qInfo() << "[perf]" << perfText();
}

void UlMatch::setFeedOnline(bool online)
{
    if (m_feedOnline == online)
        return;
    m_feedOnline = online;
    if (!online) {
        // 断线：标记数据未同步，界面停止显示“实时”状态
        m_dataSynced = false;
        pushEvent(QStringLiteral("与赛事引擎断开，等待重连"), "penalty");
    } else {
        // 重连成功：等第一帧数据回来再恢复
        pushEvent(QStringLiteral("已重连，等待数据同步"), "area");
    }
    emit feedStateChanged();
    publish();
    qInfo() << "[feed]" << (online ? "reconnected" : "disconnected");
}

void UlMatch::start()
{
    if (!m_demoMode) {
        qInfo() << "[mode] start() ignored in live mode (server-driven)";
        return;
    }
    if (m_finished)
        reset();
    if (m_running)
        return;
    m_running = true;
    if (m_duel) m_remaining = 120;
    m_timer.start();
    emit runningChanged();
    emit changed();
}

void UlMatch::reset()
{
    m_timer.stop();
    initAreas();
    initRobots();
    m_degree[0] = m_degree[1] = 600;
    m_damage[0] = m_damage[1] = 0;
    m_gold[0] = m_gold[1] = 200;
    m_goldMilestones = 0;
    m_ammo42 = 0;
    m_ammo17 = m_duel ? 200 : 750;   // 对抗赛固定 200（不可增加）
    m_damageDiff = 0;
    m_bonus200 = false;
    m_bonus400 = false;
    for (auto &row : m_prevAlive)
        for (bool &b : row)
            b = false;
    m_remaining = m_duel ? 120 : 300;
    m_running = false;
    m_finished = false;
    m_winnerText.clear();
    publish();
    emit runningChanged();
    emit finishedChanged();
}

void UlMatch::setDriveMask(int mask)
{
    m_driveMask = mask;
}

void UlMatch::setTargetX(qreal meters)
{
    m_targetSet = 1;
    m_targetX = qBound(0.3, meters, fieldWidth() - 0.3);
    m_targetY = fieldHeight() * 0.5;
}

void UlMatch::onTick()
{
    const double dt = 0.05;

    // 实机模式：本地模拟全停，界面只反映服务器下发的数据
    if (!m_demoMode) {
        publish(false);
        return;
    }

    // 未开始比赛：只跑机器人移动，方便试车
    if (!m_running && !m_finished) {
        tickRobots(dt);
        tickPower(dt);
        publish(false);      // 每个 tick 都发布（20 Hz），不再按 5 Hz 抽样
        return;
    }

    if (!m_liveData) {
        // 20 Hz 推进，累加到 1 秒才减 1（原来每帧减 1，跑快 20 倍）
        m_clockAcc += dt;
        while (m_clockAcc >= 1.0) {
            m_clockAcc -= 1.0;
            if (m_remaining > 0)
                --m_remaining;
            if (qEnvironmentVariableIsSet("RM_UL_TRACE_CLOCK") && (m_remaining % 5) == 0)
                qInfo() << "[clock] remaining" << m_remaining;
            if (m_remaining == 0)
                checkFinish();
        }
    }

    tickRobots(dt);
    tickSupplyAndBuffs(dt);
    tickCombat(dt);
    tickPower(dt);
    tickAreas(dt);
    tickDegree(dt);
    tickEconomy(dt);
    // 回血速率：累计 1 秒（20 tick）后再换算成 HP/s
    if (++m_healTicks >= 20) {
        m_selfHealRate = m_selfHealAccum;
        m_selfHealAccum = 0.0;
        m_healTicks = 0;
    }

    if (m_tunnelBuffLeft > 0.0)
        m_tunnelBuffLeft = qMax(0.0, m_tunnelBuffLeft - dt);
    // 热量冷却 30/s；隧道增益期间 1.5 倍（45/s）
    const bool tunnelOn = (m_tunnelBuffLeft > 0.0) || rfidTunnel();
    const double baseCool = m_duel ? 24.0 : 30.0;   // 对抗赛默认“冷却优先”
    const double coolRate = baseCool * (tunnelOn ? 1.5 : 1.0);
    if (m_heat > 0)
        m_heat = qMax(0, m_heat - static_cast<int>(coolRate * dt));

    if (m_running)
        checkFinish();       // 血量归零/时间到立即结算
    if (qEnvironmentVariableIsSet("RM_UL_TRACE_POS") && (m_tickCounter % 20) == 0) {
        qInfo() << "[pos] 回血速率" << m_selfHealRate;
        for (const Robot &r : m_robots)
            qInfo() << "[pos]" << (r.team == 0 ? "红" : "蓝") << r.slot
                    << r.x << r.y << "hp" << r.hp
                    << "weak" << r.weak << "inv" << r.invincibleLeft;
    }
    publish(false);          // 每个 tick 都发布（20 Hz）
}

void UlMatch::tickRobots(double dt)
{
    if (!m_demoMode) return;   // 实机模式：位置全部由协议给出
    if (m_liveData)
        return;   // 位置由 0x0305 提供，不再本地模拟

    // 演示：己方控制车按 WASD / 目标点移动，其余机器人绕原点缓慢巡逻
    for (Robot &r : m_robots) {
        if (!r.alive)
            continue;

        if (r.team == 0 && r.slot == m_controlledSlot) {
            qreal vx = 0, vy = 0;
            if (m_driveMask & 1) vy += 2.2;    // W → 北
            if (m_driveMask & 2) vy -= 2.2;    // S
            if (m_driveMask & 4) vx -= 2.2;    // A
            if (m_driveMask & 8) vx += 2.2;    // D
            if (m_targetSet) {
                const qreal dx = m_targetX - r.x;
                const qreal dy = m_targetY - r.y;
                const qreal d = qSqrt(dx * dx + dy * dy);
                if (d > 0.15) {
                    vx = dx / d * 2.2;
                    vy = dy / d * 2.2;
                } else {
                    m_targetSet = 0;
                }
            }
            r.x += vx * dt;
            r.y += vy * dt;
            if (vx != 0 || vy != 0)
                r.yaw = qRadiansToDegrees(qAtan2(vy, vx));
        } else if (m_duel) {
            // 步兵对抗赛演示：对手沿上方边线巡逻（避开中央掩体），进入射程后开火
            r.phase += dt * 0.6;
            r.x = 2.0 + (qSin(r.phase) * 0.5 + 0.5) * 2.4;
            r.y = fieldHeight() - 0.6;
            const Robot *me = nullptr;
            for (const Robot &o : m_robots) {
                if (o.team == 0 && o.alive) { me = &o; break; }
            }
            if (me)
                r.yaw = qRadiansToDegrees(qAtan2(me->y - r.y, me->x - r.x));
        } else {
            r.phase += dt * 0.35;
            r.x = r.homeX + qCos(r.phase) * 0.8;
            r.y = r.homeY + qSin(r.phase) * 0.6;
            r.yaw = qRadiansToDegrees(qAtan2(qCos(r.phase), -qSin(r.phase)));
        }

        r.x = qBound(0.15, r.x, fieldWidth() - 0.15);
        r.y = qBound(0.15, r.y, fieldHeight() - 0.15);
        if (m_duel)
            resolveCovers(r);   // 掩体碰撞：不能穿过中央两块斜掩体
    }
}






// RMUL 2027：哨兵只有全自动，属性固定
void UlMatch::setDemoMode(bool demo)
{
    if (m_demoMode == demo)
        return;
    m_demoMode = demo;
    if (!demo) {
        // 实机：停止本地计时/经济模拟，等待协议驱动
        m_liveData = true;
    m_dataSynced = true;
    }
    pushEvent(demo ? QStringLiteral("切换到演示模式") : QStringLiteral("切换到实机模式"), "area");
    emit demoModeChanged();
    publish();
    qInfo() << "[mode]" << (demo ? "demo" : "live");
}

int UlMatch::sentryMaxHp() const { return 400; }
int UlMatch::sentryHeatCap() const { return 260; }
int UlMatch::sentryHeatCool() const { return 30; }
int UlMatch::sentryPowerCap() const { return 100; }

void UlMatch::setSentryMode(int mode)
{
    if (m_sentryModeChosen) {          // 已锁定，不再允许修改
        qInfo() << "[sentry] already locked ->" << m_sentryMode;
        return;
    }
    Q_UNUSED(mode)
    m_sentryMode = 0;                  // 本赛事只有全自动
    m_sentryModeChosen = true;

    // 全自动哨兵：400 血 / 260 热量 / 30 冷却 / 100 W
    for (Robot &r : m_robots) {
        if (r.slot != 7)
            continue;
        r.maxHp = sentryMaxHp();
        if (r.hp > r.maxHp || r.hp <= 0)
            r.hp = r.maxHp;
        r.powerCap = sentryPowerCap();
    }

    pushEvent(QStringLiteral("哨兵为全自动控制"), "area");
    emit sentryModeChanged();
    publish();
    qInfo() << "[sentry] mode ->" << m_sentryMode;
}

void UlMatch::pushKill(const QString &killerText, const QString &victimText,
                       int killerTeam, int killerSlot, int victimTeam, int victimSlot)
{
    // 连杀统计：同一击杀者 10 秒内连续击杀
    if (!m_streakClock.isValid() || m_streakClock.elapsed() > 10000)
        m_streakCount = 0;
    m_streakClock.restart();
    ++m_streakCount;

    QString title = QStringLiteral("击败");
    if (m_streakCount == 1)
        title = QStringLiteral("首杀");
    else if (m_streakCount == 2)
        title = QStringLiteral("双杀");
    else if (m_streakCount == 3)
        title = QStringLiteral("三杀");
    else if (m_streakCount >= 4)
        title = QStringLiteral("大杀特杀");

    m_lastKill.clear();
    m_lastKill["killerText"] = killerText;
    m_lastKill["victimText"] = victimText;
    m_lastKill["killerTeam"] = killerTeam;
    m_lastKill["killerSlot"] = killerSlot;
    m_lastKill["victimTeam"] = victimTeam;
    m_lastKill["victimSlot"] = victimSlot;
    m_lastKill["title"] = title;
    m_lastKill["ts"] = QDateTime::currentMSecsSinceEpoch();
    emit killInfoChanged();

    pushEvent(QStringLiteral("%1 ⚔ %2").arg(killerText, victimText), "kill");
}

void UlMatch::pushEvent(const QString &text, const QString &kind)
{
    QVariantMap e;
    e["time"] = timeText();
    e["text"] = text;
    e["kind"] = kind;
    // 归属：文本以「红」/「蓝」开头即对应阵营，其余算双方
    e["team"] = text.startsWith(QStringLiteral("红")) ? 0
              : (text.startsWith(QStringLiteral("蓝")) ? 1 : -1);
    m_events.prepend(e);
    while (m_events.size() > 8)
        m_events.removeLast();
    // 同步维护分栏缓存，避免 QML 每帧 filter()
    QVariantList ally, enemy;
    for (const QVariant &v : m_events) {
        const QVariantMap em = v.toMap();
        const int team = em.value("team").toInt();
        if (team == 0 || team == -1) ally.append(v);
        if (team == 1 || team == -1) enemy.append(v);
    }
    m_allyEvents = ally;
    m_enemyEvents = enemy;

    emit eventsChanged();
}


int UlMatch::selfYaw() const
{
    for (const Robot &r : m_robots) {
        if (r.team == 0 && r.slot == m_controlledSlot)
            return static_cast<int>(r.yaw);
    }
    return 0;
}


void UlMatch::setControlledSlot(int slot)
{
    if (slot != 1 && slot != 3 && slot != 7)
        return;
    m_controlledSlot = slot;
    pushEvent(QStringLiteral("键鼠控制切换到 %1 号").arg(slot), "area");
    emit changed();
}

void UlMatch::applyGimbalDelta(int dx, int dy)
{
    Q_UNUSED(dy)
    for (Robot &r : m_robots) {
        if (r.team != 0 || r.slot != m_controlledSlot)
            continue;
        r.yaw = std::fmod(r.yaw + dx * 0.6, 360.0);
        if (r.yaw < 0.0)
            r.yaw += 360.0;
        break;
    }
    emit changed();
}

void UlMatch::fireOnce(double dt)
{
    Q_UNUSED(dt)
    bool alive = false;
    for (const Robot &r : m_robots) {
        if (r.team == 0 && r.slot == 3 && r.alive)
            alive = true;
    }
    if (!alive)
        return;
    m_heat = qMin(260, m_heat + 10);   // 17mm 每发 10 点热量
    if (m_ammo17 > 0)
        --m_ammo17;
    emit changed();
}

QString UlMatch::phaseText() const
{
    switch (m_phase) {
    case 0: return QStringLiteral("未开始");
    case 1: return QStringLiteral("准备阶段");
    case 2: return QStringLiteral("裁判系统自检");
    case 3: return QStringLiteral("五秒倒计时");
    case 4: return QStringLiteral("比赛中");
    case 5: return QStringLiteral("结算中");
    default: return QStringLiteral("未知阶段");
    }
}


bool UlMatch::exchangeAmmo(int kind, int count)
{
    emit exchangeRequested(kind, count);   // 真实兑换走 MQTT CommonCommand
    if (count <= 0 || m_finished)
        return false;

    // 手册表 3-12：17mm 10 金币/10 发；42mm 10 金币/1 发
    const int unitGold = 10;
    int cost = 0;
    int gain = 0;
    if (kind == 0) {
        gain = count * 10;          // 每 10 金币换 10 发
        cost = count * unitGold;
    } else {
        gain = count;               // 每 10 金币换 1 发
        cost = count * unitGold;
    }

    if (m_gold[0] < cost)
        return false;

    m_gold[0] -= cost;
    if (kind == 0) m_ammo17 += gain;
    else m_ammo42 += gain;
    publish();
    return true;
}

void UlMatch::applyDamageDiff(int diff)
{
    m_damageDiff = diff;
}

void UlMatch::applyGameStatus(int phase, quint16 remainSec)
{
    m_liveData = true;
    m_dataSynced = true;
    m_phase = phase;
    m_remaining = remainSec;

    if (phase == 4 && !m_finished) {
        // 裁判系统进入“比赛中”：本地 tick 继续跑（控制区进度/回血/复活），计时用协议值
        if (!m_running) {
            m_running = true;
            emit runningChanged();
        }
        if (!m_timer.isActive())
            m_timer.start();
    } else if (phase == 0 || phase == 1 || phase == 2 || phase == 3) {
        if (m_running) {
            m_running = false;
            emit runningChanged();
        }
    } else if (phase == 5) {
        if (m_running) {
            m_running = false;
            emit runningChanged();
        }
    }
    publish();
}

void UlMatch::applyGameResult(int winner)
{
    m_liveData = true;
    m_dataSynced = true;
    m_finished = true;
    m_running = false;
    m_timer.stop();
    switch (winner) {
    case 1: m_winnerText = QStringLiteral("红方获胜（裁判系统判定）"); break;
    case 2: m_winnerText = QStringLiteral("蓝方获胜（裁判系统判定）"); break;
    default: m_winnerText = QStringLiteral("平局（裁判系统判定）"); break;
    }
    publish();
    emit finishedChanged();
    emit runningChanged();
}

void UlMatch::applyAllyHp(quint16 hp1, quint16 hp3, quint16 hp7)
{
    m_liveData = true;
    m_dataSynced = true;
    for (Robot &r : m_robots) {
        if (r.team != 0)
            continue;
        quint16 hp = 0;
        bool has = true;
        switch (r.slot) {
        case 1: hp = hp1; break;
        case 3: hp = hp3; break;
        case 7: hp = hp7; break;
        default: has = false; break;
        }
        if (!has)
            continue;
        r.hp = qMin<double>(hp, r.maxHp);
        if (hp > 0 && !r.alive) {
            r.alive = true;
            r.respawnProgress = 0.0;
        } else if (hp == 0 && r.alive) {
            r.alive = false;
            r.deaths += 1;
            r.respawnNeed = 5.0 * r.deaths;
            r.respawnProgress = 0.0;
        }
    }
    publish();
}

void UlMatch::applyDegree(quint16 allyDegree, quint16 enemyDegree)
{
    m_liveData = true;
    m_dataSynced = true;
    // 0x0003 给的是“己方/对方”控制度，按本机默认红方理解
    m_degree[0] = allyDegree;
    m_degree[1] = enemyDegree;
    checkFinish();
    publish();
}

void UlMatch::applyHighlandActivation(int rState, int bState)
{
    m_liveData = true;
    m_dataSynced = true;
    // 1 = 己方激活，2 = 对方激活，0/3 = 未激活
    if (m_areas.size() >= 3) {
        m_areas[0].redActive = (rState == 1);
        m_areas[0].blueActive = (rState == 2);
        m_areas[2].redActive = (bState == 1);
        m_areas[2].blueActive = (bState == 2);
    }
    publish();
}



void UlMatch::applySelfHeat(int heatNow, int heatLimit)
{
    m_liveData = true;
    m_dataSynced = true;
    if (heatLimit > 0)
        m_heatLimit = heatLimit;
    m_heat = qBound(0, heatNow, qMax(1, m_heatLimit));
    publish();
}


void UlMatch::applyBuffs(int recoveryPct, int cooling, int defence,
                         int vulnerability, int attack)
{
    m_liveData = true;
    m_dataSynced = true;
    m_buffRecovery = qBound(0, recoveryPct, 100);
    m_buffCooling = qMax(0, cooling);
    m_buffDefence = qBound(0, defence, 100);
    m_buffVulnerability = qBound(0, vulnerability, 100);
    m_buffAttack = qMax(0, attack);

    // 增益直接作用在己方（红方）机器人上
    for (Robot &r : m_robots) {
        if (r.team != 0)
            continue;
        r.healing = m_buffRecovery > 0;
    }
    publish();
}

void UlMatch::applyRfidBits(quint32 bits)
{
    m_liveData = true;
    m_dataSynced = true;
    m_rfidBits = bits;

    // 3.3.5.2：3 秒内先后检测两处不同隧道增益点 -> 1.5 倍冷却 60 秒
    static const int tunnelBits[4] = {22, 23, 24, 25};
    int curBit = -1;
    for (int i = 0; i < 4; ++i) {
        if (bits & (1u << tunnelBits[i])) { curBit = i; break; }
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();

    // 除隧道外的其它场地交互卡（补给区/高地/中央等）：途中出现则打断隧道判定
    const quint32 nonTunnel = bits & ~(0xFu << 22);
    if (nonTunnel != 0 && nonTunnel != m_lastNonTunnelBits)
        m_otherCardMs = now;
    m_lastNonTunnelBits = nonTunnel;

    if (curBit >= 0 && curBit != m_lastTunnelBit) {
        if (m_lastTunnelBit < 0) {
            // 第一处隧道点
            m_tunnelFirstMs = now;
            m_tunnelBroken = false;
        } else if ((now - m_lastTunnelMs) <= 3000) {
            // 第二处隧道点：要求 3 秒内，且中途没有出现其它卡
            const bool interrupted = (m_otherCardMs > m_tunnelFirstMs)
                                     || (m_otherCardMs > m_lastTunnelMs);
            if (!interrupted) {
                m_tunnelBuffLeft = 60.0;
                pushEvent(QStringLiteral("隧道增益触发：1.5x 冷却 60 秒"), "area");
            } else {
                pushEvent(QStringLiteral("隧道增益中断（途中经过其它增益点）"), "area");
            }
        }
        m_lastTunnelBit = curBit;
        m_lastTunnelMs = now;
    } else if (curBit < 0) {
        m_lastTunnelBit = -1;
    }
    publish();
}

void UlMatch::applyControlZones(int rAct, int rCtrl, int bAct, int bCtrl,
                                int cAct, int cCtrl)
{
    m_liveData = true;
    m_dataSynced = true;
    // m_areas 顺序：0 红高地、1 中央、2 蓝高地
    // 控制状态：0 中立 / 1 己方控制 / 2 对方控制（己方 = 红方）
    auto applyOne = [](Area &a, int act, int ctrl) {
        a.redActive = (act == 1 || act == 3);
        a.blueActive = (act == 2 || act == 3);
        if (ctrl == 0)
            a.controller = -1;
        else if (ctrl == 1)
            a.controller = 0;      // 己方（红）
        else if (ctrl == 2)
            a.controller = 1;      // 对方（蓝）
    };
    if (m_areas.size() >= 3) {
        applyOne(m_areas[0], rAct, rCtrl);
        applyOne(m_areas[1], cAct, cCtrl);
        applyOne(m_areas[2], bAct, bCtrl);
    }
    publish();
}

void UlMatch::applyPositions(const QPointF &enemyHeavy, const QPointF &enemyInf3,
                             const QPointF &enemySentry,
                             const QPointF &allyHeavy, const QPointF &allyInf3,
                             const QPointF &allySentry)
{
    m_liveData = true;
    m_dataSynced = true;
    auto set = [this](int team, int slot, const QPointF &p) {
        for (Robot &r : m_robots) {
            if (r.team != team || r.slot != slot)
                continue;
            if (p.x() <= 0.0 && p.y() <= 0.0)
                return;
            r.x = p.x();
            r.y = p.y();
        }
    };
    set(1, 1, enemyHeavy);
    set(1, 3, enemyInf3);
    set(1, 7, enemySentry);
    set(0, 1, allyHeavy);
    set(0, 3, allyInf3);
    set(0, 7, allySentry);
    publish();
}


int UlMatch::selfEnergy() const
{
    for (const Robot &r : m_robots) {
        if (r.team == 0 && r.slot == m_controlledSlot)
            return static_cast<int>(std::lround(r.bufferEnergy));
    }
    return 0;
}

int UlMatch::selfPower() const
{
    for (const Robot &r : m_robots) {
        if (r.team == 0 && r.slot == m_controlledSlot)
            return static_cast<int>(std::lround(r.powerNow));
    }
    return 0;
}

bool UlMatch::selfPowerOff() const
{
    for (const Robot &r : m_robots) {
        if (r.team == 0 && r.slot == m_controlledSlot)
            return r.powerOffLeft > 0.0;
    }
    return false;
}

void UlMatch::tickSupplyAndBuffs(double dt)
{
    if (m_duel) return;   // 对抗赛靠造成伤害回血（4.3.1）
    // 补给区：红 (0,6)-(2.5,8)，蓝镜像 (9.5,0)-(12,2)
    // 高地：红 (2.5,3)-(4.5,7.06)，蓝 (7.5,0.94)-(9.5,5)
    auto inRect = [](const Robot &r, double x0, double y0, double x1, double y1) {
        return r.x >= x0 && r.x <= x1 && r.y >= y0 && r.y <= y1;
    };

    for (Robot &r : m_robots) {
        if (!r.alive)
            continue;

        const bool red = (r.team == 0);
        const double sx0 = red ? 0.0 : 9.5, sy0 = red ? 6.0 : 0.0;
        const double sx1 = red ? 2.5 : 12.0, sy1 = red ? 8.0 : 2.0;
        const double hx0 = red ? 2.5 : 7.5, hy0 = red ? 3.0 : 0.94;
        const double hx1 = red ? 4.5 : 9.5, hy1 = red ? 7.06 : 5.0;

        r.healing = inRect(r, sx0, sy0, sx1, sy1);
        r.onHighland = inRect(r, hx0, hy0, hx1, hy1);

        // 隧道增益点：红 (3.675,7.06)-(4.5,7.86)，蓝镜像
        const double tx0 = red ? 3.675 : 7.5, ty0 = red ? 7.06 : 0.14;
        const double tx1 = red ? 4.5 : 8.325, ty1 = red ? 7.86 : 0.94;
        // 演示模式：把隧道区域近似为上下两个增益点，3 秒内先后经过才触发
        if (inRect(r, tx0, ty0, tx1, ty1)) {
            const int half = (r.y < (ty0 + ty1) * 0.5) ? 0 : 1;
            const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
            if (half != m_demoTunnelIdx) {
                if (m_demoTunnelIdx >= 0 && (nowMs - m_demoTunnelMs) <= 3000)
                    r.tunnelLeft = 60.0;
                m_demoTunnelIdx = half;
                m_demoTunnelMs = nowMs;
            }
        }
        if (r.tunnelLeft > 0.0) {
            r.tunnelLeft -= dt;
            r.tunnelCooling = true;
            if (r.tunnelLeft <= 0.0) {
                r.tunnelLeft = 0.0;
                r.tunnelCooling = false;
            }
        } else {
            r.tunnelCooling = false;
        }

        if (r.healing) {
            const int diff = (r.team == 0) ? (m_degree[1] - m_degree[0])
                                           : (m_degree[0] - m_degree[1]);
            double rate = 0.25;
            if (diff >= 400) rate = 0.50;
            else if (diff >= 200) rate = 0.33;
            r.hp = qMin(r.maxHp, r.hp + r.maxHp * rate * dt);
        }
    }
}


void UlMatch::tickPower(double dt)
{
    for (Robot &r : m_robots) {
        if (!r.alive)
            continue;

        // 断电倒计时
        if (r.powerOffLeft > 0.0) {
            r.powerOffLeft = qMax(0.0, r.powerOffLeft - dt);
            r.powerNow = 0.0;
            continue;
        }

        // 简化功率模型：驱动时按速度给功率，静止按 20W
        double power = 20.0;
        if (r.team == 0 && r.slot == m_controlledSlot) {
            const bool moving = (m_driveMask != 0);
            power = moving ? 110.0 : 25.0;   // 全速约 110W，超出步兵 75W 上限
        } else {
            power = 45.0;
        }
        r.powerNow = power;

        if (power > r.powerCap) {
            r.bufferEnergy -= (power - r.powerCap) * dt;
            if (r.bufferEnergy <= 0.0) {
                r.bufferEnergy = 0.0;
                // 耗尽 → 底盘断电 5 秒，之后回满
                r.powerOffLeft = 5.0;
                pushEvent(QStringLiteral("%1%2 号底盘断电 5 秒")
                              .arg(r.team == 0 ? "红 " : "蓝 ").arg(r.slot), "kill");
                const int offId = r.id;
                QTimer::singleShot(5000, this, [this, offId]() {
                    for (Robot &rr : m_robots) {
                        if (rr.id == offId)
                            rr.bufferEnergy = 60.0;
                    }
                });
            }
        } else {
            // 未超限：缓慢回充
            r.bufferEnergy = qMin(60.0, r.bufferEnergy + 8.0 * dt);
        }
    }
}

void UlMatch::tickCombat(double dt)
{
    if (!m_demoMode) return;   // 实机模式：伤害由服务器裁定
    // 演示用：敌我距离 < 3 m 时对射，每秒各掉 40 点血
    for (Robot &attacker : m_robots) {
        if (!attacker.alive)
            continue;
        for (Robot &target : m_robots) {
            if (!target.alive || target.team == attacker.team)
                continue;
            const double dx = attacker.x - target.x;
            const double dy = attacker.y - target.y;
            if (dx * dx + dy * dy > 9.0)
                continue;
            // 虚弱状态：发射机构锁定
            if (attacker.weak)
                continue;
            // 对抗赛：掩体挡住弹道则不造成伤害
            if (m_duel && losBlocked(attacker.x, attacker.y, target.x, target.y))
                continue;
            // 高地增益：25% 防御（受到的伤害 ×0.75）
            const double defenseMul = target.onHighland ? 0.75 : 1.0;
            const double dealt = 40.0 * dt * defenseMul;
            target.hp = qMax(0.0, target.hp - dealt);
            // 4.3.1 步兵对抗赛：造成伤害的 50% 回复自身血量
            if (m_duel) {
                const double heal = dealt * 0.5;
                const double before = attacker.hp;
                attacker.hp = qMin(attacker.maxHp, attacker.hp + heal);
                // 记录本车实际回血量，供界面显示
                if (attacker.team == 0)
                    m_selfHealAccum += attacker.hp - before;
            }
            if (target.hp <= 0.0) {
                target.alive = false;
                target.deaths += 1;
                target.respawnNeed = 5.0 * target.deaths;
                target.respawnProgress = 0.0;
                target.weak = false;
                target.invincibleLeft = 0.0;
                const QString kName = attacker.name;
                const QString vName = target.name;
                pushKill(QStringLiteral("%1 %2 号")
                             .arg(attacker.team == 0 ? "红" : "蓝")
                             .arg(attacker.slot),
                         QStringLiteral("%1 %2 号 %3")
                             .arg(target.team == 0 ? "红" : "蓝")
                             .arg(target.slot).arg(vName),
                         attacker.team, attacker.slot, target.team, target.slot);
            }
        }
        attacker.fireTimer += dt;
    }

    // 复活读条：每秒 +1，满 5/10/15 s 复活，20% 血量 + 30 s 无敌+虚弱
    for (Robot &r : m_robots) {
        if (r.alive) {
            if (r.invincibleLeft > 0.0) {
                r.invincibleLeft -= dt;
                // 3.3.2.2：虚弱与无敌在“检测到己方补给区场地交互模块卡”时解除
                if (r.healing) {
                    r.invincibleLeft = 0.0;
                    r.weak = false;
                }
            }
            continue;
        }
        if (m_duel)
            continue;   // 步兵对抗赛：没有复活读条，血量归零即结束
        // 3.3.4.2 控制度差≥200 读条 -33%（x1.5），≥400 -50%（x2）
        const int degDiff = (r.team == 0) ? (m_degree[1] - m_degree[0])
                                          : (m_degree[0] - m_degree[1]);
        double respawnSpeed = 1.0;
        if (degDiff >= 400) respawnSpeed = 2.0;
        else if (degDiff >= 200) respawnSpeed = 1.5;
        r.respawnProgress += dt * respawnSpeed;
        if (r.respawnProgress >= r.respawnNeed) {
            r.alive = true;
            r.hp = r.maxHp * 0.20;
            r.invincibleLeft = 30.0;
            r.weak = true;
            r.respawnProgress = 0.0;
            // 3.3.2.2：战亡时射击热量重置 0、缓冲能量重置为上限
            r.heat = 0.0;
            r.bufferEnergy = 60.0;
            if (r.team == 0 && r.slot == m_controlledSlot)
                m_heat = 0;
            pushEvent(QStringLiteral("%1%2 号复活")
                          .arg(r.team == 0 ? "红 " : "蓝 ")
                          .arg(r.slot), "respawn");
        }
    }
}

void UlMatch::tickEconomy(double dt)
{
    if (!m_demoMode) return;   // 实机模式：金币由协议 0x0208 下发
    if (m_duel) return;        // 步兵对抗赛没有经济体系
    Q_UNUSED(dt)
    // 手册表 3-11：04:59 初始 200；03:59 +200；02:59 +200；01:59 +300；00:59 +300
    static const int kMarkers[] = {299, 239, 179, 119, 59};
    static const int kAdds[] = {200, 200, 200, 300, 300};
    for (int i = 0; i < 5; ++i) {
        if (m_remaining <= kMarkers[i] && m_goldMilestones < kMarkers[i]) {
            m_gold[0] += kAdds[i];
            m_gold[1] += kAdds[i];
            m_goldMilestones = kMarkers[i];
            pushEvent(QStringLiteral("金币 +%1（双方）").arg(kAdds[i]), "gold");
        }
    }

    // 控制度差首次达到 200 / 400：落后方 +200（每局最多 400）
    const int diff = m_degree[1] - m_degree[0];
    if (!m_bonus200 && qAbs(diff) >= 200) {
        m_gold[diff > 0 ? 0 : 1] += 200;
        m_bonus200 = true;
        pushEvent(QStringLiteral("落后方金币 +200（控制度差 200）"), "gold");
    }
    if (!m_bonus400 && qAbs(diff) >= 400) {
        m_gold[diff > 0 ? 0 : 1] += 200;
        m_bonus400 = true;
        pushEvent(QStringLiteral("落后方金币 +200（控制度差 400）"), "gold");
    }
}

void UlMatch::tickAreas(double dt)
{
    if (m_duel) return;   // 步兵对抗赛没有控制区
    for (Area &a : m_areas) {
        bool redOn = false, blueOn = false;
        for (const Robot &r : m_robots) {
            if (!r.alive)
                continue;
            // 虚弱状态（复活后 30 秒）不能激活控制区
            if (r.weak)
                continue;
            if (r.x < a.x0 || r.x > a.x1 || r.y < a.y0 || r.y > a.y1)
                continue;
            if (r.team == 0) redOn = true; else blueOn = true;
        }

        // 实时模式下：协议给的增益点激活状态 与 本地坐标判定 取并集
        if (m_liveData && a.id != QStringLiteral("center")) {
            redOn = redOn || a.redActive;
            blueOn = blueOn || a.blueActive;
        }

        double &pr = a.progress[0];
        double &pb = a.progress[1];

        if (redOn && !blueOn) {
            if (pb > 0.0) pb = qMax(0.0, pb - dt);
            else pr = qMin(5.0, pr + dt);
        } else if (blueOn && !redOn) {
            if (pr > 0.0) pr = qMax(0.0, pr - dt);
            else pb = qMin(5.0, pb + dt);
        } else if (!redOn && !blueOn) {
            pr = qMax(0.0, pr - dt);
            pb = qMax(0.0, pb - dt);
        }

        const int before = a.controller;
        if (pr >= 5.0) a.controller = 0;
        else if (pb >= 5.0) a.controller = 1;
        else a.controller = -1;

        if (before != a.controller && m_running) {
            if (a.controller == 0)
                pushEvent(QStringLiteral("占领 %1（红方控制）").arg(a.name), "area");
            else if (a.controller == 1)
                pushEvent(QStringLiteral("占领 %1（蓝方控制）").arg(a.name), "area");
            else if (before != -1)
                pushEvent(QStringLiteral("%1 失去控制").arg(a.name), "area");
        }
    }
}

void UlMatch::tickDegree(double dt)
{
    if (m_duel) return;   // 步兵对抗赛没有控制度
    int redCtrl = 0, blueCtrl = 0;
    for (const Area &a : m_areas) {
        if (a.controller == 0) ++redCtrl;
        else if (a.controller == 1) ++blueCtrl;
    }

    static double acc[2] = {0.0, 0.0};
    acc[0] += blueCtrl * dt;   // 蓝控 N 区 → 红每秒 -N
    acc[1] += redCtrl * dt;
    if (acc[0] >= 1.0) {
        const int d = static_cast<int>(acc[0]);
        m_degree[0] = qMax(0, m_degree[0] - d);
        acc[0] -= d;
    }
    if (acc[1] >= 1.0) {
        const int d = static_cast<int>(acc[1]);
        m_degree[1] = qMax(0, m_degree[1] - d);
        acc[1] -= d;
    }

    for (const Robot &r : m_robots) {
        const int team = r.team;
        if (r.slot < 0 || r.slot > 7)
            continue;
        const bool was = m_prevAlive[team][r.slot];
        if (was && !r.alive)
            m_degree[team] = qMax(0, m_degree[team] - 10);
        m_prevAlive[team][r.slot] = r.alive;
    }
}

void UlMatch::checkFinish()
{
    if (m_finished)
        return;

    if (m_duel) {
        // 步兵对抗赛：一方血量归零立即结束；时间到比剩余血量
        double hp[2] = {0.0, 0.0};
        for (const Robot &r : m_robots)
            hp[r.team] += r.hp;
        const bool timeUp = (m_remaining <= 0);
        if (hp[0] <= 0.0 || hp[1] <= 0.0 || timeUp) {
            m_finished = true;
            m_running = false;
            m_timer.stop();
            if (hp[0] <= 0.0 && hp[1] <= 0.0)
                m_winnerText = QStringLiteral("平局");
            else if (hp[0] <= 0.0)
                m_winnerText = QStringLiteral("蓝方获胜（红方被击毁）");
            else if (hp[1] <= 0.0)
                m_winnerText = QStringLiteral("红方获胜（蓝方被击毁）");
            else if (hp[0] > hp[1])
                m_winnerText = QStringLiteral("红方获胜（剩余血量 %1 : %2）")
                                   .arg(int(hp[0])).arg(int(hp[1]));
            else if (hp[1] > hp[0])
                m_winnerText = QStringLiteral("蓝方获胜（剩余血量 %1 : %2）")
                                   .arg(int(hp[0])).arg(int(hp[1]));
            else
                m_winnerText = QStringLiteral("平局（剩余血量相同）");
            publish();
            emit finishedChanged();
            emit runningChanged();
        }
        return;
    }

    if (m_degree[0] == 0 || m_degree[1] == 0) {
        m_finished = true;
        m_running = false;
        m_timer.stop();
        if (m_degree[0] == 0 && m_degree[1] == 0)
            m_winnerText = QStringLiteral("平局");
        else
            m_winnerText = (m_degree[0] == 0) ? QStringLiteral("蓝方获胜（红方控制度归零）")
                                              : QStringLiteral("红方获胜（蓝方控制度归零）");
        publish();
        emit finishedChanged();
        emit runningChanged();
        return;
    }

    if (m_remaining <= 0) {
        m_finished = true;
        m_running = false;
        m_timer.stop();
        if (m_degree[0] > m_degree[1])
            m_winnerText = QStringLiteral("红方获胜（控制度 %1 : %2）").arg(m_degree[0]).arg(m_degree[1]);
        else if (m_degree[1] > m_degree[0])
            m_winnerText = QStringLiteral("蓝方获胜（控制度 %1 : %2）").arg(m_degree[0]).arg(m_degree[1]);
        else if (m_damage[0] != m_damage[1]) {
            // 控制度相同：全队攻击伤害高者胜
            m_winnerText = (m_damage[0] > m_damage[1])
                ? QStringLiteral("红方获胜（伤害 %1 : %2）").arg(m_damage[0]).arg(m_damage[1])
                : QStringLiteral("蓝方获胜（伤害 %1 : %2）").arg(m_damage[0]).arg(m_damage[1]);
        } else {
            // 伤害也相同：全队剩余血量高者胜
            int hpSum[2] = {0, 0};
            for (const Robot &r : m_robots)
                hpSum[r.team] += static_cast<int>(r.hp);
            if (hpSum[0] != hpSum[1]) {
                m_winnerText = (hpSum[0] > hpSum[1])
                    ? QStringLiteral("红方获胜（剩余血量 %1 : %2）").arg(hpSum[0]).arg(hpSum[1])
                    : QStringLiteral("蓝方获胜（剩余血量 %1 : %2）").arg(hpSum[0]).arg(hpSum[1]);
            } else {
                m_winnerText = QStringLiteral("平局（控制度/伤害/血量均相同）");
            }
        }
        publish();
        emit finishedChanged();
        emit runningChanged();
    }
}

void UlMatch::publish(bool force)
{
    QVariantList areasOut;
    for (const Area &a : m_areas) {
        QVariantMap m;
        m["id"] = a.id;
        m["name"] = a.name;
        m["x0"] = a.x0 / fieldWidth();
        m["y0"] = a.y0 / fieldHeight();
        m["x1"] = a.x1 / fieldWidth();
        m["y1"] = a.y1 / fieldHeight();
        m["controller"] = a.controller;
        m["progressRed"] = a.progress[0] / 5.0;
        m["progressBlue"] = a.progress[1] / 5.0;
        m["progressRed5"] = int(std::round(a.progress[0]));
        m["progressBlue5"] = int(std::round(a.progress[1]));
        areasOut.append(m);
    }
    m_areaList = areasOut;

    QVariantList ally, enemy;
    for (const Robot &r : m_robots) {
        QVariantMap m;
        m["id"] = r.id;
        m["slot"] = r.slot;
        m["name"] = r.name;
        m["x"] = r.x / fieldWidth();
        m["y"] = r.y / fieldHeight();
        m["hp"] = r.hp;
        m["maxHp"] = r.maxHp;
        m["alive"] = r.alive;
        m["yaw"] = r.yaw;
        m["weak"] = r.weak;
        m["invincible"] = r.invincibleLeft > 0.0;
    m["invincibleLeft"] = qMax(0.0, r.invincibleLeft);
        m["healing"] = r.healing;
        // 3.3.2/3.3.4.2 回血速率：25% / 33% / 50%
        {
            const int d = (r.team == 0) ? (m_degree[1] - m_degree[0])
                                        : (m_degree[0] - m_degree[1]);
            m["healRate"] = (d >= 400) ? 50 : (d >= 200 ? 33 : 25);
        }
        m["onHighland"] = r.onHighland;
        m["respawn"] = r.respawnNeed > 0.0 ? (r.respawnProgress / r.respawnNeed) : 0.0;
        m["deaths"] = r.deaths;
        m["energy"] = static_cast<int>(std::lround(r.bufferEnergy));
        m["power"] = static_cast<int>(std::lround(r.powerNow));
        m["powerCap"] = static_cast<int>(std::lround(r.powerCap));
        m["powerOff"] = r.powerOffLeft > 0.0;
    // 协议直出字段：热量 / 等级 / 允许发弹量 / 复活剩余秒数
    const bool isControlled = (r.team == 0 && r.slot == m_controlledSlot);
    m["heat"] = isControlled ? m_heat : (r.heat > 0.0 ? r.heat : -1.0);
    m["heatLimit"] = r.heatLimit;   // 热量上限（自动哨兵 260）
    m["level"] = r.level;
    m["allowedAmmo"] = isControlled ? m_ammo17
                      : (r.allowedAmmo >= 0 ? r.allowedAmmo : -1);
    m["respawnLeft"] = r.alive ? 0.0
                     : qMax(0.0, r.respawnNeed - r.respawnProgress);
        m["tunnelCooling"] = r.tunnelCooling;
        if (r.team == 0) ally.append(m); else enemy.append(m);
    }
    m_allyList = ally;
    m_enemyList = enemy;

    
    Q_UNUSED(force)
    ++m_tickCounter;
    emit changed();
}
void UlMatch::demoKillNext(int team)
{
    if (!m_demoMode) {
        qInfo() << "[demo] ignored in live mode";
        return;
    }
    // 找一台还活着的击杀者与目标，构造一次真实的击杀流程（含复活读条）
    Robot *killer = nullptr;
    for (Robot &r : m_robots) {
        if (r.team != team && r.alive) { killer = &r; break; }
    }
    Robot *victim = nullptr;
    for (Robot &r : m_robots) {
        if (r.team == team && r.alive) { victim = &r; break; }
    }
    if (!killer || !victim) {
        qInfo() << "[demo] no available kill target for team" << team;
        return;
    }

    victim->hp = 0.0;
    victim->alive = false;
    victim->deaths += 1;
    victim->respawnNeed = 5.0 * victim->deaths;
    victim->respawnProgress = 0.0;
    victim->weak = false;
    victim->invincibleLeft = 0.0;

    pushKill(QStringLiteral("%1 %2 号")
                 .arg(killer->team == 0 ? "红" : "蓝").arg(killer->slot),
             QStringLiteral("%1 %2 号 %3")
                 .arg(victim->team == 0 ? "红" : "蓝").arg(victim->slot).arg(victim->name),
             killer->team, killer->slot, victim->team, victim->slot);

    qInfo() << "[demo] kill" << victim->slot << "of team" << team;
    publish();
}

void UlMatch::applyShooterInfo(int cooling, int heatLimit, quint16 powerCap, float speed)
{
    m_liveData = true;
    m_dataSynced = true;
    m_heatCooling = cooling;
    if (heatLimit > 0)
        m_heatLimit = heatLimit;
    m_powerCapLive = powerCap;
    m_speedLive = speed;
    for (Robot &r : m_robots) {
        if (r.team == 0)
            r.powerCap = static_cast<double>(powerCap);
    }
    publish();
}

void UlMatch::applyPowerHeat(int bufferEnergy, int heat17, int heat42)
{
    m_liveData = true;
    m_dataSynced = true;
    m_bufferEnergyLive = bufferEnergy;
    m_heat17 = heat17;
    m_heat42 = heat42;
    m_heat = qMax(heat17, heat42);
    for (Robot &r : m_robots) {
        if (r.team == 0) {
            r.bufferEnergy = bufferEnergy;
            break;
        }
    }
    publish();
}

void UlMatch::applyAmmoGold(int ammo17, int ammo42, int gold, int fortressAmmo)
{
    m_liveData = true;
    m_dataSynced = true;
    m_ammo17Live = ammo17;
    m_ammo42Live = ammo42;
    m_goldLive = gold;
    m_fortressAmmo = fortressAmmo;
    m_gold[0] = gold;
    publish();
}

void UlMatch::applyGroundPositions(const QPointF &heavy, const QPointF &inf3)
{
    m_liveData = true;
    m_dataSynced = true;
    auto set = [this](int slot, const QPointF &p) {
        if (p.x() == 0.0 && p.y() == 0.0)
            return;      // 0,0 视为未发送
        for (Robot &r : m_robots) {
            if (r.team == 0 && r.slot == slot) {
                r.x = p.x();
                r.y = p.y();
            }
        }
    };
    set(1, heavy);
    set(3, inf3);
    publish();
}

void UlMatch::applyRadarBits(quint16 bits)
{
    m_liveData = true;
    m_dataSynced = true;
    m_radarBits = bits;
    publish();
}

void UlMatch::applySentryDecision(int ammo, int remoteAmmoCount, int remoteHealCount)
{
    m_liveData = true;
    m_dataSynced = true;
    m_sentryRemoteAmmo = remoteAmmoCount;
    m_sentryRemoteHeal = remoteHealCount;
    if (ammo >= 0)
        m_ammo17Live = qMax(m_ammo17Live, ammo);
    publish();
}

void UlMatch::applyRadarDecision(int doubleVuln, int encryptLevel, int canChangeKey)
{
    m_liveData = true;
    m_dataSynced = true;
    m_radarDoubleVuln = doubleVuln;
    m_radarEncrypt = encryptLevel;
    Q_UNUSED(canChangeKey)
    publish();
}

void UlMatch::applyPenalty(int level, int reason, int seconds)
{
    m_liveData = true;
    m_dataSynced = true;
    m_penaltyLevel = level;
    m_penaltyReason = reason;
    m_penaltySeconds = seconds;
    if (level > 0) {
        pushEvent(QStringLiteral("判罚警告 等级%1（原因%2，%3s）")
                      .arg(level).arg(reason).arg(seconds), "penalty");
    }
    publish();
}

void UlMatch::applyHitEvent(int armorId, int hurtType, int seq)
{
    m_liveData = true;
    m_dataSynced = true;
    ++m_hitCount;
    Q_UNUSED(armorId)
    Q_UNUSED(hurtType)
    Q_UNUSED(seq)
    // 命中事件进战场事件（最多每秒一条，避免刷屏）
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (now - m_lastHitEventMs > 1000) {
        m_lastHitEventMs = now;
        pushEvent(QStringLiteral("命中（累计 %1 次）").arg(m_hitCount), "hit");
    }
    publish();
}

void UlMatch::applyShootEvent(int bullet, int mechanism, int rate, float speed)
{
    m_liveData = true;
    m_dataSynced = true;
    ++m_shootCount;
    Q_UNUSED(bullet)
    Q_UNUSED(mechanism)
    Q_UNUSED(rate)
    Q_UNUSED(speed)
    publish();
}

// ---------------------------------------------------------------- MQTT 通道

void UlMatch::applyServerEvent(int eventId, const QString &param)
{
    m_liveData = true;
    m_dataSynced = true;
    pushEvent(QStringLiteral("服务器事件 %1 %2").arg(eventId).arg(param), "server");
    publish();
}

void UlMatch::applySingleRobotPosition(int robotId, const QPointF &pos, float yaw)
{
    m_liveData = true;
    m_dataSynced = true;
    if (pos.x() == 0.0 && pos.y() == 0.0)
        return;                       // 0,0 视为未发送
    for (Robot &r : m_robots) {
        const int fullId = r.team == 0 ? r.slot : r.slot + 100;
        if (r.id == robotId || fullId == robotId) {
            r.x = pos.x();
            r.y = pos.y();
            r.yaw = yaw;
        }
    }
    publish();
}

void UlMatch::applyRobotStatic(int robotId, int maxHp, int maxHeat, int aliveState)
{
    m_liveData = true;
    m_dataSynced = true;
    for (Robot &r : m_robots) {
        const int fullId = r.team == 0 ? r.slot : r.slot + 100;
        if (r.id != robotId && fullId != robotId)
            continue;
        if (maxHp > 0)
            r.maxHp = maxHp;
        r.heatLimit = maxHeat;
        if (aliveState <= 1)
            r.alive = (aliveState == 1);
    }
    publish();
}

void UlMatch::applyRobotDynamic(int hp, int heat, int bufferEnergy, int ammo)
{
    m_liveData = true;
    m_dataSynced = true;
    m_heat = heat;
    m_bufferEnergyLive = bufferEnergy;
    if (ammo >= 0)
        m_ammo17Live = ammo;
    for (Robot &r : m_robots) {
        if (r.team != 0)
            continue;
        if (hp >= 0)
            r.hp = hp;
        r.bufferEnergy = bufferEnergy;
        break;
    }
    publish();
}

void UlMatch::applySentryCtrlResult(int commandId, int resultCode)
{
    m_liveData = true;
    m_dataSynced = true;
    m_sentryCtrlCommandId = commandId;
    m_sentryCtrlResultCode = resultCode;
    pushEvent(QStringLiteral("哨兵指令 %1 %2")
                  .arg(commandId)
                  .arg(resultCode == 0 ? QStringLiteral("成功")
                                       : QStringLiteral("失败(%1)").arg(resultCode)),
              resultCode == 0 ? "area" : "kill");
    publish();
}

void UlMatch::applyMapClickInfo(int mode, int type, int enemyId, float x, float y)
{
    m_liveData = true;
    m_dataSynced = true;
    m_mapClickMode = mode;
    m_mapClickType = type;
    m_mapClickEnemyId = enemyId;
    m_mapClickX = x;
    m_mapClickY = y;
    pushEvent(QStringLiteral("收到地图标记（模式%1 类型%2）").arg(type).arg(mode), "area");
    publish();
}

void UlMatch::applyGameStatusMsg(int stage, int countdownSec, bool paused, int result)
{
    m_liveData = true;
    m_dataSynced = true;
    m_serverStage = stage;
    m_serverCountdown = countdownSec;
    m_serverPaused = paused;
    if (result > 0)
        m_serverResult = result;
    publish();
}

int UlMatch::controlledHp() const
{
    for (const Robot &r : m_robots) {
        if (r.team == 0 && r.slot == m_controlledSlot)
            return r.hp;
    }
    return 0;
}
