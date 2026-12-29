#ifndef SIMULATIONNODE_H
#define SIMULATIONNODE_H

#include "simulationtypes.h"

class SimulationNode
{
public:
    explicit SimulationNode(const SimulationNodeConfig &config = {});

    const SimulationNodeConfig &config() const { return m_config; }
    const SimulationNodeState &state() const { return m_state; }
    void restoreState(const SimulationNodeState &state);

    void advanceTick();
    int takeItems(int requestedCount);

private:
    SimulationNodeConfig m_config;
    SimulationNodeState m_state;
};

#endif // SIMULATIONNODE_H
