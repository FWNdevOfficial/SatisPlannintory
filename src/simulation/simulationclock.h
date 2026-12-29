#ifndef SIMULATIONCLOCK_H
#define SIMULATIONCLOCK_H

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>

// Counts simulation ticks, independently of any user interface
class SimulationClock : public QObject
{
    Q_OBJECT

public:
    enum class State { Stopped, Running, Paused };

    static constexpr int kTicksPerGameSecond = 60; // fixed duration of one tick
    static constexpr int kDefaultTickSpeed = 60;   // ticks per real second
    static constexpr int kMinTickSpeed = 1;
    static constexpr int kMaxTickSpeed = 1000;

    explicit SimulationClock(QObject *parent = nullptr);

    State state() const { return m_state; }
    qint64 tick() const { return m_tick; }
    int tickSpeed() const { return m_tickSpeed; }
    qreal gameSeconds() const { return qreal(m_tick) / kTicksPerGameSecond; }

public slots:
    void start(); // from tick 0, only when stopped
    void stop();  // also resets the tick counter
    void pause();
    void resume();
    void stepForward();  // only while paused
    void stepBackward(); // only while paused, never below tick 0
    void setTickSpeed(int ticksPerSecond);

signals:
    // Emitted when the state or the tick counter changes
    void changed();

private:
    void advance();
    void run();

    QTimer m_timer;
    QElapsedTimer m_elapsed;
    State m_state = State::Stopped;
    qint64 m_tick = 0;
    qreal m_pending = 0; // fraction of a tick not yet counted
    int m_tickSpeed = kDefaultTickSpeed;
};

#endif // SIMULATIONCLOCK_H
