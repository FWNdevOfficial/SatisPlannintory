#include "planview.h"
#include "buildingitem.h"
#include "buildingcatalog.h"
#include "catalogtree.h"
#include <QAction>
#include <QContextMenuEvent>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QGraphicsEllipseItem>
#include <QKeyEvent>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QScrollBar>
#include <QSet>
#include <QWheelEvent>
#include <cmath>

PlanView::PlanView(QWidget *parent)
    : QGraphicsView(parent)
{
    auto *plan = new QGraphicsScene(this);
    plan->setSceneRect(-2000, -2000, 4000, 4000);
    setScene(plan);

    setRenderHint(QPainter::Antialiasing);
    setTransformationAnchor(AnchorUnderMouse);
    setDragMode(RubberBandDrag);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scale(8, 8); // 8 pixels per meter at startup
    setMouseTracking(true); // report the position even with no button pressed

    // Created after the scene, so they outlive it during destruction
    createSelectionActions();
}

void PlanView::createSelectionActions()
{
    m_rotateMenu = new QMenu(tr("Rotate"), this);
    const auto addTurn = [this](const QString &text, int degrees) {
        connect(m_rotateMenu->addAction(text), &QAction::triggered, this,
                [this, degrees] { rotateSelectedBuildings(degrees); });
    };
    addTurn(tr("Turn 90°"), 90);
    addTurn(tr("Turn 180°"), 180);
    addTurn(tr("Turn -90°/270°"), 270);

    m_removeAction = new QAction(tr("Remove"), this);
    connect(m_removeAction, &QAction::triggered, this, &PlanView::removeSelectedBuildings);

    const auto refresh = [this] {
        const bool hasSelection = !scene()->selectedItems().isEmpty();
        m_rotateMenu->menuAction()->setEnabled(hasSelection);
        m_removeAction->setEnabled(hasSelection);
    };
    connect(scene(), &QGraphicsScene::selectionChanged, this, refresh);
    refresh();
}

BuildingItem *PlanView::addBuilding(const BuildingType &type, const QPointF &position)
{
    if (!m_editingEnabled)
        return nullptr;
    auto *item = new BuildingItem(type);
    item->setPos(position);
    scene()->addItem(item);
    updateOverlaps();
    return item;
}

BuildingItem *PlanView::selectedBuilding() const
{
    const QList<QGraphicsItem *> selected = scene()->selectedItems();
    if (selected.size() != 1)
        return nullptr;
    return dynamic_cast<BuildingItem *>(selected.first());
}

void PlanView::drawBackground(QPainter *painter, const QRectF &rect)
{
    painter->fillRect(rect, QColor(45, 45, 48));

    QPen pen(QColor(90, 90, 95));
    pen.setCosmetic(true);
    painter->setPen(pen);

    const qreal left = std::floor(rect.left() / kFoundation) * kFoundation;
    const qreal top = std::floor(rect.top() / kFoundation) * kFoundation;

    // Integer counters avoid accumulating floating point errors
    const int columns = static_cast<int>((rect.right() - left) / kFoundation);
    const int rows = static_cast<int>((rect.bottom() - top) / kFoundation);

    for (int i = 0; i <= columns; ++i) {
        const qreal x = left + i * kFoundation;
        painter->drawLine(QLineF(x, rect.top(), x, rect.bottom()));
    }
    for (int i = 0; i <= rows; ++i) {
        const qreal y = top + i * kFoundation;
        painter->drawLine(QLineF(rect.left(), y, rect.right(), y));
    }
}
void PlanView::wheelEvent(QWheelEvent *event)
{
    const qreal factor = event->angleDelta().y() > 0 ? 1.15 : 1 / 1.15;
    const qreal next = transform().m11() * factor;
    if (next > 1 && next < 60) {
        // Preserve the scene position at the center of the viewport while zooming.
        const QPointF viewCenter = mapToScene(viewport()->rect().center());
        scale(factor, factor);
        centerOn(viewCenter);
    }
    event->accept();
}

