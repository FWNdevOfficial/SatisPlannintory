#include "itemcatalog.h"

#include <QDebug>
#include <QDirIterator>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>

void ItemCatalog::load(const QString &directory)
{
    m_items.clear();

    QDirIterator it(directory, {"*.json"}, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext())
        loadFile(it.next());
}

void ItemCatalog::loadFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning() << "Cannot open item" << path;
        return;
    }

    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        qWarning() << "Invalid item JSON in" << path << ":" << error.errorString();
        return;
    }

    const QJsonObject object = document.object();
    const QString content = object.value("item_type").toString();
    ItemType item;
    item.id = object.value("id").toString();
    item.name = object.value("name").toString();
    item.stackSize = object.value("stack_size").toInt();
    item.isFluid = content == "fluid";

    if (item.id.isEmpty() || item.name.isEmpty() || item.stackSize <= 0
        || (content != "item" && content != "fluid")) {
        qWarning() << "Missing or invalid field in item" << path;
        return;
    }

    if (m_items.contains(item.id)) {
        qWarning() << "Duplicate item id" << item.id << "in" << path;
        return;
    }

    m_items.insert(item.id, item);
}
