// SPDX-License-Identifier: MIT
/**
 * @file UlMatch.h
 * @brief RMUL 2027 3v3 比赛数据与规则引擎（全新客户端，不复用 UC 代码）。
 *
 * 规则依据《RoboMaster 2027 机甲大师高校联盟赛比赛规则手册 V1.0.0（20261015）》：
 *  - 场地内 3 个控制区：红高地控制区、蓝高地控制区、中央控制区；
 *  - 每方对每个控制区有独立“占领进度” 0~5，满 5 视为控制该区；
 *  - 一方控制一处控制区，对方每秒 -1 控制度；机器人战亡该方 -10 控制度；
 *  - 开局双方各 600 控制度；
 *  - 一方控制度归零即判负；时间耗尽比控制度，再比伤害，再比剩余血量。
 */

#ifndef ULMATCH_H
#define ULMATCH_H

#include <QObject>
#include <QDebug>
#include <QList>
#include <QString>
#include <QVariantList>
#include <QTimer>
#include <QElapsedTimer>
#include <QPointF>


class UlMatch : public QObject
{
    Q_OBJECT

    Q_PROPERTY(int degreeRed READ degreeRed NOTIFY changed)
    Q_PROPERTY(int degreeBlue READ degreeBlue NOTIFY changed)
    Q_PROPERTY(int degreeMax READ degreeMax CONSTANT)
    Q_PROPERTY(QVariantList areas READ areas NOTIFY changed)
    Q_PROPERTY(QVariantList allyRobots READ allyRobots NOTIFY changed)
    Q_PROPERTY(QVariantList enemyRobots READ enemyRobots NOTIFY changed)
    Q_PROPERTY(int remainingTime READ remainingTime NOTIFY changed)
    Q_PROPERTY(int round READ round NOTIFY changed)
    Q_PROPERTY(QString timeText READ timeText NOTIFY changed)
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(bool finished READ finished NOTIFY finishedChanged)
    Q_PROPERTY(QString winnerText READ winnerText NOTIFY finishedChanged)
    Q_PROPERTY(QString hintText READ hintText NOTIFY changed)

    Q_PROPERTY(bool duelMode READ duelMode CONSTANT)
    // 对抗赛掩体（斜向矩形）：cx, cy, hl(半长), ht(半厚), ang(度)
    Q_PROPERTY(QVariantList duelCovers READ duelCovers CONSTANT)
    Q_PROPERTY(qreal fieldWidth READ fieldWidth CONSTANT)
    Q_PROPERTY(qreal fieldHeight READ fieldHeight CONSTANT)
    Q_PROPERTY(int damageRed READ damageRed NOTIFY changed)
    Q_PROPERTY(int damageBlue READ damageBlue NOTIFY changed)
    Q_PROPERTY(int selfYaw READ selfYaw NOTIFY changed)
    Q_PROPERTY(int selfHeat READ selfHeat NOTIFY changed)
    Q_PROPERTY(int goldRed READ goldRed NOTIFY changed)
    Q_PROPERTY(int ammo42Red READ ammo42Red NOTIFY changed)
    Q_PROPERTY(int ammo17Red READ ammo17Red NOTIFY changed)
    Q_PROPERTY(int damageDiff READ damageDiff NOTIFY changed)
    Q_PROPERTY(int goldBlue READ goldBlue NOTIFY changed)
    Q_PROPERTY(int selfEnergy READ selfEnergy NOTIFY changed)
    Q_PROPERTY(int selfPower READ selfPower NOTIFY changed)
    Q_PROPERTY(bool selfPowerOff READ selfPowerOff NOTIFY changed)

public:
    explicit UlMatch(QObject *parent = nullptr);

    int degreeRed() const { return m_degree[0]; }
    int degreeBlue() const { return m_degree[1]; }
    int degreeMax() const { return 600; }
    QVariantList areas() const { return m_areaList; }
    QVariantList allyRobots() const { return m_allyList; }
    QVariantList enemyRobots() const { return m_enemyList; }
    int remainingTime() const { return m_remaining; }
    int round() const { return m_round; }
    QString timeText() const;
    bool running() const { return m_running; }
    bool finished() const { return m_finished; }
    QString winnerText() const { return m_winnerText; }
    QString hintText() const;
    bool duelMode() const { return m_duel; }