void PlanView::mousePressEvent(QMouseEvent *event)
{
    if (!m_editingEnabled && event->button() != Qt::MiddleButton) {
        event->accept();
        return;
    }
    if (event->button() == Qt::MiddleButton) {
        m_panning = true;
        m_lastPos = event->pos();
        setCursor(Qt::ClosedHandCursor);
        return;
    }
    // The right button only opens the context menu, it must not change the selection
    if (event->button() == Qt::RightButton)
        return;
    // The belt tool takes the left click: no selection, no building move
    if (m_drawingBelt || m_drawingPipe) {
        if (event->button() == Qt::LeftButton)
            placeBeltPoint(mapToScene(event->pos()));
        return;
    }
    QGraphicsView::mousePressEvent(event);
}

void PlanView::mouseMoveEvent(QMouseEvent *event)
{
    emit cursorMoved(mapToScene(event->pos()));

    if (m_panning) {
        const QPoint delta = event->pos() - m_lastPos;
        m_lastPos = event->pos();
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() - delta.x());
        verticalScrollBar()->setValue(verticalScrollBar()->value() - delta.y());
        return;
    }
    if (m_drawingBelt || m_drawingPipe) {
        updateBeltPreview(mapToScene(event->pos()));
        return;
    }
    QGraphicsView::mouseMoveEvent(event);
    if (event->buttons() & Qt::LeftButton)
        updateOverlaps();
}

void PlanView::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::MiddleButton) {
        m_panning = false;
        unsetCursor();
        return;
    }
    if (!m_editingEnabled || event->button() == Qt::RightButton || m_drawingBelt || m_drawingPipe)
        return;
    QGraphicsView::mouseReleaseEvent(event);
    emit buildingPropertiesChanged();
}
void PlanView::dragEnterEvent(QDragEnterEvent *event)
{
    if (!m_editingEnabled) { event->ignore(); return; }
    if (event->mimeData()->hasFormat(CatalogTree::kMimeType)) {
        event->setDropAction(Qt::CopyAction);
        event->accept();
        return;
    }
    QGraphicsView::dragEnterEvent(event);
}

void PlanView::dragMoveEvent(QDragMoveEvent *event)
{
    if (!m_editingEnabled) { event->ignore(); return; }
    if (event->mimeData()->hasFormat(CatalogTree::kMimeType)) {
        emit cursorMoved(mapToScene(event->position().toPoint()));
        event->setDropAction(Qt::CopyAction);
        event->accept();
        return;
    }
    QGraphicsView::dragMoveEvent(event);
}

void PlanView::dropEvent(QDropEvent *event)
{
    if (!m_editingEnabled) { event->ignore(); return; }
    if (!event->mimeData()->hasFormat(CatalogTree::kMimeType)) {
        QGraphicsView::dropEvent(event);
        return;
    }
    const QString typeId = QString::fromUtf8(event->mimeData()->data(CatalogTree::kMimeType));
    emit buildingDropped(typeId, mapToScene(event->position().toPoint()));
    event->setDropAction(Qt::CopyAction);
    event->accept();
}

void PlanView::dragLeaveEvent(QDragLeaveEvent *event)
{
    emit cursorLeft();
    event->accept();
}

void PlanView::leaveEvent(QEvent *event)
{
    emit cursorLeft();
    if (m_snapMarker)
        m_snapMarker->hide();
    QGraphicsView::leaveEvent(event);
}

void PlanView::contextMenuEvent(QContextMenuEvent *event)
{
    if (!m_editingEnabled) { event->ignore(); return; }
    if (m_drawingBelt || m_drawingPipe) {
        cancelBelt();
        return;
    }

    // Belts have a simpler context menu: they can only be removed.
    QGraphicsItem *item = itemAt(event->pos());
    if (dynamic_cast<BeltItem *>(item)) {
        if (!item->isSelected()) {
            scene()->clearSelection();
            item->setSelected(true);
        }

        QMenu menu(this);
        menu.addAction(m_removeAction);
        menu.exec(event->globalPos());
        return;
    }

    // The item under the cursor may be the label, so walk up to the building.
    while (item && !dynamic_cast<BuildingItem *>(item))
        item = item->parentItem();
    if (!item)
        return;

    // Right click outside the current selection selects only this building.
    if (!item->isSelected()) {
        scene()->clearSelection();
        item->setSelected(true);
    }

    QMenu menu(this);
    QAction *propertiesAction = menu.addAction(tr("Properties"));
    propertiesAction->setEnabled(selectedBuilding() != nullptr);
    connect(propertiesAction, &QAction::triggered, this,
            &PlanView::showBuildingPropertiesRequested);
    menu.addAction(tr("Copy"))->setEnabled(false);       // not implemented yet
    menu.addMenu(m_rotateMenu);
    menu.addSeparator();
    menu.addAction(m_removeAction);
    menu.exec(event->globalPos());
}

