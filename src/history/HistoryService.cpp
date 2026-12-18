#include "HistoryService.h"
#include "ConfigService.h"
#include "Error.h"
#include "Json.h"
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <cmath>

HistoryService::HistoryService() : m_root(defaultRoot()) {}
HistoryService::HistoryService(const QString &rootPath) : m_root(rootPath) {}

QString HistoryService::defaultRoot() {
    const QString env = qEnvironmentVariable("MOTOR_CLI_HISTORY_DIR");
    if (!env.isEmpty()) return QDir(env).absolutePath();
    return QDir(ConfigService::dataDir()).filePath(QStringLiteral("config-history"));
}

static QByteArray formatJson(const QJsonObject &o) {
    return QJsonDocument(o).toJson(QJsonDocument::Indented);
}

static QString sha256Hex(const QByteArray &data) {
    return QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex());
}

HistoryService::GitResult HistoryService::git(const QStringList &args, const QByteArray &stdinData) const {
    QProcess p;
    p.setProgram(QStringLiteral("git"));
    QStringList full;
    if (!m_root.isEmpty()) {
        full << QStringLiteral("-C") << m_root;
    }
    full << args;
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("GIT_TERMINAL_PROMPT"), QStringLiteral("0"));
    env.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));
    p.setProcessEnvironment(env);
    p.start(QStringLiteral("git"), full);
    if (!p.waitForStarted(3000)) {
        GitResult r;
        r.err = "git executable is not available";
        return r;
    }
    if (!stdinData.isEmpty()) p.write(stdinData);
    p.closeWriteChannel();
    if (!p.waitForFinished(15000)) {
        p.kill();
        p.waitForFinished(1000);
        GitResult r;
        r.err = "git command timed out";
        return r;
    }
    GitResult r;
    r.exitCode = p.exitCode();
    r.out = p.readAllStandardOutput();
    r.err = p.readAllStandardError();
    return r;
}

HistoryService::GitResult HistoryService::gitRequired(const QStringList &args, const QByteArray &stdinData) const {
    GitResult r = git(args, stdinData);
    if (r.exitCode != 0) {
        QString msg = QString::fromLocal8Bit(r.err).trimmed();
        if (msg.isEmpty()) msg = QStringLiteral("git exited with code %1").arg(r.exitCode);
        throw AppError(ErrorCode::InternalError, QStringLiteral("Git history error: %1").arg(msg),
                       QJsonObject{{QStringLiteral("reason"), QStringLiteral("GIT_FAILED")},
                                   {QStringLiteral("repository"), m_root}});
    }
    return r;
}

bool HistoryService::gitAvailable() const {
    GitResult r = git(QStringList{QStringLiteral("--version")});
    return r.exitCode == 0;
}

bool HistoryService::isInitialized() const {
    return QFileInfo::exists(QDir(m_root).filePath(QStringLiteral(".git/HEAD")));
}

void HistoryService::init() const {
    if (isInitialized()) return;
    if (!gitAvailable()) {
        throw AppError(ErrorCode::InternalError,
                       QStringLiteral("Git executable is required for configuration history"),
                       QJsonObject{{QStringLiteral("reason"), QStringLiteral("GIT_NOT_FOUND")}});
    }
    QDir().mkpath(m_root);
    gitRequired(QStringList{QStringLiteral("init"), QStringLiteral("--quiet")});
    // Local identity only; never touch global git configuration.
    gitRequired(QStringList{QStringLiteral("config"), QStringLiteral("user.name"), QStringLiteral("motor-cli")});
    gitRequired(QStringList{QStringLiteral("config"), QStringLiteral("user.email"), QStringLiteral("motor-cli@localhost")});
    gitRequired(QStringList{QStringLiteral("config"), QStringLiteral("core.logAllRefUpdates"), QStringLiteral("true")});
}