    struct Cover {
        double cx = 0, cy = 0, hl = 0.6, ht = 0.09, ang = -45.0;
    };
    QVariantList duelCovers() const;
    qreal fieldWidth() const { return m_duel ? 5.0 : 12.0; }
    /// 切换步兵对抗赛（1v1，5m×5m，2 分钟）与 3v3
    void setDuelMode(bool duel);
    qreal fieldHeight() const { return m_duel ? 5.0 : 8.0; }
    int damageRed() const { return m_damage[0]; }
    int damageBlue() const { return m_damage[1]; }
    int goldRed() const { return m_gold[0]; }
    int ammo42Red() const { return m_ammo42; }
    int ammo17Red() const { return m_ammo17; }
    int damageDiff() const { return m_damageDiff; }
    Q_INVOKABLE bool exchangeAmmo(int kind, int count);   // 0=17mm 1=42mm
    int goldBlue() const { return m_gold[1]; }
    int selfEnergy() const;
    int selfPower() const;
    bool selfPowerOff() const;

    Q_INVOKABLE void start();
    Q_INVOKABLE void reset();
    Q_INVOKABLE void setDriveMask(int mask);      // WASD：bit0 W、bit1 S、bit2 A、bit3 D
    Q_INVOKABLE void setTargetX(qreal meters);    // 地图点击：给 3 号步兵下达目标点

    // --- 键鼠操作（InputController 调用）---
    Q_INVOKABLE void setControlledSlot(int slot);   // 切换键鼠控制哪一台（1/3/7）

    /// 哨兵操作模式：本赛事固定为 0（全自动），保留字段用于锁定状态
    int sentryMode() const { return m_sentryMode; }
    bool sentryModeChosen() const { return m_sentryModeChosen; }
    int sentryMaxHp() const;
    int sentryHeatCap() const;
    int sentryHeatCool() const;
    int sentryPowerCap() const;
    Q_INVOKABLE void setSentryMode(int mode);
    /// 演示：击毁下一台存活的机器人（team 0 红 / 1 蓝），F8 触发
    Q_INVOKABLE void demoKillNext(int team);   // 切换键鼠控制哪一台（1/3/7）
    int controlledSlot() const { return m_controlledSlot; }
    /// 当前键鼠控制车的血量（给自定义控制器链路回传状态用）
    int controlledHp() const;
    void applyGimbalDelta(int dx, int dy);   // 鼠标增量 → 车体/云台朝向
    void fireOnce(double dt);                // 左键开火
    int selfYaw() const;
    int selfHeat() const { return m_heat; }
    int selfHeatLimit() const { return m_heatLimit; }

    int buffRecovery() const { return m_buffRecovery; }
    int buffCooling() const { return m_buffCooling; }
    int buffDefence() const { return m_buffDefence; }
    int buffVulnerability() const { return m_buffVulnerability; }
    int buffAttack() const { return m_buffAttack; }
    bool rfidSupply() const { return m_rfidBits & 0x1; }
    bool rfidRedHighland() const { return m_rfidBits & (1u << 11); }
    bool rfidBlueHighland() const { return m_rfidBits & (1u << 12); }
    bool rfidCenter() const { return m_rfidBits & (1u << 13); }
    // 协议 bit22/23/24：隧道靠己方公路侧的下/中/上三段；bit25：靠中央高地侧
    bool rfidTunnelRoadLow() const { return m_rfidBits & (1u << 22); }
    bool rfidTunnelRoadMid() const { return m_rfidBits & (1u << 23); }
    bool rfidTunnelRoadHigh() const { return m_rfidBits & (1u << 24); }
    bool rfidTunnelCenter() const { return m_rfidBits & (1u << 25); }
    bool rfidTunnel() const {
        // bit 22-25：己方隧道地形跨越增益点
        return (m_rfidBits & (0xFu << 22)) != 0;
    }

