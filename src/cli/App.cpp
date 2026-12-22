#include "App.h"
#include "ConfigService.h"
#include "Error.h"
#include "Json.h"
#include "Schema.h"
#include "HistoryService.h"
#include "SerialTransport.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QCryptographicHash>
#include <QJsonObject>
#include <QJsonParseError>
#include <QTemporaryDir>
#include <QSerialPortInfo>
#include <QTimer>
#include <QUuid>
#include <atomic>
#include <cmath>
#include <csignal>
#include <cstdio>

using Options = App::Options;

static std::atomic<bool> g_stopRequested{false};
static void handleSignal(int) { g_stopRequested.store(true); }

static bool isGlobalValueOption(const QString &name) {
    return name == QStringLiteral("--port") || name == QStringLiteral("--can-id") ||
           name == QStringLiteral("--timeout");
}

static bool isValueOption(const QString &name) {
    return isGlobalValueOption(name) || name == QStringLiteral("--fields") ||
           name == QStringLiteral("--interval") || name == QStringLiteral("--duration") ||
           name == QStringLiteral("--count") || name == QStringLiteral("--output") ||
           name == QStringLiteral("--params-file") || name == QStringLiteral("--sections") ||
           name == QStringLiteral("--request-id") || name == QStringLiteral("--request-text") ||
           name == QStringLiteral("--reason") || name == QStringLiteral("--history-dir") ||
           name == QStringLiteral("--commit") || name == QStringLiteral("--from") ||
           name == QStringLiteral("--to") || name == QStringLiteral("--branch") ||
           name == QStringLiteral("--uuid");
}

static bool isFlagOption(const QString &name) {
    return name == QStringLiteral("--json") || name == QStringLiteral("--compact") ||
           name == QStringLiteral("--verbose") || name == QStringLiteral("--help") ||
           name == QStringLiteral("-h") || name == QStringLiteral("--version") ||
           name == QStringLiteral("--dry-run") || name == QStringLiteral("--apply");
}

[[noreturn]] static void argError(const QString &message, const QJsonObject &details = {}) {
    throw AppError(ErrorCode::InvalidArgument, message, details);
}

static int parseStrictInt(const QString &text, const QString &option, int minValue) {
    bool ok = false;
    long long v = text.toLongLong(&ok);
    if (!ok || v < minValue || v > std::numeric_limits<int>::max()) {
        argError(QStringLiteral("Option %1 requires a valid integer").arg(option),
                 QJsonObject{{QStringLiteral("option"), option}, {QStringLiteral("value"), text}});
    }
    return int(v);
}

static double parseStrictDouble(const QString &text, const QString &option) {
    bool ok = false;
    double v = text.toDouble(&ok);
    if (!ok || !std::isfinite(v)) {
        argError(QStringLiteral("Option %1 requires a valid number").arg(option),
                 QJsonObject{{QStringLiteral("option"), option}, {QStringLiteral("value"), text}});
    }
    return v;
}

static QStringList parseList(const QString &text, const QString &option) {
    if (text.trimmed().isEmpty()) argError(QStringLiteral("Option %1 requires a non-empty list").arg(option));
    QStringList out;
    for (const QString &part : text.split(QLatin1Char(','))) {
        QString item = part.trimmed();
        if (item.isEmpty()) argError(QStringLiteral("Option %1 contains an empty item").arg(option),
                                     QJsonObject{{QStringLiteral("option"), option}, {QStringLiteral("value"), text}});
        out.append(item);
    }
    return out;
}

static Options parseOptions(const QStringList &args) {
    Options o;
    bool endOfOptions = false;
    for (int i = 0; i < args.size(); ++i) {
        QString tok = args.at(i);
        if (!endOfOptions && tok == QStringLiteral("--")) {
            endOfOptions = true;
            continue;
        }
        if (!endOfOptions && tok == QStringLiteral("-h")) {
            o.help = true;
            o.usedOptions.append(tok);
            continue;
        }
        if (!endOfOptions && tok.startsWith(QStringLiteral("--"))) {
            QString name = tok;
            QString inlineValue;
            bool hasInline = false;
            int eq = tok.indexOf(QLatin1Char('='));
            if (eq > 0) {
                name = tok.left(eq);
                inlineValue = tok.mid(eq + 1);
                hasInline = true;
            }
            if (isFlagOption(name)) {
                if (hasInline) argError(QStringLiteral("Option %1 does not take a value").arg(name));
                if (name == QStringLiteral("--json")) { /* JSON is the default; accepted for compatibility */ }
                else if (name == QStringLiteral("--compact")) o.compact = true;
                else if (name == QStringLiteral("--verbose")) o.verbose = true;
                else if (name == QStringLiteral("--help") || name == QStringLiteral("-h")) o.help = true;
                else if (name == QStringLiteral("--version")) o.versionFlag = true;
                else if (name == QStringLiteral("--dry-run")) o.dryRun = true;
                else if (name == QStringLiteral("--apply")) o.apply = true;
                o.usedOptions.append(name);
                continue;
            }
            if (!isValueOption(name)) {
                argError(QStringLiteral("Unknown option: %1").arg(name),
                         QJsonObject{{QStringLiteral("option"), name}});
            }
            QString value;
            if (hasInline) value = inlineValue;
            else {
                if (i + 1 >= args.size()) {
                    argError(QStringLiteral("Option %1 requires a value").arg(name),
                             QJsonObject{{QStringLiteral("option"), name}});
                }
                value = args.at(++i);
            }
            if (name == QStringLiteral("--port")) {
                if (value.isEmpty()) argError(QStringLiteral("Option --port requires a non-empty value"));
                o.hasPort = true; o.port = value;
            } else if (name == QStringLiteral("--can-id")) {
                o.canId = parseStrictInt(value, name, 0); o.hasCanId = true;
            } else if (name == QStringLiteral("--timeout")) {
                o.timeoutMs = parseStrictInt(value, name, 1);
            } else if (name == QStringLiteral("--fields")) {
                o.fields = value; o.hasFields = true;
            } else if (name == QStringLiteral("--interval")) {
                o.intervalMs = parseStrictInt(value, name, 1); o.hasInterval = true;
            } else if (name == QStringLiteral("--duration")) {
                o.durationSec = parseStrictDouble(value, name);
                if (o.durationSec <= 0.0) argError(QStringLiteral("Option --duration must be greater than zero"));
                o.hasDuration = true;
            } else if (name == QStringLiteral("--count")) {
                o.count = parseStrictInt(value, name, 1); o.hasCount = true;
            } else if (name == QStringLiteral("--output")) {
                if (value.isEmpty()) argError(QStringLiteral("Option --output requires a non-empty value"));
                o.output = value; o.hasOutput = true;
            } else if (name == QStringLiteral("--params-file")) {
                if (value.isEmpty()) argError(QStringLiteral("Option --params-file requires a non-empty value"));
                o.paramsFile = value; o.hasParamsFile = true;
            } else if (name == QStringLiteral("--sections")) {
                o.sections = parseList(value, name); o.hasSections = true;
            } else if (name == QStringLiteral("--request-id")) {
                if (value.isEmpty()) argError(QStringLiteral("Option --request-id requires a non-empty value"));
                o.requestId = value; o.hasRequestId = true;
            } else if (name == QStringLiteral("--request-text")) {
                o.requestText = value; o.hasRequestText = true;
            } else if (name == QStringLiteral("--reason")) {
                o.reason = value; o.hasReason = true;
            } else if (name == QStringLiteral("--history-dir")) {
                if (value.isEmpty()) argError(QStringLiteral("Option --history-dir requires a non-empty value"));
                o.historyDir = value; o.hasHistoryDir = true;
            } else if (name == QStringLiteral("--commit")) {
                if (value.isEmpty()) argError(QStringLiteral("Option --commit requires a non-empty value"));
                o.commit = value; o.hasCommit = true;
            } else if (name == QStringLiteral("--from")) {
                if (value.isEmpty()) argError(QStringLiteral("Option --from requires a non-empty value"));
                o.fromCommit = value; o.hasFrom = true;
            } else if (name == QStringLiteral("--to")) {
                if (value.isEmpty()) argError(QStringLiteral("Option --to requires a non-empty value"));
                o.toCommit = value; o.hasTo = true;
            } else if (name == QStringLiteral("--branch")) {
                if (value.isEmpty()) argError(QStringLiteral("Option --branch requires a non-empty value"));
                o.branch = value; o.hasBranch = true;
            } else if (name == QStringLiteral("--uuid")) {
                if (value.isEmpty()) argError(QStringLiteral("Option --uuid requires a non-empty value"));
                o.uuid = value; o.hasUuid = true;
            }
            o.usedOptions.append(name);
            continue;
        }
        o.positionals.append(tok);
    }
    if (o.dryRun && o.apply) {
        argError(QStringLiteral("Options --dry-run and --apply cannot be used together"));
    }
    return o;
}

static const QStringList &statusFields() {
    static const QStringList f = {
        QStringLiteral("voltage_v"), QStringLiteral("motor_current_a"), QStringLiteral("input_current_a"),
        QStringLiteral("erpm"), QStringLiteral("mosfet_temp_c"), QStringLiteral("motor_temp_c"),
        QStringLiteral("fault"), QStringLiteral("duty_cycle"), QStringLiteral("amp_hours"),
        QStringLiteral("amp_hours_charged"), QStringLiteral("watt_hours"), QStringLiteral("watt_hours_charged"),
        QStringLiteral("tachometer"), QStringLiteral("controller_id"), QStringLiteral("adc1_v"), QStringLiteral("adc2_v")
    };
    return f;
}

