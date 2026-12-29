#ifndef SIMULATIONWORLD_H
#define SIMULATIONWORLD_H

#include "simulationnode.h"

#include <QMap>
#include <QString>
#include <QVector>

class SimulationWorld
{
public:
    qint64 tick() const { return m_tick; }
    int nodeCount() const { return m_nodes.size(); }

    void clear();
    bool addResourceNode(const SimulationNodeConfig &config);
    bool containsNode(const QString &id) const;
    const SimulationNode *node(const QString &id) const;
    SimulationNode *node(const QString &id);

    void stepForward();
    void stepBackward();
    void reset();

private:
    using Snapshot = QMap<QString, SimulationNodeState>;

    Snapshot captureState() const;
    void restoreState(const Snapshot &snapshot);

    QMap<QString, SimulationNode> m_nodes;
    QVector<Snapshot> m_history;
    qint64 m_tick = 0;
};

#endif // SIMULATIONWORLD_H
