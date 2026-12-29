#include "simulationadapter.h"

#include "buildingitem.h"
#include "itemcatalog.h"
#include "recipecatalog.h"

#include <QtMath>

QList<SimulationMachineConfig> SimulationAdapter::createMachines(
    const QList<BuildingItem *> &buildings,
    const RecipeCatalog &recipes,
    const ItemCatalog &items)
{
    QList<SimulationMachineConfig> machines;

    for (const BuildingItem *building : buildings) {
        if (!building || building->typeId() == "ore_node")
            continue;

        const RecipeType *recipe = recipes.find(building->recipeId());
        if (!recipe || recipe->cycleTime <= 0.0 || recipe->outputs.isEmpty())
            continue;

        qreal purityModifier = 1.0;
        if (building->typeId() == "fluid_node"
            && building->extractorType() == "resource_well_extractor") {
            if (building->purity() == "impure")
                purityModifier = 0.5;
            else if (building->purity() == "pure")
                purityModifier = 2.0;
        }

        const QString buildingId = QStringLiteral("%1@%2,%3")
            .arg(building->typeId())
            .arg(building->pos().x(), 0, 'f', 3)
            .arg(building->pos().y(), 0, 'f', 3);

        SimulationMachineConfig config;
        config.id = buildingId;
        config.clockPercent = qMax(0, qRound(building->clock() * 100.0));
        config.cycleDurationHundredthsOfTick = qMax<qint64>(
            1, qRound64(recipe->cycleTime * 60.0 * 10000.0
                        / qMax<qreal>(0.01, purityModifier)));

        for (const RecipeIngredient &input : recipe->inputs) {
            const ItemType *item = items.find(input.id);
            if (!item)
                continue;
            SimulationMachineIngredient ingredient;
            ingredient.itemId = input.id;
            ingredient.quantity = qMax(1, qRound(input.quantity));
            ingredient.stackSize = qMax(1, item->stackSize);
            config.inputs.append(ingredient);
        }

        for (const RecipeIngredient &output : recipe->outputs) {
            const ItemType *item = items.find(output.id);
            if (!item)
                continue;
            SimulationMachineIngredient ingredient;
            ingredient.itemId = output.id;
            ingredient.quantity = qMax(1, qRound(output.quantity));
            ingredient.stackSize = qMax(1, item->stackSize);
            config.outputs.append(ingredient);
        }

        if (config.outputs.isEmpty())
            continue;
        machines.append(config);
    }

    return machines;
}