static QStringList selectedFields(const Options &o) {
    if (!o.hasFields) return {};
    QStringList fields = parseList(o.fields, QStringLiteral("--fields"));
    QStringList out;
    for (const QString &f : fields) {
        if (!statusFields().contains(f)) {
            argError(QStringLiteral("Unknown status field: %1").arg(f),
                     QJsonObject{{QStringLiteral("field"), f}});
        }
        if (!out.contains(f)) out.append(f);
    }
    return out;
}

static QJsonObject statusObject(const MC_VALUES &v) {
    QJsonObject o;
    o.insert(QStringLiteral("voltage_v"), Json::finiteOrNull(v.v_in));
    o.insert(QStringLiteral("motor_current_a"), Json::finiteOrNull(v.current_motor));
    o.insert(QStringLiteral("input_current_a"), Json::finiteOrNull(v.current_in));
    o.insert(QStringLiteral("erpm"), Json::finiteOrNull(v.rpm));
    o.insert(QStringLiteral("mosfet_temp_c"), Json::finiteOrNull(v.temp_mos));
    o.insert(QStringLiteral("motor_temp_c"), Json::finiteOrNull(v.temp_motor));
    o.insert(QStringLiteral("fault"), Commands::faultToStr(v.fault_code));
    o.insert(QStringLiteral("duty_cycle"), Json::finiteOrNull(v.duty_now));
    o.insert(QStringLiteral("amp_hours"), Json::finiteOrNull(v.amp_hours));
    o.insert(QStringLiteral("amp_hours_charged"), Json::finiteOrNull(v.amp_hours_charged));
    o.insert(QStringLiteral("watt_hours"), Json::finiteOrNull(v.watt_hours));
    o.insert(QStringLiteral("watt_hours_charged"), Json::finiteOrNull(v.watt_hours_charged));
    o.insert(QStringLiteral("tachometer"), QJsonValue(v.tachometer));
    o.insert(QStringLiteral("controller_id"), QJsonValue(v.vesc_id));
    return o;
}

static QJsonObject filterStatus(const QJsonObject &full, const QStringList &fields,
                                DeviceSession &session, int timeoutMs) {
    if (fields.isEmpty()) return full;
    QJsonObject o;
    for (const QString &f : fields) o.insert(f, full.value(f));
    if (fields.contains(QStringLiteral("adc1_v")) || fields.contains(QStringLiteral("adc2_v"))) {
        const auto volts = session.readAdcVoltages(timeoutMs);
        if (fields.contains(QStringLiteral("adc1_v"))) o.insert(QStringLiteral("adc1_v"), Json::finiteOrNull(volts.adc1));
        if (fields.contains(QStringLiteral("adc2_v"))) o.insert(QStringLiteral("adc2_v"), Json::finiteOrNull(volts.adc2));
    }
    return o;
}

static QJsonObject deviceSummary(const DeviceInfo &info) {
    QJsonObject d;
    d.insert(QStringLiteral("uuid"), info.uuid);
    d.insert(QStringLiteral("firmware_version"), info.firmwareVersion);
    d.insert(QStringLiteral("hardware_name"), info.hardwareName);
    return d;
}

static bool portLooksPresent(const QString &port) {
    if (QFileInfo::exists(port)) return true;
    for (const QSerialPortInfo &pi : QSerialPortInfo::availablePorts()) {
        if (pi.portName() == port || pi.systemLocation() == port) return true;
    }
    return false;
}

void App::warn(const QString &message) const {
    if (m_opts.verbose) std::fprintf(stderr, "[verbose] %s\n", message.toUtf8().constData());
}

void App::printJson(const QJsonObject &obj) const {
    QByteArray out = Json::serialize(obj, m_opts.compact);
    if (!out.endsWith('\n')) out.append('\n');
    std::fwrite(out.constData(), 1, size_t(out.size()), stdout);
    std::fflush(stdout);
}

void App::printText(const QString &text) const {
    QByteArray out = text.toUtf8();
    if (!out.endsWith('\n')) out.append('\n');
    std::fwrite(out.constData(), 1, size_t(out.size()), stdout);
    std::fflush(stdout);
}

std::unique_ptr<DeviceSession> App::connectDevice(const Options &opts) {
    if (opts.hasPort) {
        auto session = std::make_unique<DeviceSession>();
        if (!portLooksPresent(opts.port)) {
            throw AppError(ErrorCode::DeviceNotFound,
                           QStringLiteral("Serial port not found"),
                           QJsonObject{{QStringLiteral("port"), opts.port}});
        }
        try {
            session->open(opts.port, opts.hasCanId ? opts.canId : -1, opts.timeoutMs);
        } catch (const AppError &e) {
            if (e.code() == ErrorCode::ConnectionFailed && !portLooksPresent(opts.port)) {
                throw AppError(ErrorCode::DeviceNotFound, QStringLiteral("Serial port not found"),
                               QJsonObject{{QStringLiteral("port"), opts.port}});
            }
            throw;
        }
        warn(QStringLiteral("Opened port %1").arg(opts.port));
        try {
            DeviceInfo info = session->requestFirmwareInfo(opts.timeoutMs);
            warn(QStringLiteral("Controller %1 firmware %2").arg(info.uuid, info.firmwareVersion));
            return session;
        } catch (const AppError &e) {
            if (e.code() == ErrorCode::Timeout) {
                throw AppError(ErrorCode::DeviceNotFound,
                               QStringLiteral("No compatible controller found on port %1").arg(opts.port),
                               QJsonObject{{QStringLiteral("port"), opts.port}});
            }
            throw;
        }
    }
    const auto ports = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &pi : ports) {
        QString port = pi.portName();
        auto session = std::make_unique<DeviceSession>();
        try {
            const int probeTimeout = qMin(opts.timeoutMs, 1000);
            session->open(port, opts.hasCanId ? opts.canId : -1, probeTimeout);
            warn(QStringLiteral("Probing %1").arg(port));
            DeviceInfo info = session->requestFirmwareInfo(probeTimeout);
            warn(QStringLiteral("Controller %1 firmware %2 on %3").arg(info.uuid, info.firmwareVersion, port));
            return session;
        } catch (const AppError &) {
            session->close();
            continue;
        }
    }
    throw AppError(ErrorCode::DeviceNotFound, QStringLiteral("No compatible controller found"),
                   QJsonObject{{QStringLiteral("ports_scanned"), int(ports.size())}});
}

int App::runHelp(const QStringList &args) const {
    if (!args.isEmpty()) {
        QString cmd = args.join(QLatin1Char(' '));
        for (const QJsonValue &v : Schema::commandList()) {
            QJsonObject c = v.toObject();
            if (c.value(QStringLiteral("name")).toString() == cmd) {
                printText(QStringLiteral("motor-cli %1 — %2\n\nUsage:\n  motor-cli %1 [arguments] [options]")
                              .arg(cmd, c.value(QStringLiteral("summary")).toString()));
                return 0;
            }
        }
        printText(QStringLiteral("motor-cli help — Show human-readable help"));
        return 0;
    }
    QString text;
    text += QStringLiteral("motor-cli 0.1.0\n\nUsage:\n  motor-cli <command> [arguments] [options]\n\nCommands:\n");
    for (const QJsonValue &v : Schema::commandList()) {
        QJsonObject c = v.toObject();
        text += QStringLiteral("  %1 — %2\n").arg(c.value(QStringLiteral("name")).toString().leftJustified(18),
                                                  c.value(QStringLiteral("summary")).toString());
    }
    text += QStringLiteral("\nGlobal options:\n"
                           "  --port <device>    Serial port (auto-detect if omitted)\n"
                           "  --can-id <id>      CAN forwarding id\n"
                           "  --timeout <ms>     Operation timeout in milliseconds (default 2000)\n"
                           "  --json             JSON output (default; accepted for compatibility)\n"
                           "  --compact          Minified JSON output\n"
                           "  --verbose          Diagnostic messages on stderr\n"
                           "  --help, -h         Show this help\n"
                           "  --version          Show version as JSON\n");
    printText(text);
    return 0;
}

