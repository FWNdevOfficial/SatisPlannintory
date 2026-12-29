#ifndef SIMULATIONMACHINE_H
#define SIMULATIONMACHINE_H

#include "simulationtypes.h"

class SimulationMachine
{
public:
    explicit SimulationMachine(const SimulationMachineConfig &config = {});

    const SimulationMachineConfig &config() const { return m_config; }
    const SimulationMachineState &state() const { return m_state; }
    void restoreState(const SimulationMachineState &state);

    int insertInput(const QString &itemId, int count);
    int takeOutput(const QString &itemId, int count);
    int inputCount(const QString &itemId) const;
    int outputCount(const QString &itemId) const;
    void advanceTick();

private:
    bool canStartCycle() const;
    bool outputsHaveRoom() const;

    SimulationMachineConfig m_config;
    SimulationMachineState m_state;
};

#endif // SIMULATIONMACHINE_H
