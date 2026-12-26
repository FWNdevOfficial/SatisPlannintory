#ifndef PLANVIEW_H
#define PLANVIEW_H

#include "beltitem.h"

#include <QGraphicsView>
#include <QList>
#include <QRectF>
#include <QString>

class QAction;
class QGraphicsEllipseItem;
class QMenu;
struct BuildingType; // forward declaration, must stay outside the class

// One problem found on the plan
struct PlanIssue
{
    QString message;
    QList<QRectF> areas; // footprints of the buildings involved
};

class PlanView : public QGraphicsView
{
    Q_OBJECT

public:
    explicit PlanView(QWidget *parent = nullptr);
    void addBuilding(const BuildingType &type, const QPointF &position);
    void removeSelectedBuildings();
    // Turns each selected building around its own center, clockwise
    void rotateSelectedBuildings(int degrees);

    // Shared by the context menu and the Edit menu, disabled without a selection
    QMenu *rotateMenu() const { return m_rotateMenu; }
    QAction *deleteSelectionAction() const { return m_removeAction; }

    // While active, two left clicks draw a straight belt
    void setDrawBeltMode(bool active);

    // Checks the whole plan, an empty list means no errors
    QList<PlanIssue> verify() const;
    // Selects the buildings involved and centers the view on them
    void showIssue(const PlanIssue &issue);

signals:
    // Emitted when a catalog entry is dropped, position in scene coordinates
    void buildingDropped(const QString &typeId, const QPointF &position);
    // Cursor position over the plan, in scene coordinates (meters)
    void cursorMoved(const QPointF &position);
    void cursorLeft();
    // The user left the belt tool from the plan (Escape or right click)
    void drawBeltCancelled();

protected:
    void drawBackground(QPainter *painter, const QRectF &rect) override;
    void wheelEvent(QWheelEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void dragLeaveEvent(QDragLeaveEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    void updateOverlaps();

    void createSelectionActions();
    void placeBeltPoint(const QPointF &cursor);
    // Moves the preview and the snap marker to match the cursor
    void updateBeltPreview(const QPointF &cursor);
    // Nearest free connector within reach, otherwise the grid
    BeltConnector snapBeltPoint(const QPointF &cursor, bool *onConnector = nullptr) const;
    // Free belt ends and building ports accepting a start or an end point
    QList<BeltConnector> freeConnectors(bool forStart) const;
    // True if a belt cannot start (or end) at this point
    bool isBlocked(const QPointF &position, bool forStart) const;
    // True if a belt following this line crosses no building
    bool isPathClear(const QPainterPath &centerLine) const;
    // True if the point lies strictly inside a building
    bool isInsideBuilding(const QPointF &position) const;
    // Drops the unfinished belt first, leaves the tool if there is none
    void cancelBelt();
    static QPointF snapToGrid(const QPointF &position);

    static constexpr qreal kFoundation = 8.0;
    static constexpr qreal kBeltSnapRadius = 1.5; // meters
    QMenu *m_rotateMenu = nullptr;
    QAction *m_removeAction = nullptr;
    bool m_panning = false;
    bool m_drawingBelt = false;
    BeltItem *m_previewBelt = nullptr; // belt waiting for its end point
    QGraphicsEllipseItem *m_snapMarker = nullptr; // circle around the snapped connector
    QPoint m_lastPos;
};

#endif // PLANVIEW_H