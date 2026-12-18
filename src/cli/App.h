#pragma once
#include <QStringList>
#include "DeviceSession.h"

class App {
public:
    int run(const QStringList &args);

private:
public:
    struct Options {
        bool compact = false;
        bool verbose = false;
        bool help = false;
        bool versionFlag = false;
        bool hasPort = false;
        QString port;
        bool hasCanId = false;
        int canId = -1;
        int timeoutMs = 2000;
        bool hasFields = false;
        QString fields;
        bool hasInterval = false;
        int intervalMs = 100;
        bool hasDuration = false;
        double durationSec = 0.0;
        bool hasCount = false;
        int count = 0;
        bool hasOutput = false;
        QString output;
        bool hasParamsFile = false;
        QString paramsFile;
        bool dryRun = false;
        bool apply = false;
        bool hasSections = false;
        QStringList sections;
        QStringList positionals;
        QStringList usedOptions;
    };

    std::unique_ptr<DeviceSession> connectDevice(const Options &opts);
    int dispatch(const Options &opts);
    int runMonitor(DeviceSession &session, const Options &opts);
    int runConfig(const QString &sub, const Options &opts, const QStringList &args);
    int runHelp(const QStringList &args) const;
    void warn(const QString &message) const;
    void printJson(const QJsonObject &obj) const;
    void printText(const QString &text) const;

    Options m_opts;
    QString m_commandForErrors;
};