void PlanView::rotateSelectedBuildings(int degrees)
{
    if (!m_editingEnabled) return;
    const QList<QGraphicsItem *> selected = scene()->selectedItems();
    for (QGraphicsItem *item : selected) {
        if (auto *building = dynamic_cast<BuildingItem *>(item))
            building->turn(degrees);
    }
    updateOverlaps();
    emit buildingPropertiesChanged();
}

void PlanView::removeSelectedBuildings()
{
    if (!m_editingEnabled) return;
    const QList<QGraphicsItem *> selected = scene()->selectedItems();
    QSet<BuildingItem *> buildingsToDelete;
    for (QGraphicsItem *item : selected)
        if (auto *building = dynamic_cast<BuildingItem *>(item))
            buildingsToDelete.insert(building);

    QSet<QGraphicsItem *> deletedItems;
    for (QGraphicsItem *item : scene()->items()) {
        auto *belt = dynamic_cast<BeltItem *>(item);
        if (belt && (buildingsToDelete.contains(belt->startBuilding())
                     || buildingsToDelete.contains(belt->endBuilding()))) {
            deletedItems.insert(belt);
            delete belt;
        }
    }
    for (QGraphicsItem *item : selected) {
        if (deletedItems.contains(item))
            continue;
        if (dynamic_cast<BuildingItem *>(item) || dynamic_cast<BeltItem *>(item))
            delete item;
    }
    updateOverlaps();
    emit buildingPropertiesChanged();
}

void PlanView::setEditingEnabled(bool enabled)
{
    if (m_editingEnabled == enabled) return;
    m_editingEnabled = enabled;
    if (!enabled) {
        m_drawingBelt = false;
        m_drawingPipe = false;
        m_panning = false;
        delete m_previewBelt;
        m_previewBelt = nullptr;
        if (m_snapMarker) m_snapMarker->hide();
        viewport()->unsetCursor();
        scene()->clearSelection();
    }
    setInteractive(enabled);
    m_rotateMenu->menuAction()->setEnabled(enabled && !scene()->selectedItems().isEmpty());
    m_removeAction->setEnabled(enabled && !scene()->selectedItems().isEmpty());
}

void PlanView::setDrawBeltMode(bool active)
{
    if (!m_editingEnabled) active = false;
    m_drawingBelt = active;
    if (active) m_drawingPipe = false;
    if (active) {
        scene()->clearSelection();
        viewport()->setCursor(Qt::CrossCursor);
        setFocus(); // so that Escape reaches the plan
        return;
    }
    delete m_previewBelt;
    m_previewBelt = nullptr;
    if (m_snapMarker)
        m_snapMarker->hide();
    viewport()->unsetCursor();
}

void PlanView::setDrawPipeMode(bool active)
{
    if (!m_editingEnabled) active = false;
    m_drawingPipe = active;
    if (active) m_drawingBelt = false;
    if (active) { scene()->clearSelection(); viewport()->setCursor(Qt::CrossCursor); setFocus(); return; }
    delete m_previewBelt; m_previewBelt = nullptr;
    if (m_snapMarker) m_snapMarker->hide();
    viewport()->unsetCursor();
}

