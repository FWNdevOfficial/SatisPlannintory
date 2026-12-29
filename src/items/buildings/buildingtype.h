#ifndef BUILDINGTYPE_H
#define BUILDINGTYPE_H

#include <QColor>
#include <QList>
#include <QPointF>
#include <QString>

// Connection point of a building
struct BuildingPort
{
    bool isInput = false;
    bool isFluid = false;
    QPointF offset; // meters, from the building center, without rotation
};

struct BuildingType
{
    QString id;
    QString name;
    QString category;
    QString texture; // Optional shared texture resource name
    qreal nominalPower = 0.0; // MW at 100% clock speed
    QString tier = "mk1";
    QString extractorType = "water_extractor";
    QString purity = "normal";
    qreal width = 0;  // meters
    qreal length = 0; // meters
    QColor color;
    QList<BuildingPort> ports;
};

#endif // BUILDINGTYPE_H