int App::runMonitor(DeviceSession &session, const Options &opts) {
    QStringList fields = selectedFields(opts);
    QFile outFile;
    if (opts.hasOutput) {
        outFile.setFileName(opts.output);
        if (!outFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            throw AppError(ErrorCode::InvalidArgument,
                           QStringLiteral("Could not open output file: %1").arg(outFile.errorString()),
                           QJsonObject{{QStringLiteral("file"), opts.output}});
        }
    }
    auto emitLine = [&](const QJsonObject &obj) {
        QByteArray line = Json::serialize(obj, true);
        line.append('\n');
        std::fwrite(line.constData(), 1, size_t(line.size()), stdout);
        std::fflush(stdout);
        if (outFile.isOpen()) {
            outFile.write(line);
            outFile.flush();
        }
    };
    g_stopRequested.store(false);
    std::signal(SIGINT, handleSignal);
#ifdef SIGTERM
    std::signal(SIGTERM, handleSignal);
#endif
    QElapsedTimer elapsed;
    elapsed.start();
    qint64 lastSampleAt = -1000000;
    int samples = 0;
    const double durationMs = opts.hasDuration ? opts.durationSec * 1000.0 : -1.0;
    int exitCode = 0;
    try {
        while (true) {
            qint64 now = elapsed.elapsed();
            if (g_stopRequested.load()) {
                QJsonObject end;
                end.insert(QStringLiteral("ok"), true);
                end.insert(QStringLiteral("api_version"), QStringLiteral("1.0"));
                end.insert(QStringLiteral("command"), QStringLiteral("monitor"));
                end.insert(QStringLiteral("type"), QStringLiteral("end"));
                end.insert(QStringLiteral("data"), QJsonObject{{QStringLiteral("reason"), QStringLiteral("signal")}});
                emitLine(end);
                break;
            }
            MC_VALUES values = session.readValues(opts.timeoutMs);
            QJsonObject sample;
            sample.insert(QStringLiteral("ok"), true);
            sample.insert(QStringLiteral("api_version"), QStringLiteral("1.0"));
            sample.insert(QStringLiteral("command"), QStringLiteral("monitor"));
            sample.insert(QStringLiteral("type"), QStringLiteral("sample"));
            sample.insert(QStringLiteral("timestamp"), Json::timestampUtc());
            sample.insert(QStringLiteral("data"), filterStatus(statusObject(values), fields, session, opts.timeoutMs));
            emitLine(sample);
            ++samples;
            lastSampleAt = elapsed.elapsed();
            QString reason;
            if (opts.hasCount && samples >= opts.count) reason = QStringLiteral("count");
            else if (opts.hasDuration && double(lastSampleAt) >= durationMs) reason = QStringLiteral("duration");
            if (!reason.isEmpty()) {
                QJsonObject end;
                end.insert(QStringLiteral("ok"), true);
                end.insert(QStringLiteral("api_version"), QStringLiteral("1.0"));
                end.insert(QStringLiteral("command"), QStringLiteral("monitor"));
                end.insert(QStringLiteral("type"), QStringLiteral("end"));
                end.insert(QStringLiteral("data"), QJsonObject{{QStringLiteral("reason"), reason}});
                emitLine(end);
                break;
            }
            // Wait until the next sampling interval, watching for duration expiry and stop signals.
            qint64 nextSampleAt = lastSampleAt + opts.intervalMs;
            while (true) {
                if (g_stopRequested.load()) {
                    QJsonObject end;
                    end.insert(QStringLiteral("ok"), true);
                    end.insert(QStringLiteral("api_version"), QStringLiteral("1.0"));
                    end.insert(QStringLiteral("command"), QStringLiteral("monitor"));
                    end.insert(QStringLiteral("type"), QStringLiteral("end"));
                    end.insert(QStringLiteral("data"), QJsonObject{{QStringLiteral("reason"), QStringLiteral("signal")}});
                    emitLine(end);
                    return 0;
                }
                qint64 nowMs = elapsed.elapsed();
                if (opts.hasDuration && double(nowMs) >= durationMs) {
                    QJsonObject end;
                    end.insert(QStringLiteral("ok"), true);
                    end.insert(QStringLiteral("api_version"), QStringLiteral("1.0"));
                    end.insert(QStringLiteral("command"), QStringLiteral("monitor"));
                    end.insert(QStringLiteral("type"), QStringLiteral("end"));
                    end.insert(QStringLiteral("data"), QJsonObject{{QStringLiteral("reason"), QStringLiteral("duration")}});
                    emitLine(end);
                    return 0;
                }
                if (nowMs >= nextSampleAt) break;
                qint64 waitMs = nextSampleAt - nowMs;
                if (opts.hasDuration) waitMs = qMin<qint64>(waitMs, qint64(std::ceil(durationMs - double(nowMs))));
                if (waitMs > 50) waitMs = 50;
                if (waitMs < 1) waitMs = 1;
                QEventLoop waitLoop;
                QTimer::singleShot(int(waitMs), &waitLoop, &QEventLoop::quit);
                waitLoop.exec();
            }
        }
    } catch (const AppError &e) {
        QJsonObject line;
        line.insert(QStringLiteral("ok"), false);
        line.insert(QStringLiteral("api_version"), QStringLiteral("1.0"));
        line.insert(QStringLiteral("command"), QStringLiteral("monitor"));
        line.insert(QStringLiteral("type"), QStringLiteral("error"));
        line.insert(QStringLiteral("error"), e.toJson());
        emitLine(line);
        exitCode = e.exitCode();
    }
    if (outFile.isOpen()) outFile.close();
    return exitCode;
}

static QJsonObject flattenParameters(const QJsonObject &getJson) {
    QJsonObject params;
    const QJsonObject wrapped = getJson.value(QStringLiteral("parameters")).toObject();
    for (auto it = wrapped.constBegin(); it != wrapped.constEnd(); ++it) {
        params.insert(it.key(), it.value().toObject().value(QStringLiteral("value")));
    }
    return params;
}

static QJsonArray parameterDiff(const QJsonObject &before, const QJsonObject &after) {
    QJsonArray changes;
    for (auto it = before.constBegin(); it != before.constEnd(); ++it) {
        if (!after.contains(it.key()) || after.value(it.key()) != it.value()) {
            QJsonObject c;
            c.insert(QStringLiteral("name"), it.key());
            c.insert(QStringLiteral("old"), it.value());
            c.insert(QStringLiteral("new"), after.value(it.key()));
            changes.append(c);
        }
    }
    for (auto it = after.constBegin(); it != after.constEnd(); ++it) {
        if (!before.contains(it.key())) {
            QJsonObject c;
            c.insert(QStringLiteral("name"), it.key());
            c.insert(QStringLiteral("old"), QJsonValue::Null);
            c.insert(QStringLiteral("new"), it.value());
            changes.append(c);
        }
    }
    return changes;
}

