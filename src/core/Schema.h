#pragma once
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace Schema {
QStringList names();
bool has(const QString &name);
QJsonObject get(const QString &name);
QJsonObject argumentsFor(const QString &name);
QJsonArray commandList();
QJsonObject capabilities();
QJsonObject versionInfo();
}
