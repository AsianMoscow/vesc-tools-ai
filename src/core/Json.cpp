#include "Json.h"
#include <QDateTime>
#include <QJsonDocument>
#include <cmath>

namespace Json {
QString timestampUtc() {
    return QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyy-MM-ddTHH:mm:ssZ"));
}

QJsonValue finiteOrNull(double value) {
    if (!std::isfinite(value)) return QJsonValue(QJsonValue::Null);
    return QJsonValue(value);
}

QJsonObject successEnvelope(const QString &command, const QJsonObject &data, const QJsonArray &warnings) {
    QJsonObject o;
    o.insert(QStringLiteral("ok"), true);
    o.insert(QStringLiteral("api_version"), QStringLiteral("1.0"));
    o.insert(QStringLiteral("command"), command);
    if (!warnings.isEmpty()) o.insert(QStringLiteral("warnings"), warnings);
    o.insert(QStringLiteral("data"), data);
    return o;
}

QJsonObject errorEnvelope(const QString &command, const AppError &error) {
    return errorEnvelope(command, error.toJson());
}

QJsonObject errorEnvelope(const QString &command, const QJsonObject &error) {
    QJsonObject o;
    o.insert(QStringLiteral("ok"), false);
    o.insert(QStringLiteral("api_version"), QStringLiteral("1.0"));
    o.insert(QStringLiteral("command"), command.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(command));
    o.insert(QStringLiteral("error"), error);
    return o;
}

QByteArray serialize(const QJsonObject &obj, bool compact) {
    return QJsonDocument(obj).toJson(compact ? QJsonDocument::Compact : QJsonDocument::Indented);
}

QByteArray serialize(const QJsonArray &arr, bool compact) {
    return QJsonDocument(arr).toJson(compact ? QJsonDocument::Compact : QJsonDocument::Indented);
}

QString toCompactString(const QJsonObject &obj) {
    return QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}
}