static QString ensureRequestId(const Options &opts) {
    if (opts.hasRequestId && !opts.requestId.trimmed().isEmpty()) return opts.requestId.trimmed();
    const QString unique = QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
    return QStringLiteral("REQ-%1-%2").arg(QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMddTHHmmsszzz")), unique);
}

int App::runConfig(const QString &sub, const Options &opts, const QStringList &args) {
    auto session = connectDevice(opts);
    ConfigService svc(session.get(), opts.timeoutMs);

    const QString requestId = ensureRequestId(opts);
    HistoryService history(opts.hasHistoryDir ? opts.historyDir : QString());
    QJsonObject historyData;
    historyData.insert(QStringLiteral("request_id"), requestId);

    // Mandatory BEFORE snapshot for every supported section of this controller.
    svc.ensureMetadata();
    QStringList supported{QStringLiteral("motor"), QStringLiteral("app")};
    if (svc.hasCustom()) supported.append(QStringLiteral("custom"));
    QJsonObject beforeCommits;
    for (const QString &sec : supported) {
        const QJsonObject lastReq = history.lastRequest(session->info().uuid, sec);
        if (lastReq.value(QStringLiteral("request_id")).toString() == requestId && !lastReq.isEmpty()) {
            const QString head = history.branchHead(history.branchName(session->info().uuid, sec));
            beforeCommits.insert(sec, head);
            continue;
        }
        svc.readSection(sec);
        const QJsonObject params = flattenParameters(svc.getJson(sec));
        QJsonArray externalChanges;
        const QJsonObject prev = history.lastSnapshot(session->info().uuid, sec);
        if (!prev.isEmpty()) {
            QJsonObject prevParams = prev;
            prevParams.remove(QStringLiteral("_commit"));
            externalChanges = parameterDiff(prevParams, params);
        }
        HistoryService::SnapshotInput in;
        in.uuid = session->info().uuid;
        in.section = sec;
        in.firmwareVersion = session->info().firmwareVersion;
        in.hardwareName = session->info().hardwareName;
        in.xml = svc.xmlFor(sec, svc.live(sec));
        in.parameters = params;
        in.requestId = requestId;
        in.requestText = opts.hasRequestText ? opts.requestText : QString();
        in.reason = opts.hasReason ? opts.reason : QString();
        in.action = QStringLiteral("Фиксация состояния перед операцией config %1").arg(sub);
        in.phase = QStringLiteral("BEFORE");
        in.changes = externalChanges;
        in.result = externalChanges.isEmpty()
                        ? QStringLiteral("Исходное состояние сохранено; запись не выполнялась")
                        : QStringLiteral("Обнаружены изменения, выполненные вне агента (EXTERNAL_CHANGE)");
        const QString commit = history.snapshot(in);
        beforeCommits.insert(sec, commit);
    }
    historyData.insert(QStringLiteral("before_commits"), beforeCommits);

    auto snapshotAfter = [&](const QString &sec, const QJsonArray &changes) -> QString {
        const QJsonObject params = flattenParameters(svc.getJson(sec));
        HistoryService::SnapshotInput in;
        in.uuid = session->info().uuid;
        in.section = sec;
        in.firmwareVersion = session->info().firmwareVersion;
        in.hardwareName = session->info().hardwareName;
        in.xml = svc.xmlFor(sec, svc.live(sec));
        in.parameters = params;
        in.requestId = requestId;
        in.requestText = opts.hasRequestText ? opts.requestText : QString();
        in.reason = opts.hasReason ? opts.reason : QString();
        in.action = QStringLiteral("Изменение настроек секции %1").arg(sec);
        in.phase = QStringLiteral("AFTER");
        in.changes = changes;
        in.result = QStringLiteral("Запись выполнена и подтверждена контрольным чтением (SUCCESS)");
        in.parentCommit = beforeCommits.value(sec).toString();
        return history.snapshot(in);
    };

    auto ensureSection = [&](const QString &sec) {
        if (!ConfigService::isValidSection(sec)) {
            throw AppError(ErrorCode::InvalidConfiguration, QStringLiteral("Unknown configuration section"),
                           QJsonObject{{QStringLiteral("section"), sec}, {QStringLiteral("reason"), QStringLiteral("UNKNOWN_SECTION")}});
        }
    };
    auto resolveSections = [&](const QStringList *requested, const QStringList &available, bool requireAll) {
        QStringList chosen;
        if (requested) {
            for (const QString &s : *requested) {
                ensureSection(s);
                if (requireAll && !available.contains(s)) {
                    throw AppError(ErrorCode::InvalidConfiguration, QStringLiteral("Requested section is missing from backup"),
                                   QJsonObject{{QStringLiteral("section"), s}, {QStringLiteral("reason"), QStringLiteral("SECTION_NOT_IN_BACKUP")}});
                }
            }
            for (const QString &s : ConfigService::allSections()) if (requested->contains(s) && available.contains(s)) chosen.append(s);
        } else {
            for (const QString &s : ConfigService::allSections()) if (available.contains(s)) chosen.append(s);
        }
        return chosen;
    };
    auto activeFaultCheck = [&](const QString &section) {
        MC_VALUES values = session->readValues(opts.timeoutMs);
        if (values.fault_code != FAULT_CODE_NONE) {
            throw AppError(ErrorCode::InvalidConfiguration,
                           QStringLiteral("Active controller fault prevents configuration write"),
                           QJsonObject{{QStringLiteral("section"), section},
                                       {QStringLiteral("fault"), Commands::faultToStr(values.fault_code)},
                                       {QStringLiteral("reason"), QStringLiteral("ACTIVE_FAULT")}});
        }
    };

    if (sub == QStringLiteral("get")) {
        if (args.size() < 1 || args.size() > 2) argError(QStringLiteral("config get requires <section> [name]"));
        ensureSection(args.at(0));
        svc.ensureMetadata();
        svc.readSection(args.at(0));
        printJson(Json::successEnvelope(m_commandForErrors, svc.getJson(args.at(0), args.size() == 2 ? args.at(1) : QString())));
        return 0;
    }
    if (sub == QStringLiteral("list")) {
        if (args.size() != 1) argError(QStringLiteral("config list requires <section>"));
        ensureSection(args.at(0));
        svc.ensureMetadata();
        printJson(Json::successEnvelope(m_commandForErrors, svc.listJson(args.at(0))));
        return 0;
    }
    if (sub == QStringLiteral("describe")) {
        if (args.size() != 2) argError(QStringLiteral("config describe requires <section> <name>"));
        ensureSection(args.at(0));
        svc.ensureMetadata();
        printJson(Json::successEnvelope(m_commandForErrors, svc.describeJson(args.at(0), args.at(1))));
        return 0;
    }
    if (sub == QStringLiteral("set")) {
        if (opts.hasParamsFile) {
            if (args.size() != 1) argError(QStringLiteral("config set with --params-file requires only <section>"));
        } else {
            if (args.size() != 3) argError(QStringLiteral("config set requires <section> <name> <value> or <section> --params-file <file>"));
        }
        const QString section = args.at(0);
        ensureSection(section);
        svc.ensureMetadata();
        QMap<QString, QJsonValue> requested;
        if (opts.hasParamsFile) {
            QFile file(opts.paramsFile);
            if (!file.exists()) argError(QStringLiteral("Parameters file not found"), QJsonObject{{QStringLiteral("file"), opts.paramsFile}});
            if (!file.open(QIODevice::ReadOnly)) argError(QStringLiteral("Could not read parameters file"), QJsonObject{{QStringLiteral("file"), opts.paramsFile}});
            QByteArray bytes = file.readAll();
            file.close();
            QJsonParseError pe{};
            QJsonDocument doc = QJsonDocument::fromJson(bytes, &pe);
            if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
                argError(QStringLiteral("Parameters file must contain a JSON object"), QJsonObject{{QStringLiteral("file"), opts.paramsFile}});
            }
            QJsonObject obj = doc.object();
            if (obj.isEmpty()) argError(QStringLiteral("Parameters file must not be empty"), QJsonObject{{QStringLiteral("file"), opts.paramsFile}});
            for (auto it = obj.constBegin(); it != obj.constEnd(); ++it) {
                requested.insert(it.key(), svc.parseJsonValue(section, it.key(), it.value()));
            }
        } else {
            requested.insert(args.at(1), svc.parseCliValue(section, args.at(1), args.at(2)));
        }
        svc.readSection(section);
        QJsonArray changes;
        for (const QString &name : svc.meta(section).getParamOrder()) {
            if (!requested.contains(name)) continue;
            QJsonValue oldVal = svc.canonicalValue(svc.live(section), name);
            QJsonValue newVal = requested.value(name);
            if (svc.valuesEqualForChange(svc.live(section), name, oldVal, newVal)) continue;
            changes.append(svc.changeJson(section, name, oldVal, newVal));
        }
        const bool apply = opts.apply;
        QJsonObject data;
        data.insert(QStringLiteral("dry_run"), !apply);
        data.insert(QStringLiteral("section"), section);
        data.insert(QStringLiteral("changes"), changes);
        if (changes.isEmpty()) {
            data.insert(QStringLiteral("applied"), false);
            data.insert(QStringLiteral("backup"), QJsonValue(QJsonValue::Null));
            data.insert(QStringLiteral("verified"), true);
            printJson(Json::successEnvelope(m_commandForErrors, data));
            return 0;
        }
        if (!apply) {
            data.insert(QStringLiteral("applied"), false);
            data.insert(QStringLiteral("backup"), QJsonValue(QJsonValue::Null));
            data.insert(QStringLiteral("verified"), QJsonValue(QJsonValue::Null));
            printJson(Json::successEnvelope(m_commandForErrors, data));
            return 0;
        }
        activeFaultCheck(section);
        QMap<QString, QString> currentXml;
        currentXml.insert(section, svc.xmlFor(section, svc.live(section)));
        BackupData backupData;
        backupData.root = svc.buildBackupObject(currentXml, session->info());
        backupData.device = backupData.root.value(QStringLiteral("device")).toObject();
        backupData.xmlBySection = currentXml;
        backupData.sections = QStringList{section};
        QString backupPath = svc.writeAutoBackup(backupData);
        auto expected = std::make_unique<ConfigParams>();
        *expected = svc.live(section);
        for (auto it = requested.constBegin(); it != requested.constEnd(); ++it) {
            svc.applyCanonicalValue(*expected, it.key(), it.value());
        }
        svc.writeSection(section, *expected);
        svc.readSection(section);
        QStringList mismatched = svc.diffParamNames(section, *expected, svc.live(section), true);
        if (!mismatched.isEmpty()) {
            QJsonObject details{{QStringLiteral("section"), section}, {QStringLiteral("mismatched"), QJsonArray::fromStringList(mismatched)},
                                {QStringLiteral("backup"), backupPath}};
            throw AppError(ErrorCode::VerificationFailed,
                           QStringLiteral("Read-back does not match the requested configuration"), details);
        }
        QJsonArray journalChanges;
        for (const QJsonValue &v : changes) {
            QJsonObject c = v.toObject();
            QJsonObject j;
            j.insert(QStringLiteral("name"), c.value(QStringLiteral("name")));
            j.insert(QStringLiteral("old"), c.value(QStringLiteral("old")));
            j.insert(QStringLiteral("new"), c.value(QStringLiteral("new")));
            journalChanges.append(j);
        }
        QJsonObject entry;
        entry.insert(QStringLiteral("timestamp"), Json::timestampUtc());
        entry.insert(QStringLiteral("action"), QStringLiteral("set"));
        entry.insert(QStringLiteral("device_uuid"), session->info().uuid);
        entry.insert(QStringLiteral("firmware_version"), session->info().firmwareVersion);
        entry.insert(QStringLiteral("section"), section);
        entry.insert(QStringLiteral("changes"), journalChanges);
        entry.insert(QStringLiteral("backup"), backupPath);
        entry.insert(QStringLiteral("result"), QStringLiteral("ok"));
        entry.insert(QStringLiteral("error_code"), QJsonValue(QJsonValue::Null));
        svc.appendJournal(entry);
        QJsonObject afterCommits;
        afterCommits.insert(section, snapshotAfter(section, changes));
        historyData.insert(QStringLiteral("after_commits"), afterCommits);
        data.insert(QStringLiteral("history"), historyData);
        data.insert(QStringLiteral("applied"), true);
        data.insert(QStringLiteral("backup"), backupPath);
        data.insert(QStringLiteral("verified"), true);
        printJson(Json::successEnvelope(m_commandForErrors, data));
        return 0;
    }
    if (sub == QStringLiteral("backup")) {
        if (!opts.hasOutput) argError(QStringLiteral("config backup requires --output <file>"));
        if (!args.isEmpty()) argError(QStringLiteral("config backup takes no positional arguments"));
        svc.ensureMetadata();
        QStringList sections;
        if (opts.hasSections) {
            for (const QString &s : opts.sections) ensureSection(s);
            for (const QString &s : ConfigService::allSections()) if (opts.sections.contains(s)) sections.append(s);
        } else {
            sections = ConfigService::allSections();
        }
        QMap<QString, QString> xmls;
        for (const QString &s : sections) {
            svc.readSection(s);
            xmls.insert(s, svc.xmlFor(s, svc.live(s)));
        }
        QJsonObject root = svc.buildBackupObject(xmls, session->info());
        QString err;
        if (!svc.writeBackupFile(opts.output, root, &err)) {
            throw AppError(ErrorCode::InvalidArgument, QStringLiteral("Could not write backup file: %1").arg(err),
                           QJsonObject{{QStringLiteral("file"), opts.output}});
        }
        QJsonObject data;
        data.insert(QStringLiteral("file"), opts.output);
        data.insert(QStringLiteral("sections"), QJsonArray::fromStringList(sections));
        data.insert(QStringLiteral("device"), deviceSummary(session->info()));
        printJson(Json::successEnvelope(m_commandForErrors, data));
        return 0;
    }
    if (sub == QStringLiteral("diff")) {
        if (args.size() != 1) argError(QStringLiteral("config diff requires <backup.json>"));
        svc.ensureMetadata();
        BackupData backup = svc.loadBackupFile(args.at(0));
        QStringList selected = resolveSections(opts.hasSections ? &opts.sections : nullptr, backup.sections, true);
        if (selected.isEmpty()) argError(QStringLiteral("No sections selected for diff"));
        QJsonObject sectionsObj;
        for (const QString &sec : selected) {
            auto backupCfg = svc.parseXmlForSection(sec, backup.xmlBySection.value(sec));
            auto backupNames = svc.parameterNamesPresentInXml(backup.xmlBySection.value(sec));
            svc.readSection(sec);
            QJsonArray changes, onlyDevice, onlyBackup;
            QStringList deviceNames;
            for (const QString &n : svc.meta(sec).getParamOrder()) {
                ConfigParam *p = svc.meta(sec).getParam(n);
                if (!p || p->type == CFG_T_UNDEFINED) continue;
                deviceNames.append(n);
                if (!backupNames.contains(n)) {
                    onlyDevice.append(n);
                    continue;
                }
                QJsonValue dv = svc.canonicalValue(svc.live(sec), n);
                QJsonValue bv = svc.canonicalValue(*backupCfg, n);
                if (!svc.valuesEqualForChange(svc.live(sec), n, dv, bv)) {
                    QJsonObject c;
                    c.insert(QStringLiteral("name"), n);
                    c.insert(QStringLiteral("old"), dv);
                    c.insert(QStringLiteral("new"), bv);
                    changes.append(c);
                }
            }
            for (const QString &n : backupNames) {
                if (!deviceNames.contains(n)) onlyBackup.append(n);
            }
            QJsonObject so;
            so.insert(QStringLiteral("changes"), changes);
            so.insert(QStringLiteral("only_in_device"), onlyDevice);
            so.insert(QStringLiteral("only_in_backup"), onlyBackup);
            sectionsObj.insert(sec, so);
        }
        QJsonObject data;
        data.insert(QStringLiteral("against"), args.at(0));
        data.insert(QStringLiteral("sections"), sectionsObj);
        printJson(Json::successEnvelope(m_commandForErrors, data));
        return 0;
    }
    if (sub == QStringLiteral("restore")) {
        if (args.size() != 1) argError(QStringLiteral("config restore requires <backup.json>"));
        svc.ensureMetadata();
        BackupData backup = svc.loadBackupFile(args.at(0));
        const QString backupUuid = backup.device.value(QStringLiteral("uuid")).toString();
        const QString backupFw = backup.device.value(QStringLiteral("firmware_version")).toString();
        const QString backupHw = backup.device.value(QStringLiteral("hardware_name")).toString();
        if (backupUuid.compare(session->info().uuid, Qt::CaseInsensitive) != 0) {
            throw AppError(ErrorCode::InvalidConfiguration, QStringLiteral("Backup belongs to a different device UUID"),
                           QJsonObject{{QStringLiteral("reason"), QStringLiteral("UUID_MISMATCH")},
                                       {QStringLiteral("expected_uuid"), backupUuid},
                                       {QStringLiteral("actual_uuid"), session->info().uuid}});
        }
        QStringList mismatchedDevice;
        if (backupFw != session->info().firmwareVersion) mismatchedDevice.append(QStringLiteral("firmware_version"));
        if (backupHw != session->info().hardwareName) mismatchedDevice.append(QStringLiteral("hardware_name"));
        if (!mismatchedDevice.isEmpty()) {
            throw AppError(ErrorCode::UnsupportedFirmware, QStringLiteral("Backup does not match device firmware or hardware"),
                           QJsonObject{{QStringLiteral("reason"), QStringLiteral("DEVICE_MISMATCH")},
                                       {QStringLiteral("mismatched"), QJsonArray::fromStringList(mismatchedDevice)},
                                       {QStringLiteral("backup"), args.at(0)}});
        }
        QStringList selected = resolveSections(opts.hasSections ? &opts.sections : nullptr, backup.sections, true);
        if (selected.isEmpty()) argError(QStringLiteral("No sections selected for restore"));
        std::map<std::string, std::unique_ptr<ConfigParams>> expectedBySection;
        QMap<QString, QJsonArray> changesBySection;
        QMap<QString, bool> sectionChanged;
        for (const QString &sec : selected) {
            auto backupCfg = svc.parseXmlForSection(sec, backup.xmlBySection.value(sec));
            auto backupNames = svc.parameterNamesPresentInXml(backup.xmlBySection.value(sec));
            svc.readSection(sec);
            auto expected = std::make_unique<ConfigParams>();
            *expected = svc.live(sec);
            QJsonArray changes;
            for (const QString &n : svc.meta(sec).getParamOrder()) {
                if (!backupNames.contains(n)) continue;
                ConfigParam *p = svc.meta(sec).getParam(n);
                if (!p || p->type == CFG_T_UNDEFINED) continue;
                QJsonValue oldVal = svc.canonicalValue(svc.live(sec), n);
                QJsonValue newVal = svc.canonicalValue(*backupCfg, n);
                if (!svc.valuesEqualForChange(svc.live(sec), n, oldVal, newVal)) {
                    changes.append(svc.changeJson(sec, n, oldVal, newVal));
                }
                svc.applyCanonicalValue(*expected, n, newVal);
            }
            changesBySection.insert(sec, changes);
            sectionChanged.insert(sec, !changes.isEmpty());
            expectedBySection.emplace(sec.toStdString(), std::move(expected));
        }
        QJsonObject changesObj;
        bool anyChanges = false;
        for (const QString &sec : selected) {
            changesObj.insert(sec, changesBySection.value(sec));
            if (sectionChanged.value(sec)) anyChanges = true;
        }
        QJsonObject data;
        data.insert(QStringLiteral("dry_run"), !opts.apply);
        data.insert(QStringLiteral("source"), args.at(0));
        data.insert(QStringLiteral("sections"), QJsonArray::fromStringList(selected));
        if (!anyChanges) {
            data.insert(QStringLiteral("applied"), false);
            data.insert(QStringLiteral("backup"), QJsonValue(QJsonValue::Null));
            data.insert(QStringLiteral("verified"), true);
            data.insert(QStringLiteral("changes"), changesObj);
            printJson(Json::successEnvelope(m_commandForErrors, data));
            return 0;
        }
        if (!opts.apply) {
            data.insert(QStringLiteral("applied"), false);
            data.insert(QStringLiteral("backup"), QJsonValue(QJsonValue::Null));
            data.insert(QStringLiteral("verified"), QJsonValue(QJsonValue::Null));
            data.insert(QStringLiteral("changes"), changesObj);
            printJson(Json::successEnvelope(m_commandForErrors, data));
            return 0;
        }
        if (!selected.isEmpty()) activeFaultCheck(selected.first());
        QMap<QString, QString> currentXml;
        for (const QString &sec : selected) currentXml.insert(sec, svc.xmlFor(sec, svc.live(sec)));
        BackupData autoBackup;
        autoBackup.root = svc.buildBackupObject(currentXml, session->info());
        autoBackup.device = autoBackup.root.value(QStringLiteral("device")).toObject();
        autoBackup.xmlBySection = currentXml;
        autoBackup.sections = selected;
        QString backupPath = svc.writeAutoBackup(autoBackup);
        QJsonObject mismatchedSections;
        for (const QString &sec : selected) {
            if (!sectionChanged.value(sec)) continue;
            ConfigParams &expected = *expectedBySection.at(sec.toStdString());
            svc.writeSection(sec, expected);
            svc.readSection(sec);
            QStringList mismatched = svc.diffParamNames(sec, expected, svc.live(sec), true);
            if (!mismatched.isEmpty()) mismatchedSections.insert(sec, QJsonArray::fromStringList(mismatched));
        }
        if (!mismatchedSections.isEmpty()) {
            QJsonObject details{{QStringLiteral("sections"), mismatchedSections}, {QStringLiteral("backup"), backupPath}};
            if (mismatchedSections.size() == 1) {
                QString sec = mismatchedSections.keys().first();
                details.insert(QStringLiteral("section"), sec);
                details.insert(QStringLiteral("mismatched"), mismatchedSections.value(sec));
            }
            throw AppError(ErrorCode::VerificationFailed,
                           QStringLiteral("Read-back does not match the backup configuration"), details);
        }
        QJsonObject journalChanges;
        for (const QString &sec : selected) {
            QJsonArray arr;
            for (const QJsonValue &v : changesBySection.value(sec)) {
                QJsonObject c = v.toObject();
                QJsonObject j;
                j.insert(QStringLiteral("name"), c.value(QStringLiteral("name")));
                j.insert(QStringLiteral("old"), c.value(QStringLiteral("old")));
                j.insert(QStringLiteral("new"), c.value(QStringLiteral("new")));
                arr.append(j);
            }
            journalChanges.insert(sec, arr);
        }
        QJsonObject entry;
        entry.insert(QStringLiteral("timestamp"), Json::timestampUtc());
        entry.insert(QStringLiteral("action"), QStringLiteral("restore"));
        entry.insert(QStringLiteral("device_uuid"), session->info().uuid);
        entry.insert(QStringLiteral("firmware_version"), session->info().firmwareVersion);
        entry.insert(QStringLiteral("section"), selected.join(QLatin1Char(',')));
        entry.insert(QStringLiteral("sections"), QJsonArray::fromStringList(selected));
        entry.insert(QStringLiteral("changes"), journalChanges);
        entry.insert(QStringLiteral("backup"), backupPath);
        entry.insert(QStringLiteral("result"), QStringLiteral("ok"));
        entry.insert(QStringLiteral("error_code"), QJsonValue(QJsonValue::Null));
        svc.appendJournal(entry);
        QJsonObject afterCommits;
        for (const QString &sec : selected) {
            if (!sectionChanged.value(sec)) continue;
            afterCommits.insert(sec, snapshotAfter(sec, changesBySection.value(sec)));
        }
        historyData.insert(QStringLiteral("after_commits"), afterCommits);
        data.insert(QStringLiteral("history"), historyData);
        data.insert(QStringLiteral("applied"), true);
        data.insert(QStringLiteral("backup"), backupPath);
        data.insert(QStringLiteral("verified"), true);
        data.insert(QStringLiteral("changes"), changesObj);
        printJson(Json::successEnvelope(m_commandForErrors, data));
        return 0;
    }
    argError(QStringLiteral("Unknown config subcommand"));
}


