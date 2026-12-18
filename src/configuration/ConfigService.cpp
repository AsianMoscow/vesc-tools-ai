#include "ConfigService.h"
#include "Error.h"
#include "Json.h"
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <cmath>
#include <limits>

static QString sectionConfigName(const QString &section) {
    if (section == QStringLiteral("motor")) return QStringLiteral("MCConfiguration");
    if (section == QStringLiteral("app")) return QStringLiteral("APPConfiguration");
    return QStringLiteral("CustomConfiguration");
}

ConfigService::ConfigService(DeviceSession *session, int timeoutMs)
    : m_session(session), m_timeoutMs(timeoutMs) {}

ConfigService::~ConfigService() = default;

QStringList ConfigService::allSections() {
    return {QStringLiteral("motor"), QStringLiteral("app"), QStringLiteral("custom")};
}

bool ConfigService::isValidSection(const QString &section) {
    return allSections().contains(section);
}

QString ConfigService::configName(const QString &section) { return sectionConfigName(section); }

bool ConfigService::hasCustom() const { return m_session->info().customConfigNum > 0; }

void ConfigService::loadResourceMetadata(const QString &resourcePath, const QString &tempName, ConfigParams &target) {
    if (!m_tempDir) m_tempDir = std::make_unique<QTemporaryDir>();
    if (!m_tempDir->isValid()) throw AppError(ErrorCode::InternalError, QStringLiteral("Could not create temporary directory"));
    QFile res(resourcePath);
    if (!res.exists()) {
        throw AppError(ErrorCode::UnsupportedFirmware,
                       QStringLiteral("No configuration metadata for firmware version %1").arg(m_session->info().firmwareVersion),
                       QJsonObject{{QStringLiteral("firmware_version"), m_session->info().firmwareVersion}});
    }
    if (!res.open(QIODevice::ReadOnly)) throw AppError(ErrorCode::InternalError, QStringLiteral("Could not read embedded configuration metadata"));
    QString path = m_tempDir->filePath(tempName);
    QFile out(path);
    if (!out.open(QIODevice::WriteOnly) || out.write(res.readAll()) < 0) {
        throw AppError(ErrorCode::InternalError, QStringLiteral("Could not materialize configuration metadata"));
    }
    out.close();
    if (!target.loadParamsXml(path)) {
        throw AppError(ErrorCode::InternalError, QStringLiteral("Could not parse configuration metadata: %1").arg(target.xmlStatus()));
    }
}

void ConfigService::ensureMetadata() {
    if (m_metadataLoaded) return;
    const DeviceInfo &info = m_session->info();
    if (info.major < 0 || info.minor < 0) {
        throw AppError(ErrorCode::InternalError, QStringLiteral("Firmware information is not available"));
    }
    if (info.uuid.isEmpty()) {
        throw AppError(ErrorCode::ProtocolError, QStringLiteral("Device did not report a UUID"));
    }
    QString ver = QStringLiteral("%1.%2").arg(info.major).arg(info.minor, 2, 10, QLatin1Char('0'));
    loadResourceMetadata(QStringLiteral(":/config/%1/parameters_mcconf.xml").arg(ver),
                         QStringLiteral("parameters_mcconf.xml"), m_mcMeta);
    loadResourceMetadata(QStringLiteral(":/config/%1/parameters_appconf.xml").arg(ver),
                         QStringLiteral("parameters_appconf.xml"), m_appMeta);
    m_customAvailable = false;
    if (info.customConfigNum > 0) {
        QByteArray compressed = m_session->fetchCustomParamsXmlCompressed(0, m_timeoutMs);
        if (!m_customMeta.loadCompressedParamsXml(compressed)) {
            throw AppError(ErrorCode::ProtocolError, QStringLiteral("Could not parse custom configuration metadata"));
        }
        m_customAvailable = true;
    }
    m_metadataLoaded = true;
}

ConfigParams &ConfigService::meta(const QString &section) {
    if (section == QStringLiteral("motor")) return m_mcMeta;
    if (section == QStringLiteral("app")) return m_appMeta;
    if (section == QStringLiteral("custom")) {
        if (!m_customAvailable) {
            throw AppError(ErrorCode::UnsupportedFirmware,
                           QStringLiteral("Custom configuration is not available on this device"),
                           QJsonObject{{QStringLiteral("section"), section}, {QStringLiteral("reason"), QStringLiteral("CUSTOM_CONFIG_UNAVAILABLE")}});
        }
        return m_customMeta;
    }
    throw AppError(ErrorCode::InvalidConfiguration, QStringLiteral("Unknown configuration section"),
                   QJsonObject{{QStringLiteral("section"), section}, {QStringLiteral("reason"), QStringLiteral("UNKNOWN_SECTION")}});
}

