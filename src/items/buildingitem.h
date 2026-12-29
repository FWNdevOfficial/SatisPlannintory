#ifndef BUILDINGITEM_H
#define BUILDINGITEM_H

#include "buildingtype.h"

#include <QApplication>
#include <QBrush>
#include <QGraphicsRectItem>
#include <QPainter>
#include <QPen>
#include <QPixmap>
#include <QSettings>
#include <cmath>

class BuildingItem : public QGraphicsRectItem
{
public:
    static constexpr qreal kSnap = 1.0; // snap step in meters

    explicit BuildingItem(const BuildingType &type)
        : QGraphicsRectItem(0, 0, type.width, type.length)
        , m_typeId(type.id)
        , m_name(type.name)
        , m_nominalPower(type.nominalPower)
        , m_tier(type.tier)
        , m_extractorType(type.extractorType)
        , m_purity(type.purity)
        , m_ports(type.ports)
        , m_texture(texturePath(type.texture.isEmpty() ? type.id : type.texture))
    {
        setFlags(ItemIsMovable | ItemIsSelectable | ItemSendsGeometryChanges);
        applyStateColor();

    }

    QString typeId() const { return m_typeId; }
    QString name() const { return m_name; }
    qreal nominalPower() const { return m_nominalPower; }
    qreal powerUsage() const
    {
        qreal basePower = m_nominalPower;
        if (m_typeId == "fluid_node") {
            if (m_extractorType == "water_extractor") basePower = 20.0;
            else if (m_extractorType == "oil_extractor") basePower = 40.0;
            else if (m_extractorType == "resource_well_extractor") basePower = 0.0;
        }
        if (m_typeId == "ore_node") {
            if (m_tier == "mk1")
                basePower = 5.0;
            else if (m_tier == "mk2")
                basePower = 15.0;
            else if (m_tier == "mk3")
                basePower = 45.0;
        }
        return basePower * std::pow(m_clock / 100.0, 1.321928);
    }
    QString tier() const { return m_tier; }
    QString extractorType() const { return m_extractorType; }
    void setExtractorType(const QString &type) { m_extractorType = type; }
    void setTier(const QString &tier) { m_tier = tier; }
    QString purity() const { return m_purity; }
    void setPurity(const QString &purity) { m_purity = purity; }
    const QList<BuildingPort> &ports() const { return m_ports; }

    QString recipeId() const { return m_recipeId; }
    void setRecipeId(const QString &id) { m_recipeId = id; }

    qreal clock() const { return m_clock; }
    void setClock(qreal percent) { m_clock = qBound<qreal>(0.1, percent, 250.0); }

    // Position of a port on the plan, follows moves and rotations
    QPointF portPosition(const BuildingPort &port) const
    {
        return mapToScene(rect().center() + port.offset);
    }

    // Direction items travel through a port: out of an output, into an input
    QPointF portDirection(const BuildingPort &port) const
    {
        const bool onSide = qAbs(qAbs(port.offset.x()) - rect().width() / 2) < 0.01;
        const QPointF normal = onSide ? QPointF(port.offset.x() < 0 ? -1 : 1, 0)
                                      : QPointF(0, port.offset.y() < 0 ? -1 : 1);
        const QPointF local = rect().center() + port.offset;
        const QPointF turned = mapToScene(local + normal) - mapToScene(local);
        const QPointF outward(qRound(turned.x()), qRound(turned.y()));
        return port.isInput ? -outward : outward;
    }

    static QString texturePath(const QString &textureId)
    {
        return QStringLiteral(":/textures/buildings/%1.png").arg(textureId);
    }

    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option,
               QWidget *widget) override
    {
        if (!m_texture.isNull()) {
            painter->setRenderHint(QPainter::SmoothPixmapTransform);
            painter->drawPixmap(rect(), m_texture, QRectF(m_texture.rect()));
        }
        QGraphicsRectItem::paint(painter, option, widget);
    }

    QRectF footprint() const { return mapRectToScene(rect()); }

    void turn(int degrees)
    {
        const QRectF before = footprint();
        const int angle = (qRound(rotation()) + degrees) % 360;
        setRotation(angle);
        const QRectF after = footprint();

        const bool sideways = angle % 180 != 0;
        const auto snap = [sideways](qreal value) {
            const qreal steps = value / kSnap;
            return (sideways ? std::floor(steps) : std::ceil(steps)) * kSnap;
        };
        const QPointF target = before.topLeft()
                               + QPointF(snap((before.width() - after.width()) / 2),
                                         snap((before.height() - after.height()) / 2));
        setPos(pos() + target - after.topLeft());
    }

    void setOverlapping(bool overlapping)
    {
        if (overlapping == m_overlapping)
            return;
        m_overlapping = overlapping;
        applyStateColor();
    }

protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant &value) override
    {
        if (change == ItemPositionChange) {
            const QPointF p = value.toPointF();
            // Snap the building center to the meter grid, not its top-left
            // corner. This keeps fractional-size buildings (such as 2.5 m nodes)
            // centered on the same grid coordinates as regular machines.
            const QPointF center = rect().center();
            // The configured nudge size is permanent; Ctrl temporarily inverts it.
            QSettings settings("FWNdevOfficial", "SatisPlannintory");
            const qreal configuredStep = settings.value("editor/placement/nudgeSize", 1.0).toDouble();
            const qreal snapStep = QApplication::keyboardModifiers().testFlag(Qt::ControlModifier)
                                       ? (qFuzzyCompare(configuredStep, 1.0) ? 0.5 : 1.0)
                                       : configuredStep;
            return QPointF(std::round((p.x() + center.x()) / snapStep) * snapStep - center.x(),
                           std::round((p.y() + center.y()) / snapStep) * snapStep - center.y());
        }
        return QGraphicsRectItem::itemChange(change, value);
    }

private:
    void applyStateColor()
    {
        QColor color = m_overlapping ? QColor(220, 60, 60) : QColor(60, 140, 230);
        QPen outline(color);
        outline.setWidth(2);
        outline.setCosmetic(true);
        setPen(outline);

        color.setAlpha(120);
        if (m_texture.isNull())
            setBrush(color);
        else
            setBrush(m_overlapping ? QBrush(color) : QBrush(Qt::NoBrush));
    }

    QString m_typeId;
    QString m_name;
    qreal m_nominalPower = 0.0;
    QString m_tier = "mk1";
    QString m_extractorType = "water_extractor";
    QString m_purity = "normal";
    QString m_recipeId;
    qreal m_clock = 100.0;
    QList<BuildingPort> m_ports;
    QPixmap m_texture;
    bool m_overlapping = false;
};

#endif // BUILDINGITEM_H
