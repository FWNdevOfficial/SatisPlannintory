#ifndef BUILDINGITEM_H
#define BUILDINGITEM_H

#include "buildingtype.h"

#include <QBrush>
#include <QFont>
#include <QGraphicsRectItem>
#include <QGraphicsSceneHoverEvent>
#include <QPainter>
#include <QPen>
#include <QPixmap>
#include <cmath>

class BuildingItem : public QGraphicsRectItem
{
public:
    static constexpr qreal kSnap = 1.0; // snap step in meters

    explicit BuildingItem(const BuildingType &type)
        : QGraphicsRectItem(0, 0, type.width, type.length)
        , m_typeId(type.id)
        , m_name(type.name)
        , m_ports(type.ports)
        , m_texture(texturePath(type.id))
    {
        setFlags(ItemIsMovable | ItemIsSelectable | ItemSendsGeometryChanges);
        setAcceptHoverEvents(true);
        applyStateColor();

        m_label = new QGraphicsSimpleTextItem(type.name, this);
        m_label->setFont(QFont("Arial", 10));
        m_label->setBrush(Qt::white);
        m_label->setScale(0.08);
        m_label->setVisible(false);
        updateLabel();
    }

    QString typeId() const { return m_typeId; }
    QString name() const { return m_name; }
    const QList<BuildingPort> &ports() const { return m_ports; }

    // Position of a port on the plan, follows moves and rotations
    QPointF portPosition(const BuildingPort &port) const
    {
        return mapToScene(rect().center() + port.offset);
    }

    // Direction items travel through a port: out of an output, into an input
    QPointF portDirection(const BuildingPort &port) const
    {
        // The edge holding the port gives the outward normal
        const bool onSide = qAbs(qAbs(port.offset.x()) - rect().width() / 2) < 0.01;
        const QPointF normal = onSide ? QPointF(port.offset.x() < 0 ? -1 : 1, 0)
                                      : QPointF(0, port.offset.y() < 0 ? -1 : 1);
        const QPointF local = rect().center() + port.offset;
        const QPointF turned = mapToScene(local + normal) - mapToScene(local);
        const QPointF outward(qRound(turned.x()), qRound(turned.y()));
        return port.isInput ? -outward : outward;
    }

    // Resource path of the texture matching a building id
    static QString texturePath(const QString &typeId)
    {
        return QStringLiteral(":/textures/buildings/%1.png").arg(typeId);
    }

    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option,
               QWidget *widget) override
    {
        if (!m_texture.isNull()) {
            painter->setRenderHint(QPainter::SmoothPixmapTransform);
            painter->drawPixmap(rect(), m_texture, QRectF(m_texture.rect()));
        }
        // Draws the tint, the outline and the selection frame above the texture
        QGraphicsRectItem::paint(painter, option, widget);
    }

    // Area occupied on the plan, without the outline margin
    QRectF footprint() const { return mapRectToScene(rect()); }

    // Turns the building clockwise around its center, degrees is a multiple of 90
    void turn(int degrees)
    {
        const QRectF before = footprint();
        const int angle = (qRound(rotation()) + degrees) % 360;
        setRotation(angle);
        const QRectF after = footprint();

        // Keeping the exact center can leave the building half a step off the grid.
        // Rounding down when lying sideways and up otherwise makes turning back
        // restore the original place, without any drift.
        const bool sideways = angle % 180 != 0;
        const auto snap = [sideways](qreal value) {
            const qreal steps = value / kSnap;
            return (sideways ? std::floor(steps) : std::ceil(steps)) * kSnap;
        };
        const QPointF target = before.topLeft()
                               + QPointF(snap((before.width() - after.width()) / 2),
                                         snap((before.height() - after.height()) / 2));
        setPos(pos() + target - after.topLeft());
        updateLabel();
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
            return QPointF(std::round(p.x() / kSnap) * kSnap,
                           std::round(p.y() / kSnap) * kSnap);
        }
        return QGraphicsRectItem::itemChange(change, value);
    }

    void hoverEnterEvent(QGraphicsSceneHoverEvent *event) override
    {
        m_label->setVisible(true);
        QGraphicsRectItem::hoverEnterEvent(event);
    }

    void hoverLeaveEvent(QGraphicsSceneHoverEvent *event) override
    {
        m_label->setVisible(false);
        QGraphicsRectItem::hoverLeaveEvent(event);
    }

private:
    // Keeps the name horizontal, in the top left corner of the footprint
    void updateLabel()
    {
        m_label->setRotation(-rotation());
        m_label->setPos(mapFromScene(footprint().topLeft() + QPointF(0.5, 0.5)));
    }

    void applyStateColor()
    {
        QColor color = m_overlapping ? QColor(220, 60, 60) : QColor(60, 140, 230);

        QPen outline(color);
        outline.setWidth(2);
        outline.setCosmetic(true);
        setPen(outline);

        color.setAlpha(120);
        if (m_texture.isNull())
            setBrush(color); // fallback when there is no texture
        else
            setBrush(m_overlapping ? QBrush(color) : QBrush(Qt::NoBrush));
    }

    QString m_typeId; // used later to save the plan
    QString m_name;
    QList<BuildingPort> m_ports;
    QPixmap m_texture;
    QGraphicsSimpleTextItem *m_label = nullptr;
    bool m_overlapping = false;
};

#endif // BUILDINGITEM_H