ConfigParams &ConfigService::live(const QString &section) {
    if (section == QStringLiteral("motor")) return m_liveMc;
    if (section == QStringLiteral("app")) return m_liveApp;
    if (section == QStringLiteral("custom")) return m_liveCustom;
    throw AppError(ErrorCode::InvalidConfiguration, QStringLiteral("Unknown configuration section"),
                   QJsonObject{{QStringLiteral("section"), section}, {QStringLiteral("reason"), QStringLiteral("UNKNOWN_SECTION")}});
}

void ConfigService::readSection(const QString &section) {
    ensureMetadata();
    if (section == QStringLiteral("motor")) {
        m_liveMc = m_mcMeta;
        m_session->commands()->setMcConfig(&m_liveMc);
        m_session->readMotorConfig(&m_liveMc, m_timeoutMs);
    } else if (section == QStringLiteral("app")) {
        m_liveApp = m_appMeta;
        m_session->commands()->setAppConfig(&m_liveApp);
        m_session->readAppConfig(&m_liveApp, m_timeoutMs);
    } else if (section == QStringLiteral("custom")) {
        if (!m_customAvailable) meta(section);
        m_liveCustom = m_customMeta;
        m_session->readCustomConfig(0, &m_liveCustom, m_timeoutMs);
    } else {
        meta(section);
    }
}

void ConfigService::writeSection(const QString &section, ConfigParams &expected) {
    if (section == QStringLiteral("motor")) {
        m_session->commands()->setMcConfig(&expected);
        try {
            m_session->writeMotorConfig(&expected, m_timeoutMs);
        } catch (...) {
            m_session->commands()->setMcConfig(&m_liveMc);
            throw;
        }
        m_session->commands()->setMcConfig(&m_liveMc);
    } else if (section == QStringLiteral("app")) {
        m_session->commands()->setAppConfig(&expected);
        try {
            m_session->writeAppConfig(&expected, m_timeoutMs);
        } catch (...) {
            m_session->commands()->setAppConfig(&m_liveApp);
            throw;
        }
        m_session->commands()->setAppConfig(&m_liveApp);
    } else if (section == QStringLiteral("custom")) {
        if (!m_customAvailable) meta(section);
        m_session->writeCustomConfig(0, &expected, m_timeoutMs);
    } else {
        meta(section);
    }
}

QString ConfigService::paramTypeName(CFG_T type) {
    switch (type) {
    case CFG_T_DOUBLE: return QStringLiteral("double");
    case CFG_T_INT: return QStringLiteral("int");
    case CFG_T_QSTRING: return QStringLiteral("string");
    case CFG_T_ENUM: return QStringLiteral("enum");
    case CFG_T_BOOL: return QStringLiteral("bool");
    case CFG_T_BITFIELD: return QStringLiteral("bitfield");
    default: return QStringLiteral("undefined");
    }
}

QString ConfigService::plainDescription(const QString &html) {
    static const QRegularExpression tags(QStringLiteral("<[^>]*>"));
    static const QRegularExpression spaces(QStringLiteral("\\s+"));
    QString text = html;
    text.replace(QStringLiteral("&nbsp;"), QStringLiteral(" "));
    text.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
    text.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
    text.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
    text.replace(QStringLiteral("&#39;"), QStringLiteral("'"));
    text.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
    text.remove(tags);
    text.replace(spaces, QStringLiteral(" "));
    return text.trimmed();
}

ConfigParam *ConfigService::param(const QString &section, const QString &name) {
    ConfigParams &m = meta(section);
    if (!m.hasParam(name)) return nullptr;
    ConfigParam *p = m.getParam(name);
    if (!p || p->type == CFG_T_UNDEFINED) return nullptr;
    return p;
}

[[noreturn]] void ConfigService::configError(const QString &message, const QString &reason, const QString &section,
                                             const QString &name, const QJsonValue &value) const {
    QJsonObject details;
    if (!section.isEmpty()) details.insert(QStringLiteral("section"), section);
    if (!name.isEmpty()) details.insert(QStringLiteral("name"), name);
    if (!value.isUndefined()) details.insert(QStringLiteral("value"), value);
    details.insert(QStringLiteral("reason"), reason);
    throw AppError(ErrorCode::InvalidConfiguration, message, details);
}

[[noreturn]] void ConfigService::validateTypeError(const ConfigParam &, const QString &section, const QString &name,
                                                   const QJsonValue &raw, const QString &reason) const {
    configError(QStringLiteral("Invalid configuration value"), reason, section, name, raw);
}

QJsonValue ConfigService::canonicalValue(ConfigParams &cfg, const QString &name) {
    ConfigParam *p = cfg.getParam(name);
    if (!p) return QJsonValue(QJsonValue::Null);
    switch (p->type) {
    case CFG_T_DOUBLE: return Json::finiteOrNull(p->valDouble);
    case CFG_T_INT: return QJsonValue(p->valInt);
    case CFG_T_BOOL: return QJsonValue(p->valInt != 0);
    case CFG_T_ENUM:
        if (!p->enumNames.isEmpty()) {
            if (p->valInt >= 0 && p->valInt < p->enumNames.size()) return QJsonValue(p->enumNames.at(p->valInt));
            return QJsonValue(p->valInt);
        }
        return QJsonValue(p->valInt);
    case CFG_T_QSTRING: return QJsonValue(p->valString);
    case CFG_T_BITFIELD: return QJsonValue(p->valInt);
    default: return QJsonValue(QJsonValue::Null);
    }
}

