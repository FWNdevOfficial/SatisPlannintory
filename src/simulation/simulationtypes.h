#ifndef SIMULATIONTYPES_H
#define SIMULATIONTYPES_H

#include <QMap>
#include <QString>
#include <QVector>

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

struct SimulationMachineIngredient
{
    QString itemId;
    int quantity = 0;
    int stackSize = 1;
};

struct SimulationMachineConfig
{
    QString id;
    QVector<SimulationMachineIngredient> inputs;
    QVector<SimulationMachineIngredient> outputs;
    qint64 cycleDurationHundredthsOfTick = 0;
    int clockPercent = 100;
};

struct SimulationMachineState
{
    QMap<QString, int> inputBuffers;
    QMap<QString, int> outputBuffers;
    qint64 cycleProgress = 0;
    bool cycleRunning = false;
};

#endif // SIMULATIONTYPES_H
