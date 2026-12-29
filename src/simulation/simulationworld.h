#ifndef SIMULATIONWORLD_H
#define SIMULATIONWORLD_H

#include "simulationmachine.h"
#include "simulationnode.h"

#include <QMap>
#include <QString>
#include <QVector>

class SimulationWorld
{
public:
    qint64 tick() const { return m_tick; }
    int nodeCount() const { return m_nodes.size() + m_machines.size(); }
    int machineCount() const { return m_machines.size(); }

    void clear();
    bool addResourceNode(const SimulationNodeConfig &config);
    bool addMachine(const SimulationMachineConfig &config);
    bool containsNode(const QString &id) const;
    const SimulationNode *node(const QString &id) const;
    SimulationNode *node(const QString &id);
    const SimulationMachine *machine(const QString &id) const;
    SimulationMachine *machine(const QString &id);

    void stepForward();
    void stepBackward();
    void reset();

private:
    struct Snapshot {
        QMap<QString, SimulationNodeState> nodes;
        QMap<QString, SimulationMachineState> machines;
    };

    Snapshot captureState() const;
    void restoreState(const Snapshot &snapshot);

    QMap<QString, SimulationNode> m_nodes;
    QMap<QString, SimulationMachine> m_machines;
    QVector<Snapshot> m_history;
    qint64 m_tick = 0;
};

#endif // SIMULATIONWORLD_H