    // --- 实时数据入口（ProtocolFeed 调用）---
    void applyGameStatus(int phase, quint16 remainSec);   // 0x0001
    void applyGameResult(int winner);                     // 0x0002
    void applyAllyHp(quint16 hp1, quint16 hp3, quint16 hp7);
    void applyDamageDiff(int diff);
    void applyDegree(quint16 allyDegree, quint16 enemyDegree);
    void applyHighlandActivation(int rState, int bState);
    /// 0x0101 event_data_2：三个控制区的激活/控制状态（RMUL 专用）
    /// 取值：激活 0 未激活 / 1 己方 / 2 对方 / 3 双方；控制 0 中立 / 1 己方 / 2 对方
    void applySelfHeat(int heatNow, int heatLimit);
    // ---- MQTT 通道（2027 官方） ----
    void applyServerEvent(int eventId, const QString &param);
    void applySingleRobotPosition(int robotId, const QPointF &pos, float yaw);
    void applyRobotStatic(int robotId, int maxHp, int maxHeat, int aliveState);
    void applyRobotDynamic(int hp, int heat, int bufferEnergy, int ammo);
    void applySentryCtrlResult(int commandId, int resultCode);
    void applyMapClickInfo(int mode, int type, int enemyId, float x, float y);
    void applyGameStatusMsg(int stage, int countdownSec, bool paused, int result);
    void applyShooterInfo(int cooling, int heatLimit, quint16 powerCap, float speed);
    void applyPowerHeat(int bufferEnergy, int heat17, int heat42);
    void applyAmmoGold(int ammo17, int ammo42, int gold, int fortressAmmo);
    void applyGroundPositions(const QPointF &heavy, const QPointF &inf3);
    void applyRadarBits(quint16 bits);
    void applySentryDecision(int ammo, int remoteAmmoCount, int remoteHealCount);
    void applyRadarDecision(int doubleVuln, int encryptLevel, int canChangeKey);
    void applyPenalty(int level, int reason, int seconds);
    void applyHitEvent(int armorId, int hurtType, int seq);
    void applyShootEvent(int bullet, int mechanism, int rate, float speed);
    /// 0x0204 增益
    void applyBuffs(int recoveryPct, int cooling, int defence, int vulnerability, int attack);
    /// 0x0209 增益点 RFID 位
    void applyRfidBits(quint32 bits);
    void applyControlZones(int rAct, int rCtrl, int bAct, int bCtrl,
                           int cAct, int cCtrl);
    void applyPositions(const QPointF &enemyHeavy, const QPointF &enemyInf3,
                        const QPointF &enemySentry,
                        const QPointF &allyHeavy, const QPointF &allyInf3,
                        const QPointF &allySentry);
    Q_PROPERTY(bool liveData READ liveData NOTIFY changed)
    Q_PROPERTY(QString phaseText READ phaseText NOTIFY changed)
    Q_PROPERTY(QVariantList events READ events NOTIFY eventsChanged)
    Q_PROPERTY(QVariantList allyEvents READ allyEvents NOTIFY eventsChanged)
    Q_PROPERTY(QVariantList enemyEvents READ enemyEvents NOTIFY eventsChanged)
    // 最近一次击杀（用于 MOBA 式播报横幅）
    Q_PROPERTY(QVariantMap killInfo READ killInfo NOTIFY killInfoChanged)
    // 哨兵操作模式（启动时选择，选定后不可更改）
    Q_PROPERTY(int sentryMode READ sentryMode NOTIFY sentryModeChanged)
    Q_PROPERTY(bool sentryModeChosen READ sentryModeChosen NOTIFY sentryModeChanged)
    Q_PROPERTY(int sentryMaxHp READ sentryMaxHp NOTIFY sentryModeChanged)
    Q_PROPERTY(int sentryHeatCap READ sentryHeatCap NOTIFY sentryModeChanged)
    Q_PROPERTY(int sentryHeatCool READ sentryHeatCool NOTIFY sentryModeChanged)
    Q_PROPERTY(int sentryPowerCap READ sentryPowerCap NOTIFY sentryModeChanged)
    // 热量上限（0x0201/0x0202）
    Q_PROPERTY(int selfHeatLimit READ selfHeatLimit NOTIFY changed)
    // 增益（0x0204）与增益点 RFID（0x0209）
    Q_PROPERTY(int buffRecovery READ buffRecovery NOTIFY changed)
    Q_PROPERTY(int buffCooling READ buffCooling NOTIFY changed)
    Q_PROPERTY(int buffDefence READ buffDefence NOTIFY changed)
    Q_PROPERTY(int buffVulnerability READ buffVulnerability NOTIFY changed)
    Q_PROPERTY(int buffAttack READ buffAttack NOTIFY changed)
    Q_PROPERTY(bool rfidSupply READ rfidSupply NOTIFY changed)
    Q_PROPERTY(bool rfidCenter READ rfidCenter NOTIFY changed)
    Q_PROPERTY(bool rfidRedHighland READ rfidRedHighland NOTIFY changed)
    Q_PROPERTY(bool rfidBlueHighland READ rfidBlueHighland NOTIFY changed)
    Q_PROPERTY(bool rfidTunnel READ rfidTunnel NOTIFY changed)
    Q_PROPERTY(int matchPhase READ matchPhase NOTIFY changed)
    // 演示 / 实机模式：演示只用本地模拟，实机只吃协议数据
    Q_PROPERTY(bool demoMode READ demoMode NOTIFY demoModeChanged)
    // 性能体系（赛前选择）：shooter 1=冷却优先 2=爆发优先；chassis 1=血量优先 2=功率优先
    // 对抗赛回血速率（造成伤害的 50% 回复自身，用于界面反馈）
    Q_PROPERTY(double selfHealRate READ selfHealRate NOTIFY changed)
    Q_PROPERTY(int perfShooter READ perfShooter NOTIFY perfChanged)
    Q_PROPERTY(int perfChassis READ perfChassis NOTIFY perfChanged)
    Q_PROPERTY(bool perfChosen READ perfChosen NOTIFY perfChanged)
    Q_PROPERTY(QString perfText READ perfText NOTIFY perfChanged)
    // 服务器连接与数据同步状态
    Q_PROPERTY(bool feedOnline READ feedOnline NOTIFY feedStateChanged)
    Q_PROPERTY(bool dataSynced READ dataSynced NOTIFY feedStateChanged)
    Q_PROPERTY(QString modeText READ modeText NOTIFY demoModeChanged)
    // 0x0104 判罚
    Q_PROPERTY(int penaltyLevel READ penaltyLevel NOTIFY changed)
    Q_PROPERTY(int penaltyReason READ penaltyReason NOTIFY changed)
    Q_PROPERTY(int penaltySeconds READ penaltySeconds NOTIFY changed)
    // 0x020C 雷达标记 / 0x020E 雷达决策
    Q_PROPERTY(int radarBits READ radarBits NOTIFY changed)
    Q_PROPERTY(int radarDoubleVuln READ radarDoubleVuln NOTIFY changed)
    Q_PROPERTY(int radarEncrypt READ radarEncrypt NOTIFY changed)
    // 0x020D 哨兵决策
    Q_PROPERTY(int sentryRemoteAmmo READ sentryRemoteAmmo NOTIFY changed)
    Q_PROPERTY(int sentryRemoteHeal READ sentryRemoteHeal NOTIFY changed)
    // 0x0206 / 0x0207 事件计数
    Q_PROPERTY(int hitCount READ hitCount NOTIFY changed)
    Q_PROPERTY(int shootCount READ shootCount NOTIFY changed)
    bool liveData() const { return m_liveData; }
    QString phaseText() const;
    int matchPhase() const { return m_phase; }
    bool demoMode() const { return m_demoMode; }
    double selfHealRate() const { return m_selfHealRate; }
    int perfShooter() const { return m_perfShooter; }
    int perfChassis() const { return m_perfChassis; }
    bool perfChosen() const { return m_perfChosen; }
    QString perfText() const;
    /// 赛前选择性能体系：应用到步兵并广播事件（哨兵固定自动）
    Q_INVOKABLE void selectPerformance(int shooter, int chassis);