static QJsonObject snapshotAllSupported(DeviceSession &session, ConfigService &svc, HistoryService &history,
                                        const Options &opts, const QString &requestId, const QString &action) {
    svc.ensureMetadata();
    QStringList supported{QStringLiteral("motor"), QStringLiteral("app")};
    if (svc.hasCustom()) supported.append(QStringLiteral("custom"));
    QJsonObject commits;
    for (const QString &sec : supported) {
        const QJsonObject lastReq = history.lastRequest(session.info().uuid, sec);
        if (!lastReq.isEmpty() && lastReq.value(QStringLiteral("request_id")).toString() == requestId) {
            commits.insert(sec, history.branchHead(history.branchName(session.info().uuid, sec)));
            continue;
        }
        svc.readSection(sec);
        QJsonObject params = flattenParameters(svc.getJson(sec));
        QJsonArray externalChanges;
        const QJsonObject prev = history.lastSnapshot(session.info().uuid, sec);
        if (!prev.isEmpty()) {
            QJsonObject prevParams = prev;
            prevParams.remove(QStringLiteral("_commit"));
            externalChanges = parameterDiff(prevParams, params);
        }
        HistoryService::SnapshotInput in;
        in.uuid = session.info().uuid;
        in.section = sec;
        in.firmwareVersion = session.info().firmwareVersion;
        in.hardwareName = session.info().hardwareName;
        in.xml = svc.xmlFor(sec, svc.live(sec));
        in.parameters = params;
        in.requestId = requestId;
        in.requestText = opts.hasRequestText ? opts.requestText : QString();
        in.reason = opts.hasReason ? opts.reason : QString();
        in.action = action;
        in.phase = QStringLiteral("BEFORE");
        in.changes = externalChanges;
        in.result = externalChanges.isEmpty()
                        ? QStringLiteral("Исходное состояние сохранено; запись не выполнялась")
                        : QStringLiteral("Обнаружены изменения, выполненные вне агента (EXTERNAL_CHANGE)");
        commits.insert(sec, history.snapshot(in));
    }
    return commits;
}