QJsonValue ConfigService::defaultValue(const QString &section, const QString &name) {
    ConfigParams &m = meta(section);
    if (!m.hasParam(name)) return QJsonValue(QJsonValue::Null);
    ConfigParam *p = m.getParam(name);
    if (!p || p->type == CFG_T_UNDEFINED) return QJsonValue(QJsonValue::Null);
    return canonicalValue(m, name);
}

QJsonObject ConfigService::changeJson(const QString &section, const QString &name, const QJsonValue &oldValue, const QJsonValue &newValue) {
    Q_UNUSED(section);
    QJsonObject o;
    o.insert(QStringLiteral("name"), name);
    o.insert(QStringLiteral("old"), oldValue);
    o.insert(QStringLiteral("new"), newValue);
    o.insert(QStringLiteral("type"), paramTypeName(meta(section).getParam(name)->type));
    return o;
}

QJsonObject ConfigService::getJson(const QString &section, const QString &name) {
    ConfigParams &cfg = live(section);
    ConfigParams &m = meta(section);
    if (!name.isEmpty()) {
        ConfigParam *p = param(section, name);
        if (!p) configError(QStringLiteral("Unknown configuration parameter"), QStringLiteral("UNKNOWN_PARAMETER"), section, name);
        QJsonObject o;
        o.insert(QStringLiteral("section"), section);
        o.insert(QStringLiteral("name"), name);
        o.insert(QStringLiteral("type"), paramTypeName(p->type));
        o.insert(QStringLiteral("value"), canonicalValue(cfg, name));
        return o;
    }
    QJsonObject params;
    for (const QString &n : m.getParamOrder()) {
        ConfigParam *p = m.getParam(n);
        if (!p || p->type == CFG_T_UNDEFINED) continue;
        QJsonObject e;
        e.insert(QStringLiteral("type"), paramTypeName(p->type));
        e.insert(QStringLiteral("value"), canonicalValue(cfg, n));
        params.insert(n, e);
    }
    QJsonObject o;
    o.insert(QStringLiteral("section"), section);
    o.insert(QStringLiteral("parameters"), params);
    return o;
}

QJsonObject ConfigService::listJson(const QString &section) {
    ConfigParams &m = meta(section);
    QJsonArray arr;
    for (const QString &n : m.getParamOrder()) {
        ConfigParam *p = m.getParam(n);
        if (!p || p->type == CFG_T_UNDEFINED) continue;
        QJsonObject e;
        e.insert(QStringLiteral("name"), n);
        e.insert(QStringLiteral("type"), paramTypeName(p->type));
        if (!p->suffix.isEmpty()) e.insert(QStringLiteral("unit"), p->suffix);
        if (p->type == CFG_T_DOUBLE) {
            e.insert(QStringLiteral("min"), Json::finiteOrNull(p->minDouble));
            e.insert(QStringLiteral("max"), Json::finiteOrNull(p->maxDouble));
        } else if (p->type == CFG_T_INT) {
            e.insert(QStringLiteral("min"), p->minInt);
            e.insert(QStringLiteral("max"), p->maxInt);
        }
        if ((p->type == CFG_T_ENUM || p->type == CFG_T_BITFIELD) && !p->enumNames.isEmpty()) {
            e.insert(QStringLiteral("enum"), QJsonArray::fromStringList(p->enumNames));
        }
        QString desc = plainDescription(p->description);
        if (!desc.isEmpty()) e.insert(QStringLiteral("description"), desc);
        e.insert(QStringLiteral("default"), defaultValue(section, n));
        arr.append(e);
    }
    QJsonObject o;
    o.insert(QStringLiteral("section"), section);
    o.insert(QStringLiteral("parameters"), arr);
    return o;
}

QJsonObject ConfigService::describeJson(const QString &section, const QString &name) {
    ConfigParam *p = param(section, name);
    if (!p) configError(QStringLiteral("Unknown configuration parameter"), QStringLiteral("UNKNOWN_PARAMETER"), section, name);
    QJsonObject o;
    o.insert(QStringLiteral("section"), section);
    o.insert(QStringLiteral("name"), name);
    o.insert(QStringLiteral("type"), paramTypeName(p->type));
    o.insert(QStringLiteral("unit"), p->suffix.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(p->suffix));
    if (p->type == CFG_T_DOUBLE) {
        o.insert(QStringLiteral("min"), Json::finiteOrNull(p->minDouble));
        o.insert(QStringLiteral("max"), Json::finiteOrNull(p->maxDouble));
    } else if (p->type == CFG_T_INT) {
        o.insert(QStringLiteral("min"), p->minInt);
        o.insert(QStringLiteral("max"), p->maxInt);
    } else {
        o.insert(QStringLiteral("min"), QJsonValue(QJsonValue::Null));
        o.insert(QStringLiteral("max"), QJsonValue(QJsonValue::Null));
    }
    if ((p->type == CFG_T_ENUM || p->type == CFG_T_BITFIELD) && !p->enumNames.isEmpty()) {
        o.insert(QStringLiteral("enum"), QJsonArray::fromStringList(p->enumNames));
    } else {
        o.insert(QStringLiteral("enum"), QJsonValue(QJsonValue::Null));
    }
    QString desc = plainDescription(p->description);
    o.insert(QStringLiteral("description"), desc.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(desc));
    o.insert(QStringLiteral("default"), defaultValue(section, name));
    return o;
}

