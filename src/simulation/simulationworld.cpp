#include "simulationworld.h"

void SimulationWorld::clear()
{
    m_nodes.clear();
    m_machines.clear();
    m_history.clear();
    m_tick = 0;
}

bool SimulationWorld::addResourceNode(const SimulationNodeConfig &config)
{
    if (config.id.isEmpty() || config.itemId.isEmpty() || m_nodes.contains(config.id)
        || m_machines.contains(config.id))
        return false;
    m_nodes.insert(config.id, SimulationNode(config));
    m_history.clear();
    m_tick = 0;
    return true;
}

bool SimulationWorld::addMachine(const SimulationMachineConfig &config)
{
    if (config.id.isEmpty() || config.cycleDurationHundredthsOfTick <= 0
        || m_nodes.contains(config.id) || m_machines.contains(config.id)
        || config.outputs.isEmpty())
        return false;
    m_machines.insert(config.id, SimulationMachine(config));
    m_history.clear();
    m_tick = 0;
    return true;
}

bool SimulationWorld::containsNode(const QString &id) const
{
    return m_nodes.contains(id) || m_machines.contains(id);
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

const SimulationMachine *SimulationWorld::machine(const QString &id) const
{
    const auto it = m_machines.constFind(id);
    return it == m_machines.cend() ? nullptr : &it.value();
}

SimulationMachine *SimulationWorld::machine(const QString &id)
{
    auto it = m_machines.find(id);
    return it == m_machines.end() ? nullptr : &it.value();
}

void SimulationWorld::stepForward()
{
    m_history.append(captureState());
    for (auto it = m_nodes.begin(); it != m_nodes.end(); ++it)
        it.value().advanceTick();
    for (auto it = m_machines.begin(); it != m_machines.end(); ++it)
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
    for (auto it = m_machines.begin(); it != m_machines.end(); ++it)
        it.value().restoreState({});
    m_history.clear();
    m_tick = 0;
}

SimulationWorld::Snapshot SimulationWorld::captureState() const
{
    Snapshot snapshot;
    for (auto it = m_nodes.cbegin(); it != m_nodes.cend(); ++it)
        snapshot.nodes.insert(it.key(), it.value().state());
    for (auto it = m_machines.cbegin(); it != m_machines.cend(); ++it)
        snapshot.machines.insert(it.key(), it.value().state());
    return snapshot;
}

void SimulationWorld::restoreState(const Snapshot &snapshot)
{
    for (auto it = m_nodes.begin(); it != m_nodes.end(); ++it) {
        const auto stateIt = snapshot.nodes.constFind(it.key());
        if (stateIt != snapshot.nodes.cend())
            it.value().restoreState(stateIt.value());
    }
    for (auto it = m_machines.begin(); it != m_machines.end(); ++it) {
        const auto stateIt = snapshot.machines.constFind(it.key());
        if (stateIt != snapshot.machines.cend())
            it.value().restoreState(stateIt.value());
    }
}
