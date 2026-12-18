#pragma once
#include <QHash>
#include <QJsonObject>
#include <QJsonValue>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <memory>
#include "configparams.h"
#include "DeviceSession.h"

struct BackupData {
    QJsonObject root;
    QJsonObject device;
    QMap<QString, QString> xmlBySection;
    QStringList sections;
};

class ConfigService {
public:
    ConfigService(DeviceSession *session, int timeoutMs);
    ~ConfigService();

    void ensureMetadata();
    bool hasCustom() const;

    ConfigParams &meta(const QString &section);
    ConfigParams &live(const QString &section);
    void readSection(const QString &section);
    void writeSection(const QString &section, ConfigParams &expected);

    static QStringList allSections();
    static bool isValidSection(const QString &section);
    static QString configName(const QString &section);
    static QString paramTypeName(CFG_T type);
    static QString plainDescription(const QString &html);

    QJsonValue canonicalValue(ConfigParams &cfg, const QString &name);
    QJsonValue defaultValue(const QString &section, const QString &name);
    QJsonObject getJson(const QString &section, const QString &name = QString());
    QJsonObject listJson(const QString &section);
    QJsonObject describeJson(const QString &section, const QString &name);
    QJsonObject changeJson(const QString &section, const QString &name, const QJsonValue &oldValue, const QJsonValue &newValue);
    QHash<QString, QJsonValue> snapshot(const QString &section, ConfigParams &cfg);
    QStringList diffParamNames(const QString &section, ConfigParams &expected, ConfigParams &actual, bool verifyTolerance);
    QStringList parameterNamesPresentInXml(const QString &xml);

    QJsonValue parseCliValue(const QString &section, const QString &name, const QString &text);
    QJsonValue parseJsonValue(const QString &section, const QString &name, const QJsonValue &value);
    QJsonValue validateCanonical(const QString &section, const QString &name, const QJsonValue &value);
    void applyCanonicalValue(ConfigParams &cfg, const QString &name, const QJsonValue &value);

    QString xmlFor(const QString &section, ConfigParams &cfg);
    std::unique_ptr<ConfigParams> parseXmlForSection(const QString &section, const QString &xml);
    bool valuesEqualForChange(ConfigParams &cfg, const QString &name, const QJsonValue &a, const QJsonValue &b);

    static QString dataDir();
    static QString backupDir();
    static QString logDir();
    QString writeAutoBackup(const BackupData &data);
    bool writeBackupFile(const QString &path, const QJsonObject &root, QString *error) const;
    BackupData loadBackupFile(const QString &path) const;
    QJsonObject buildBackupObject(const QMap<QString, QString> &xmlBySection, const DeviceInfo &info) const;
    QString appendJournal(const QJsonObject &entry) const;

private:
    void loadResourceMetadata(const QString &resourcePath, const QString &tempName, ConfigParams &target);
    ConfigParam *param(const QString &section, const QString &name);
    [[noreturn]] void configError(const QString &message, const QString &reason, const QString &section = QString(),
                                  const QString &name = QString(), const QJsonValue &value = QJsonValue()) const;
    [[noreturn]] void validateTypeError(const ConfigParam &p, const QString &section, const QString &name,
                                        const QJsonValue &raw, const QString &reason) const;

    DeviceSession *m_session;
    int m_timeoutMs;
    bool m_metadataLoaded = false;
    bool m_customAvailable = false;
    ConfigParams m_mcMeta;
    ConfigParams m_appMeta;
    ConfigParams m_customMeta;
    ConfigParams m_liveMc;
    ConfigParams m_liveApp;
    ConfigParams m_liveCustom;
    std::unique_ptr<QTemporaryDir> m_tempDir;
};