QHash<QString, QJsonValue> ConfigService::snapshot(const QString &section, ConfigParams &cfg) {
    QHash<QString, QJsonValue> out;
    ConfigParams &m = meta(section);
    for (const QString &n : m.getParamOrder()) {
        ConfigParam *p = m.getParam(n);
        if (!p || p->type == CFG_T_UNDEFINED) continue;
        out.insert(n, canonicalValue(cfg, n));
    }
    return out;
}

bool ConfigService::valuesEqualForChange(ConfigParams &cfg, const QString &name, const QJsonValue &a, const QJsonValue &b) {
    ConfigParam *p = cfg.getParam(name);
    if (!p) return a == b;
    if (p->type == CFG_T_DOUBLE) {
        if (!a.isDouble() || !b.isDouble()) return a == b;
        double av = a.toDouble(), bv = b.toDouble();
        double tol = qMax(1e-9, 1e-9 * qMax(qAbs(av), qAbs(bv)));
        return std::abs(av - bv) <= tol;
    }
    return a == b;
}

QStringList ConfigService::diffParamNames(const QString &section, ConfigParams &expected, ConfigParams &actual, bool verifyTolerance) {
    QStringList out;
    ConfigParams &m = meta(section);
    Q_UNUSED(verifyTolerance);
    for (const QString &n : m.getParamOrder()) {
        ConfigParam *p = m.getParam(n);
        if (!p || p->type == CFG_T_UNDEFINED) continue;
        QJsonValue a = canonicalValue(expected, n);
        QJsonValue b = canonicalValue(actual, n);
        if (p->type == CFG_T_DOUBLE) {
            if (!a.isDouble() || !b.isDouble()) {
                if (a != b) out.append(n);
                continue;
            }
            double av = a.toDouble(), bv = b.toDouble();
            double tol = (p->vTx == VESC_TX_DOUBLE16) ? 0.01 : (1e-4 + 1e-5 * qMax(qAbs(av), qAbs(bv)));
            if (std::abs(av - bv) > tol) out.append(n);
        } else if (a != b) {
            out.append(n);
        }
    }
    return out;
}

void ConfigService::applyCanonicalValue(ConfigParams &cfg, const QString &name, const QJsonValue &value) {
    ConfigParam *p = cfg.getParam(name);
    if (!p) return;
    switch (p->type) {
    case CFG_T_DOUBLE: p->valDouble = value.toDouble(); break;
    case CFG_T_INT: p->valInt = value.toInt(); break;
    case CFG_T_BOOL: p->valInt = value.toBool() ? 1 : 0; break;
    case CFG_T_ENUM:
        if (value.isString()) {
            int idx = p->enumNames.indexOf(value.toString());
            p->valInt = idx >= 0 ? idx : 0;
        } else {
            p->valInt = value.toInt();
        }
        break;
    case CFG_T_QSTRING: p->valString = value.toString(); break;
    case CFG_T_BITFIELD: p->valInt = value.toInt(); break;
    default: break;
    }
}

