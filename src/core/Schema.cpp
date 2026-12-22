#include "Schema.h"
#include <QJsonValue>

namespace Schema {
static QJsonObject obj(std::initializer_list<QPair<QString, QJsonValue>> items) {
    QJsonObject o;
    for (const auto &p : items) o.insert(p.first, p.second);
    return o;
}

static QJsonObject schemaObj(const QString &title, const QJsonObject &properties,
                             const QJsonArray &required = {}, bool additional = true) {
    QJsonObject o;
    o.insert(QStringLiteral("$schema"), QStringLiteral("https://json-schema.org/draft/2020-12/schema"));
    o.insert(QStringLiteral("title"), title);
    o.insert(QStringLiteral("type"), QStringLiteral("object"));
    o.insert(QStringLiteral("properties"), properties);
    if (!required.isEmpty()) o.insert(QStringLiteral("required"), required);
    o.insert(QStringLiteral("additionalProperties"), additional);
    return o;
}

static QJsonObject ref(const QString &name) {
    return obj({{QStringLiteral("$ref"), QStringLiteral("#/$defs/") + name}});
}

static QJsonObject getBase(const QString &name) {
    if (name == QStringLiteral("envelope")) {
        return obj({
            {QStringLiteral("$schema"), QStringLiteral("https://json-schema.org/draft/2020-12/schema")},
            {QStringLiteral("title"), QStringLiteral("motor-cli success envelope")},
            {QStringLiteral("type"), QStringLiteral("object")},
            {QStringLiteral("properties"), obj({
                {QStringLiteral("ok"), obj({{QStringLiteral("const"), true}})},
                {QStringLiteral("api_version"), obj({{QStringLiteral("const"), QStringLiteral("1.0")}})},
                {QStringLiteral("command"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
                {QStringLiteral("data"), obj({{QStringLiteral("type"), QStringLiteral("object")}})},
                {QStringLiteral("warnings"), obj({{QStringLiteral("type"), QStringLiteral("array")}})},
                {QStringLiteral("timestamp"), obj({{QStringLiteral("type"), QStringLiteral("string")}})}
            })},
            {QStringLiteral("required"), QJsonArray{QStringLiteral("ok"), QStringLiteral("api_version"), QStringLiteral("command"), QStringLiteral("data")}}
        });
    }
    if (name == QStringLiteral("error")) {
        return schemaObj(QStringLiteral("motor-cli error envelope"), obj({
            {QStringLiteral("ok"), obj({{QStringLiteral("const"), false}})},
            {QStringLiteral("api_version"), obj({{QStringLiteral("const"), QStringLiteral("1.0")}})},
            {QStringLiteral("command"), obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("string"), QStringLiteral("null")}}})},
            {QStringLiteral("error"), schemaObj(QStringLiteral("error"), obj({
                {QStringLiteral("code"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
                {QStringLiteral("message"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
                {QStringLiteral("retryable"), obj({{QStringLiteral("type"), QStringLiteral("boolean")}})},
                {QStringLiteral("details"), obj({{QStringLiteral("type"), QStringLiteral("object")}})}
            }), QJsonArray{QStringLiteral("code"), QStringLiteral("message"), QStringLiteral("retryable")})}
        }), QJsonArray{QStringLiteral("ok"), QStringLiteral("api_version"), QStringLiteral("command"), QStringLiteral("error")});
    }
    if (name == QStringLiteral("version")) {
        return schemaObj(QStringLiteral("version data"), obj({
            {QStringLiteral("name"), obj({{QStringLiteral("const"), QStringLiteral("motor-cli")}})},
            {QStringLiteral("version"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("upstream_commit"), obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("string"), QStringLiteral("null")}}})},
            {QStringLiteral("platform"), obj({{QStringLiteral("type"), QStringLiteral("string")}})}
        }), QJsonArray{QStringLiteral("name"), QStringLiteral("version"), QStringLiteral("upstream_commit"), QStringLiteral("platform")});
    }
    if (name == QStringLiteral("capabilities")) {
        return schemaObj(QStringLiteral("capabilities data"), obj({
            {QStringLiteral("features"), schemaObj(QStringLiteral("features"), obj({
                {QStringLiteral("diagnostics"), obj({{QStringLiteral("type"), QStringLiteral("boolean")}})},
                {QStringLiteral("configuration_read"), obj({{QStringLiteral("type"), QStringLiteral("boolean")}})},
                {QStringLiteral("configuration_write"), obj({{QStringLiteral("type"), QStringLiteral("boolean")}})},
                {QStringLiteral("configuration_backup"), obj({{QStringLiteral("type"), QStringLiteral("boolean")}})},
                {QStringLiteral("can_forwarding"), obj({{QStringLiteral("type"), QStringLiteral("boolean")}})},
                {QStringLiteral("monitor"), obj({{QStringLiteral("type"), QStringLiteral("boolean")}})},
                {QStringLiteral("config_history"), obj({{QStringLiteral("type"), QStringLiteral("boolean")}})}
            }))}
        }), QJsonArray{QStringLiteral("features")});
    }
    if (name == QStringLiteral("commands")) {
        QJsonObject item = schemaObj(QStringLiteral("command"), obj({
            {QStringLiteral("name"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("summary"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("requires_device"), obj({{QStringLiteral("type"), QStringLiteral("boolean")}})},
            {QStringLiteral("mutating"), obj({{QStringLiteral("type"), QStringLiteral("boolean")}})}
        }), QJsonArray{QStringLiteral("name"), QStringLiteral("summary"), QStringLiteral("requires_device"), QStringLiteral("mutating")});
        return schemaObj(QStringLiteral("commands data"), obj({
            {QStringLiteral("commands"), obj({{QStringLiteral("type"), QStringLiteral("array")}, {QStringLiteral("items"), item}})}
        }), QJsonArray{QStringLiteral("commands")});
    }
    if (name == QStringLiteral("ports")) {
        QJsonObject item = schemaObj(QStringLiteral("port"), obj({
            {QStringLiteral("port"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("description"), obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("string"), QStringLiteral("null")}}})},
            {QStringLiteral("manufacturer"), obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("string"), QStringLiteral("null")}}})},
            {QStringLiteral("serial_number"), obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("string"), QStringLiteral("null")}}})},
            {QStringLiteral("vid"), obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("integer"), QStringLiteral("null")}}})},
            {QStringLiteral("pid"), obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("integer"), QStringLiteral("null")}}})}
        }), QJsonArray{QStringLiteral("port")});
        return schemaObj(QStringLiteral("ports data"), obj({
            {QStringLiteral("ports"), obj({{QStringLiteral("type"), QStringLiteral("array")}, {QStringLiteral("items"), item}})}
        }), QJsonArray{QStringLiteral("ports")});
    }
    if (name == QStringLiteral("info")) {
        return schemaObj(QStringLiteral("info data"), obj({
            {QStringLiteral("port"), obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("string"), QStringLiteral("null")}}})},
            {QStringLiteral("can_id"), obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("integer"), QStringLiteral("null")}}})},
            {QStringLiteral("uuid"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("firmware_version"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("firmware_name"), obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("string"), QStringLiteral("null")}}})},
            {QStringLiteral("hardware_name"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("hardware_version"), obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("string"), QStringLiteral("null")}}})},
            {QStringLiteral("firmware_crc"), obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("string"), QStringLiteral("null")}}})},
            {QStringLiteral("paired"), obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("boolean"), QStringLiteral("null")}}})}
        }), QJsonArray{QStringLiteral("uuid"), QStringLiteral("firmware_version"), QStringLiteral("hardware_name")});
    }
    if (name == QStringLiteral("scan") || name == QStringLiteral("can scan")) {
        QJsonObject item = schemaObj(QStringLiteral("scan device"), obj({
            {QStringLiteral("port"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("can_id"), obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("integer"), QStringLiteral("null")}}})},
            {QStringLiteral("uuid"), obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("string"), QStringLiteral("null")}}})},
            {QStringLiteral("firmware_version"), obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("string"), QStringLiteral("null")}}})},
            {QStringLiteral("hardware_name"), obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("string"), QStringLiteral("null")}}})}
        }), QJsonArray{QStringLiteral("port"), QStringLiteral("can_id")});
        QJsonObject data = obj({{QStringLiteral("devices"), obj({{QStringLiteral("type"), QStringLiteral("array")}, {QStringLiteral("items"), item}})}});
        if (name == QStringLiteral("can scan")) {
            data.insert(QStringLiteral("port"), obj({{QStringLiteral("type"), QStringLiteral("string")}}));
            return schemaObj(QStringLiteral("can scan data"), data, QJsonArray{QStringLiteral("port"), QStringLiteral("devices")});
        }
        return schemaObj(QStringLiteral("scan data"), data, QJsonArray{QStringLiteral("devices")});
    }
    if (name == QStringLiteral("status")) {
        QJsonValue numberOrNull = obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("number"), QStringLiteral("null")}}});
        QJsonObject props = obj({
            {QStringLiteral("voltage_v"), numberOrNull},
            {QStringLiteral("adc1_v"), numberOrNull},
            {QStringLiteral("adc2_v"), numberOrNull},
            {QStringLiteral("motor_current_a"), numberOrNull},
            {QStringLiteral("input_current_a"), numberOrNull},
            {QStringLiteral("erpm"), obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("number"), QStringLiteral("null")}}})},
            {QStringLiteral("mosfet_temp_c"), numberOrNull},
            {QStringLiteral("motor_temp_c"), numberOrNull},
            {QStringLiteral("fault"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("duty_cycle"), numberOrNull},
            {QStringLiteral("amp_hours"), numberOrNull},
            {QStringLiteral("amp_hours_charged"), numberOrNull},
            {QStringLiteral("watt_hours"), numberOrNull},
            {QStringLiteral("watt_hours_charged"), numberOrNull},
            {QStringLiteral("tachometer"), obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("integer"), QStringLiteral("null")}}})},
            {QStringLiteral("controller_id"), obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("integer"), QStringLiteral("null")}}})}
        });
        return schemaObj(QStringLiteral("status data"), props,
            QJsonArray{QStringLiteral("voltage_v"), QStringLiteral("motor_current_a"), QStringLiteral("input_current_a"),
                       QStringLiteral("erpm"), QStringLiteral("mosfet_temp_c"), QStringLiteral("motor_temp_c"), QStringLiteral("fault")});
    }
    if (name == QStringLiteral("faults")) {
        return schemaObj(QStringLiteral("faults data"), obj({
            {QStringLiteral("fault"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("description"), obj({{QStringLiteral("type"), QStringLiteral("string")}})}
        }), QJsonArray{QStringLiteral("fault")});
    }
    if (name == QStringLiteral("diagnostics")) {
        return schemaObj(QStringLiteral("diagnostics data"), obj({
            {QStringLiteral("device"), ref(QStringLiteral("info"))},
            {QStringLiteral("status"), ref(QStringLiteral("status"))},
            {QStringLiteral("fault"), obj({{QStringLiteral("type"), QStringLiteral("string")}})}
        }), QJsonArray{QStringLiteral("device"), QStringLiteral("status"), QStringLiteral("fault")});
    }
    if (name == QStringLiteral("monitor")) {
        return obj({
            {QStringLiteral("$schema"), QStringLiteral("https://json-schema.org/draft/2020-12/schema")},
            {QStringLiteral("title"), QStringLiteral("monitor JSONL line")},
            {QStringLiteral("type"), QStringLiteral("object")},
            {QStringLiteral("properties"), obj({
                {QStringLiteral("ok"), obj({{QStringLiteral("type"), QStringLiteral("boolean")}})},
                {QStringLiteral("api_version"), obj({{QStringLiteral("const"), QStringLiteral("1.0")}})},
                {QStringLiteral("command"), obj({{QStringLiteral("const"), QStringLiteral("monitor")}})},
                {QStringLiteral("type"), obj({{QStringLiteral("enum"), QJsonArray{QStringLiteral("sample"), QStringLiteral("end"), QStringLiteral("error")}}})},
                {QStringLiteral("timestamp"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
                {QStringLiteral("data"), obj({{QStringLiteral("type"), QStringLiteral("object")}})},
                {QStringLiteral("error"), obj({{QStringLiteral("type"), QStringLiteral("object")}})}
            })},
            {QStringLiteral("required"), QJsonArray{QStringLiteral("ok"), QStringLiteral("api_version"), QStringLiteral("command"), QStringLiteral("type")}}
        });
    }
    if (name == QStringLiteral("config get") || name == QStringLiteral("config list") || name == QStringLiteral("config describe") ||
        name == QStringLiteral("config set") || name == QStringLiteral("config backup") || name == QStringLiteral("config diff") ||
        name == QStringLiteral("config restore")) {
        QJsonObject props;
        if (name == QStringLiteral("config get")) props = obj({
            {QStringLiteral("section"), obj({{QStringLiteral("enum"), QJsonArray{QStringLiteral("motor"), QStringLiteral("app"), QStringLiteral("custom")}}})},
            {QStringLiteral("name"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("type"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("value"), QJsonValue()},
            {QStringLiteral("parameters"), obj({{QStringLiteral("type"), QStringLiteral("object")}})}
        });
        else if (name == QStringLiteral("config list")) props = obj({
            {QStringLiteral("section"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("parameters"), obj({{QStringLiteral("type"), QStringLiteral("array")}})}
        });
        else if (name == QStringLiteral("config describe")) props = obj({
            {QStringLiteral("section"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("name"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("type"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("unit"), obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("string"), QStringLiteral("null")}}})},
            {QStringLiteral("min"), obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("number"), QStringLiteral("null")}}})},
            {QStringLiteral("max"), obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("number"), QStringLiteral("null")}}})},
            {QStringLiteral("enum"), obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("array"), QStringLiteral("null")}}})},
            {QStringLiteral("description"), obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("string"), QStringLiteral("null")}}})},
            {QStringLiteral("default"), QJsonValue()}
        });
        else if (name == QStringLiteral("config set")) props = obj({
            {QStringLiteral("dry_run"), obj({{QStringLiteral("type"), QStringLiteral("boolean")}})},
            {QStringLiteral("applied"), obj({{QStringLiteral("type"), QStringLiteral("boolean")}})},
            {QStringLiteral("section"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("changes"), obj({{QStringLiteral("type"), QStringLiteral("array")}})},
            {QStringLiteral("backup"), obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("string"), QStringLiteral("null")}}})},
            {QStringLiteral("verified"), obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("boolean"), QStringLiteral("null")}}})}
        });
        else if (name == QStringLiteral("config backup")) props = obj({
            {QStringLiteral("file"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("sections"), obj({{QStringLiteral("type"), QStringLiteral("array")}})},
            {QStringLiteral("device"), obj({{QStringLiteral("type"), QStringLiteral("object")}})}
        });
        else if (name == QStringLiteral("config diff")) props = obj({
            {QStringLiteral("against"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("sections"), obj({{QStringLiteral("type"), QStringLiteral("object")}})}
        });
        else props = obj({
            {QStringLiteral("dry_run"), obj({{QStringLiteral("type"), QStringLiteral("boolean")}})},
            {QStringLiteral("applied"), obj({{QStringLiteral("type"), QStringLiteral("boolean")}})},
            {QStringLiteral("source"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("sections"), obj({{QStringLiteral("type"), QStringLiteral("array")}})},
            {QStringLiteral("changes"), obj({{QStringLiteral("type"), QStringLiteral("object")}})},
            {QStringLiteral("backup"), obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("string"), QStringLiteral("null")}}})},
            {QStringLiteral("verified"), obj({{QStringLiteral("type"), QJsonArray{QStringLiteral("boolean"), QStringLiteral("null")}}})}
        });
        return schemaObj(name + QStringLiteral(" data"), props);
    }
    if (name.startsWith(QStringLiteral("history "))) {
        auto nullable = [](const QString &type) {
            return obj({{QStringLiteral("type"), QJsonArray{type, QStringLiteral("null")}}});
        };
        QJsonObject props;
        if (name == QStringLiteral("history init")) props = obj({
            {QStringLiteral("repository"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("initialized"), obj({{QStringLiteral("type"), QStringLiteral("boolean")}})}
        });
        else if (name == QStringLiteral("history snapshot")) props = obj({
            {QStringLiteral("repository"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("request_id"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("uuid"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("commits"), obj({{QStringLiteral("type"), QStringLiteral("object")}})}
        });
        else if (name == QStringLiteral("history devices") || name == QStringLiteral("history branches")) props = obj({
            {QStringLiteral("repository"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {name == QStringLiteral("history devices") ? QStringLiteral("devices") : QStringLiteral("branches"),
             obj({{QStringLiteral("type"), QStringLiteral("array")}})}
        });
        else if (name == QStringLiteral("history log")) props = obj({
            {QStringLiteral("branch"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("exists"), obj({{QStringLiteral("type"), QStringLiteral("boolean")}})},
            {QStringLiteral("commits"), obj({{QStringLiteral("type"), QStringLiteral("array")}})}
        });
        else if (name == QStringLiteral("history show")) props = obj({
            {QStringLiteral("commit"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("message"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("request"), obj({{QStringLiteral("type"), QStringLiteral("object")}})},
            {QStringLiteral("device"), obj({{QStringLiteral("type"), QStringLiteral("object")}})},
            {QStringLiteral("config"), obj({{QStringLiteral("type"), QStringLiteral("object")}})},
            {QStringLiteral("checksums"), obj({{QStringLiteral("type"), QStringLiteral("object")}})}
        });
        else if (name == QStringLiteral("history diff")) props = obj({
            {QStringLiteral("from"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("to"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("changes"), obj({{QStringLiteral("type"), QStringLiteral("array")}})},
            {QStringLiteral("identical"), obj({{QStringLiteral("type"), QStringLiteral("boolean")}})}
        });
        else if (name == QStringLiteral("history verify")) props = obj({
            {QStringLiteral("repository"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("valid"), obj({{QStringLiteral("type"), QStringLiteral("boolean")}})},
            {QStringLiteral("output"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("branches"), obj({{QStringLiteral("type"), QStringLiteral("array")}})}
        });
        else if (name == QStringLiteral("history export")) props = obj({
            {QStringLiteral("commit"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("file"), obj({{QStringLiteral("type"), QStringLiteral("string")}})}
        });
        else props = obj({
            {QStringLiteral("dry_run"), obj({{QStringLiteral("type"), QStringLiteral("boolean")}})},
            {QStringLiteral("applied"), obj({{QStringLiteral("type"), QStringLiteral("boolean")}})},
            {QStringLiteral("source"), obj({{QStringLiteral("type"), QStringLiteral("string")}})},
            {QStringLiteral("sections"), obj({{QStringLiteral("type"), QStringLiteral("array")}})},
            {QStringLiteral("changes"), obj({{QStringLiteral("type"), QStringLiteral("object")}})},
            {QStringLiteral("backup"), nullable(QStringLiteral("string"))},
            {QStringLiteral("verified"), nullable(QStringLiteral("boolean"))},
            {QStringLiteral("history"), obj({{QStringLiteral("type"), QStringLiteral("object")}})}
        });
        return schemaObj(name + QStringLiteral(" data"), props);
    }
    return QJsonObject();
}

static QJsonObject optionDef(const QString &type, const QString &description,
                             const QJsonObject &extra = {}) {
    QJsonObject o;
    o.insert(QStringLiteral("type"), type);
    o.insert(QStringLiteral("description"), description);
    for (auto it = extra.constBegin(); it != extra.constEnd(); ++it) o.insert(it.key(), it.value());
    return o;
}

static QJsonObject positionalDef(const QString &name, bool required, const QString &description,
                                 const QJsonObject &extra = {}) {
    QJsonObject o;
    o.insert(QStringLiteral("name"), name);
    o.insert(QStringLiteral("type"), QStringLiteral("string"));
    o.insert(QStringLiteral("required"), required);
    o.insert(QStringLiteral("description"), description);
    for (auto it = extra.constBegin(); it != extra.constEnd(); ++it) o.insert(it.key(), it.value());
    return o;
}

static QJsonObject positionalList(int min, int max, const QJsonArray &items, bool variadic = false) {
    QJsonObject o;
    o.insert(QStringLiteral("min"), min);
    if (!variadic) o.insert(QStringLiteral("max"), max);
    o.insert(QStringLiteral("variadic"), variadic);
    o.insert(QStringLiteral("items"), items);
    return o;
}

static QJsonObject variantDef(const QJsonArray &positionals, const QJsonArray &requiredOptions) {
    QJsonObject o;
    o.insert(QStringLiteral("positionals"), positionals);
    o.insert(QStringLiteral("required_options"), requiredOptions);
    return o;
}

QJsonObject argumentsFor(const QString &name) {
    QJsonObject options;
    QJsonArray requiredOptions;
    QJsonObject result;
    if (name == QStringLiteral("envelope") || name == QStringLiteral("error")) return result;

    auto addCommon = [&]() {
        options.insert(QStringLiteral("--json"), optionDef(QStringLiteral("boolean"),
            QStringLiteral("Явно запросить JSON-вывод (формат по умолчанию).")));
        options.insert(QStringLiteral("--compact"), optionDef(QStringLiteral("boolean"),
            QStringLiteral("Компактный JSON без лишних пробелов.")));
        options.insert(QStringLiteral("--verbose"), optionDef(QStringLiteral("boolean"),
            QStringLiteral("Диагностические сообщения в stderr.")));
        options.insert(QStringLiteral("--help"), optionDef(QStringLiteral("boolean"),
            QStringLiteral("Показать справку; вывод не является JSON.")));
        options.insert(QStringLiteral("-h"), optionDef(QStringLiteral("boolean"),
            QStringLiteral("Краткий алиас --help.")));
        options.insert(QStringLiteral("--version"), optionDef(QStringLiteral("boolean"),
            QStringLiteral("То же, что команда version (JSON).")));
    };
    auto addDevice = [&]() {
        options.insert(QStringLiteral("--port"), optionDef(QStringLiteral("string"),
            QStringLiteral("Последовательный порт (например, COM5 или /dev/ttyACM0). Если не указан — автоопределение."),
            QJsonObject{{QStringLiteral("minLength"), 1}}));
        options.insert(QStringLiteral("--can-id"), optionDef(QStringLiteral("integer"),
            QStringLiteral("Неотрицательный CAN ID для forwarding."),
            QJsonObject{{QStringLiteral("minimum"), 0}}));
        options.insert(QStringLiteral("--timeout"), optionDef(QStringLiteral("integer"),
            QStringLiteral("Таймаут операций с устройством, мс."),
            QJsonObject{{QStringLiteral("minimum"), 1}, {QStringLiteral("default"), 2000}}));
    };
    auto addRequest = [&]() {
        options.insert(QStringLiteral("--request-id"), optionDef(QStringLiteral("string"),
            QStringLiteral("Идентификатор запроса для группировки BEFORE/AFTER-коммитов истории.")));
        options.insert(QStringLiteral("--request-text"), optionDef(QStringLiteral("string"),
            QStringLiteral("Формулировка запроса владельца для сообщения коммита истории.")));
        options.insert(QStringLiteral("--reason"), optionDef(QStringLiteral("string"),
            QStringLiteral("Причина изменения/обращения к устройству для сообщения коммита.")));
        options.insert(QStringLiteral("--history-dir"), optionDef(QStringLiteral("string"),
            QStringLiteral("Каталог локального офлайн-репозитория Git-истории.")));
    };
    auto addHistory = [&]() {
        options.insert(QStringLiteral("--request-id"), optionDef(QStringLiteral("string"),
            QStringLiteral("Идентификатор запроса для группировки коммитов истории.")));
        options.insert(QStringLiteral("--request-text"), optionDef(QStringLiteral("string"),
            QStringLiteral("Формулировка запроса владельца для сообщения коммита истории.")));
        options.insert(QStringLiteral("--reason"), optionDef(QStringLiteral("string"),
            QStringLiteral("Причина обращения к истории для сообщения коммита.")));
        options.insert(QStringLiteral("--history-dir"), optionDef(QStringLiteral("string"),
            QStringLiteral("Каталог локального офлайн-репозитория Git-истории.")));
    };
    auto addDryRun = [&]() {
        options.insert(QStringLiteral("--dry-run"), optionDef(QStringLiteral("boolean"),
            QStringLiteral("Предварительный просмотр без записи (режим по умолчанию).")));
        options.insert(QStringLiteral("--apply"), optionDef(QStringLiteral("boolean"),
            QStringLiteral("Явно применить изменения к контроллеру.")));
    };
    auto addSections = [&]() {
        options.insert(QStringLiteral("--sections"), optionDef(QStringLiteral("string"),
            QStringLiteral("Список секций через запятую: motor, app, custom.")));
    };
    QJsonArray sectionEnum{QStringLiteral("motor"), QStringLiteral("app"), QStringLiteral("custom")};
    QJsonArray noPositions;
    QJsonObject noPos = positionalList(0, 0, QJsonArray{});

    QJsonArray pos;
    QJsonObject posObj = noPos;
    QJsonArray variants;

    if (name == QStringLiteral("help")) {
        addCommon();
        posObj = positionalList(0, 0, QJsonArray{positionalDef(QStringLiteral("command"), false,
            QStringLiteral("Имя команды для подробной справки."))}, true);
    } else if (name == QStringLiteral("schema")) {
        addCommon();
        posObj = positionalList(0, 0, QJsonArray{positionalDef(QStringLiteral("name"), false,
            QStringLiteral("Имя схемы (например: status, config set, history log)."))}, true);
    } else if (name == QStringLiteral("scan")) {
        addCommon(); addDevice(); addRequest();
    } else if (name == QStringLiteral("info") || name == QStringLiteral("status") ||
               name == QStringLiteral("faults") || name == QStringLiteral("diagnostics") ||
               name == QStringLiteral("monitor") || name == QStringLiteral("can scan")) {
        addCommon(); addDevice(); addRequest();
        if (name == QStringLiteral("can scan")) requiredOptions.append(QStringLiteral("--port"));
        if (name == QStringLiteral("status") || name == QStringLiteral("monitor")) {
            options.insert(QStringLiteral("--fields"), optionDef(QStringLiteral("string"),
                QStringLiteral("Список полей через запятую для ограничения вывода.")));
        }
        if (name == QStringLiteral("monitor")) {
            options.insert(QStringLiteral("--interval"), optionDef(QStringLiteral("integer"),
                QStringLiteral("Период опроса, мс."),
                QJsonObject{{QStringLiteral("minimum"), 1}, {QStringLiteral("default"), 100}}));
            options.insert(QStringLiteral("--duration"), optionDef(QStringLiteral("number"),
                QStringLiteral("Длительность потока, секунды (> 0)."),
                QJsonObject{{QStringLiteral("exclusiveMinimum"), 0}}));
            options.insert(QStringLiteral("--count"), optionDef(QStringLiteral("integer"),
                QStringLiteral("Количество сэмплов (> 0)."),
                QJsonObject{{QStringLiteral("minimum"), 1}}));
            options.insert(QStringLiteral("--output"), optionDef(QStringLiteral("string"),
                QStringLiteral("Файл для дополнительной записи JSONL."),
                QJsonObject{{QStringLiteral("format"), QStringLiteral("path")}}));
        }
    } else if (name.startsWith(QStringLiteral("config "))) {
        addCommon(); addDevice(); addRequest();
        if (name == QStringLiteral("config get")) {
            posObj = positionalList(1, 2, QJsonArray{
                positionalDef(QStringLiteral("section"), true,
                    QStringLiteral("Секция конфигурации."), QJsonObject{{QStringLiteral("enum"), sectionEnum}}),
                positionalDef(QStringLiteral("name"), false,
                    QStringLiteral("Каноническое имя параметра; если не указано — все параметры секции."))
            });
        } else if (name == QStringLiteral("config list")) {
            posObj = positionalList(1, 1, QJsonArray{
                positionalDef(QStringLiteral("section"), true,
                    QStringLiteral("Секция конфигурации."), QJsonObject{{QStringLiteral("enum"), sectionEnum}})
            });
        } else if (name == QStringLiteral("config describe")) {
            posObj = positionalList(2, 2, QJsonArray{
                positionalDef(QStringLiteral("section"), true,
                    QStringLiteral("Секция конфигурации."), QJsonObject{{QStringLiteral("enum"), sectionEnum}}),
                positionalDef(QStringLiteral("name"), true, QStringLiteral("Каноническое имя параметра."))
            });
        } else if (name == QStringLiteral("config set")) {
            posObj = positionalList(1, 3, QJsonArray{
                positionalDef(QStringLiteral("section"), true,
                    QStringLiteral("Секция конфигурации."), QJsonObject{{QStringLiteral("enum"), sectionEnum}}),
                positionalDef(QStringLiteral("name"), false, QStringLiteral("Каноническое имя параметра.")),
                positionalDef(QStringLiteral("value"), false, QStringLiteral("Новое значение в каноническом представлении."))
            });
            options.insert(QStringLiteral("--params-file"), optionDef(QStringLiteral("string"),
                QStringLiteral("JSON-файл с объектом {имя_параметра: значение}; альтернатива <name> <value>."),
                QJsonObject{{QStringLiteral("format"), QStringLiteral("path")}}));
            addDryRun();
            variants.append(variantDef(QJsonArray{QStringLiteral("section"), QStringLiteral("name"), QStringLiteral("value")}, QJsonArray{}));
            variants.append(variantDef(QJsonArray{QStringLiteral("section")}, QJsonArray{QStringLiteral("--params-file")}));
        } else if (name == QStringLiteral("config backup")) {
            options.insert(QStringLiteral("--output"), optionDef(QStringLiteral("string"),
                QStringLiteral("Файл резервной копии."),
                QJsonObject{{QStringLiteral("format"), QStringLiteral("path")}}));
            addSections();
            requiredOptions.append(QStringLiteral("--output"));
        } else if (name == QStringLiteral("config diff")) {
            posObj = positionalList(1, 1, QJsonArray{
                positionalDef(QStringLiteral("backup"), true, QStringLiteral("Файл резервной копии."),
                    QJsonObject{{QStringLiteral("format"), QStringLiteral("path")}})
            });
            addSections();
        } else if (name == QStringLiteral("config restore")) {
            posObj = positionalList(1, 1, QJsonArray{
                positionalDef(QStringLiteral("backup"), true, QStringLiteral("Файл резервной копии."),
                    QJsonObject{{QStringLiteral("format"), QStringLiteral("path")}})
            });
            addSections(); addDryRun();
        }
    } else if (name.startsWith(QStringLiteral("history "))) {
        addCommon(); addHistory();
        if (name == QStringLiteral("history log")) {
            options.insert(QStringLiteral("--branch"), optionDef(QStringLiteral("string"),
                QStringLiteral("Полное имя ветки истории.")));
            options.insert(QStringLiteral("--uuid"), optionDef(QStringLiteral("string"),
                QStringLiteral("UUID устройства (вместе с позиционной секцией).")));
            posObj = positionalList(0, 1, QJsonArray{
                positionalDef(QStringLiteral("section"), false,
                    QStringLiteral("Секция конфигурации при использовании --uuid."),
                    QJsonObject{{QStringLiteral("enum"), sectionEnum}})
            });
            variants.append(variantDef(QJsonArray{}, QJsonArray{QStringLiteral("--branch")}));
            variants.append(variantDef(QJsonArray{QStringLiteral("section")}, QJsonArray{QStringLiteral("--uuid")}));
        } else if (name == QStringLiteral("history snapshot") || name == QStringLiteral("history restore")) {
            addDevice(); addRequest();
            if (name == QStringLiteral("history restore")) {
                options.insert(QStringLiteral("--commit"), optionDef(QStringLiteral("string"),
                    QStringLiteral("Хеш коммита истории для восстановления.")));
                addSections(); addDryRun();
                requiredOptions.append(QStringLiteral("--commit"));
            }
        } else {
            if (name == QStringLiteral("history show") || name == QStringLiteral("history restore") ||
                name == QStringLiteral("history export")) {
                options.insert(QStringLiteral("--commit"), optionDef(QStringLiteral("string"),
                    QStringLiteral("Хеш коммита истории.")));
            }
            if (name == QStringLiteral("history show") || name == QStringLiteral("history export")) {
                requiredOptions.append(QStringLiteral("--commit"));
            }
            if (name == QStringLiteral("history export")) {
                options.insert(QStringLiteral("--output"), optionDef(QStringLiteral("string"),
                    QStringLiteral("Файл для экспорта снимка конфигурации."),
                    QJsonObject{{QStringLiteral("format"), QStringLiteral("path")}}));
                requiredOptions.append(QStringLiteral("--output"));
            }
            if (name == QStringLiteral("history diff")) {
                options.insert(QStringLiteral("--from"), optionDef(QStringLiteral("string"),
                    QStringLiteral("Исходный коммит.")));
                options.insert(QStringLiteral("--to"), optionDef(QStringLiteral("string"),
                    QStringLiteral("Конечный коммит.")));
                requiredOptions.append(QStringLiteral("--from"));
                requiredOptions.append(QStringLiteral("--to"));
            }
        }
    } else {
        // version, commands, capabilities, ports
        addCommon();
    }

    result.insert(QStringLiteral("positionals"), posObj);
    result.insert(QStringLiteral("options"), options);
    if (!requiredOptions.isEmpty()) result.insert(QStringLiteral("required_options"), requiredOptions);
    if (!variants.isEmpty()) result.insert(QStringLiteral("variants"), variants);
    return result;
}

QJsonObject get(const QString &name) {
    QJsonObject schema = getBase(name);
    if (!schema.isEmpty() && name != QStringLiteral("envelope") && name != QStringLiteral("error")) {
        schema.insert(QStringLiteral("arguments"), argumentsFor(name));
    }
    return schema;
}

QStringList names() {
    return {QStringLiteral("envelope"), QStringLiteral("error"), QStringLiteral("version"), QStringLiteral("capabilities"),
            QStringLiteral("commands"), QStringLiteral("ports"), QStringLiteral("scan"), QStringLiteral("info"),
            QStringLiteral("can scan"), QStringLiteral("status"), QStringLiteral("faults"), QStringLiteral("diagnostics"),
            QStringLiteral("monitor"), QStringLiteral("config get"), QStringLiteral("config list"),
            QStringLiteral("config describe"), QStringLiteral("config set"), QStringLiteral("config backup"),
            QStringLiteral("config diff"), QStringLiteral("config restore"),
            QStringLiteral("history init"), QStringLiteral("history snapshot"), QStringLiteral("history devices"),
            QStringLiteral("history branches"), QStringLiteral("history log"), QStringLiteral("history show"),
            QStringLiteral("history diff"), QStringLiteral("history restore"), QStringLiteral("history verify"),
            QStringLiteral("history export")};
}

bool has(const QString &name) { return names().contains(name); }

QJsonArray commandList() {
    struct Cmd { const char *name; const char *summary; bool device; bool mutating; };
    static const Cmd cmds[] = {
        {"version", "Show CLI version and pinned upstream commit", false, false},
        {"help", "Show human-readable help", false, false},
        {"commands", "List commands with machine-readable metadata", false, false},
        {"capabilities", "List build capabilities", false, false},
        {"schema", "Return JSON Schema for envelopes and commands", false, false},
        {"ports", "List available serial ports", false, false},
        {"scan", "Scan serial ports for compatible controllers", false, false},
        {"info", "Read controller and firmware information", true, false},
        {"can scan", "Scan CAN bus through a serial port", true, false},
        {"status", "Read current controller values", true, false},
        {"faults", "Read current controller fault", true, false},
        {"diagnostics", "Aggregate device, status and fault report", true, false},
        {"monitor", "Stream controller telemetry as JSONL", true, false},
        {"config get", "Read one or all configuration parameters", true, false},
        {"config list", "List configuration parameters and metadata", true, false},
        {"config describe", "Describe one configuration parameter", true, false},
        {"config set", "Preview or apply configuration changes", true, true},
        {"config backup", "Save configuration sections to a backup file", true, false},
        {"config diff", "Compare device configuration with a backup", true, false},
        {"config restore", "Preview or restore configuration sections", true, true},
        {"history init", "Initialize local offline Git configuration history", false, false},
        {"history snapshot", "Commit BEFORE snapshots for all device sections", true, false},
        {"history devices", "List controllers recorded in local history", false, false},
        {"history branches", "List history branches per controller and section", false, false},
        {"history log", "Show commits of one history branch", false, false},
        {"history show", "Show one history commit with configuration", false, false},
        {"history diff", "Diff configuration between two history commits", false, false},
        {"history restore", "Preview or restore configuration from a history commit", true, true},
        {"history verify", "Verify history repository integrity and checksums", false, false},
        {"history export", "Export one history commit to a JSON file", false, false}
    };
    QJsonArray arr;
    for (const auto &c : cmds) {
        QJsonObject o;
        o.insert(QStringLiteral("name"), QString::fromLatin1(c.name));
        o.insert(QStringLiteral("summary"), QString::fromLatin1(c.summary));
        o.insert(QStringLiteral("requires_device"), c.device);
        o.insert(QStringLiteral("mutating"), c.mutating);
        arr.append(o);
    }
    return arr;
}

QJsonObject capabilities() {
    return obj({{QStringLiteral("features"), obj({
        {QStringLiteral("diagnostics"), true},
        {QStringLiteral("configuration_read"), true},
        {QStringLiteral("configuration_write"), true},
        {QStringLiteral("configuration_backup"), true},
        {QStringLiteral("can_forwarding"), true},
        {QStringLiteral("monitor"), true},
        {QStringLiteral("config_history"), true}
    })}});
}

QJsonObject versionInfo() {
    QJsonObject o;
    o.insert(QStringLiteral("name"), QStringLiteral("motor-cli"));
    o.insert(QStringLiteral("version"), QStringLiteral("0.1.0"));
#ifdef MOTOR_CLI_UPSTREAM_COMMIT
    o.insert(QStringLiteral("upstream_commit"), QStringLiteral(MOTOR_CLI_UPSTREAM_COMMIT));
#else
    o.insert(QStringLiteral("upstream_commit"), QJsonValue(QJsonValue::Null));
#endif
#ifdef Q_OS_WIN
    o.insert(QStringLiteral("platform"), QStringLiteral("windows-x64"));
#else
    o.insert(QStringLiteral("platform"), QStringLiteral("linux-x64"));
#endif
    return o;
}
}