    bool feedOnline() const { return m_feedOnline; }
    bool dataSynced() const { return m_dataSynced; }
    /// 服务器连接状态变化（断线清状态、重连等首帧）
    void setFeedOnline(bool online);
    QString modeText() const { return m_demoMode ? QStringLiteral("演示") : QStringLiteral("实机"); }
    /// 切换演示/实机；实机模式下不再跑本地模拟，也不响应演示快捷键
    void setDemoMode(bool demo);
    int penaltyLevel() const { return m_penaltyLevel; }
    int penaltyReason() const { return m_penaltyReason; }
    int penaltySeconds() const { return m_penaltySeconds; }
    int radarBits() const { return m_radarBits; }
    int radarDoubleVuln() const { return m_radarDoubleVuln; }
    int radarEncrypt() const { return m_radarEncrypt; }
    int sentryRemoteAmmo() const { return m_sentryRemoteAmmo; }
    int sentryRemoteHeal() const { return m_sentryRemoteHeal; }
    int hitCount() const { return m_hitCount; }
    int shootCount() const { return m_shootCount; }
    QVariantList events() const { return m_events; }
    QVariantList allyEvents() const { return m_allyEvents; }
    QVariantList enemyEvents() const { return m_enemyEvents; }
    QVariantMap killInfo() const { return m_lastKill; }
    void pushKill(const QString &killerText, const QString &victimText,
                  int killerTeam, int killerSlot, int victimTeam, int victimSlot);
    void pushEvent(const QString &text, const QString &kind);

signals:
    void changed();
    void eventsChanged();
    void killInfoChanged();
    // 下行指令请求（由 main 转给 MqttFeed 发布）
    void exchangeRequested(int kind, int count);
    void mapClickRequested(int mode, int type, int enemyId, float x, float y);
    void sentryCtrlRequested(int commandId);
    void sentryModeChanged();
    void runningChanged();
    void demoModeChanged();
    void feedStateChanged();
    void perfChanged();
    void finishedChanged();

private slots:
    void onTick();

private:
    struct Area {
        QString id;
        QString name;
        qreal x0 = 0, y0 = 0, x1 = 0, y1 = 0;   // 米，原点=内场西南角
        double progress[2] = {0.0, 0.0};         // 红/蓝占领进度 0~5
        int controller = -1;                     // -1 中立，0 红，1 蓝
        bool redActive = false;                  // 协议 0x0101 给的激活状态
        bool blueActive = false;
    };