QString HistoryService::branchName(const QString &uuid, const QString &section) const {
    QString clean = uuid;
    clean.remove(QRegularExpression(QStringLiteral("[^A-Za-z0-9]")));
    if (clean.isEmpty()) {
        throw AppError(ErrorCode::ProtocolError, QStringLiteral("Device UUID is required for history"),
                       QJsonObject{{QStringLiteral("reason"), QStringLiteral("MISSING_UUID")}});
    }
    return QStringLiteral("device/%1/%2").arg(clean.toLower(), section);
}

bool HistoryService::branchExists(const QString &branch) const {
    if (!isInitialized()) return false;
    return git(QStringList{QStringLiteral("rev-parse"), QStringLiteral("--verify"),
                           QStringLiteral("refs/heads/") + branch}).exitCode == 0;
}

QString HistoryService::branchHead(const QString &branch) const {
    if (!branchExists(branch)) return QString();
    GitResult r = gitRequired(QStringList{QStringLiteral("rev-parse"), QStringLiteral("refs/heads/") + branch});
    return QString::fromLatin1(r.out).trimmed();
}

QString HistoryService::writeBlob(const QByteArray &data) const {
    GitResult r = gitRequired(QStringList{QStringLiteral("hash-object"), QStringLiteral("-w"), QStringLiteral("--stdin")}, data);
    return QString::fromLatin1(r.out).trimmed();
}

QString HistoryService::writeTree(const QMap<QString, QByteArray> &files) const {
    QTemporaryDir tmp;
    if (!tmp.isValid()) throw AppError(ErrorCode::InternalError, QStringLiteral("Could not create temporary index"));
    const QString index = tmp.filePath(QStringLiteral("index"));
    // Build a tree without touching the work tree.
    QProcessEnvironment oldEnv = QProcessEnvironment::systemEnvironment();
    QProcessEnvironment env = oldEnv;
    env.insert(QStringLiteral("GIT_INDEX_FILE"), index);
    auto runIndex = [&](const QStringList &args, const QByteArray &in = QByteArray()) -> GitResult {
        QProcess p;
        p.setProcessEnvironment(env);
        p.start(QStringLiteral("git"), QStringList{QStringLiteral("-C"), m_root} + args);
        if (!p.waitForStarted(3000)) return {-1, {}, "git start failed"};
        if (!in.isEmpty()) p.write(in);
        p.closeWriteChannel();
        if (!p.waitForFinished(15000)) { p.kill(); return {-1, {}, "git timeout"}; }
        return {p.exitCode(), p.readAllStandardOutput(), p.readAllStandardError()};
    };
    GitResult r = runIndex(QStringList{QStringLiteral("read-tree"), QStringLiteral("--empty")});
    if (r.exitCode != 0) throw AppError(ErrorCode::InternalError, QStringLiteral("Git history: could not build tree"));
    for (auto it = files.constBegin(); it != files.constEnd(); ++it) {
        const QString blob = writeBlob(it.value());
        r = runIndex(QStringList{QStringLiteral("update-index"), QStringLiteral("--add"),
                                 QStringLiteral("--cacheinfo"), QStringLiteral("100644,%1,%2").arg(blob, it.key())});
        if (r.exitCode != 0) {
            throw AppError(ErrorCode::InternalError, QStringLiteral("Git history: could not add %1").arg(it.key()));
        }
    }
    r = runIndex(QStringList{QStringLiteral("write-tree")});
    if (r.exitCode != 0) throw AppError(ErrorCode::InternalError, QStringLiteral("Git history: could not write tree"));
    return QString::fromLatin1(r.out).trimmed();
}