int App::runHistory(const QString &sub, const Options &opts, const QStringList &args) {
    HistoryService history(opts.hasHistoryDir ? opts.historyDir : QString());
    const QString requestId = ensureRequestId(opts);
    if (sub == QStringLiteral("init")) {
        history.init();
        QJsonObject data;
        data.insert(QStringLiteral("repository"), history.rootPath());
        data.insert(QStringLiteral("initialized"), true);
        printJson(Json::successEnvelope(m_commandForErrors, data));
        return 0;
    }
    if (sub == QStringLiteral("snapshot")) {
        auto session = connectDevice(opts);
        ConfigService svc(session.get(), opts.timeoutMs);
        svc.ensureMetadata();
        QStringList supported{QStringLiteral("motor"), QStringLiteral("app")};
        if (svc.hasCustom()) supported.append(QStringLiteral("custom"));
        QJsonObject commits;
        for (const QString &sec : supported) {
            const QJsonObject lastReq = history.lastRequest(session->info().uuid, sec);
            if (!lastReq.isEmpty() && lastReq.value(QStringLiteral("request_id")).toString() == requestId) {
                commits.insert(sec, history.branchHead(history.branchName(session->info().uuid, sec)));
                continue;
            }
            svc.readSection(sec);
            QJsonObject params = flattenParameters(svc.getJson(sec));
            QJsonArray externalChanges;
            const QJsonObject prev = history.lastSnapshot(session->info().uuid, sec);
            if (!prev.isEmpty()) {
                QJsonObject prevParams = prev;
                prevParams.remove(QStringLiteral("_commit"));
                externalChanges = parameterDiff(prevParams, params);
            }
            HistoryService::SnapshotInput in;
            in.uuid = session->info().uuid;
            in.section = sec;
            in.firmwareVersion = session->info().firmwareVersion;
            in.hardwareName = session->info().hardwareName;
            in.xml = svc.xmlFor(sec, svc.live(sec));
            in.parameters = params;
            in.requestId = requestId;
            in.requestText = opts.hasRequestText ? opts.requestText : QString();
            in.reason = opts.hasReason ? opts.reason : QString();
            in.action = QStringLiteral("Снимок состояния контроллера по запросу");
            in.phase = QStringLiteral("BEFORE");
            in.changes = externalChanges;
            commits.insert(sec, history.snapshot(in));
        }
        QJsonObject data;
        data.insert(QStringLiteral("repository"), history.rootPath());
        data.insert(QStringLiteral("request_id"), requestId);
        data.insert(QStringLiteral("uuid"), session->info().uuid);
        data.insert(QStringLiteral("commits"), commits);
        printJson(Json::successEnvelope(m_commandForErrors, data));
        return 0;
    }
    if (sub == QStringLiteral("devices")) {
        QJsonObject data;
        data.insert(QStringLiteral("repository"), history.rootPath());
        data.insert(QStringLiteral("devices"), history.devices());
        printJson(Json::successEnvelope(m_commandForErrors, data));
        return 0;
    }
    if (sub == QStringLiteral("branches")) {
        QJsonObject data;
        data.insert(QStringLiteral("repository"), history.rootPath());
        data.insert(QStringLiteral("branches"), history.branches());
        printJson(Json::successEnvelope(m_commandForErrors, data));
        return 0;
    }
    if (sub == QStringLiteral("log")) {
        QString branch = opts.hasBranch ? opts.branch : history.branchName(opts.uuid, args.at(0));
        printJson(Json::successEnvelope(m_commandForErrors, history.log(branch)));
        return 0;
    }
    if (sub == QStringLiteral("show")) {
        printJson(Json::successEnvelope(m_commandForErrors, history.show(opts.commit)));
        return 0;
    }
    if (sub == QStringLiteral("diff")) {
        printJson(Json::successEnvelope(m_commandForErrors, history.diff(opts.fromCommit, opts.toCommit)));
        return 0;
    }
    if (sub == QStringLiteral("verify")) {
        printJson(Json::successEnvelope(m_commandForErrors, history.verify()));
        return 0;
    }
    if (sub == QStringLiteral("export")) {
        QString path = history.exportSnapshot(opts.commit, opts.output);
        QJsonObject data;
        data.insert(QStringLiteral("commit"), opts.commit);
        data.insert(QStringLiteral("file"), path);
        printJson(Json::successEnvelope(m_commandForErrors, data));
        return 0;
    }
    if (sub == QStringLiteral("restore")) {
        const QJsonObject shown = history.show(opts.commit);
        const QJsonObject req = shown.value(QStringLiteral("request")).toObject();
        const QJsonObject dev = shown.value(QStringLiteral("device")).toObject();
        const QString section = req.value(QStringLiteral("section")).toString();
        if (!ConfigService::isValidSection(section)) {
            throw AppError(ErrorCode::InvalidArgument, QStringLiteral("History commit has no valid configuration section"),
                           QJsonObject{{QStringLiteral("commit"), opts.commit}});
        }
        const QString xml = history.fileAt(opts.commit, QStringLiteral("config.xml"));
        QJsonObject s;
        s.insert(QStringLiteral("xml"), xml);
        s.insert(QStringLiteral("sha256"), QString::fromLatin1(
            QCryptographicHash::hash(xml.toUtf8(), QCryptographicHash::Sha256).toHex()));
        QJsonObject device;
        device.insert(QStringLiteral("uuid"), dev.value(QStringLiteral("uuid")));
        device.insert(QStringLiteral("firmware_version"), dev.value(QStringLiteral("firmware_version")));
        device.insert(QStringLiteral("hardware_name"), dev.value(QStringLiteral("hardware_name")));
        QJsonObject root;
        root.insert(QStringLiteral("format"), QStringLiteral("vesc-tools-ai-backup"));
        root.insert(QStringLiteral("format_version"), 1);
        root.insert(QStringLiteral("created_at"), Json::timestampUtc());
        root.insert(QStringLiteral("device"), device);
        root.insert(QStringLiteral("sections"), QJsonObject{{section, s}});
        QTemporaryDir tmp;
        if (!tmp.isValid()) throw AppError(ErrorCode::InternalError, QStringLiteral("Could not create temporary directory"));
        const QString path = tmp.filePath(QStringLiteral("history-restore.json"));
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate) || f.write(QJsonDocument(root).toJson(QJsonDocument::Indented)) < 0) {
            throw AppError(ErrorCode::InternalError, QStringLiteral("Could not write temporary backup"));
        }
        f.close();
        Options restoreOpts = opts;
        if (!opts.hasSections) {
            restoreOpts.hasSections = true;
            restoreOpts.sections = QStringList{section};
        }
        return runConfig(QStringLiteral("restore"), restoreOpts, QStringList{path});
    }
    argError(QStringLiteral("Unknown history subcommand"));
}

