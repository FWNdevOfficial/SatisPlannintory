#ifndef SIMULATIONADAPTER_H
#define SIMULATIONADAPTER_H

#include "simulationtypes.h"

#include <QList>

class BuildingItem;
class ItemCatalog;
class RecipeCatalog;

class SimulationAdapter
{
public:
    static QList<SimulationMachineConfig> createMachines(
        const QList<BuildingItem *> &buildings,
        const RecipeCatalog &recipes,
        const ItemCatalog &items);
};

#endif // SIMULATIONADAPTER_H
