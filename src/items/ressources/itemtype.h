#ifndef ITEMTYPE_H
#define ITEMTYPE_H

#include <QString>

// Resource carried by belts or pipes
struct ItemType
{
    QString id;
    QString name;
    int stackSize = 0;
    bool isFluid = false;
};

#endif // ITEMTYPE_H
