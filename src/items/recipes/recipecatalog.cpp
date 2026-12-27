#include "recipecatalog.h"

#include <QDebug>
#include <QDirIterator>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>

void RecipeCatalog::load(const QString &directory)
{
    m_recipes.clear();

    QDirIterator it(directory, {"*.json"}, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext())
        loadFile(it.next());
}

QList<RecipeType> RecipeCatalog::recipesForMachine(const QString &machineId) const
{
    QList<RecipeType> result;
    if (machineId.isEmpty())
        return result;

    for (const RecipeType &recipe : m_recipes) {
        if (recipe.machines.contains(machineId))
            result.append(recipe);
    }
    return result;
}

void RecipeCatalog::loadFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning() << "Cannot open recipe" << path;
        return;
    }

    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        qWarning() << "Invalid recipe JSON in" << path << ":" << error.errorString();
        return;
    }

    const QJsonObject object = document.object();
    RecipeType recipe;
    recipe.id = object.value("id").toString();
    recipe.name = object.value("name").toString();
    // clock_time is the preferred JSON key; cycle_time remains supported for existing data.
    recipe.cycleTime = object.contains("clock_time")
                           ? object.value("clock_time").toDouble()
                           : object.value("cycle_time").toDouble();

    // Accept a string for compatibility with the first recipe format,
    // and an array when a recipe is available in several machine types.
    const QJsonValue machinesValue = object.value("machines");
    if (machinesValue.isString()) {
        recipe.machines.append(machinesValue.toString());
    } else if (machinesValue.isArray()) {
        for (const QJsonValue &value : machinesValue.toArray()) {
            if (value.isString() && !value.toString().isEmpty())
                recipe.machines.append(value.toString());
        }
    }

    const auto readIngredients = [&path](const QJsonValue &value,
                                         QList<RecipeIngredient> &destination) {
        if (!value.isArray())
            return false;

        for (const QJsonValue &entry : value.toArray()) {
            if (!entry.isObject())
                return false;

            const QJsonObject ingredientObject = entry.toObject();
            const QString id = ingredientObject.value("id").toString();
            const QJsonValue quantityValue = ingredientObject.value("quantity");
            if (id.isEmpty() || !quantityValue.isDouble()
                || quantityValue.toDouble() <= 0) {
                qWarning() << "Invalid ingredient in recipe" << path;
                return false;
            }

            destination.append({id, quantityValue.toDouble()});
        }
        return true;
    };

    if (recipe.id.isEmpty() || recipe.name.isEmpty() || recipe.machines.isEmpty()
        || recipe.cycleTime <= 0
        || !readIngredients(object.value("inputs"), recipe.inputs)
        || !readIngredients(object.value("outputs"), recipe.outputs)
        || recipe.outputs.isEmpty()) {
        qWarning() << "Missing or invalid field in recipe" << path;
        return;
    }

    if (m_recipes.contains(recipe.id)) {
        qWarning() << "Duplicate recipe id" << recipe.id << "in" << path;
        return;
    }

    m_recipes.insert(recipe.id, recipe);
}