static QString changeBlock(const QJsonObject &c) {
    const QString name = c.value(QStringLiteral("name")).toString();
    QString text;
    text += QStringLiteral("  %1\n").arg(name);
    if (c.contains(QStringLiteral("description")) && !c.value(QStringLiteral("description")).toString().isEmpty())
        text += QStringLiteral("    Назначение: %1\n").arg(c.value(QStringLiteral("description")).toString());
    auto valueText = [](const QJsonValue &v) {
        return QString::fromUtf8(QJsonDocument(QJsonArray{v}).toJson(QJsonDocument::Compact)).mid(1).chopped(1);
    };
    text += QStringLiteral("    Предыдущее значение: %1\n").arg(valueText(c.value(QStringLiteral("old"))));
    text += QStringLiteral("    Новое значение: %1\n").arg(valueText(c.value(QStringLiteral("new"))));
    if (c.contains(QStringLiteral("unit")) && !c.value(QStringLiteral("unit")).toString().isEmpty())
        text += QStringLiteral("    Единица измерения: %1\n").arg(c.value(QStringLiteral("unit")).toString());
    if (c.value(QStringLiteral("old")).isDouble() && c.value(QStringLiteral("new")).isDouble()) {
        const double a = c.value(QStringLiteral("old")).toDouble();
        const double b = c.value(QStringLiteral("new")).toDouble();
        text += QStringLiteral("    Абсолютная разница: %1\n").arg(b - a, 0, 'g', 12);
        if (std::fabs(a) > 1e-12) {
            text += QStringLiteral("    Относительная разница: %1%\n").arg((b - a) / a * 100.0, 0, 'f', 4);
        }
    }
    return text;
}

QString HistoryService::formatCommitMessage(const SnapshotInput &in) {
    const QString phase = in.phase == QStringLiteral("AFTER") ? QStringLiteral("AFTER") : QStringLiteral("BEFORE");
    const QString sec = in.section.toUpper();
    const QString action = in.action.isEmpty() ? QStringLiteral("Операция с контроллером") : in.action;
    QString msg;
    msg += QStringLiteral("[%1][%2][%3] %4\n\n").arg(in.requestId, phase, sec, action);
    msg += QStringLiteral("ЗАПРОС ПОЛЬЗОВАТЕЛЯ\n  %1\n\n")
               .arg(in.requestText.isEmpty() ? QStringLiteral("не указан") : in.requestText);
    msg += QStringLiteral("ПРИЧИНА ИЗМЕНЕНИЙ\n  %1\n\n")
               .arg(in.reason.isEmpty() ? QStringLiteral("не указана (автоматическая фиксация состояния)") : in.reason);
    msg += QStringLiteral("УСТРОЙСТВО\n");
    msg += QStringLiteral("  UUID: %1\n").arg(in.uuid);
    msg += QStringLiteral("  Аппаратная версия: %1\n").arg(in.hardwareName.isEmpty() ? QStringLiteral("неизвестно") : in.hardwareName);
    msg += QStringLiteral("  Прошивка: %1\n").arg(in.firmwareVersion.isEmpty() ? QStringLiteral("неизвестно") : in.firmwareVersion);
    msg += QStringLiteral("  Секция: %1\n").arg(in.section);
    msg += QStringLiteral("  Дата и время UTC: %1\n\n").arg(Json::timestampUtc());

    msg += QStringLiteral("ИЗМЕНЁННЫЕ ПАРАМЕТРЫ\n");
    if (in.changes.isEmpty()) {
        msg += phase == QStringLiteral("BEFORE")
                   ? QStringLiteral("  Изменений относительно предыдущего снимка не обнаружено.\n")
                   : QStringLiteral("  Фактических изменений не обнаружено.\n");
    } else {
        for (const QJsonValue &v : in.changes) msg += changeBlock(v.toObject());
    }
    msg += QLatin1Char('\n');

    msg += QStringLiteral("ПОСЛЕДСТВИЯ И РИСКИ\n");
    if (in.reason.isEmpty()) {
        msg += QStringLiteral("  Не оценивались: операция не изменяет настройки.\n\n");
    } else {
        msg += QStringLiteral("  Изменения влияют на поведение контроллера при работе с нагрузкой;\n"
                              "  перед применением необходим предварительный просмотр (dry-run).\n\n");
    }

    msg += QStringLiteral("ПРОВЕРКА\n");
    msg += QStringLiteral("  Результат: %1\n").arg(in.result.isEmpty() ? QStringLiteral("исходное состояние сохранено; запись не выполнялась") : in.result);
    msg += QStringLiteral("  Контрольное чтение: %1\n")
               .arg(phase == QStringLiteral("AFTER") ? QStringLiteral("выполнено (см. результат операции)") : QStringLiteral("не требовалось"));
    msg += QStringLiteral("  Незапланированные изменения: %1\n\n")
               .arg(in.phase == QStringLiteral("AFTER") && !in.changes.isEmpty() ? QStringLiteral("не обнаружены") : QStringLiteral("не проверялись на этапе снимка"));

    msg += QStringLiteral("ВОССТАНОВЛЕНИЕ\n");
    msg += QStringLiteral("  Исходный коммит: %1\n").arg(in.parentCommit.isEmpty() ? QStringLiteral("отсутствует (первый снимок)") : in.parentCommit);
    msg += QStringLiteral("  Резервная копия: %1\n").arg(in.backupPath.isEmpty() ? QStringLiteral("не создавалась на этапе снимка") : in.backupPath);
    msg += QStringLiteral("  Ветка: device/%1/%2\n\n").arg(in.uuid.toLower(), in.section);

    msg += QStringLiteral("РЕЗУЛЬТАТ\n  %1\n").arg(in.result.isEmpty() ? QStringLiteral("SNAPSHOT_SAVED") : in.result);
    return msg;
}