void PlanView::placeBeltPoint(const QPointF &cursor)
{
    const BeltConnector target = snapBeltPoint(cursor);
    const bool isStart = !m_previewBelt;
    if (isBlocked(target.position, isStart))
        return;

    // First click: start a preview that follows the cursor
    if (isStart) {
        if (isInsideBuilding(target.position))
            return;
        m_previewBelt = new BeltItem(target, m_drawingPipe ? m_pipeTier : m_beltTier, m_drawingPipe);
        for (QGraphicsItem *item : scene()->items()) {
            auto *building = dynamic_cast<BuildingItem *>(item);
            if (!building) continue;
            const int index = matchingPortIndex(building, target.position);
            if (index >= 0) { m_previewBelt->attachStart(building, index); break; }
        }
        scene()->addItem(m_previewBelt);
        return;
    }

    // Second click: a belt needs a length and a legal path
    if (BeltItem::samePoint(target.position, m_previewBelt->start().position)
        || !m_previewBelt->routeTo(target, [this](const QPainterPath &line) {
               return isPathClear(line, m_previewBelt);
           }))
        return;

    for (QGraphicsItem *item : scene()->items()) {
        auto *building = dynamic_cast<BuildingItem *>(item);
        if (!building) continue;
        const int index = matchingPortIndex(building, target.position);
        if (index >= 0) { m_previewBelt->attachEnd(building, index); break; }
    }
    m_previewBelt->setState(BeltItem::State::Placed);
    m_previewBelt = nullptr;
}

void PlanView::updateBeltPreview(const QPointF &cursor)
{
    bool onConnector = false;
    const BeltConnector target = snapBeltPoint(cursor, &onConnector);

    if (!m_snapMarker) {
        QPen pen(QColor(255, 210, 60), 2);
        pen.setCosmetic(true);
        m_snapMarker = scene()->addEllipse(QRectF(-1.2, -1.2, 2.4, 2.4), pen);
        m_snapMarker->setZValue(10); // above belts and buildings
    }
    m_snapMarker->setPos(target.position);
    m_snapMarker->setVisible(onConnector);

    if (!m_previewBelt)
        return;
    const bool clear = m_previewBelt->routeTo(target, [this](const QPainterPath &line) {
        return isPathClear(line, m_previewBelt);
    });
    const bool legal = clear && !isBlocked(target.position, false);
    m_previewBelt->setState(legal ? BeltItem::State::Preview : BeltItem::State::Blocked);
}

BeltConnector PlanView::snapBeltPoint(const QPointF &cursor, bool *onConnector) const
{
    BeltConnector result{snapToGrid(cursor), QPointF()};
    qreal best = kBeltSnapRadius;
    bool found = false;

    const QList<BeltConnector> connectors = freeConnectors(!m_previewBelt);
    for (const BeltConnector &connector : connectors) {
        const qreal distance = QLineF(cursor, connector.position).length();
        if (distance <= best) {
            best = distance;
            result = connector;
            found = true;
        }
    }
    if (onConnector)
        *onConnector = found;
    return result;
}

QList<BeltConnector> PlanView::freeConnectors(bool forStart) const
{
    QList<BeltConnector> candidates;
    const QList<QGraphicsItem *> all = scene()->items();
    for (QGraphicsItem *item : all) {
        if (const auto *belt = dynamic_cast<BeltItem *>(item)) {
            // A new belt starts where another ends, and the other way round
            if (belt != m_previewBelt && belt->isPipe() == m_drawingPipe)
                candidates.append(forStart ? belt->end() : belt->start());
        } else if (const auto *building = dynamic_cast<BuildingItem *>(item)) {
            // Belts leave from outputs and arrive on inputs, fluids need pipes
            for (const BuildingPort &port : building->ports()) {
                if (port.isFluid == m_drawingPipe && port.isInput != forStart)
                    candidates.append({building->portPosition(port),
                                       building->portDirection(port)});
            }
        }
    }
    candidates.removeIf([this, forStart](const BeltConnector &connector) {
        return isBlocked(connector.position, forStart);
    });
    return candidates;
}

bool PlanView::isBlocked(const QPointF &position, bool forStart) const
{
    const QList<QGraphicsItem *> all = scene()->items();
    for (QGraphicsItem *item : all) {
        if (const auto *belt = dynamic_cast<BeltItem *>(item)) {
            // Only one belt may leave from, or arrive at, a given point
            const QPointF used = forStart ? belt->start().position : belt->end().position;
            if (belt != m_previewBelt && belt->isPipe() == m_drawingPipe && BeltItem::samePoint(used, position))
                return true;
        } else if (const auto *building = dynamic_cast<BuildingItem *>(item)) {
            for (const BuildingPort &port : building->ports()) {
                const bool wrong = (port.isFluid != m_drawingPipe) || port.isInput == forStart;
                if (wrong && BeltItem::samePoint(building->portPosition(port), position))
                    return true;
            }
        }
    }
    return false;
}