    struct Robot {
        int id = 0;
        int slot = 0;
        int team = 0;          // 0 红 1 蓝
        QString name;
        qreal x = 0, y = 0;
        qreal hp = 0, maxHp = 0;
        qreal yaw = 0;
        bool alive = true;
        qreal homeX = 0, homeY = 0;
        qreal phase = 0;
        // 规则状态
        // 缓冲能量（UL：上限 60 J，超功率扣减，耗尽断电 5 秒）
        double bufferEnergy = 60.0;
        double powerCap = 75.0;
        int heatLimit = 260;      // 热量上限
        double heat = 0.0;        // 当前热量（仅本车有协议来源）
        int level = 1;            // 等级
        int allowedAmmo = -1;     // 允许发弹量，-1 表示未知
        double powerNow = 0.0;
        double powerOffLeft = 0.0;   // 断电剩余秒数
        int deaths = 0;
        double respawnProgress = 0.0;   // 读条（秒）
        double respawnNeed = 5.0;       // 首次 5 s，每次 +5
        double invincibleLeft = 0.0;    // 复活后 30 s 无敌
        bool weak = false;              // 虚弱：发射锁定、不能激活控制区
        bool onHighland = false;        // 高地 25% 防御
        bool healing = false;           // 补给区回血
        bool tunnelCooling = false;     // 隧道冷却增益
        double tunnelLeft = 0.0;        // 隧道增益剩余秒数（60 s）
        double fireTimer = 0.0;
    };

    void initAreas();
    void initRobots();
    void tickAreas(double dt);
    void tickSupplyAndBuffs(double dt);
    void tickCombat(double dt);
    void tickPower(double dt);
    void tickEconomy(double dt);
    void tickRobots(double dt);
    void tickDegree(double dt);
    void checkFinish();
    void publish(bool force = true);

    QList<Area> m_areas;
    QList<Robot> m_robots;
    QVariantList m_areaList;
    QVariantList m_allyList;
    QVariantList m_enemyList;