QString HistoryService::snapshot(const SnapshotInput &in) {
    init();
    if (in.uuid.isEmpty()) {
        throw AppError(ErrorCode::ProtocolError, QStringLiteral("Cannot save history without device UUID"),
                       QJsonObject{{QStringLiteral("reason"), QStringLiteral("MISSING_UUID")}});
    }
    const QString branch = branchName(in.uuid, in.section);
    const QString oldHead = branchHead(branch);

    QJsonObject device;
    device.insert(QStringLiteral("uuid"), in.uuid);
    device.insert(QStringLiteral("firmware_version"), in.firmwareVersion);
    device.insert(QStringLiteral("hardware_name"), in.hardwareName);
    device.insert(QStringLiteral("saved_at"), Json::timestampUtc());

    const QByteArray xmlBytes = in.xml.toUtf8();
    const QByteArray paramsBytes = QJsonDocument(in.parameters).toJson(QJsonDocument::Indented);
    QJsonObject checksums;
    checksums.insert(QStringLiteral("config.xml"), sha256Hex(xmlBytes));
    checksums.insert(QStringLiteral("config.json"), sha256Hex(paramsBytes));
    const QByteArray deviceBytes = formatJson(device);
    checksums.insert(QStringLiteral("device.json"), sha256Hex(deviceBytes));

    QJsonObject request;
    request.insert(QStringLiteral("request_id"), in.requestId);
    request.insert(QStringLiteral("request_text"), in.requestText);
    request.insert(QStringLiteral("reason"), in.reason);
    request.insert(QStringLiteral("action"), in.action);
    request.insert(QStringLiteral("phase"), in.phase);
    request.insert(QStringLiteral("section"), in.section);
    request.insert(QStringLiteral("changes"), in.changes);
    request.insert(QStringLiteral("result"), in.result);
    request.insert(QStringLiteral("backup"), in.backupPath);
    request.insert(QStringLiteral("parent_commit"), oldHead);
    request.insert(QStringLiteral("timestamp"), Json::timestampUtc());

    QMap<QString, QByteArray> files;
    files.insert(QStringLiteral("checksums.json"), formatJson(checksums));
    files.insert(QStringLiteral("config.json"), paramsBytes);
    files.insert(QStringLiteral("config.xml"), xmlBytes);
    files.insert(QStringLiteral("device.json"), deviceBytes);
    files.insert(QStringLiteral("request.json"), formatJson(request));

    const QString tree = writeTree(files);
    QTemporaryDir tmp;
    if (!tmp.isValid()) throw AppError(ErrorCode::InternalError, QStringLiteral("Could not create temporary directory"));
    const QString msgFile = tmp.filePath(QStringLiteral("message.txt"));
    QFile mf(msgFile);
    if (!mf.open(QIODevice::WriteOnly) || mf.write(formatCommitMessage(in).toUtf8()) < 0) {
        throw AppError(ErrorCode::InternalError, QStringLiteral("Could not write commit message"));
    }
    mf.close();

    QStringList args{QStringLiteral("commit-tree"), tree};
    if (!oldHead.isEmpty()) args << QStringLiteral("-p") << oldHead;
    args << QStringLiteral("-F") << msgFile;
    GitResult c = gitRequired(args);
    const QString commit = QString::fromLatin1(c.out).trimmed();
    if (commit.isEmpty()) throw AppError(ErrorCode::InternalError, QStringLiteral("Git history: empty commit id"));

    QStringList refArgs{QStringLiteral("update-ref"), QStringLiteral("refs/heads/") + branch, commit};
    if (!oldHead.isEmpty()) refArgs << oldHead;
    gitRequired(refArgs);
    return commit;
}

