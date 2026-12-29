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
class BuildingItem;
struct BuildingType;

struct PlanIssue
{
    QString message;
    QList<QRectF> areas;
};

class PlanView : public QGraphicsView
{
    Q_OBJECT

public:
    explicit PlanView(QWidget *parent = nullptr);
    BuildingItem *addBuilding(const BuildingType &type, const QPointF &position);
    void removeSelectedBuildings();
    void rotateSelectedBuildings(int degrees);
    QMenu *rotateMenu() const { return m_rotateMenu; }
    QAction *deleteSelectionAction() const { return m_removeAction; }
    BuildingItem *selectedBuilding() const;

    void setEditingEnabled(bool enabled);
    bool isEditingEnabled() const { return m_editingEnabled; }
    void setDrawBeltMode(bool active);
    void setDrawPipeMode(bool active);
    void setBeltTier(int tier) { m_beltTier = qBound(1, tier, 6); }
    void setPipeTier(int tier) { m_pipeTier = qBound(1, tier, 2); }
    int pipeTier() const { return m_pipeTier; }
    int beltTier() const { return m_beltTier; }
    QList<PlanIssue> verify() const;
    void showIssue(const PlanIssue &issue);

signals:
    void buildingDropped(const QString &typeId, const QPointF &position);
    void cursorMoved(const QPointF &position);
    void cursorLeft();
    void drawBeltCancelled();
    void drawPipeCancelled();
    void buildingPropertiesChanged();
    void showBuildingPropertiesRequested();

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
    void updateAttachedBelts();
    static int matchingPortIndex(const BuildingItem *building, const QPointF &position);
    void createSelectionActions();
    void placeBeltPoint(const QPointF &cursor);
    void updateBeltPreview(const QPointF &cursor);
    BeltConnector snapBeltPoint(const QPointF &cursor, bool *onConnector = nullptr) const;
    QList<BeltConnector> freeConnectors(bool forStart) const;
    bool isBlocked(const QPointF &position, bool forStart) const;
    bool isPathClear(const QPainterPath &centerLine, const BeltItem *ignoreBelt = nullptr) const;
    bool isInsideBuilding(const QPointF &position) const;
    void cancelBelt();
    static QPointF snapToGrid(const QPointF &position);

    static constexpr qreal kFoundation = 8.0;
    static constexpr qreal kBeltSnapRadius = 1.5;
    QMenu *m_rotateMenu = nullptr;
    QAction *m_removeAction = nullptr;
    bool m_editingEnabled = true;
    bool m_panning = false;
    bool m_drawingBelt = false;
    bool m_drawingPipe = false;
    int m_beltTier = 1;
    int m_pipeTier = 1;
    BeltItem *m_previewBelt = nullptr;
    QGraphicsEllipseItem *m_snapMarker = nullptr;
    QPoint m_lastPos;
};

#endif // PLANVIEW_H
