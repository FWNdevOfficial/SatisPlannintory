#ifndef SIMULATIONTYPES_H
#define SIMULATIONTYPES_H

#include <QString>

struct SimulationNodeConfig
{
    QString id;
    QString itemId;
    double itemsPerMinute = 0.0;
    int stackSize = 1;
    int clockPercent = 100;
};

struct SimulationNodeState
{
    int bufferedItems = 0;
    qint64 productionRemainder = 0;
};

#endif // SIMULATIONTYPES_H