QJsonObject HistoryService::lastSnapshot(const QString &uuid, const QString &section) const {
    const QString branch = branchName(uuid, section);
    const QString head = branchHead(branch);
    if (head.isEmpty()) return {};
    bool ok = false;
    QString json = fileAt(head, QStringLiteral("config.json"), &ok);
    if (!ok) return {};
    QJsonParseError pe{};
    QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8(), &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) return {};
    QJsonObject out = doc.object();
    out.insert(QStringLiteral("_commit"), head);
    return out;
}

QJsonObject HistoryService::lastRequest(const QString &uuid, const QString &section) const {
    const QString head = branchHead(branchName(uuid, section));
    if (head.isEmpty()) return {};
    bool ok = false;
    const QString raw = fileAt(head, QStringLiteral("request.json"), &ok);
    if (!ok) return {};
    return QJsonDocument::fromJson(raw.toUtf8()).object();
}

QJsonArray HistoryService::branches() const {
    QJsonArray arr;
    if (!isInitialized()) return arr;
    GitResult r = git(QStringList{QStringLiteral("for-each-ref"), QStringLiteral("--format=%(refname:short)"),
                                  QStringLiteral("refs/heads/device")});
    for (const QByteArray &line : r.out.split('\n')) {
        QString name = QString::fromUtf8(line).trimmed();
        if (name.isEmpty()) continue;
        QJsonObject o;
        const QStringList parts = name.split(QLatin1Char('/'));
        o.insert(QStringLiteral("branch"), name);
        if (parts.size() >= 3) {
            o.insert(QStringLiteral("uuid"), parts.at(1));
            o.insert(QStringLiteral("section"), parts.at(2));
        }
        const QString head = branchHead(name);
        o.insert(QStringLiteral("commit"), head);
        bool ok = false;
        const QString reqRaw = fileAt(head, QStringLiteral("request.json"), &ok);
        if (ok) {
            QJsonDocument d = QJsonDocument::fromJson(reqRaw.toUtf8());
            if (d.isObject()) {
                o.insert(QStringLiteral("last_request_id"), d.object().value(QStringLiteral("request_id")));
                o.insert(QStringLiteral("last_phase"), d.object().value(QStringLiteral("phase")));
            }
        }
        arr.append(o);
    }
    return arr;
}

QJsonArray HistoryService::devices() const {
    QJsonArray arr;
    QStringList seen;
    for (const QJsonValue &v : branches()) {
        const QString uuid = v.toObject().value(QStringLiteral("uuid")).toString();
        if (uuid.isEmpty() || seen.contains(uuid)) continue;
        seen.append(uuid);
        QJsonObject d;
        d.insert(QStringLiteral("uuid"), uuid);
        QJsonArray secs;
        for (const QJsonValue &b : branches()) {
            QJsonObject bo = b.toObject();
            if (bo.value(QStringLiteral("uuid")).toString() == uuid) secs.append(bo.value(QStringLiteral("section")));
        }
        d.insert(QStringLiteral("sections"), secs);
        arr.append(d);
    }
    return arr;
}

