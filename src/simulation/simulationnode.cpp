#include "simulationnode.h"

#include <algorithm>

namespace {
constexpr qint64 kProductionDenominator = 60LL * 60LL * 100LL;
}

SimulationNode::SimulationNode(const SimulationNodeConfig &config)
    : m_config(config)
{
    m_config.itemsPerMinute = std::max(0, m_config.itemsPerMinute);
    m_config.stackSize = std::max(1, m_config.stackSize);
    m_config.clockPercent = std::max(0, m_config.clockPercent);
}

void SimulationNode::restoreState(const SimulationNodeState &state)
{
    m_state.bufferedItems = std::clamp(state.bufferedItems, 0, m_config.stackSize);
    m_state.productionRemainder = std::max<qint64>(0, state.productionRemainder);
}

void SimulationNode::advanceTick()
{
    if (m_state.bufferedItems >= m_config.stackSize
        || m_config.itemsPerMinute == 0
        || m_config.clockPercent == 0) {
        return;
    }

    m_state.productionRemainder +=
        static_cast<qint64>(m_config.itemsPerMinute) * m_config.clockPercent;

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