QJsonValue ConfigService::validateCanonical(const QString &section, const QString &name, const QJsonValue &value) {
    ConfigParam *p = param(section, name);
    if (!p) configError(QStringLiteral("Unknown configuration parameter"), QStringLiteral("UNKNOWN_PARAMETER"), section, name, value);
    QString typeError = QStringLiteral("INVALID_TYPE");
    switch (p->type) {
    case CFG_T_DOUBLE: {
        if (!value.isDouble()) validateTypeError(*p, section, name, value, typeError);
        double v = value.toDouble();
        if (!std::isfinite(v)) validateTypeError(*p, section, name, value, typeError);
        if (v < p->minDouble || v > p->maxDouble) {
            QJsonObject details{{QStringLiteral("section"), section}, {QStringLiteral("name"), name},
                                {QStringLiteral("value"), value}, {QStringLiteral("min"), p->minDouble},
                                {QStringLiteral("max"), p->maxDouble}, {QStringLiteral("reason"), QStringLiteral("OUT_OF_RANGE")}};
            throw AppError(ErrorCode::InvalidConfiguration, QStringLiteral("Value is out of range"), details);
        }
        return QJsonValue(v);
    }
    case CFG_T_INT: {
        if (!value.isDouble()) validateTypeError(*p, section, name, value, typeError);
        double dv = value.toDouble();
        if (!std::isfinite(dv) || std::floor(dv) != dv || dv < double(std::numeric_limits<int>::min()) || dv > double(std::numeric_limits<int>::max()))
            validateTypeError(*p, section, name, value, typeError);
        int v = int(dv);
        if (v < p->minInt || v > p->maxInt) {
            QJsonObject details{{QStringLiteral("section"), section}, {QStringLiteral("name"), name},
                                {QStringLiteral("value"), value}, {QStringLiteral("min"), p->minInt},
                                {QStringLiteral("max"), p->maxInt}, {QStringLiteral("reason"), QStringLiteral("OUT_OF_RANGE")}};
            throw AppError(ErrorCode::InvalidConfiguration, QStringLiteral("Value is out of range"), details);
        }
        return QJsonValue(v);
    }
    case CFG_T_BOOL:
        if (!value.isBool()) validateTypeError(*p, section, name, value, typeError);
        return value;
    case CFG_T_ENUM: {
        if (value.isString()) {
            if (p->enumNames.isEmpty()) validateTypeError(*p, section, name, value, QStringLiteral("INVALID_ENUM"));
            int idx = p->enumNames.indexOf(value.toString());
            if (idx < 0) configError(QStringLiteral("Value is not a valid enum name"), QStringLiteral("INVALID_ENUM"), section, name, value);
            return value;
        }
        if (value.isDouble()) {
            double dv = value.toDouble();
            if (!std::isfinite(dv) || std::floor(dv) != dv) validateTypeError(*p, section, name, value, typeError);
            int idx = int(dv);
            if (idx < 0 || (!p->enumNames.isEmpty() && idx >= p->enumNames.size()))
                configError(QStringLiteral("Enum value is out of range"), QStringLiteral("OUT_OF_RANGE"), section, name, value);
            return p->enumNames.isEmpty() ? QJsonValue(idx) : QJsonValue(p->enumNames.at(idx));
        }
        validateTypeError(*p, section, name, value, typeError);
        break;
    }
    case CFG_T_QSTRING:
        if (!value.isString()) validateTypeError(*p, section, name, value, typeError);
        if (p->maxLen > 0 && value.toString().size() > p->maxLen) {
            QJsonObject details{{QStringLiteral("section"), section}, {QStringLiteral("name"), name},
                                {QStringLiteral("reason"), QStringLiteral("STRING_TOO_LONG")}, {QStringLiteral("max_length"), p->maxLen}};
            throw AppError(ErrorCode::InvalidConfiguration, QStringLiteral("String is too long"), details);
        }
        return value;
    case CFG_T_BITFIELD:
        if (!value.isDouble() || !std::isfinite(value.toDouble()) || std::floor(value.toDouble()) != value.toDouble())
            validateTypeError(*p, section, name, value, typeError);
        return QJsonValue(int(value.toDouble()));
    default:
        validateTypeError(*p, section, name, value, typeError);
    }
    validateTypeError(*p, section, name, value, typeError);
}

QJsonValue ConfigService::parseCliValue(const QString &section, const QString &name, const QString &text) {
    ConfigParam *p = param(section, name);
    if (!p) configError(QStringLiteral("Unknown configuration parameter"), QStringLiteral("UNKNOWN_PARAMETER"), section, name, QJsonValue(text));
    switch (p->type) {
    case CFG_T_DOUBLE: {
        bool ok = false;
        double v = text.trimmed().toDouble(&ok);
        if (!ok || !std::isfinite(v)) validateTypeError(*p, section, name, QJsonValue(text), QStringLiteral("INVALID_TYPE"));
        return validateCanonical(section, name, QJsonValue(v));
    }
    case CFG_T_INT: {
        bool ok = false;
        long long v = text.trimmed().toLongLong(&ok);
        if (!ok) validateTypeError(*p, section, name, QJsonValue(text), QStringLiteral("INVALID_TYPE"));
        return validateCanonical(section, name, QJsonValue(double(v)));
    }
    case CFG_T_BOOL: {
        if (text == QStringLiteral("true")) return QJsonValue(true);
        if (text == QStringLiteral("false")) return QJsonValue(false);
        validateTypeError(*p, section, name, QJsonValue(text), QStringLiteral("INVALID_TYPE"));
    }
    case CFG_T_ENUM: {
        bool ok = false;
        long long v = text.trimmed().toLongLong(&ok);
        if (ok) return validateCanonical(section, name, QJsonValue(double(v)));
        if (!p->enumNames.isEmpty()) {
            int idx = p->enumNames.indexOf(text);
            if (idx >= 0) return validateCanonical(section, name, QJsonValue(double(idx)));
        }
        configError(QStringLiteral("Value is not a valid enum name"), QStringLiteral("INVALID_ENUM"), section, name, QJsonValue(text));
    }
    case CFG_T_QSTRING:
        return validateCanonical(section, name, QJsonValue(text));
    case CFG_T_BITFIELD: {
        bool ok = false;
        long long v = text.trimmed().toLongLong(&ok);
        if (!ok) validateTypeError(*p, section, name, QJsonValue(text), QStringLiteral("INVALID_TYPE"));
        return validateCanonical(section, name, QJsonValue(double(v)));
    }
    default:
        validateTypeError(*p, section, name, QJsonValue(text), QStringLiteral("INVALID_TYPE"));
    }
    validateTypeError(*p, section, name, QJsonValue(text), QStringLiteral("INVALID_TYPE"));
}

