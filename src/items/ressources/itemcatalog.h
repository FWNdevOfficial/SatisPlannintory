#ifndef ITEMCATALOG_H
#define ITEMCATALOG_H

#include "itemtype.h"

#include <QList>
#include <QMap>

class ItemCatalog
{
public:
    // Loads every *.json item found in the given directory
    void load(const QString &directory);

    QList<ItemType> types() const { return m_items.values(); }

    // Returns nullptr when the id is unknown
    const ItemType *find(const QString &id) const
    {
        const auto it = m_items.constFind(id);
        return it == m_items.constEnd() ? nullptr : &it.value();
    }

private:
    void loadFile(const QString &path);

    QMap<QString, ItemType> m_items; // indexed by id
};

#endif // ITEMCATALOG_H