    int m_degree[2] = {600, 600};
    int m_damage[2] = {0, 0};
    int m_gold[2] = {200, 200};          // 开局各 200，每分钟 +200
    int m_goldMilestones = 0;            // 已发放金币的分钟数
    int m_controlledSlot = 3;   // 当前键鼠控制的机器人
    int m_heat = 0;                      // 热度（0~260）
    int m_ammo42 = 0;                    // 允许发弹量：42mm
    int m_ammo17 = 750;                  // 允许发弹量：17mm（UL 比赛初始 750）
    int m_damageDiff = 0;                // 0x0003 的 damage_difference
    bool m_bonus200 = false;             // 控制度差 ≥200 的金币奖励已发
    bool m_bonus400 = false;             // 控制度差 ≥400 的金币奖励已发
    bool m_prevAlive[2][8] = {};
    int m_remaining = 300;      // 5 分钟（步兵对抗赛 2 分钟）
    bool m_duel = false;
    QVector<Cover> m_covers;
    /// 把机器人推出掩体（演示模式下的简易碰撞）
    void resolveCovers(Robot &r) const;
    /// 线段 (x0,y0)-(x1,y1) 是否被掩体挡住（弹道遮挡）
    bool losBlocked(double x0, double y0, double x1, double y1) const;
    int m_round = 1;
    bool m_running = false;
    bool m_finished = false;
    QString m_winnerText;

    int m_driveMask = 0;
    int m_targetSet = 0;
    qreal m_targetX = 0, m_targetY = 0;

    bool m_liveData = false;
    bool m_demoMode = true;
    bool m_feedOnline = true;
    bool m_dataSynced = true;
    double m_selfHealRate = 0.0;   // HP/s（最近 1 秒）
    double m_selfHealAccum = 0.0;
    int m_healTicks = 0;
    int m_perfShooter = 1;   // 1=冷却优先
    int m_perfChassis = 1;   // 1=血量优先
    bool m_perfChosen = false;   // 重连后等第一帧协议数据
    QVariantList m_events;
    QVariantList m_allyEvents;
    QVariantList m_enemyEvents;
    int m_tickCounter = 0;
    double m_clockAcc = 0.0;   // 计时累加器（秒）
    int m_heatLimit = 260;   // 热量上限（UL 默认 260；0x0202 会覆盖）
    int m_buffRecovery = 0;
    int m_buffCooling = 0;
    int m_buffDefence = 0;
    int m_buffVulnerability = 0;
    int m_buffAttack = 0;
    quint32 m_rfidBits = 0;
    // 3.3.5.2 隧道两处增益点：3 秒内先后检测到两处才生效
    int m_lastTunnelBit = -1;
    qint64 m_lastTunnelMs = 0;
    double m_tunnelBuffLeft = 0.0;
    quint32 m_lastNonTunnelBits = 0;
    qint64 m_otherCardMs = 0;
    qint64 m_tunnelFirstMs = 0;
    bool m_tunnelBroken = false;
    int m_demoTunnelIdx = -1;
    qint64 m_demoTunnelMs = 0;
    int m_heatCooling = 0;
    int m_heat17 = 0;
    int m_heat42 = 0;
    int m_bufferEnergyLive = 0;
    quint16 m_powerCapLive = 0;
    float m_speedLive = 0.0f;
    int m_ammo17Live = 0;
    int m_ammo42Live = 0;
    int m_goldLive = 0;
    int m_fortressAmmo = 0;
    quint16 m_radarBits = 0;
    int m_sentryCtrlCommandId = 0;
    int m_sentryCtrlResultCode = 0;
    int m_mapClickMode = 0;
    int m_mapClickType = 0;
    int m_mapClickEnemyId = 0;
    float m_mapClickX = 0.0f;
    float m_mapClickY = 0.0f;
    int m_serverStage = 0;
    int m_serverCountdown = 0;
    bool m_serverPaused = false;
    int m_serverResult = 0;
    int m_sentryRemoteAmmo = 0;
    int m_sentryRemoteHeal = 0;
    int m_radarDoubleVuln = 0;
    int m_radarEncrypt = 0;
    int m_penaltyLevel = 0;
    int m_penaltyReason = 0;
    int m_penaltySeconds = 0;
    int m_hitCount = 0;
    qint64 m_lastHitEventMs = 0;
    int m_shootCount = 0;
    int m_sentryMode = 0;
    bool m_sentryModeChosen = false;
    QVariantMap m_lastKill;
    QElapsedTimer m_streakClock;
    int m_streakCount = 0;
    int m_phase = 0;            // 0 未开始 1 准备 2 自检 3 倒计时 4 比赛中 5 结算

    QTimer m_timer;
};

#endif // ULMATCH_H
