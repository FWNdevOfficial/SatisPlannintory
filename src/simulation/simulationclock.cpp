#include "simulationclock.h"

SimulationClock::SimulationClock(QObject *parent)
    : QObject(parent)
{
    m_timer.setTimerType(Qt::PreciseTimer);
    m_timer.setInterval(16); // refresh period, several ticks may elapse at once
    connect(&m_timer, &QTimer::timeout, this, &SimulationClock::advance);
}

void SimulationClock::start()
{
    if (m_state != State::Stopped)
        return;
    m_tick = 0;
    m_pending = 0;
    run();
}

void SimulationClock::stop()
{
    m_timer.stop();
    m_state = State::Stopped;
    m_tick = 0;
    m_pending = 0;
    emit changed();
}

void SimulationClock::pause()
{
    if (m_state != State::Running)
        return;
    advance(); // count the time elapsed since the last refresh
    m_timer.stop();
    m_state = State::Paused;
    emit changed();
}

void SimulationClock::resume()
{
    if (m_state == State::Paused)
        run();
}

void SimulationClock::stepForward()
{
    if (m_state != State::Paused)
        return;
    ++m_tick;
    emit changed();
}

void SimulationClock::stepBackward()
{
    if (m_state != State::Paused || m_tick == 0)
        return;
    --m_tick;
    emit changed();
}

void SimulationClock::setTickSpeed(int ticksPerSecond)
{
    // Time already elapsed is counted at the previous speed
    if (m_state == State::Running)
        advance();
    m_tickSpeed = qBound(kMinTickSpeed, ticksPerSecond, kMaxTickSpeed);
}

void SimulationClock::run()
{
    m_state = State::Running;
    m_elapsed.start();
    m_timer.start();
    emit changed();
}

void SimulationClock::advance()
{
    m_pending += m_elapsed.nsecsElapsed() * 1e-9 * m_tickSpeed;
    m_elapsed.restart();

    const qint64 ticks = static_cast<qint64>(m_pending);
    if (ticks == 0)
        return;
    m_pending -= ticks;
    m_tick += ticks;
    emit changed();
}
