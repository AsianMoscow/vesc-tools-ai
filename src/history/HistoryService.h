#pragma once
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QString>
#include <QStringList>
#include "DeviceSession.h"

// Local, offline Git repository with one branch per controller UUID and
// configuration section: refs/heads/device/<uuid>/<section>.
class HistoryService {
public:
    struct SnapshotInput {
        QString uuid;
        QString section;
        QString firmwareVersion;
        QString hardwareName;
        QString xml;
        QJsonObject parameters;
        QString requestId;
        QString requestText;
        QString reason;
        QString action;
        QString phase; // BEFORE or AFTER
        QJsonArray changes;
        QString result;
        QString backupPath;
        QString parentCommit;
    };

    HistoryService();
    explicit HistoryService(const QString &rootPath);

    QString rootPath() const { return m_root; }
    static QString defaultRoot();

    void init() const;
    bool isInitialized() const;
    QString branchName(const QString &uuid, const QString &section) const;

    // Creates a commit on the branch and advances only that branch. Never rewrites history.
    QString snapshot(const SnapshotInput &in);
    bool branchExists(const QString &branch) const;
    QString branchHead(const QString &branch) const;
    QJsonObject lastSnapshot(const QString &uuid, const QString &section) const;
    QJsonObject lastRequest(const QString &uuid, const QString &section) const;

    QJsonArray branches() const;
    QJsonArray devices() const;
    QJsonObject log(const QString &branch, int limit = 50) const;
    QJsonObject show(const QString &commit) const;
    QJsonObject diff(const QString &fromCommit, const QString &toCommit) const;
    QString fileAt(const QString &commit, const QString &path, bool *ok = nullptr) const;
    QJsonObject verify() const;
    QString exportSnapshot(const QString &commit, const QString &outputFile) const;

    static QString formatCommitMessage(const SnapshotInput &in);

private:
    struct GitResult { int exitCode = -1; QByteArray out; QByteArray err; };
    GitResult git(const QStringList &args, const QByteArray &stdinData = QByteArray()) const;
    GitResult gitRequired(const QStringList &args, const QByteArray &stdinData = QByteArray()) const;
    QString writeBlob(const QByteArray &data) const;
    QString writeTree(const QMap<QString, QByteArray> &files) const;
    bool gitAvailable() const;

    QString m_root;
};
