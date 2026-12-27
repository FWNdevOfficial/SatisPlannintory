#ifndef RECIPECATALOG_H
#define RECIPECATALOG_H

#include "recipetype.h"

#include <QMap>

class RecipeCatalog
{
public:
    // Loads every *.json recipe found in the given directory.
    void load(const QString &directory);

    QList<RecipeType> types() const { return m_recipes.values(); }

    // Returns nullptr when the id is unknown.
    const RecipeType *find(const QString &id) const
    {
        const auto it = m_recipes.constFind(id);
        return it == m_recipes.constEnd() ? nullptr : &it.value();
    }

    // Returns only recipes supported by the given machine id.
    QList<RecipeType> recipesForMachine(const QString &machineId) const;

private:
    void loadFile(const QString &path);

    QMap<QString, RecipeType> m_recipes;
};

#endif // RECIPECATALOG_H