bool PlanView::isPathClear(const QPainterPath &centerLine, const BeltItem *ignoreBelt) const
{
    const QList<QGraphicsItem *> all = scene()->items();
    const BeltConnector candidateStart = ignoreBelt ? ignoreBelt->start() : BeltConnector{};
    const BeltConnector candidateEnd = ignoreBelt ? ignoreBelt->end() : BeltConnector{};

    for (QGraphicsItem *item : all) {
        if (const auto *building = dynamic_cast<BuildingItem *>(item)) {
            if (BeltItem::covers(centerLine, building->footprint()))
                return false;
            continue;
        }

        const auto *other = dynamic_cast<BeltItem *>(item);
        if (!other || other == ignoreBelt)
            continue;

        // Belts and pipes occupy the same physical corridor: neither may cross
        // or run alongside the other. The sole exception is a short shared
        // footprint at a valid belt-to-belt endpoint connection.
        const QPainterPath overlap = BeltItem::outline(centerLine)
                                         .intersected(BeltItem::outline(other->path()));
        if (overlap.isEmpty())
            continue;

        bool validConnection = false;
        if (ignoreBelt && ignoreBelt->isPipe() == other->isPipe()) {
            const bool joinsAtEnd = BeltItem::samePoint(candidateStart.position, other->end().position)
                                    || BeltItem::samePoint(candidateEnd.position, other->start().position);
            if (joinsAtEnd) {
                const QRectF sharedArea = overlap.boundingRect();
                const qreal maxSharedSize = BeltItem::kWidth * 1.1;
                validConnection = sharedArea.width() <= maxSharedSize
                                  && sharedArea.height() <= maxSharedSize;
            }
        }
        if (!validConnection)
            return false;
    }
    return true;
}

bool PlanView::isInsideBuilding(const QPointF &position) const
{
    const QList<QGraphicsItem *> all = scene()->items();
    for (QGraphicsItem *item : all) {
        const auto *building = dynamic_cast<BuildingItem *>(item);
        if (building
            && building->footprint().adjusted(0.01, 0.01, -0.01, -0.01).contains(position))
            return true;
    }
    return false;
}

void PlanView::cancelBelt()
{
    if (m_previewBelt) {
        delete m_previewBelt;
        m_previewBelt = nullptr;
        return;
    }
    if (m_drawingPipe) emit drawPipeCancelled(); else emit drawBeltCancelled();
}

QPointF PlanView::snapToGrid(const QPointF &position)
{
    return QPointF(std::round(position.x() / BuildingItem::kSnap) * BuildingItem::kSnap,
                   std::round(position.y() / BuildingItem::kSnap) * BuildingItem::kSnap);
}

void PlanView::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (!m_editingEnabled) { event->accept(); return; }
    // A quick second click must still place a belt point
    if (m_drawingBelt || m_drawingPipe) {
        mousePressEvent(event);
        return;
    }

    QGraphicsView::mouseDoubleClickEvent(event);

    QGraphicsItem *item = itemAt(event->pos());
    while (item && !dynamic_cast<BuildingItem *>(item))
        item = item->parentItem();

    if (item && selectedBuilding())
        emit showBuildingPropertiesRequested();
}

void PlanView::keyPressEvent(QKeyEvent *event)
{
    if (!m_editingEnabled) { event->accept(); return; }
    if ((m_drawingBelt || m_drawingPipe) && event->key() == Qt::Key_Escape) {
        cancelBelt();
        return;
    }
    QGraphicsView::keyPressEvent(event);
}

