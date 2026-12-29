#ifndef SIMULATIONADAPTER_H
#define SIMULATIONADAPTER_H

#include "simulationtypes.h"

#include <QList>

class BuildingItem;
class ItemCatalog;
class RecipeCatalog;

// Converts the current plan's configured production buildings into output nodes.
class SimulationAdapter
{
public:
    static QList<SimulationNodeConfig> createNodes(
        const QList<BuildingItem *> &buildings,
        const RecipeCatalog &recipes,
        const ItemCatalog &items);
};

#endif // SIMULATIONADAPTER_H
