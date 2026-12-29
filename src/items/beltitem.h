#ifndef BELTITEM_H
#define BELTITEM_H

#include <QGraphicsPathItem>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QtMath>
#include <functional>
#include <optional>

// Point where a belt can start or end
struct BeltConnector
{
    QPointF position;
    QPointF direction; // travel direction (unit, along an axis), null when free
};

class BuildingItem;

// Conveyor belt made of straight parts and rounded turns
class BeltItem : public QGraphicsPathItem
{
public:
    static constexpr qreal kWidth = 2.0;      // meters
    static constexpr qreal kTurnRadius = 2.0; // meters, tightest turn allowed

    enum class State { Preview, Blocked, Placed };

    explicit BeltItem(const BeltConnector &start, int tier = 1, bool pipe = false)
        : m_start(start)
        , m_end(start)
        , m_tier(qBound(1, tier, pipe ? 2 : 6))
        , m_pipe(pipe)
    {
        setZValue(-1); // belts stay under the buildings
        setState(State::Preview);
    }

    // Items travel from start to end
    static int capacityForTier(int tier)
    {
        static constexpr int capacities[] = {60, 120, 270, 480, 720, 1200};
        return capacities[qBound(1, tier, 6) - 1];
    }

    static int pipeCapacityForTier(int tier) { return qBound(1, tier, 2) * 300; }
    int tier() const { return m_tier; }
    bool isPipe() const { return m_pipe; }
    int capacity() const { return m_pipe ? pipeCapacityForTier(m_tier) : capacityForTier(m_tier); }
    BeltConnector start() const { return m_start; }
    BeltConnector end() const { return m_end; }

    void attachStart(BuildingItem *building, int portIndex)
    { m_startBuilding = building; m_startPort = portIndex; }
    void attachEnd(BuildingItem *building, int portIndex)
    { m_endBuilding = building; m_endPort = portIndex; }
    BuildingItem *startBuilding() const { return m_startBuilding; }
    BuildingItem *endBuilding() const { return m_endBuilding; }
    int startPort() const { return m_startPort; }
    int endPort() const { return m_endPort; }
    void setStartConnector(const BeltConnector &start)
    { m_start = start; m_freeStart = start.direction.isNull(); }

    // Tolerant comparison, rotated ports may carry rounding noise
    static bool samePoint(const QPointF &a, const QPointF &b)
    {
        return QLineF(a, b).length() < 0.01;
    }

    // Area covered by a belt following this center line
    static QPainterPath outline(const QPainterPath &centerLine)
    {
        QPainterPathStroker stroker;
        stroker.setWidth(kWidth);
        stroker.setCapStyle(Qt::FlatCap);
        return stroker.createStroke(centerLine);
    }

    // True if the belt covers part of the area, touching its edge is allowed
    static bool covers(const QPainterPath &centerLine, const QRectF &area)
    {
        return outline(centerLine).intersects(area.adjusted(0.01, 0.01, -0.01, -0.01));
    }

    // Draws the path toward the target, preferring one that "isClear" accepts.
    // Returns false when there is none: the preview then shows the refused path,
    // or a straight line if no turn can reach the target
    bool routeTo(const BeltConnector &target,
                 const std::function<bool(const QPainterPath &)> &isClear)
    {
        const QPointF from = m_start.position;
        const QPointF to = target.position;
        const QPointF delta = to - from;

        // Free ends try every axis direction, the longest axis first
        const QPointF x(delta.x() < 0 ? -1 : 1, 0);
        const QPointF y(0, delta.y() < 0 ? -1 : 1);
        QList<QPointF> axes{x, y, -x, -y};
        if (qAbs(delta.y()) > qAbs(delta.x()))
            axes = {y, x, -y, -x};

        const QList<QPointF> starts = m_freeStart
                                          ? axes : QList<QPointF>{m_start.direction};
        const QList<QPointF> ends = target.direction.isNull()
                                        ? axes : QList<QPointF>{target.direction};

        std::optional<Route> best;
        bool bestClear = false;
        for (const QPointF &first : starts) {
            for (const QPointF &last : ends) {
                const std::optional<Route> route = buildRoute(from, first, to, last);
                if (!route)
                    continue;
                const bool clear = isClear(route->path);
                // A clear path wins over a blocked one, then the fewest turns
                if (!best || (clear && !bestClear)
                    || (clear == bestClear && route->turns < best->turns)) {
                    best = route;
                    bestClear = clear;
                }
            }
        }

        if (!best) {
            QPainterPath line(from);
            line.lineTo(to);
            setPath(line);
            m_end = target;
            return false;
        }
        setPath(best->path);
        m_start.direction = best->first;
        m_end = {to, best->last};
        return bestClear;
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
        setToolTip(m_pipe ? QStringLiteral("MK %1 — %2 m³/min").arg(m_tier).arg(capacity()) : QStringLiteral("MK %1 — %2 items/min").arg(m_tier).arg(capacity()));
        setFlag(ItemIsSelectable, state == State::Placed);
    }

    // Highlights a placed belt that a building has been put on
    void setOverlapping(bool overlapping)
    {
        QPen current = pen();
        current.setColor(overlapping ? QColor(220, 60, 60) : QColor(200, 200, 200));
        setPen(current);
    }

    // Only the belt itself is clickable, not the area inside its turns
    QPainterPath shape() const override { return outline(path()); }

    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option,
               QWidget *widget) override
    {
        QGraphicsPathItem::paint(painter, option, widget);
        if (m_pipe) drawPipeMark(painter); else drawArrow(painter);
    }