QList<PlanIssue> PlanView::verify() const
{
    QList<const BuildingItem *> buildings;
    const QList<QGraphicsItem *> all = scene()->items(Qt::AscendingOrder);
    for (QGraphicsItem *item : all) {
        if (const auto *building = dynamic_cast<BuildingItem *>(item))
            buildings.append(building);
    }

    const auto describe = [](const BuildingItem *building) {
        return QStringLiteral("%1 (%2, %3)")
        .arg(building->name())
            .arg(building->footprint().x())
            .arg(building->footprint().y());
    };

    QList<PlanIssue> issues;
    // Starting j after i reports each pair only once
    for (int i = 0; i < buildings.size(); ++i) {
        for (int j = i + 1; j < buildings.size(); ++j) {
            const QRectF first = buildings[i]->footprint();
            const QRectF second = buildings[j]->footprint();
            if (!first.intersects(second))
                continue;

            issues.append({tr("Building overlapping: %1 / %2")
                               .arg(describe(buildings[i]), describe(buildings[j])),
                           {first, second}});
        }
    }

    for (QGraphicsItem *item : all) {
        const auto *belt = dynamic_cast<BeltItem *>(item);
        if (!belt || belt == m_previewBelt)
            continue;
        for (const BuildingItem *building : std::as_const(buildings)) {
            if (BeltItem::covers(belt->path(), building->footprint()))
                issues.append({tr("Belt overlapping: %1").arg(describe(building)),
                               {building->footprint()}});
        }
    }
    return issues;
}

void PlanView::showIssue(const PlanIssue &issue)
{
    scene()->clearSelection();

    QRectF bounds;
    const QList<QGraphicsItem *> all = scene()->items();
    for (QGraphicsItem *item : all) {
        auto *building = dynamic_cast<BuildingItem *>(item);
        if (building && issue.areas.contains(building->footprint())) {
            building->setSelected(true);
            bounds = bounds.united(building->footprint());
        }
    }
    // Nothing to show if the buildings were moved or removed since the check
    if (!bounds.isNull())
        centerOn(bounds.center());
}

int PlanView::matchingPortIndex(const BuildingItem *building, const QPointF &position)
{
    if (!building) return -1;
    const auto &ports = building->ports();
    for (int i = 0; i < ports.size(); ++i)
        if (BeltItem::samePoint(building->portPosition(ports[i]), position))
            return i;
    return -1;
}

void PlanView::updateAttachedBelts()
{
    const QList<QGraphicsItem *> all = scene()->items();
    for (QGraphicsItem *item : all) {
        auto *belt = dynamic_cast<BeltItem *>(item);
        if (!belt || belt == m_previewBelt) continue;
        BeltConnector start = belt->start();
        BeltConnector end = belt->end();
        if (belt->startBuilding()) {
            const auto *building = belt->startBuilding();
            if (belt->startPort() >= 0 && belt->startPort() < building->ports().size()) {
                const auto &port = building->ports()[belt->startPort()];
                start = {building->portPosition(port), building->portDirection(port)};
                belt->setStartConnector(start);
            }
        }
        if (belt->endBuilding()) {
            const auto *building = belt->endBuilding();
            if (belt->endPort() >= 0 && belt->endPort() < building->ports().size()) {
                const auto &port = building->ports()[belt->endPort()];
                end = {building->portPosition(port), building->portDirection(port)};
            }
        }
        const bool valid = !BeltItem::samePoint(start.position, end.position)
            && belt->routeTo(end, [this, belt](const QPainterPath &line) {
                   return isPathClear(line, belt);
               });
        belt->setOverlapping(!valid);
    }
}

void PlanView::updateOverlaps()
{
    const QList<QGraphicsItem *> all = scene()->items();
    for (QGraphicsItem *item : all) {
        auto *building = dynamic_cast<BuildingItem *>(item);
        if (!building)
            continue;

        const QRectF area = building->footprint();
        bool overlapping = false;
        const QList<QGraphicsItem *> nearby = scene()->items(area);
        for (QGraphicsItem *other : nearby) {
            auto *neighbor = dynamic_cast<BuildingItem *>(other);
            // QRectF::intersects is false when edges only touch
            if (neighbor && neighbor != building && area.intersects(neighbor->footprint())) {
                overlapping = true;
                break;
            }
        }
        for (QGraphicsItem *other : all) {
            const auto *belt = dynamic_cast<BeltItem *>(other);
            if (belt && belt != m_previewBelt && BeltItem::covers(belt->path(), area))
                overlapping = true;
        }
        building->setOverlapping(overlapping);
    }

    for (QGraphicsItem *item : all) {
        auto *belt = dynamic_cast<BeltItem *>(item);
        if (belt && belt != m_previewBelt)
            belt->setOverlapping(!isPathClear(belt->path(), belt));
    }

    // Re-apply attachment validity after generic overlap checks.
    updateAttachedBelts();
}