QJsonValue ConfigService::parseJsonValue(const QString &section, const QString &name, const QJsonValue &value) {
    ConfigParam *p = param(section, name);
    if (!p) configError(QStringLiteral("Unknown configuration parameter"), QStringLiteral("UNKNOWN_PARAMETER"), section, name, value);
    switch (p->type) {
    case CFG_T_BOOL:
        if (!value.isBool()) validateTypeError(*p, section, name, value, QStringLiteral("INVALID_TYPE"));
        break;
    case CFG_T_QSTRING:
        if (!value.isString()) validateTypeError(*p, section, name, value, QStringLiteral("INVALID_TYPE"));
        break;
    case CFG_T_DOUBLE:
    case CFG_T_INT:
    case CFG_T_ENUM:
    case CFG_T_BITFIELD:
        if (!value.isDouble() && !(p->type == CFG_T_ENUM && value.isString()))
            validateTypeError(*p, section, name, value, QStringLiteral("INVALID_TYPE"));
        break;
    default:
        validateTypeError(*p, section, name, value, QStringLiteral("INVALID_TYPE"));
    }
    return validateCanonical(section, name, value);
}

QString ConfigService::xmlFor(const QString &section, ConfigParams &cfg) {
    QByteArray bytes;
    QXmlStreamWriter writer(&bytes);
    writer.setAutoFormatting(true);
    cfg.getXML(writer, configName(section));
    return QString::fromUtf8(bytes);
}

QStringList ConfigService::parameterNamesPresentInXml(const QString &xml) {
    QStringList names;
    QXmlStreamReader reader(xml);
    while (!reader.atEnd()) {
        reader.readNext();
        if (reader.isStartElement() && reader.name() != QStringLiteral("ConfigVersion")) {
            QString n = reader.name().toString();
            if (n != configName(QStringLiteral("motor")) && n != configName(QStringLiteral("app")) && n != configName(QStringLiteral("custom")))
                names.append(n);
        }
    }
    return names;
}

std::unique_ptr<ConfigParams> ConfigService::parseXmlForSection(const QString &section, const QString &xml) {
    QByteArray bytes = xml.toUtf8();
    QXmlStreamReader check(bytes);
    QString rootName;
    QMap<QString, QString> raw;
    while (!check.atEnd()) {
        check.readNext();
        if (check.isStartElement()) {
            if (rootName.isEmpty()) {
                rootName = check.name().toString();
            } else {
                QString n = check.name().toString();
                if (n == QStringLiteral("ConfigVersion")) {
                    check.skipCurrentElement();
                    continue;
                }
                if (raw.contains(n)) configError(QStringLiteral("Duplicate parameter in backup XML"), QStringLiteral("INVALID_XML"), section, n);
                raw.insert(n, check.readElementText());
            }
        }
    }
    if (check.hasError()) configError(QStringLiteral("Backup XML is malformed"), QStringLiteral("INVALID_XML"), section);
    if (rootName != configName(section)) configError(QStringLiteral("Backup XML root does not match section"), QStringLiteral("INVALID_XML"), section);
    if (raw.isEmpty()) configError(QStringLiteral("Backup section XML has no parameters"), QStringLiteral("INVALID_XML"), section);
    for (auto it = raw.constBegin(); it != raw.constEnd(); ++it) {
        const QString &name = it.key();
        ConfigParam *p = param(section, name);
        if (!p) configError(QStringLiteral("Unknown configuration parameter in backup XML"), QStringLiteral("UNKNOWN_PARAMETER"), section, name, QJsonValue(it.value()));
        const QString &text = it.value();
        bool ok = false;
        QJsonValue v;
        switch (p->type) {
        case CFG_T_DOUBLE: {
            double d = text.toDouble(&ok);
            if (!ok || !std::isfinite(d)) configError(QStringLiteral("Invalid numeric value in backup XML"), QStringLiteral("INVALID_TYPE"), section, name, QJsonValue(text));
            v = validateCanonical(section, name, QJsonValue(d));
            break;
        }
        case CFG_T_INT:
        case CFG_T_BITFIELD: {
            long long l = text.toLongLong(&ok);
            if (!ok) configError(QStringLiteral("Invalid integer value in backup XML"), QStringLiteral("INVALID_TYPE"), section, name, QJsonValue(text));
            v = validateCanonical(section, name, QJsonValue(double(l)));
            break;
        }
        case CFG_T_BOOL:
            if (text != QStringLiteral("0") && text != QStringLiteral("1"))
                configError(QStringLiteral("Invalid boolean value in backup XML"), QStringLiteral("INVALID_TYPE"), section, name, QJsonValue(text));
            v = QJsonValue(text == QStringLiteral("1"));
            break;
        case CFG_T_ENUM: {
            long long l = text.toLongLong(&ok);
            if (!ok) configError(QStringLiteral("Invalid enum value in backup XML"), QStringLiteral("INVALID_TYPE"), section, name, QJsonValue(text));
            v = validateCanonical(section, name, QJsonValue(double(l)));
            break;
        }
        case CFG_T_QSTRING:
            v = validateCanonical(section, name, QJsonValue(text));
            break;
        default:
            configError(QStringLiteral("Unsupported parameter type in backup XML"), QStringLiteral("INVALID_TYPE"), section, name);
        }
        Q_UNUSED(v);
    }
    auto cfg = std::make_unique<ConfigParams>();
    *cfg = meta(section);
    QXmlStreamReader reader(bytes);
    if (!cfg->setXML(reader, configName(section))) {
        configError(QStringLiteral("Backup XML does not match section metadata"), QStringLiteral("INVALID_XML"), section);
    }
    return cfg;
}

