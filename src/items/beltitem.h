#ifndef BELTITEM_H
#define BELTITEM_H

#include <QGraphicsLineItem>
#include <QGraphicsScene>
#include <QPainter>
#include <QPen>

// Straight conveyor belt, items travel from line().p1() to line().p2()
class BeltItem : public QGraphicsLineItem
{
public:
    static constexpr qreal kWidth = 2.0; // meters

    enum class State { Preview, Blocked, Placed };

    explicit BeltItem(const QLineF &line)
        : QGraphicsLineItem(line)
    {
        setZValue(-1); // belts stay under the buildings
        setState(State::Preview);
    }

    QPointF start() const { return line().p1(); }
    QPointF end() const { return line().p2(); }

    // Tolerant comparison, rotated ports may carry rounding noise
    static bool samePoint(const QPointF &a, const QPointF &b)
    {
        return QLineF(a, b).length() < 0.01;
    }

    void setState(State state)
    {
        QColor color(200, 200, 200);
        if (state == State::Preview)
            color.setAlpha(120);
        else if (state == State::Blocked)
            color = QColor(220, 60, 60, 150);

        QPen pen(color, kWidth);
        pen.setCapStyle(Qt::FlatCap);
        setPen(pen);
        setFlag(ItemIsSelectable, state == State::Placed);
    }

    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option,
               QWidget *widget) override
    {
        // Round off the joint with the belt feeding this one, to avoid a notch
        if (hasFeedingBelt()) {
            painter->setPen(Qt::NoPen);
            painter->setBrush(pen().color());
            painter->drawEllipse(start(), kWidth / 2, kWidth / 2);
        }
        QGraphicsLineItem::paint(painter, option, widget);
        drawArrow(painter);
    }

private:
    bool hasFeedingBelt() const
    {
        if (!scene() || !(flags() & ItemIsSelectable))
            return false;
        const QList<QGraphicsItem *> all = scene()->items();
        for (QGraphicsItem *item : all) {
            const auto *belt = dynamic_cast<BeltItem *>(item);
            if (belt && belt != this && samePoint(belt->end(), start()))
                return true;
        }
        return false;
    }

    // Chevron in the middle of the belt, pointing in the travel direction
    void drawArrow(QPainter *painter) const
    {
        if (line().length() < kWidth)
            return;
        painter->save();
        painter->translate(line().center());
        painter->rotate(-line().angle()); // QLineF angles are counterclockwise
        painter->setPen(QPen(QColor(70, 70, 75), 0.25));
        painter->drawLine(QPointF(-0.3, -0.6), QPointF(0.3, 0));
        painter->drawLine(QPointF(0.3, 0), QPointF(-0.3, 0.6));
        painter->restore();
    }
};

#endif // BELTITEM_H