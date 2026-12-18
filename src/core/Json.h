#pragma once
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include "Error.h"

namespace Json {
QString timestampUtc();
QJsonValue finiteOrNull(double value);
QJsonObject successEnvelope(const QString &command, const QJsonObject &data,
                            const QJsonArray &warnings = {});
QJsonObject errorEnvelope(const QString &command, const AppError &error);
QJsonObject errorEnvelope(const QString &command, const QJsonObject &error);
QByteArray serialize(const QJsonObject &obj, bool compact);
QByteArray serialize(const QJsonArray &arr, bool compact);
QString toCompactString(const QJsonObject &obj);
}