QString ConfigService::dataDir() {
    QString base = qEnvironmentVariable("LOCALAPPDATA");
    if (base.isEmpty()) {
        base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
        if (base.isEmpty()) base = QDir::homePath() + QStringLiteral("/.local/share");
    }
    return QDir(base).absoluteFilePath(QStringLiteral("vesc-tools-ai"));
}

QString ConfigService::backupDir() { return QDir(dataDir()).filePath(QStringLiteral("backups")); }
QString ConfigService::logDir() { return QDir(dataDir()).filePath(QStringLiteral("logs")); }

QJsonObject ConfigService::buildBackupObject(const QMap<QString, QString> &xmlBySection, const DeviceInfo &info) const {
    QJsonObject device;
    device.insert(QStringLiteral("uuid"), info.uuid);
    device.insert(QStringLiteral("firmware_version"), info.firmwareVersion);
    device.insert(QStringLiteral("hardware_name"), info.hardwareName);
    QJsonObject sections;
    for (auto it = xmlBySection.constBegin(); it != xmlBySection.constEnd(); ++it) {
        QJsonObject s;
        s.insert(QStringLiteral("xml"), it.value());
        s.insert(QStringLiteral("sha256"), QString::fromLatin1(
            QCryptographicHash::hash(it.value().toUtf8(), QCryptographicHash::Sha256).toHex()));
        sections.insert(it.key(), s);
    }
    QJsonObject root;
    root.insert(QStringLiteral("format"), QStringLiteral("vesc-tools-ai-backup"));
    root.insert(QStringLiteral("format_version"), 1);
    root.insert(QStringLiteral("created_at"), Json::timestampUtc());
    root.insert(QStringLiteral("device"), device);
    root.insert(QStringLiteral("sections"), sections);
    return root;
}

bool ConfigService::writeBackupFile(const QString &path, const QJsonObject &root, QString *error) const {
    QFileInfo fi(path);
    QDir dir = fi.absoluteDir();
    if (!dir.exists() && !QDir().mkpath(dir.absolutePath())) {
        if (error) *error = QStringLiteral("Could not create directory %1").arg(dir.absolutePath());
        return false;
    }
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error) *error = file.errorString();
        return false;
    }
    QByteArray data = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (file.write(data) != data.size()) {
        if (error) *error = file.errorString();
        return false;
    }
    file.close();
    return true;
}

QString ConfigService::writeAutoBackup(const BackupData &data) {
    QDir().mkpath(backupDir());
    QString uuid = data.device.value(QStringLiteral("uuid")).toString();
    uuid.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9]")), QString());
    QString ts = QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMddTHHmmssZ"));
    QString filePath = QDir(backupDir()).filePath(QStringLiteral("%1-%2.json").arg(ts, uuid));
    int suffix = 1;
    while (QFileInfo::exists(filePath)) {
        filePath = QDir(backupDir()).filePath(QStringLiteral("%1-%2-%3.json").arg(ts, uuid).arg(suffix++));
    }
    QString err;
    if (!writeBackupFile(filePath, data.root, &err)) {
        throw AppError(ErrorCode::InternalError, QStringLiteral("Could not create automatic backup: %1").arg(err),
                       QJsonObject{{QStringLiteral("path"), filePath}});
    }
    // Safety: verify that the backup written to disk is readable and passes checksum validation.
    try {
        loadBackupFile(filePath);
    } catch (const AppError &e) {
        throw AppError(ErrorCode::InternalError, QStringLiteral("Automatic backup verification failed: %1").arg(e.message()),
                       QJsonObject{{QStringLiteral("path"), filePath}});
    }
    return filePath;
}

