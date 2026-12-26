#ifndef BUILDINGCATALOG_H
#define BUILDINGCATALOG_H

#include "buildingtype.h"

#include <QList>
#include <QMap>

class BuildingCatalog
{
public:
    // Loads every *.json file found in the given directory
    void load(const QString &directory);

    QList<BuildingType> types() const { return m_types.values(); }

    // Returns nullptr when the id is unknown
    const BuildingType *find(const QString &id) const
    {
        const auto it = m_types.constFind(id);
        return it == m_types.constEnd() ? nullptr : &it.value();
    }

private:
    void loadFile(const QString &path);

    QMap<QString, BuildingType> m_types; // indexed by id
};

#endif // BUILDINGCATALOG_H