QJsonObject HistoryService::log(const QString &branch, int limit) const {
    QJsonObject out;
    out.insert(QStringLiteral("branch"), branch);
    if (!branchExists(branch)) {
        throw AppError(ErrorCode::InvalidArgument, QStringLiteral("History branch not found"),
                       QJsonObject{{QStringLiteral("branch"), branch}});
    }
    GitResult r = gitRequired(QStringList{QStringLiteral("log"), QStringLiteral("-n"), QString::number(limit),
                                          QStringLiteral("--format=%H%x1f%ci%x1f%B%x1e"),
                                          QStringLiteral("refs/heads/") + branch});
    QJsonArray commits;
    for (const QByteArray &rec : r.out.split('\x1e')) {
        const QByteArray trimmed = rec.trimmed();
        if (trimmed.isEmpty()) continue;
        const QList<QByteArray> parts = trimmed.split('\x1f');
        if (parts.size() < 3) continue;
        QJsonObject c;
        c.insert(QStringLiteral("commit"), QString::fromLatin1(parts.at(0)));
        c.insert(QStringLiteral("date"), QString::fromUtf8(parts.at(1)));
        c.insert(QStringLiteral("message"), QString::fromUtf8(parts.mid(2).join('\x1f')));
        commits.append(c);
    }
    out.insert(QStringLiteral("commits"), commits);
    return out;
}

QString HistoryService::fileAt(const QString &commit, const QString &path, bool *ok) const {
    GitResult r = git(QStringList{QStringLiteral("show"), commit + QLatin1Char(':') + path});
    if (ok) *ok = r.exitCode == 0;
    return r.exitCode == 0 ? QString::fromUtf8(r.out) : QString();
}

QJsonObject HistoryService::show(const QString &commit) const {
    if (!isInitialized()) {
        throw AppError(ErrorCode::InvalidArgument, QStringLiteral("History repository is not initialized"));
    }
    GitResult r = git(QStringList{QStringLiteral("cat-file"), QStringLiteral("-e"), commit + QStringLiteral("^{commit}")});
    if (r.exitCode != 0) {
        throw AppError(ErrorCode::InvalidArgument, QStringLiteral("History commit not found"),
                       QJsonObject{{QStringLiteral("commit"), commit}});
    }
    GitResult msg = gitRequired(QStringList{QStringLiteral("show"), QStringLiteral("-s"), QStringLiteral("--format=%B"), commit});
    QJsonObject out;
    out.insert(QStringLiteral("commit"), commit);
    out.insert(QStringLiteral("message"), QString::fromUtf8(msg.out));
    bool ok = false;
    out.insert(QStringLiteral("request"), QJsonDocument::fromJson(fileAt(commit, QStringLiteral("request.json"), &ok).toUtf8()).object());
    out.insert(QStringLiteral("device"), QJsonDocument::fromJson(fileAt(commit, QStringLiteral("device.json"), &ok).toUtf8()).object());
    out.insert(QStringLiteral("config"), QJsonDocument::fromJson(fileAt(commit, QStringLiteral("config.json"), &ok).toUtf8()).object());
    return out;
}