static bool isAllowedSpecificOption(const QString &cmd, const QString &opt) {
    if (opt == QStringLiteral("--fields")) return cmd == QStringLiteral("status") || cmd == QStringLiteral("monitor");
    if (opt == QStringLiteral("--interval") || opt == QStringLiteral("--duration") ||
        opt == QStringLiteral("--count")) return cmd == QStringLiteral("monitor");
    if (opt == QStringLiteral("--output")) return cmd == QStringLiteral("monitor") || cmd == QStringLiteral("config backup") || cmd == QStringLiteral("history export");
    if (opt == QStringLiteral("--params-file")) return cmd == QStringLiteral("config set");
    if (opt == QStringLiteral("--dry-run") || opt == QStringLiteral("--apply"))
        return cmd == QStringLiteral("config set") || cmd == QStringLiteral("config restore") || cmd == QStringLiteral("history restore");
    if (opt == QStringLiteral("--sections"))
        return cmd == QStringLiteral("config backup") || cmd == QStringLiteral("config diff") || cmd == QStringLiteral("config restore") || cmd == QStringLiteral("history restore");
    if (opt == QStringLiteral("--request-id") || opt == QStringLiteral("--request-text") || opt == QStringLiteral("--reason") || opt == QStringLiteral("--history-dir"))
        return cmd == QStringLiteral("config get") || cmd == QStringLiteral("config list") || cmd == QStringLiteral("config describe") ||
               cmd == QStringLiteral("config set") || cmd == QStringLiteral("config backup") || cmd == QStringLiteral("config diff") ||
               cmd == QStringLiteral("config restore") || cmd == QStringLiteral("info") || cmd == QStringLiteral("scan") ||
               cmd == QStringLiteral("can scan") || cmd == QStringLiteral("status") || cmd == QStringLiteral("faults") ||
               cmd == QStringLiteral("diagnostics") || cmd == QStringLiteral("monitor") || cmd.startsWith(QStringLiteral("history "));
    if (opt == QStringLiteral("--commit")) return cmd == QStringLiteral("history show") || cmd == QStringLiteral("history restore") || cmd == QStringLiteral("history export");
    if (opt == QStringLiteral("--from") || opt == QStringLiteral("--to")) return cmd == QStringLiteral("history diff");
    if (opt == QStringLiteral("--branch") || opt == QStringLiteral("--uuid")) return cmd == QStringLiteral("history log");
    return false;
}

static bool isGlobalOption(const QString &opt) {
    return opt == QStringLiteral("--port") || opt == QStringLiteral("--can-id") || opt == QStringLiteral("--timeout") ||
           opt == QStringLiteral("--json") || opt == QStringLiteral("--compact") || opt == QStringLiteral("--verbose") ||
           opt == QStringLiteral("--help") || opt == QStringLiteral("-h") || opt == QStringLiteral("--version");
}

