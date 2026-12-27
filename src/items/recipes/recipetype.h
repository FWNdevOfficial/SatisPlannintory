#ifndef RECIPETYPE_H
#define RECIPETYPE_H

#include <QString>
#include <QStringList>
#include <QList>

struct RecipeIngredient
{
    QString id;
    qreal quantity = 0;
};

struct RecipeType
{
    QString id;
    QString name;
    QStringList machines;
    qreal cycleTime = 0;
    QList<RecipeIngredient> inputs;
    QList<RecipeIngredient> outputs;
};

#endif // RECIPETYPE_H
