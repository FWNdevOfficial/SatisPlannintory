#ifndef CATALOGTREE_H
#define CATALOGTREE_H

#include <QMimeData>
#include <QTreeWidget>

// Catalog tree whose building entries can be dragged onto the plan
class CatalogTree : public QTreeWidget
{
public:
    static constexpr const char *kMimeType = "application/x-satisplannintory-building";

    explicit CatalogTree(QWidget *parent = nullptr)
        : QTreeWidget(parent)
    {
        setDragEnabled(true);
        setDragDropMode(DragOnly);
        setDefaultDropAction(Qt::CopyAction); // never remove entries from the catalog
    }

protected:
    // Only the building id travels with the drag
    QMimeData *mimeData(const QList<QTreeWidgetItem *> &items) const override
    {
        if (items.isEmpty())
            return nullptr;

        const QString typeId = items.first()->data(0, Qt::UserRole).toString();
        if (typeId.isEmpty())
            return nullptr;

        auto *data = new QMimeData;
        data->setData(kMimeType, typeId.toUtf8());
        return data;
    }
};

#endif // CATALOGTREE_H