int App::dispatch(const Options &opts) {
    if (opts.help) return runHelp(opts.positionals);

    QStringList p = opts.positionals;
    QString cmd;
    QStringList args;
    QString configSub;

    if (opts.versionFlag && p.isEmpty()) {
        cmd = QStringLiteral("version");
    } else if (p.isEmpty()) {
        argError(QStringLiteral("Command is required"));
    } else if (p.at(0) == QStringLiteral("config")) {
        if (p.size() < 2) {
            m_commandForErrors = QStringLiteral("config");
            argError(QStringLiteral("config requires a subcommand"));
        }
        static const QStringList subs = {QStringLiteral("get"), QStringLiteral("list"), QStringLiteral("describe"),
                                         QStringLiteral("set"), QStringLiteral("backup"), QStringLiteral("diff"),
                                         QStringLiteral("restore")};
        configSub = p.at(1);
        if (!subs.contains(configSub)) {
            m_commandForErrors = QStringLiteral("config");
            argError(QStringLiteral("Unknown config subcommand: %1").arg(configSub),
                     QJsonObject{{QStringLiteral("subcommand"), configSub}});
        }
        cmd = QStringLiteral("config ") + configSub;
        args = p.mid(2);
    } else if (p.at(0) == QStringLiteral("history")) {
        if (p.size() < 2) {
            m_commandForErrors = QStringLiteral("history");
            argError(QStringLiteral("history requires a subcommand"));
        }
        static const QStringList hsubs = {QStringLiteral("init"), QStringLiteral("snapshot"), QStringLiteral("devices"),
                                          QStringLiteral("branches"), QStringLiteral("log"), QStringLiteral("show"),
                                          QStringLiteral("diff"), QStringLiteral("restore"), QStringLiteral("verify"),
                                          QStringLiteral("export")};
        configSub = p.at(1);
        if (!hsubs.contains(configSub)) {
            m_commandForErrors = QStringLiteral("history");
            argError(QStringLiteral("Unknown history subcommand: %1").arg(configSub),
                     QJsonObject{{QStringLiteral("subcommand"), configSub}});
        }
        cmd = QStringLiteral("history ") + configSub;
        args = p.mid(2);
    } else if (p.at(0) == QStringLiteral("can")) {
        if (p.size() < 2 || p.at(1) != QStringLiteral("scan")) {
            m_commandForErrors = QStringLiteral("can");
            argError(QStringLiteral("Unknown can subcommand"));
        }
        cmd = QStringLiteral("can scan");
        args = p.mid(2);
    } else {
        cmd = p.at(0);
        args = p.mid(1);
    }
    m_commandForErrors = cmd;

    static const QStringList validCommands = {
        QStringLiteral("version"), QStringLiteral("help"), QStringLiteral("commands"), QStringLiteral("capabilities"),
        QStringLiteral("schema"), QStringLiteral("ports"), QStringLiteral("scan"), QStringLiteral("info"),
        QStringLiteral("can scan"), QStringLiteral("status"), QStringLiteral("faults"), QStringLiteral("diagnostics"),
        QStringLiteral("monitor"), QStringLiteral("config get"), QStringLiteral("config list"),
        QStringLiteral("config describe"), QStringLiteral("config set"), QStringLiteral("config backup"),
        QStringLiteral("config diff"), QStringLiteral("config restore"),
        QStringLiteral("history init"), QStringLiteral("history snapshot"), QStringLiteral("history devices"),
        QStringLiteral("history branches"), QStringLiteral("history log"), QStringLiteral("history show"),
        QStringLiteral("history diff"), QStringLiteral("history restore"), QStringLiteral("history verify"),
        QStringLiteral("history export")
    };
    if (!validCommands.contains(cmd)) {
        argError(QStringLiteral("Unknown command: %1").arg(cmd), QJsonObject{{QStringLiteral("command"), cmd}});
    }
    // Validate that command-specific options belong to this command and that global options are well-formed.
    for (const QString &opt : opts.usedOptions) {
        if (isGlobalOption(opt)) continue;
        if (!isAllowedSpecificOption(cmd, opt)) {
            argError(QStringLiteral("Option %1 is not valid for command %2").arg(opt, cmd),
                     QJsonObject{{QStringLiteral("option"), opt}, {QStringLiteral("command"), cmd}});
        }
    }
    // Validate positional arity before touching hardware.
    auto requireExact = [&](int n) {
        if (args.size() != n) argError(QStringLiteral("%1 requires %2 positional argument(s)").arg(cmd).arg(n),
                                       QJsonObject{{QStringLiteral("expected"), n}, {QStringLiteral("actual"), args.size()}});
    };
    if (cmd == QStringLiteral("version") || cmd == QStringLiteral("commands") || cmd == QStringLiteral("capabilities") ||
        cmd == QStringLiteral("ports") || cmd == QStringLiteral("scan") || cmd == QStringLiteral("info") ||
        cmd == QStringLiteral("can scan") || cmd == QStringLiteral("status") || cmd == QStringLiteral("faults") ||
        cmd == QStringLiteral("diagnostics") || cmd == QStringLiteral("monitor") || cmd == QStringLiteral("config backup")) {
        requireExact(0);
    } else if (cmd == QStringLiteral("config get")) {
        if (args.size() < 1 || args.size() > 2) argError(QStringLiteral("config get requires <section> [name]"));
    } else if (cmd == QStringLiteral("config list")) {
        requireExact(1);
    } else if (cmd == QStringLiteral("config describe")) {
        requireExact(2);
    } else if (cmd == QStringLiteral("config set")) {
        if (opts.hasParamsFile) {
            if (args.size() != 1) argError(QStringLiteral("config set with --params-file requires only <section>"));
        } else {
            if (args.size() != 3) argError(QStringLiteral("config set requires <section> <name> <value> or <section> --params-file <file>"));
        }
    } else if (cmd == QStringLiteral("config diff") || cmd == QStringLiteral("config restore")) {
        requireExact(1);
    } else if (cmd == QStringLiteral("history init") || cmd == QStringLiteral("history snapshot") ||
               cmd == QStringLiteral("history devices") || cmd == QStringLiteral("history branches") ||
               cmd == QStringLiteral("history verify") || cmd == QStringLiteral("history show") ||
               cmd == QStringLiteral("history restore") ||
               cmd == QStringLiteral("history diff") || cmd == QStringLiteral("history export")) {
        requireExact(0);
    }
    if (cmd.startsWith(QStringLiteral("history "))) {
        if (cmd == QStringLiteral("history log")) {
            if (opts.hasBranch) {
                requireExact(0);
            } else if (opts.hasUuid) {
                requireExact(1);
            } else {
                argError(QStringLiteral("history log requires --branch <name> or --uuid <uuid> <section>"));
            }
        }
        if (cmd == QStringLiteral("history show") && !opts.hasCommit) argError(QStringLiteral("history show requires --commit <hash>"));
        if (cmd == QStringLiteral("history diff") && (!opts.hasFrom || !opts.hasTo))
            argError(QStringLiteral("history diff requires --from <hash> and --to <hash>"));
        if (cmd == QStringLiteral("history restore") && !opts.hasCommit) argError(QStringLiteral("history restore requires --commit <hash>"));
        if (cmd == QStringLiteral("history export")) {
            if (!opts.hasCommit) argError(QStringLiteral("history export requires --commit <hash>"));
            if (!opts.hasOutput) argError(QStringLiteral("history export requires --output <file>"));
        }
    }
    if (cmd == QStringLiteral("can scan") && !opts.hasPort) {
        argError(QStringLiteral("can scan requires --port <device>"));
    }
    if (cmd == QStringLiteral("config backup") && !opts.hasOutput) {
        argError(QStringLiteral("config backup requires --output <file>"));
    }
    // Validate --fields early so bad input fails with INVALID_ARGUMENT even without a device.
    if (cmd == QStringLiteral("status") || cmd == QStringLiteral("monitor")) selectedFields(opts);
    // Validate config section names before opening any device.
    if (cmd == QStringLiteral("config get") || cmd == QStringLiteral("config list") ||
        cmd == QStringLiteral("config describe") || cmd == QStringLiteral("config set")) {
        if (!ConfigService::isValidSection(args.at(0))) {
            throw AppError(ErrorCode::InvalidConfiguration, QStringLiteral("Unknown configuration section"),
                           QJsonObject{{QStringLiteral("section"), args.at(0)}, {QStringLiteral("reason"), QStringLiteral("UNKNOWN_SECTION")}});
        }
    }

    if (cmd == QStringLiteral("version")) {
        printJson(Json::successEnvelope(cmd, Schema::versionInfo()));
        return 0;
    }
    if (cmd == QStringLiteral("commands")) {
        QJsonObject data;
        data.insert(QStringLiteral("commands"), Schema::commandList());
        printJson(Json::successEnvelope(cmd, data));
        return 0;
    }
    if (cmd == QStringLiteral("capabilities")) {
        printJson(Json::successEnvelope(cmd, Schema::capabilities()));
        return 0;
    }
    if (cmd == QStringLiteral("schema")) {
        if (args.isEmpty()) {
            QJsonObject data;
            data.insert(QStringLiteral("schemas"), QJsonArray::fromStringList(Schema::names()));
            printJson(Json::successEnvelope(cmd, data));
            return 0;
        }
        QString name = args.join(QLatin1Char(' '));
        if (!Schema::has(name)) {
            argError(QStringLiteral("Unknown schema: %1").arg(name), QJsonObject{{QStringLiteral("schema"), name}});
        }
        printJson(Json::successEnvelope(cmd, Schema::get(name)));
        return 0;
    }
    if (cmd == QStringLiteral("ports")) {
        QJsonObject data;
        data.insert(QStringLiteral("ports"), DeviceSession::listPorts());
        printJson(Json::successEnvelope(cmd, data));
        return 0;
    }
    if (cmd == QStringLiteral("scan")) {
        QJsonArray devices;
        if (opts.hasPort) {
            if (!portLooksPresent(opts.port)) {
                throw AppError(ErrorCode::DeviceNotFound, QStringLiteral("Serial port not found"),
                               QJsonObject{{QStringLiteral("port"), opts.port}});
            }
            auto session = std::make_unique<DeviceSession>();
            try {
                session->open(opts.port, opts.hasCanId ? opts.canId : -1, opts.timeoutMs);
                DeviceInfo info = session->requestFirmwareInfo(opts.timeoutMs);
                QJsonObject d;
                d.insert(QStringLiteral("port"), opts.port);
                d.insert(QStringLiteral("can_id"), QJsonValue(QJsonValue::Null));
                d.insert(QStringLiteral("uuid"), info.uuid);
                d.insert(QStringLiteral("firmware_version"), info.firmwareVersion);
                d.insert(QStringLiteral("hardware_name"), info.hardwareName);
                devices.append(d);
            } catch (const AppError &e) {
                if (e.code() == ErrorCode::Timeout) {
                    throw AppError(ErrorCode::DeviceNotFound,
                                   QStringLiteral("No compatible controller found on port %1").arg(opts.port),
                                   QJsonObject{{QStringLiteral("port"), opts.port}});
                }
                throw;
            }
        } else {
            for (const QSerialPortInfo &pi : QSerialPortInfo::availablePorts()) {
                auto session = std::make_unique<DeviceSession>();
                QString port = pi.portName();
                try {
                    const int probeTimeout = qMin(opts.timeoutMs, 1000);
                    session->open(port, opts.hasCanId ? opts.canId : -1, probeTimeout);
                    DeviceInfo info = session->requestFirmwareInfo(probeTimeout);
                    QJsonObject d;
                    d.insert(QStringLiteral("port"), port);
                    d.insert(QStringLiteral("can_id"), QJsonValue(QJsonValue::Null));
                    d.insert(QStringLiteral("uuid"), info.uuid);
                    d.insert(QStringLiteral("firmware_version"), info.firmwareVersion);
                    d.insert(QStringLiteral("hardware_name"), info.hardwareName);
                    devices.append(d);
                } catch (const AppError &) {
                    session->close();
                }
            }
        }
        QJsonObject data;
        data.insert(QStringLiteral("devices"), devices);
        printJson(Json::successEnvelope(cmd, data));
        return 0;
    }
    auto snapshotRequest = [&](DeviceSession &session) {
        HistoryService history(opts.hasHistoryDir ? opts.historyDir : QString());
        ConfigService svc(&session, opts.timeoutMs);
        snapshotAllSupported(session, svc, history, opts, ensureRequestId(opts),
                             QStringLiteral("Фиксация состояния перед командой %1").arg(cmd));
    };
    if (cmd == QStringLiteral("info")) {
        auto session = connectDevice(opts);
        snapshotRequest(*session);
        printJson(Json::successEnvelope(cmd, session->info().toJson()));
        return 0;
    }
    if (cmd == QStringLiteral("can scan")) {
        auto session = connectDevice(opts);
        QVector<int> ids = session->scanCan(opts.timeoutMs);
        QJsonArray devices;
        for (int id : ids) {
            QJsonObject d;
            d.insert(QStringLiteral("can_id"), id);
            d.insert(QStringLiteral("uuid"), QJsonValue(QJsonValue::Null));
            d.insert(QStringLiteral("firmware_version"), QJsonValue(QJsonValue::Null));
            d.insert(QStringLiteral("hardware_name"), QJsonValue(QJsonValue::Null));
            devices.append(d);
        }
        QJsonObject data;
        data.insert(QStringLiteral("port"), session->port());
        data.insert(QStringLiteral("devices"), devices);
        printJson(Json::successEnvelope(cmd, data));
        return 0;
    }
    if (cmd == QStringLiteral("status")) {
        auto session = connectDevice(opts);
        snapshotRequest(*session);
        MC_VALUES values = session->readValues(opts.timeoutMs);
        printJson(Json::successEnvelope(cmd, filterStatus(statusObject(values), selectedFields(opts), *session, opts.timeoutMs)));
        return 0;
    }
    if (cmd == QStringLiteral("faults")) {
        auto session = connectDevice(opts);
        snapshotRequest(*session);
        MC_VALUES values = session->readValues(opts.timeoutMs);
        QJsonObject data;
        data.insert(QStringLiteral("fault"), Commands::faultToStr(values.fault_code));
        printJson(Json::successEnvelope(cmd, data));
        return 0;
    }
    if (cmd == QStringLiteral("diagnostics")) {
        auto session = connectDevice(opts);
        snapshotRequest(*session);
        MC_VALUES values = session->readValues(opts.timeoutMs);
        QJsonObject full = statusObject(values);
        QJsonObject data;
        data.insert(QStringLiteral("device"), session->info().toJson());
        data.insert(QStringLiteral("status"), full);
        data.insert(QStringLiteral("fault"), full.value(QStringLiteral("fault")));
        printJson(Json::successEnvelope(cmd, data));
        return 0;
    }
    if (cmd == QStringLiteral("monitor")) {
        auto session = connectDevice(opts);
        snapshotRequest(*session);
        return runMonitor(*session, opts);
    }
    if (cmd.startsWith(QStringLiteral("history "))) {
        return runHistory(configSub, opts, args);
    }
    if (cmd.startsWith(QStringLiteral("config "))) {
        return runConfig(configSub, opts, args);
    }
    argError(QStringLiteral("Unknown command"));
}

int App::run(const QStringList &args) {
    try {
        m_opts = parseOptions(args);
    } catch (const AppError &e) {
        m_commandForErrors.clear();
        QJsonObject env = Json::errorEnvelope(QString(), e);
        QByteArray out = Json::serialize(env, false);
        if (!out.endsWith('\n')) out.append('\n');
        std::fwrite(out.constData(), 1, size_t(out.size()), stdout);
        std::fflush(stdout);
        return e.exitCode();
    }
    try {
        return dispatch(m_opts);
    } catch (const AppError &e) {
        printJson(Json::errorEnvelope(m_commandForErrors, e));
        return e.exitCode();
    } catch (const std::exception &e) {
        AppError internal(ErrorCode::InternalError, QStringLiteral("Unexpected error: %1").arg(QString::fromUtf8(e.what())));
        printJson(Json::errorEnvelope(m_commandForErrors, internal));
        return internal.exitCode();
    }
}
