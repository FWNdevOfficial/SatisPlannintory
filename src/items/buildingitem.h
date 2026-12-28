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
#include <QTimer>
#include <QToolTip>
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
        m_label->hide();
        updateLabel();
        m_hoverTimer.setSingleShot(true);
        QObject::connect(&m_hoverTimer, &QTimer::timeout, [this] {
            if (!m_hovering)
                return;
            m_hoverVisible = true;
            m_label->show();
            if (!m_hoverDetails.isEmpty())
                QToolTip::showText(m_hoverScreenPos, m_hoverDetails);
        });
    }

    QString typeId() const { return m_typeId; }
    QString name() const { return m_name; }
    const QList<BuildingPort> &ports() const { return m_ports; }

    QString recipeId() const { return m_recipeId; }
    void setRecipeId(const QString &id) { m_recipeId = id; }

    qreal clock() const { return m_clock; }
    void setClock(qreal percent) { m_clock = qBound<qreal>(0.1, percent, 250.0); }

    void setHoverDetails(const QString &details)
    {
        m_hoverDetails = details;
        if (m_hovering && m_hoverVisible && !m_hoverDetails.isEmpty())
            QToolTip::showText(m_hoverScreenPos, m_hoverDetails);
    }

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
    void hoverEnterEvent(QGraphicsSceneHoverEvent *event) override
    {
        m_hovering = true;
        m_hoverVisible = false;
        m_hoverScreenPos = event->screenPos();
        m_label->hide();
        QToolTip::hideText();
        m_hoverTimer.start(2000);
        QGraphicsRectItem::hoverEnterEvent(event);
    }

    void hoverMoveEvent(QGraphicsSceneHoverEvent *event) override
    {
        m_hoverScreenPos = event->screenPos();
        QGraphicsRectItem::hoverMoveEvent(event);
    }

    void hoverLeaveEvent(QGraphicsSceneHoverEvent *event) override
    {
        m_hovering = false;
        m_hoverVisible = false;
        m_hoverTimer.stop();
        m_label->hide();
        QToolTip::hideText();
        QGraphicsRectItem::hoverLeaveEvent(event);
    }

    QVariant itemChange(GraphicsItemChange change, const QVariant &value) override
    {
        if (change == ItemPositionChange) {
            const QPointF p = value.toPointF();
            return QPointF(std::round(p.x() / kSnap) * kSnap,
                           std::round(p.y() / kSnap) * kSnap);
        }
        return QGraphicsRectItem::itemChange(change, value);
    }

private:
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
            setBrush(color);
        else
            setBrush(m_overlapping ? QBrush(color) : QBrush(Qt::NoBrush));
    }

    QString m_typeId;
    QString m_name;
    QString m_recipeId;
    qreal m_clock = 100.0;
    QList<BuildingPort> m_ports;
    QPixmap m_texture;
    QGraphicsSimpleTextItem *m_label = nullptr;
    QTimer m_hoverTimer;
    QPoint m_hoverScreenPos;
    QString m_hoverDetails;
    bool m_hovering = false;
    bool m_hoverVisible = false;
    bool m_overlapping = false;
};

#endif // BUILDINGITEM_H
