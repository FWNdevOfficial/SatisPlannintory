#include "simulationworld.h"

void SimulationWorld::clear()
{
    m_nodes.clear();
    m_history.clear();
    m_tick = 0;
}

bool SimulationWorld::addResourceNode(const SimulationNodeConfig &config)
{
    if (config.id.isEmpty() || config.itemId.isEmpty() || m_nodes.contains(config.id))
        return false;

    m_nodes.insert(config.id, SimulationNode(config));
    m_history.clear();
    m_tick = 0;
    return true;
}

bool SimulationWorld::containsNode(const QString &id) const
{
    return m_nodes.contains(id);
}

const SimulationNode *SimulationWorld::node(const QString &id) const
{
    const auto it = m_nodes.constFind(id);
    return it == m_nodes.cend() ? nullptr : &it.value();
}

SimulationNode *SimulationWorld::node(const QString &id)
{
    auto it = m_nodes.find(id);
    return it == m_nodes.end() ? nullptr : &it.value();
}

void SimulationWorld::stepForward()
{
    m_history.append(captureState());
    for (auto it = m_nodes.begin(); it != m_nodes.end(); ++it)
        it.value().advanceTick();
    ++m_tick;
}

void SimulationWorld::stepBackward()
{
    if (m_tick <= 0 || m_history.isEmpty())
        return;

    restoreState(m_history.takeLast());
    --m_tick;
}

void SimulationWorld::reset()
{
    for (auto it = m_nodes.begin(); it != m_nodes.end(); ++it)
        it.value().restoreState({});
    m_history.clear();
    m_tick = 0;
}

SimulationWorld::Snapshot SimulationWorld::captureState() const
{
    Snapshot snapshot;
    for (auto it = m_nodes.cbegin(); it != m_nodes.cend(); ++it)
        snapshot.insert(it.key(), it.value().state());
    return snapshot;
}

void SimulationWorld::restoreState(const Snapshot &snapshot)
{
    for (auto it = m_nodes.begin(); it != m_nodes.end(); ++it) {
        const auto stateIt = snapshot.constFind(it.key());
        if (stateIt != snapshot.cend())
            it.value().restoreState(stateIt.value());
    }
}