private:
    struct Route
    {
        QPainterPath path;
        QPointF first; // direction when leaving the start
        QPointF last;  // direction when reaching the end
        int turns = 0;
    };

    // Appends an arc leaving along "heading" and bending toward "side"
    static void addTurn(QPainterPath &path, const QPointF &heading,
                        const QPointF &side, qreal angle)
    {
        const QPointF from = path.currentPosition();
        const QPointF to = from + kTurnRadius * (heading * std::sin(angle)
                                                 + side * (1 - std::cos(angle)));
        const QPointF exit = heading * std::cos(angle) + side * std::sin(angle);
        const qreal handle = 4.0 / 3.0 * std::tan(angle / 4) * kTurnRadius;
        path.cubicTo(from + heading * handle, to - exit * handle, to);
    }

    static std::optional<Route> buildRoute(const QPointF &from, const QPointF &first,
                                           const QPointF &to, const QPointF &last)
    {
        constexpr qreal kEpsilon = 0.01;
        const QPointF delta = to - from;
        const qreal forward = QPointF::dotProduct(delta, first);
        const qreal alignment = QPointF::dotProduct(first, last);
        Route route{QPainterPath(from), first, last, 0};

        // Perpendicular directions: a single 90° turn
        if (qAbs(alignment) < kEpsilon) {
            const qreal after = QPointF::dotProduct(delta, last);
            if (forward < kTurnRadius - kEpsilon || after < kTurnRadius - kEpsilon)
                return std::nullopt;
            route.path.lineTo(from + first * (forward - kTurnRadius));
            addTurn(route.path, first, last, M_PI / 2);
            route.path.lineTo(to);
            route.turns = 1;
            return route;
        }
        if (alignment < 0 || forward < kEpsilon)
            return std::nullopt; // U-turns are not supported

        const QPointF lateral = delta - first * forward;
        const qreal offset = std::hypot(lateral.x(), lateral.y());
        if (offset < kEpsilon) {
            route.path.lineTo(to);
            return route;
        }

        // Same direction with a sideways offset: an S made of two turns.
        // A small offset uses shallower turns, never a tighter radius.
        const QPointF side = lateral / offset;
        const bool wide = offset >= 2 * kTurnRadius;
        const qreal angle = wide ? M_PI / 2 : std::acos(1 - offset / (2 * kTurnRadius));
        const qreal needed = 2 * kTurnRadius * std::sin(angle);
        if (forward < needed - kEpsilon)
            return std::nullopt;

        route.path.lineTo(from + first * ((forward - needed) / 2));
        addTurn(route.path, first, side, angle);
        if (wide)
            route.path.lineTo(route.path.currentPosition() + side * (offset - 2 * kTurnRadius));
        const QPointF heading = first * std::cos(angle) + side * std::sin(angle);
        const QPointF back = first * std::sin(angle) - side * std::cos(angle);
        addTurn(route.path, heading, back, angle);
        route.path.lineTo(to);
        route.turns = 2;
        return route;
    }

    // Draw a compact chain of chevrons at the center of the belt.
    void drawArrow(QPainter *painter) const
    {
        const qreal totalLength = path().length();
        if (totalLength < 0.6)
            return;

        // Each chevron is 0.6 m long; keep them adjacent instead of spreading
        // them over the full belt. Short belts compress the group slightly.
        const qreal spacing = qMin(0.6, totalLength / (m_tier + 1));
        const qreal center = totalLength / 2;

        painter->save();
        painter->setPen(QPen(QColor(70, 70, 75), 0.25));

        for (int i = 0; i < m_tier; ++i) {
            const qreal distance = center + (i - (m_tier - 1) / 2.0) * spacing;
            const qreal percent = path().percentAtLength(qBound(0.0, distance, totalLength));
            painter->save();
            painter->translate(path().pointAtPercent(percent));
            painter->rotate(-path().angleAtPercent(percent)); // Qt angles are counterclockwise
            painter->drawLine(QPointF(-0.3, -0.6), QPointF(0.3, 0));
            painter->drawLine(QPointF(0.3, 0), QPointF(-0.3, 0.6));
            painter->restore();
        }

        painter->restore();
    }

    void drawPipeMark(QPainter *painter) const
    {
        const qreal totalLength = path().length();
        if (totalLength < 0.6) return;
        const qreal percent = path().percentAtLength(totalLength / 2);
        painter->save();
        painter->translate(path().pointAtPercent(percent));
        painter->rotate(-path().angleAtPercent(percent));
        painter->setPen(QPen(QColor(70, 70, 75), 0.3));
        QFont font = painter->font(); font.setBold(true); font.setPointSizeF(1.8); painter->setFont(font);
        painter->drawText(QRectF(-0.9, -0.75, 1.8, 1.5), Qt::AlignCenter, m_tier == 1 ? QStringLiteral("~") : QStringLiteral("≈"));
        painter->restore();
    }

    BeltConnector m_start;
    BeltConnector m_end;
    int m_tier = 1;
    bool m_pipe = false;
    bool m_freeStart = m_start.direction.isNull(); // no imposed direction
    BuildingItem *m_startBuilding = nullptr;
    BuildingItem *m_endBuilding = nullptr;
    int m_startPort = -1;
    int m_endPort = -1;
};

#endif // BELTITEM_H