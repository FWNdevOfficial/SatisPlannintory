#include "simulationadapter.h"

#include "buildingitem.h"
#include "itemcatalog.h"
#include "recipecatalog.h"

#include <QtMath>

QList<SimulationNodeConfig> SimulationAdapter::createNodes(
    const QList<BuildingItem *> &buildings,
    const RecipeCatalog &recipes,
    const ItemCatalog &items)
{
    QList<SimulationNodeConfig> nodes;

    for (const BuildingItem *building : buildings) {
        if (!building || building->typeId() == "ore_node")
            continue; // Ore nodes do not yet expose the resource they contain.

        const RecipeType *recipe = recipes.find(building->recipeId());
        if (!recipe || recipe->cycleTime <= 0.0)
            continue;

        qreal purityModifier = 1.0;
        if (building->typeId() == "fluid_node"
            && building->extractorType() == "resource_well_extractor") {
            if (building->purity() == "impure")
                purityModifier = 0.5;
            else if (building->purity() == "pure")
                purityModifier = 2.0;
        }

        const qreal baseCyclesPerMinute = 60.0 / recipe->cycleTime * purityModifier;
        const QString buildingId = QStringLiteral("%1@%2,%3")
            .arg(building->typeId())
            .arg(building->pos().x(), 0, 'f', 3)
            .arg(building->pos().y(), 0, 'f', 3);

        for (qsizetype outputIndex = 0; outputIndex < recipe->outputs.size(); ++outputIndex) {
            const RecipeIngredient &output = recipe->outputs.at(outputIndex);
            const ItemType *item = items.find(output.id);
            if (!item)
                continue;

            SimulationNodeConfig config;
            config.id = QStringLiteral("%1/out%2").arg(buildingId).arg(outputIndex);
            config.itemId = output.id;
            config.itemsPerMinute = qMax<qreal>(0.0, output.quantity * baseCyclesPerMinute);
            config.stackSize = qMax(1, item->stackSize);
            config.clockPercent = qMax(0, qRound(building->clock()));
            nodes.append(config);
        }
    }

    return nodes;
}
