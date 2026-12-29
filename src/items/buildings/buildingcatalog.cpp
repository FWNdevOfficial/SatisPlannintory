#include "buildingcatalog.h"

#include <QDebug>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

void BuildingCatalog::load(const QString &directory)
{
    QDirIterator it(directory, {"*.json"}, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext())
        loadFile(it.next());
}

void BuildingCatalog::loadFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning() << "Cannot open" << path;
        return;
    }

    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        qWarning() << "Invalid JSON in" << path << ":" << error.errorString();
        return;
    }

    const QJsonObject object = document.object();
    BuildingType type;
    type.id = object.value("id").toString();
    type.name = object.value("name").toString();
    type.category = object.value("category").toString();
    type.texture = object.value("texture").toString();
    type.nominalPower = object.value("nominal_power").toDouble(0.0);
    type.tier = object.value("tier").toString("mk1");
    type.extractorType = object.value("extractor_type").toString("water_extractor");
    type.purity = object.value("purity").toString(object.value("default_raw").toString("normal"));
    type.width = object.value("width").toDouble();
    type.length = object.value("length").toDouble();
    type.color = QColor::fromString(object.value("color").toString());

    if (type.id.isEmpty() || type.name.isEmpty() || type.category.isEmpty()
        || type.width <= 0 || type.length <= 0 || !type.color.isValid()) {
        qWarning() << "Missing or invalid field in" << path;
        return;
    }

    const QJsonArray ports = object.value("ports").toArray();
    for (const QJsonValue &value : ports) {
        const QJsonObject port = value.toObject();
        const QString direction = port.value("type").toString();
        const QString content = port.value("item_type").toString();
        if ((direction != "input" && direction != "output")
            || (content != "item" && content != "fluid")
            || !port.value("cor_x").isDouble() || !port.value("cor_y").isDouble()) {
            qWarning() << "Invalid port in" << path;
            continue;
        }
        type.ports.append({direction == "input", content == "fluid",
                           QPointF(port.value("cor_x").toDouble(),
                                   port.value("cor_y").toDouble())});
    }

    if (m_types.contains(type.id)) {
        qWarning() << "Duplicate id" << type.id << "in" << path;
        return;
    }

    m_types.insert(type.id, type);
}
