#include "simulationnode.h"

#include <algorithm>
#include <QtMath>

namespace {
// Simulation runs at 60 ticks per second. Store the rate in millionths of
// an item per minute so fractional rates remain deterministic.
constexpr qint64 kRateScale = 1'000'000LL;
constexpr qint64 kProductionDenominator = 60LL * 60LL * 100LL * kRateScale;
}

SimulationNode::SimulationNode(const SimulationNodeConfig &config)
    : m_config(config)
{
    m_config.itemsPerMinute = std::max(0.0, m_config.itemsPerMinute);
    m_config.stackSize = std::max(1, m_config.stackSize);
    m_config.clockPercent = std::max(0, m_config.clockPercent);
}

void SimulationNode::restoreState(const SimulationNodeState &state)
{
    m_state.bufferedItems = std::clamp(state.bufferedItems, 0, m_config.stackSize);
    m_state.productionRemainder = std::clamp<qint64>(
        state.productionRemainder, 0, kProductionDenominator - 1);
}

void SimulationNode::advanceTick()
{
    if (m_state.bufferedItems >= m_config.stackSize
        || m_config.itemsPerMinute <= 0.0
        || m_config.clockPercent == 0) {
        return;
    }

    const qint64 scaledRate = qRound64(m_config.itemsPerMinute * kRateScale);
    m_state.productionRemainder += scaledRate * m_config.clockPercent;

    while (m_state.productionRemainder >= kProductionDenominator
           && m_state.bufferedItems < m_config.stackSize) {
        ++m_state.bufferedItems;
        m_state.productionRemainder -= kProductionDenominator;
    }

    // A full output buffer cannot accumulate production that did not occur.
    if (m_state.bufferedItems >= m_config.stackSize)
        m_state.productionRemainder = 0;
}

int SimulationNode::takeItems(int requestedCount)
{
    const int taken = std::clamp(requestedCount, 0, m_state.bufferedItems);
    m_state.bufferedItems -= taken;
    return taken;
}