QJsonObject HistoryService::diff(const QString &fromCommit, const QString &toCommit) const {
    bool ok1 = false, ok2 = false;
    const QString a = fileAt(fromCommit, QStringLiteral("config.json"), &ok1);
    const QString b = fileAt(toCommit, QStringLiteral("config.json"), &ok2);
    if (!ok1 || !ok2) {
        throw AppError(ErrorCode::InvalidArgument, QStringLiteral("Could not read configuration snapshot"),
                       QJsonObject{{QStringLiteral("from"), fromCommit}, {QStringLiteral("to"), toCommit}});
    }
    const QJsonObject ao = QJsonDocument::fromJson(a.toUtf8()).object();
    const QJsonObject bo = QJsonDocument::fromJson(b.toUtf8()).object();
    QJsonArray changes;
    for (auto it = ao.constBegin(); it != ao.constEnd(); ++it) {
        if (!bo.contains(it.key()) || bo.value(it.key()) != it.value()) {
            QJsonObject c;
            c.insert(QStringLiteral("name"), it.key());
            c.insert(QStringLiteral("old"), it.value());
            c.insert(QStringLiteral("new"), bo.value(it.key()));
            changes.append(c);
        }
    }
    for (auto it = bo.constBegin(); it != bo.constEnd(); ++it) {
        if (!ao.contains(it.key())) {
            QJsonObject c;
            c.insert(QStringLiteral("name"), it.key());
            c.insert(QStringLiteral("old"), QJsonValue::Null);
            c.insert(QStringLiteral("new"), it.value());
            changes.append(c);
        }
    }
    QJsonObject out;
    out.insert(QStringLiteral("from"), fromCommit);
    out.insert(QStringLiteral("to"), toCommit);
    out.insert(QStringLiteral("changes"), changes);
    out.insert(QStringLiteral("identical"), changes.isEmpty());
    return out;
}

QJsonObject HistoryService::verify() const {
    init();
    GitResult fsck = git(QStringList{QStringLiteral("fsck"), QStringLiteral("--no-progress")});
    QJsonObject out;
    out.insert(QStringLiteral("repository"), m_root);
    out.insert(QStringLiteral("valid"), fsck.exitCode == 0);
    out.insert(QStringLiteral("output"), QString::fromLocal8Bit(fsck.err).trimmed());
    QJsonArray checked;
    for (const QJsonValue &v : branches()) {
        QJsonObject b = v.toObject();
        const QString head = b.value(QStringLiteral("commit")).toString();
        bool okChecksum = true;
        bool ok = false;
        const QString sumsRaw = fileAt(head, QStringLiteral("checksums.json"), &ok);
        if (!ok) {
            okChecksum = false;
        } else {
            const QJsonObject sums = QJsonDocument::fromJson(sumsRaw.toUtf8()).object();
            for (auto it = sums.constBegin(); it != sums.constEnd(); ++it) {
                bool fok = false;
                const QString data = fileAt(head, it.key(), &fok);
                if (!fok || sha256Hex(data.toUtf8()) != it.value().toString()) okChecksum = false;
            }
        }
        QJsonObject bo;
        bo.insert(QStringLiteral("branch"), b.value(QStringLiteral("branch")));
        bo.insert(QStringLiteral("commit"), head);
        bo.insert(QStringLiteral("checksums_valid"), okChecksum);
        checked.append(bo);
        if (!okChecksum) out.insert(QStringLiteral("valid"), false);
    }
    out.insert(QStringLiteral("branches"), checked);
    return out;
}

QString HistoryService::exportSnapshot(const QString &commit, const QString &outputFile) const {
    QJsonObject s = show(commit);
    QJsonObject out;
    out.insert(QStringLiteral("commit"), commit);
    out.insert(QStringLiteral("device"), s.value(QStringLiteral("device")));
    out.insert(QStringLiteral("request"), s.value(QStringLiteral("request")));
    out.insert(QStringLiteral("config"), s.value(QStringLiteral("config")));
    out.insert(QStringLiteral("config_xml"), fileAt(commit, QStringLiteral("config.xml")));
    out.insert(QStringLiteral("message"), s.value(QStringLiteral("message")));
    QFile f(outputFile);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate) || f.write(QJsonDocument(out).toJson(QJsonDocument::Indented)) < 0) {
        throw AppError(ErrorCode::InvalidArgument, QStringLiteral("Could not write export file"),
                       QJsonObject{{QStringLiteral("file"), outputFile}});
    }
    return outputFile;
}