BackupData ConfigService::loadBackupFile(const QString &path) const {
    QFile file(path);
    if (!file.exists()) {
        throw AppError(ErrorCode::InvalidArgument, QStringLiteral("Backup file not found"),
                       QJsonObject{{QStringLiteral("file"), path}, {QStringLiteral("reason"), QStringLiteral("FILE_NOT_FOUND")}});
    }
    if (!file.open(QIODevice::ReadOnly)) {
        throw AppError(ErrorCode::InvalidArgument, QStringLiteral("Could not read backup file: %1").arg(file.errorString()),
                       QJsonObject{{QStringLiteral("file"), path}, {QStringLiteral("reason"), QStringLiteral("FILE_READ_ERROR")}});
    }
    QByteArray bytes = file.readAll();
    file.close();
    QJsonParseError pe{};
    QJsonDocument doc = QJsonDocument::fromJson(bytes, &pe);
    auto fail = [&](const QString &reason, const QString &message) -> void {
        throw AppError(ErrorCode::InvalidConfiguration, message,
                       QJsonObject{{QStringLiteral("file"), path}, {QStringLiteral("reason"), reason}});
    };
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) fail(QStringLiteral("INVALID_BACKUP"), QStringLiteral("Backup file is not valid JSON"));
    QJsonObject root = doc.object();
    if (root.value(QStringLiteral("format")).toString() != QStringLiteral("vesc-tools-ai-backup"))
        fail(QStringLiteral("INVALID_BACKUP_FORMAT"), QStringLiteral("Unsupported backup format"));
    if (!root.value(QStringLiteral("format_version")).isDouble() || root.value(QStringLiteral("format_version")).toInt() != 1)
        fail(QStringLiteral("UNSUPPORTED_BACKUP_VERSION"), QStringLiteral("Unsupported backup format version"));
    if (!root.value(QStringLiteral("created_at")).isString())
        fail(QStringLiteral("INVALID_BACKUP"), QStringLiteral("Backup is missing created_at"));
    if (!root.value(QStringLiteral("device")).isObject())
        fail(QStringLiteral("INVALID_BACKUP_DEVICE"), QStringLiteral("Backup is missing device metadata"));
    QJsonObject device = root.value(QStringLiteral("device")).toObject();
    for (const QString &k : {QStringLiteral("uuid"), QStringLiteral("firmware_version"), QStringLiteral("hardware_name")}) {
        if (!device.value(k).isString() || device.value(k).toString().isEmpty())
            fail(QStringLiteral("INVALID_BACKUP_DEVICE"), QStringLiteral("Backup device metadata is incomplete"));
    }
    if (!root.value(QStringLiteral("sections")).isObject())
        fail(QStringLiteral("INVALID_BACKUP"), QStringLiteral("Backup is missing sections"));
    QJsonObject sections = root.value(QStringLiteral("sections")).toObject();
    if (sections.isEmpty()) fail(QStringLiteral("INVALID_BACKUP"), QStringLiteral("Backup has no sections"));
    BackupData out;
    out.root = root;
    out.device = device;
    for (auto it = sections.constBegin(); it != sections.constEnd(); ++it) {
        const QString &sec = it.key();
        if (!isValidSection(sec)) fail(QStringLiteral("UNKNOWN_SECTION"), QStringLiteral("Backup contains an unknown section"));
        if (!it.value().isObject()) fail(QStringLiteral("INVALID_BACKUP"), QStringLiteral("Backup section is not an object"));
        QJsonObject s = it.value().toObject();
        if (!s.value(QStringLiteral("xml")).isString() || !s.value(QStringLiteral("sha256")).isString())
            fail(QStringLiteral("INVALID_BACKUP"), QStringLiteral("Backup section is missing xml or sha256"));
        QString xml = s.value(QStringLiteral("xml")).toString();
        QString actual = QString::fromLatin1(QCryptographicHash::hash(xml.toUtf8(), QCryptographicHash::Sha256).toHex());
        if (actual.compare(s.value(QStringLiteral("sha256")).toString(), Qt::CaseInsensitive) != 0)
            fail(QStringLiteral("CHECKSUM_MISMATCH"), QStringLiteral("Backup section checksum mismatch"));
        out.xmlBySection.insert(sec, xml);
        out.sections.append(sec);
    }
    return out;
}

QString ConfigService::appendJournal(const QJsonObject &entry) const {
    QDir().mkpath(logDir());
    QString path = QDir(logDir()).filePath(QStringLiteral("changes.jsonl"));
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append)) {
        throw AppError(ErrorCode::InternalError, QStringLiteral("Could not write changes journal: %1").arg(file.errorString()),
                       QJsonObject{{QStringLiteral("path"), path}});
    }
    file.write(QJsonDocument(entry).toJson(QJsonDocument::Compact));
    file.write("\n");
    file.close();
    return path;
}
