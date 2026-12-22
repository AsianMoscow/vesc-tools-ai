#include "ConfigService.h"
#include "DeviceSession.h"
#include "HistoryService.h"
#include "Error.h"
#include "Json.h"
#include "Schema.h"
#include "Transport.h"
#include "commands.h"
#include "packet.h"
#include "vbytearray.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcessEnvironment>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QJsonArray>
#include <QProcess>
#include <QElapsedTimer>
#include <QTimer>
#ifdef Q_OS_UNIX
#include <fcntl.h>
#include <poll.h>
#include <stdlib.h>
#include <unistd.h>
#endif
#include <cmath>
#include <cstdio>

static int g_failures = 0;
static int g_checks = 0;
#define CHECK(cond, msg) do { ++g_checks; if (!(cond)) { ++g_failures; std::fprintf(stderr, "FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); } } while (0)

static QByteArray encodeFrame(const QByteArray &payload) {
    Packet p;
    QByteArray out;
    QObject::connect(&p, &Packet::dataToSend, [&](QByteArray &d) { out = d; });
    p.sendPacket(payload);
    return out;
}

enum FakeFault {
    FakeFaultNone = 0,
    FakeFaultCorruptMcConfig = 1 << 0,
    FakeFaultIgnoreMcWrite = 1 << 1
};

static void respondToVesc(const QByteArray &payload, ConfigParams &m_mc, ConfigParams &m_app, int &valuesReads, QByteArray &out, int faults = 0)
{
    out.clear();
    if (payload.isEmpty()) return;
    int id = quint8(payload.at(0));
        switch (id) {
        case COMM_FW_VERSION: {
            VByteArray vb;
            vb.vbAppendUint8(COMM_FW_VERSION);
            vb.vbAppendInt8(8);
            vb.vbAppendInt8(0);
            vb.vbAppendString(QStringLiteral("TestHW"));
            QByteArray uuid(12, '\0');
            for (int i = 0; i < 12; ++i) uuid[i] = char(i + 1);
            vb.append(uuid);
            vb.vbAppendInt8(0); // isPaired
            vb.vbAppendInt8(0); // isTestFw
            vb.vbAppendInt8(0); // hwType VESC
            vb.vbAppendInt8(0); // customConfigNum
            vb.vbAppendInt8(0); // phase filters
            vb.vbAppendInt8(0);
            vb.vbAppendInt8(0);
            vb.vbAppendUint8(0);
            vb.vbAppendString(QStringLiteral("TestFW"));
            vb.vbAppendUint32(0x12345678);
            vb.vbAppendUint8(1);
            out = vb;
        } break;
        case COMM_GET_DECODED_ADC: {
            VByteArray vb;
            vb.vbAppendUint8(COMM_GET_DECODED_ADC);
            for (double value : {0.25, 1.234, 0.75, 2.5}) vb.vbAppendDouble32(value, 1e6);
            out = vb;
        } break;
        case COMM_GET_VALUES: {
            ++valuesReads;
            VByteArray vb;
            vb.vbAppendUint8(COMM_GET_VALUES);
            vb.vbAppendDouble16(32.5, 1e1);   // temp_mos
            vb.vbAppendDouble16(28.1, 1e1);   // temp_motor
            vb.vbAppendDouble32(1.25, 1e2);   // current_motor
            vb.vbAppendDouble32(-0.5, 1e2);   // current_in
            vb.vbAppendDouble32(0.0, 1e2);    // id
            vb.vbAppendDouble32(0.0, 1e2);    // iq
            vb.vbAppendDouble16(0.1, 1e3);    // duty
            vb.vbAppendDouble32(1234.0, 1.0); // rpm
            vb.vbAppendDouble16(52.4, 1e1);   // v_in
            vb.vbAppendDouble32(1.0, 1e4);    // amp_hours
            vb.vbAppendDouble32(0.5, 1e4);
            vb.vbAppendDouble32(50.0, 1e4);
            vb.vbAppendDouble32(25.0, 1e4);
            vb.vbAppendInt32(100);
            vb.vbAppendInt32(100);
            vb.vbAppendInt8(FAULT_CODE_NONE);
            vb.vbAppendDouble32(0.0, 1e6);    // position
            vb.vbAppendUint8(7);              // vesc_id
            vb.vbAppendDouble16(31.0, 1e1);
            vb.vbAppendDouble16(32.0, 1e1);
            vb.vbAppendDouble16(33.0, 1e1);
            vb.vbAppendDouble32(0.0, 1e3);    // vd
            vb.vbAppendDouble32(0.0, 1e3);    // vq
            vb.vbAppendUint8(0);              // status
            out = vb;
        } break;
        case COMM_GET_MCCONF:
        case COMM_GET_MCCONF_DEFAULT: {
            if ((faults & FakeFaultCorruptMcConfig) && id == COMM_GET_MCCONF) {
                out = QByteArray(1, char(COMM_GET_MCCONF));
                break;
            }
            VByteArray vb;
            vb.vbAppendUint8(id);
            m_mc.serialize(vb);
            out = vb;
        } break;
        case COMM_GET_APPCONF:
        case COMM_GET_APPCONF_DEFAULT: {
            VByteArray vb;
            vb.vbAppendUint8(id);
            m_app.serialize(vb);
            out = vb;
        } break;
        case COMM_SET_MCCONF: {
            if (!(faults & FakeFaultIgnoreMcWrite)) {
                VByteArray in(payload.mid(1));
                if (m_mc.deSerialize(in)) m_mc.storeReference();
            }
            out.append(char(COMM_SET_MCCONF));
        } break;
        case COMM_SET_APPCONF: {
            VByteArray in(payload.mid(1));
            if (m_app.deSerialize(in)) m_app.storeReference();
            out.append(char(COMM_SET_APPCONF));
        } break;
        default:
            break;
        }
}

class FakeTransport : public Transport {
public:
    FakeTransport() {
        QString base = QStringLiteral(UPSTREAM_DIR) + QStringLiteral("/res/config/8.00/");
        if (!m_mc.loadParamsXml(base + QStringLiteral("parameters_mcconf.xml"))) {
            std::fprintf(stderr, "Warning: could not load fake mc metadata\n");
        }
        if (!m_app.loadParamsXml(base + QStringLiteral("parameters_appconf.xml"))) {
            std::fprintf(stderr, "Warning: could not load fake app metadata\n");
        }
        m_mc.storeReference();
        m_app.storeReference();
    }
    bool open(QString *) override { return true; }
    void close() override {}
    bool isOpen() const override { return true; }
    QString portName() const override { return QStringLiteral("FAKE"); }
    bool write(const QByteArray &data) override {
        int offset = 0;
        while (offset < data.size()) {
            quint8 start = quint8(data.at(offset));
            int lenB = start == 2 ? 1 : (start == 3 ? 2 : (start == 4 ? 3 : 0));
            if (lenB == 0) { ++offset; continue; }
            if (offset + 1 + lenB > data.size()) break;
            int len = 0;
            for (int i = 0; i < lenB; ++i) len = (len << 8) | quint8(data.at(offset + 1 + i));
            int header = 1 + lenB;
            if (offset + header + len + 3 > data.size()) break;
            QByteArray payload = data.mid(offset + header, len);
            offset += header + len + 3;
            handle(payload);
        }
        return true;
    }
    ConfigParams &deviceMc() { return m_mc; }
    ConfigParams &deviceApp() { return m_app; }
    int valuesReads = 0;
    int faults = FakeFaultNone;

private:
    void inject(const QByteArray &payload) { emit dataReceived(encodeFrame(payload)); }
    void handle(const QByteArray &payload) {
        QByteArray out;
        respondToVesc(payload, m_mc, m_app, valuesReads, out, faults);
        if (!out.isEmpty()) inject(out);
    }
    ConfigParams m_mc;
    ConfigParams m_app;
};

static void testSchemaAndJson() {
    CHECK(Schema::names().contains(QStringLiteral("status")), "schema names include status");
    CHECK(Schema::get(QStringLiteral("status")).value(QStringLiteral("type")).toString() == QStringLiteral("object"), "status schema object");
    CHECK(Schema::commandList().size() >= 20, "command list populated");
    QJsonObject data{{QStringLiteral("x"), 1.0}};
    QJsonObject ok = Json::successEnvelope(QStringLiteral("version"), data);
    CHECK(ok.value(QStringLiteral("ok")).toBool() == true, "success envelope ok");
    CHECK(ok.value(QStringLiteral("api_version")).toString() == QStringLiteral("1.0"), "api version");
    AppError e(ErrorCode::Timeout, QStringLiteral("timed out"));
    QJsonObject err = Json::errorEnvelope(QStringLiteral("status"), e);
    CHECK(err.value(QStringLiteral("error")).toObject().value(QStringLiteral("code")).toString() == QStringLiteral("TIMEOUT"), "error code TIMEOUT");
    CHECK(e.exitCode() == 5 && e.retryable(), "timeout exit/retryable");
    CHECK(Json::successEnvelope(QStringLiteral("x"), data).value(QStringLiteral("command")).toString() == QStringLiteral("x"), "command name");
    QJsonObject cfgSetArgs = Schema::argumentsFor(QStringLiteral("config set"));
    CHECK(cfgSetArgs.value(QStringLiteral("positionals")).toObject().value(QStringLiteral("min")).toInt() == 1,
          "config set arguments have positional schema");
    CHECK(cfgSetArgs.value(QStringLiteral("options")).toObject().contains(QStringLiteral("--params-file")),
          "config set arguments include --params-file");
    CHECK(cfgSetArgs.value(QStringLiteral("variants")).toArray().size() == 2,
          "config set argument variants describe both forms");
    QJsonObject backupArgs = Schema::argumentsFor(QStringLiteral("config backup"));
    CHECK(backupArgs.value(QStringLiteral("required_options")).toArray().contains(QStringLiteral("--output")),
          "config backup requires --output in argument schema");
    QJsonObject logArgs = Schema::argumentsFor(QStringLiteral("history log"));
    CHECK(logArgs.value(QStringLiteral("variants")).toArray().size() == 2,
          "history log argument variants describe --branch and --uuid");
    CHECK(!Schema::get(QStringLiteral("envelope")).contains(QStringLiteral("arguments")),
          "envelope schema has no CLI arguments");
    for (const QString &n : Schema::names()) {
        if (n == QStringLiteral("envelope") || n == QStringLiteral("error")) continue;
        QJsonObject sc = Schema::get(n);
        CHECK(sc.contains(QStringLiteral("arguments")) && sc.value(QStringLiteral("arguments")).toObject().contains(QStringLiteral("options")),
              qPrintable(QStringLiteral("schema %1 exposes argument schema").arg(n)));
    }
    AppError wf(ErrorCode::WriteFailed, QStringLiteral("write rejected"));
    CHECK(wf.exitCode() == 9 && !wf.retryable(), "write failed exit 9");
}

static void testMetadataAndValidation() {
    DeviceSession session;
    DeviceInfo info;
    info.major = 8; info.minor = 0; info.firmwareVersion = QStringLiteral("8.00");
    info.uuid = QStringLiteral("0102030405060708090a0b0c"); info.hardwareName = QStringLiteral("TestHW");
    info.customConfigNum = 0;
    session.setInfoForTests(info);
    ConfigService svc(&session, 500);
    svc.ensureMetadata();
    QJsonObject list = svc.listJson(QStringLiteral("motor"));
    QJsonArray arr = list.value(QStringLiteral("parameters")).toArray();
    CHECK(!arr.isEmpty(), "motor metadata has parameters");
    QString doubleName, intName, enumName, boolName, stringName;
    for (const QJsonValue &v : arr) {
        QJsonObject o = v.toObject();
        QString t = o.value(QStringLiteral("type")).toString();
        QString n = o.value(QStringLiteral("name")).toString();
        if (doubleName.isEmpty() && t == QStringLiteral("double")) doubleName = n;
        if (intName.isEmpty() && t == QStringLiteral("int")) intName = n;
        if (enumName.isEmpty() && t == QStringLiteral("enum")) enumName = n;
        if (boolName.isEmpty() && t == QStringLiteral("bool")) boolName = n;
        if (stringName.isEmpty() && t == QStringLiteral("string")) stringName = n;
    }
    CHECK(!doubleName.isEmpty() && !intName.isEmpty() && !enumName.isEmpty() && !boolName.isEmpty(), "all basic metadata types exist");
    QJsonObject desc = svc.describeJson(QStringLiteral("motor"), doubleName);
    CHECK(desc.value(QStringLiteral("type")).toString() == QStringLiteral("double"), "describe type");
    CHECK(desc.contains(QStringLiteral("min")) && desc.contains(QStringLiteral("max")), "describe range present");
    bool threw = false;
    try { svc.parseCliValue(QStringLiteral("motor"), QStringLiteral("no_such_param_xyz"), QStringLiteral("1")); }
    catch (const AppError &e) { threw = e.code() == ErrorCode::InvalidConfiguration && e.details().value(QStringLiteral("reason")).toString() == QStringLiteral("UNKNOWN_PARAMETER"); }
    CHECK(threw, "unknown parameter rejected");
    // Out-of-range double
    ConfigParam *dp = svc.meta(QStringLiteral("motor")).getParam(doubleName);
    if (dp) {
        QString bad = QString::number(dp->maxDouble + 1000.0, 'g', 17);
        threw = false;
        try { svc.parseCliValue(QStringLiteral("motor"), doubleName, bad); }
        catch (const AppError &e) { threw = e.code() == ErrorCode::InvalidConfiguration && e.details().value(QStringLiteral("reason")).toString() == QStringLiteral("OUT_OF_RANGE"); }
        CHECK(threw, "out-of-range double rejected");
        CHECK(svc.parseCliValue(QStringLiteral("motor"), doubleName, QString::number(dp->minDouble, 'g', 17)).isDouble(), "min double accepted");
    }
    ConfigParam *ip = svc.meta(QStringLiteral("motor")).getParam(intName);
    if (ip) {
        threw = false;
        try { svc.parseCliValue(QStringLiteral("motor"), intName, QString::number(double(ip->maxInt) + 1.0)); }
        catch (const AppError &e) { threw = e.details().value(QStringLiteral("reason")).toString() == QStringLiteral("OUT_OF_RANGE"); }
        CHECK(threw, "int out of range rejected");
        threw = false;
        try { svc.parseCliValue(QStringLiteral("motor"), intName, QStringLiteral("not-a-number")); }
        catch (const AppError &e) { threw = e.code() == ErrorCode::InvalidConfiguration; }
        CHECK(threw, "bad int rejected");
    }
    ConfigParam *ep = svc.meta(QStringLiteral("motor")).getParam(enumName);
    if (ep && !ep->enumNames.isEmpty()) {
        CHECK(svc.parseCliValue(QStringLiteral("motor"), enumName, ep->enumNames.first()).isString(), "enum name accepted");
        threw = false;
        try { svc.parseCliValue(QStringLiteral("motor"), enumName, QStringLiteral("__invalid_enum__")); }
        catch (const AppError &e) { threw = e.details().value(QStringLiteral("reason")).toString() == QStringLiteral("INVALID_ENUM"); }
        CHECK(threw, "invalid enum rejected");
    }
    ConfigParam *bp = svc.meta(QStringLiteral("motor")).getParam(boolName);
    if (bp) {
        CHECK(svc.parseCliValue(QStringLiteral("motor"), boolName, QStringLiteral("true")).toBool() == true, "bool true accepted");
        threw = false;
        try { svc.parseCliValue(QStringLiteral("motor"), boolName, QStringLiteral("1")); }
        catch (const AppError &e) { threw = e.code() == ErrorCode::InvalidConfiguration; }
        CHECK(threw, "bool 1 rejected");
    }
    if (!stringName.isEmpty()) {
        ConfigParam *sp = svc.meta(QStringLiteral("motor")).getParam(stringName);
        if (sp && sp->maxLen > 0) {
            QString tooLong(sp->maxLen + 1, QLatin1Char('x'));
            threw = false;
            try { svc.parseCliValue(QStringLiteral("motor"), stringName, tooLong); }
            catch (const AppError &e) { threw = e.details().value(QStringLiteral("reason")).toString() == QStringLiteral("STRING_TOO_LONG"); }
            CHECK(threw, "string too long rejected");
        }
    }
    // XML roundtrip and backup integrity
    svc.live(QStringLiteral("motor")) = svc.meta(QStringLiteral("motor"));
    QString xml = svc.xmlFor(QStringLiteral("motor"), svc.live(QStringLiteral("motor")));
    CHECK(xml.contains(QStringLiteral("MCConfiguration")), "xml has MCConfiguration root");
    CHECK(svc.parameterNamesPresentInXml(xml).size() > 10, "xml lists parameters");
    auto parsed = svc.parseXmlForSection(QStringLiteral("motor"), xml);
    CHECK(svc.canonicalValue(*parsed, doubleName) == svc.canonicalValue(svc.meta(QStringLiteral("motor")), doubleName), "xml roundtrip value");

    QTemporaryDir dir;
    QString backupFile = dir.filePath(QStringLiteral("backup.json"));
    QMap<QString, QString> xmls;
    xmls.insert(QStringLiteral("motor"), xml);
    QJsonObject root = svc.buildBackupObject(xmls, info);
    QString err;
    CHECK(svc.writeBackupFile(backupFile, root, &err), "backup file written");
    BackupData loaded = svc.loadBackupFile(backupFile);
    CHECK(loaded.sections == QStringList{QStringLiteral("motor")}, "backup section loaded");
    CHECK(loaded.xmlBySection.value(QStringLiteral("motor")) == xml, "backup xml preserved");

    // Tampered checksum must be rejected
    QJsonObject badRoot = root;
    QJsonObject sections = badRoot.value(QStringLiteral("sections")).toObject();
    QJsonObject sec = sections.value(QStringLiteral("motor")).toObject();
    sec.insert(QStringLiteral("sha256"), QString(64, QLatin1Char('0')));
    sections.insert(QStringLiteral("motor"), sec);
    badRoot.insert(QStringLiteral("sections"), sections);
    QString badFile = dir.filePath(QStringLiteral("bad.json"));
    CHECK(svc.writeBackupFile(badFile, badRoot, &err), "bad backup written");
    threw = false;
    try { svc.loadBackupFile(badFile); }
    catch (const AppError &e) { threw = e.code() == ErrorCode::InvalidConfiguration && e.details().value(QStringLiteral("reason")).toString() == QStringLiteral("CHECKSUM_MISMATCH"); }
    CHECK(threw, "tampered backup checksum rejected");

    // Tampered XML out-of-range with matching checksum must be rejected when parsed against metadata
    ConfigParams tampered;
    tampered = svc.meta(QStringLiteral("motor"));
    ConfigParam *tdp = tampered.getParam(doubleName);
    if (tdp) {
        tdp->valDouble = tdp->maxDouble + 1000.0;
        QString badXml = svc.xmlFor(QStringLiteral("motor"), tampered);
        QJsonObject root2 = root;
        QJsonObject sections2 = root2.value(QStringLiteral("sections")).toObject();
        QJsonObject sec2;
        sec2.insert(QStringLiteral("xml"), badXml);
        sec2.insert(QStringLiteral("sha256"), QString::fromLatin1(QCryptographicHash::hash(badXml.toUtf8(), QCryptographicHash::Sha256).toHex()));
        sections2.insert(QStringLiteral("motor"), sec2);
        root2.insert(QStringLiteral("sections"), sections2);
        CHECK(svc.writeBackupFile(backupFile, root2, &err), "out-of-range backup written");
        BackupData b2 = svc.loadBackupFile(backupFile);
        threw = false;
        try { svc.parseXmlForSection(QStringLiteral("motor"), b2.xmlBySection.value(QStringLiteral("motor"))); }
        catch (const AppError &e) { threw = e.code() == ErrorCode::InvalidConfiguration && e.details().value(QStringLiteral("reason")).toString() == QStringLiteral("OUT_OF_RANGE"); }
        CHECK(threw, "out-of-range XML in backup rejected");
    }
}

static void testFakeDeviceProtocol() {
    auto fake = std::make_unique<FakeTransport>();
    FakeTransport *fp = fake.get();
    DeviceSession session;
    session.openTransport(std::move(fake), -1, 500);
    DeviceInfo info = session.requestFirmwareInfo(500);
    CHECK(info.firmwareVersion == QStringLiteral("8.00"), "fake fw version");
    CHECK(info.uuid == QStringLiteral("0102030405060708090a0b0c"), "fake uuid hex");
    CHECK(info.hardwareName == QStringLiteral("TestHW"), "fake hardware name");
    CHECK(info.firmwareName == QStringLiteral("TestFW"), "fake firmware name");
    MC_VALUES v = session.readValues(500);
    const auto adc = session.readAdcVoltages(500);
    CHECK(std::abs(adc.adc1 - 1.234) < 0.00001, "ADC1 voltage distinct from throttle and ADC2");
    CHECK(std::abs(adc.adc2 - 2.5) < 0.00001, "ADC2 voltage distinct from decoded brake");
    CHECK(std::abs(v.v_in - 52.4) < 0.05, "fake voltage decoded");
    CHECK(std::abs(v.temp_mos - 32.5) < 0.05, "fake temp decoded");
    CHECK(v.vesc_id == 7, "fake controller id decoded");
    CHECK(v.fault_code == FAULT_CODE_NONE, "fake fault none");
    CHECK(fp->valuesReads == 1, "fake values requested once");

    ConfigService svc(&session, 500);
    svc.ensureMetadata();
    svc.readSection(QStringLiteral("motor"));
    QJsonObject motor = svc.getJson(QStringLiteral("motor"));
    QJsonObject params = motor.value(QStringLiteral("parameters")).toObject();
    CHECK(!params.isEmpty(), "motor config read via fake");
    // Find a double param whose current value differs from min and max, modify it and verify write/readback.
    QString target;
    ConfigParam *tp = nullptr;
    for (const QString &n : svc.meta(QStringLiteral("motor")).getParamOrder()) {
        ConfigParam *p = svc.meta(QStringLiteral("motor")).getParam(n);
        if (p && p->type == CFG_T_DOUBLE && p->maxDouble > p->minDouble + 0.2) { target = n; tp = p; break; }
    }
    CHECK(!target.isEmpty() && tp != nullptr, "found writable double parameter");
    if (!target.isEmpty()) {
        double oldVal = svc.canonicalValue(svc.live(QStringLiteral("motor")), target).toDouble();
        double newVal = (oldVal <= (tp->minDouble + tp->maxDouble) / 2.0) ? (tp->minDouble + (tp->maxDouble - tp->minDouble) * 0.75) : (tp->minDouble + (tp->maxDouble - tp->minDouble) * 0.25);
        newVal = std::round(newVal * 100.0) / 100.0;
        if (newVal < tp->minDouble || newVal > tp->maxDouble) newVal = (tp->minDouble + tp->maxDouble) / 2.0;
        QJsonValue parsed = svc.parseCliValue(QStringLiteral("motor"), target, QString::number(newVal, 'g', 12));
        auto expected = std::make_unique<ConfigParams>();
        *expected = svc.live(QStringLiteral("motor"));
        svc.applyCanonicalValue(*expected, target, parsed);
        svc.writeSection(QStringLiteral("motor"), *expected);
        svc.readSection(QStringLiteral("motor"));
        QStringList mismatched = svc.diffParamNames(QStringLiteral("motor"), *expected, svc.live(QStringLiteral("motor")), true);
        CHECK(mismatched.isEmpty(), "write/readback matches with fake device");
        CHECK(std::abs(svc.canonicalValue(svc.live(QStringLiteral("motor")), target).toDouble() - parsed.toDouble()) < 0.02, "modified value persisted in fake");
        // App config read
        svc.readSection(QStringLiteral("app"));
        CHECK(!svc.getJson(QStringLiteral("app")).value(QStringLiteral("parameters")).toObject().isEmpty(), "app config read via fake");
    }
}


#ifdef Q_OS_UNIX
struct CliResult {
    int exitCode = -1;
    QByteArray out;
    QByteArray err;
    QJsonDocument doc;
    QByteArray rawLines;
};

class PtyFakeDevice {
public:
    PtyFakeDevice() {
        QString base = QStringLiteral(UPSTREAM_DIR) + QStringLiteral("/res/config/8.00/");
        mc.loadParamsXml(base + QStringLiteral("parameters_mcconf.xml"));
        app.loadParamsXml(base + QStringLiteral("parameters_appconf.xml"));
        mc.storeReference();
        app.storeReference();
        m_master = posix_openpt(O_RDWR | O_NOCTTY);
        if (m_master >= 0 && grantpt(m_master) == 0 && unlockpt(m_master) == 0) {
            char *name = ptsname(m_master);
            if (name) m_slave = QString::fromLocal8Bit(name);
            int flags = fcntl(m_master, F_GETFL, 0);
            fcntl(m_master, F_SETFL, flags | O_NONBLOCK);
        }
    }
    ~PtyFakeDevice() { if (m_master >= 0) ::close(m_master); }
    bool isValid() const { return m_master >= 0 && !m_slave.isEmpty(); }
    QString slave() const { return m_slave; }
    QByteArray pendingData() const { return m_pending; }

    CliResult run(const QStringList &args, int timeoutMs = 15000) {
        CliResult res;
        QProcess proc;
        proc.start(QStringLiteral(MOTOR_CLI_PATH), args);
        if (!proc.waitForStarted(3000)) return res;
        QElapsedTimer timer; timer.start();
        while (proc.state() != QProcess::NotRunning && timer.elapsed() < timeoutMs) {
            pump(proc, res.out, res.err, 20);
        }
        if (proc.state() != QProcess::NotRunning) {
            proc.kill();
            proc.waitForFinished(1000);
        }
        pump(proc, res.out, res.err, 0);
        res.out += proc.readAllStandardOutput();
        res.err += proc.readAllStandardError();
        res.exitCode = proc.exitCode();
        res.rawLines = res.out;
        res.doc = QJsonDocument::fromJson(res.out);
        return res;
    }
    ConfigParams mc;
    ConfigParams app;
    int valuesReads = 0;
    int faults = FakeFaultNone;

private:
    void pump(QProcess &proc, QByteArray &out, QByteArray &err, int waitMs) {
        if (m_master < 0) return;
        struct pollfd pfd;
        pfd.fd = m_master; pfd.events = POLLIN; pfd.revents = 0;
        int pr = ::poll(&pfd, 1, waitMs);
        if (pr > 0 && (pfd.revents & POLLIN)) {
            char buf[4096];
            for (;;) {
                ssize_t n = ::read(m_master, buf, sizeof(buf));
                if (n > 0) m_pending.append(buf, int(n));
                else break;
            }
            processPending();
        }
        out += proc.readAllStandardOutput();
        err += proc.readAllStandardError();
        QCoreApplication::processEvents();
    }
    void processPending() {
        for (;;) {
            int startPos = -1;
            int lenB = 0;
            for (int i = 0; i < m_pending.size(); ++i) {
                quint8 b = quint8(m_pending.at(i));
                if (b == 2) { startPos = i; lenB = 1; break; }
                if (b == 3) { startPos = i; lenB = 2; break; }
                if (b == 4) { startPos = i; lenB = 3; break; }
            }
            if (startPos < 0) { m_pending.clear(); return; }
            if (startPos > 0) m_pending.remove(0, startPos);
            if (m_pending.size() < 1 + lenB) return;
            int len = 0;
            for (int i = 0; i < lenB; ++i) len = (len << 8) | quint8(m_pending.at(1 + i));
            int total = 1 + lenB + len + 3;
            if (m_pending.size() < total) return;
            QByteArray payload = m_pending.mid(1 + lenB, len);
            m_pending.remove(0, total);
            QByteArray response;
            respondToVesc(payload, mc, app, valuesReads, response, faults);
            if (!response.isEmpty()) {
                QByteArray frame = encodeFrame(response);
                ssize_t written = 0;
                while (written < frame.size()) {
                    ssize_t w = ::write(m_master, frame.constData() + written, size_t(frame.size() - written));
                    if (w <= 0) break;
                    written += w;
                }
            }
        }
    }
    int m_master = -1;
    QString m_slave;
    QByteArray m_pending;
};

static QJsonObject findConfigParam(const QJsonArray &params, const QString &name) {
    for (const QJsonValue &v : params) {
        QJsonObject o = v.toObject();
        if (o.value(QStringLiteral("name")).toString() == name) return o;
    }
    return QJsonObject();
}

static void testCliEndToEnd() {
    QTemporaryDir historyDir;
    CHECK(historyDir.isValid(), "history temp dir created");
    qputenv("MOTOR_CLI_HISTORY_DIR", historyDir.path().toUtf8());
    PtyFakeDevice dev;
    CHECK(dev.isValid(), "pty fake device created");
    if (!dev.isValid()) return;
    const QString port = dev.slave();

    CliResult st = dev.run({QStringLiteral("status"), QStringLiteral("--port"), port, QStringLiteral("--json")});
    CHECK(st.exitCode == 0, "CLI status exit 0");
    CHECK(st.doc.object().value(QStringLiteral("ok")).toBool(), "CLI status ok");
    QJsonObject stData = st.doc.object().value(QStringLiteral("data")).toObject();
    CHECK(std::abs(stData.value(QStringLiteral("voltage_v")).toDouble() - 52.4) < 0.05, "CLI status voltage");
    CHECK(stData.value(QStringLiteral("fault")).toString().size() > 0, "CLI status fault string");

    CliResult info = dev.run({QStringLiteral("info"), QStringLiteral("--port"), port, QStringLiteral("--json")});
    CHECK(info.exitCode == 0, "CLI info exit 0");
    QJsonObject infoData = info.doc.object().value(QStringLiteral("data")).toObject();
    CHECK(infoData.value(QStringLiteral("uuid")).toString() == QStringLiteral("0102030405060708090a0b0c"), "CLI info uuid");
    CHECK(infoData.value(QStringLiteral("firmware_version")).toString() == QStringLiteral("8.00"), "CLI info fw");

    CliResult list = dev.run({QStringLiteral("config"), QStringLiteral("list"), QStringLiteral("motor"), QStringLiteral("--port"), port, QStringLiteral("--json")});
    CHECK(list.exitCode == 0, "CLI config list exit 0");
    QJsonArray listParams = list.doc.object().value(QStringLiteral("data")).toObject().value(QStringLiteral("parameters")).toArray();
    CHECK(listParams.size() > 100, "CLI config list has parameters");
    QString target, altValue, origValue;
    for (const QJsonValue &v : listParams) {
        QJsonObject o = v.toObject();
        if (o.value(QStringLiteral("type")).toString() == QStringLiteral("enum")) {
            QJsonArray names = o.value(QStringLiteral("enum")).toArray();
            if (names.size() >= 2) {
                target = o.value(QStringLiteral("name")).toString();
                break;
            }
        }
    }
    CHECK(!target.isEmpty(), "found enum target parameter for CLI test");
    if (!target.isEmpty()) {
        CliResult g = dev.run({QStringLiteral("config"), QStringLiteral("get"), QStringLiteral("motor"), target, QStringLiteral("--port"), port, QStringLiteral("--compact")});
        CHECK(g.exitCode == 0 && g.doc.object().value(QStringLiteral("ok")).toBool(), "CLI config get single");
        origValue = g.doc.object().value(QStringLiteral("data")).toObject().value(QStringLiteral("value")).toString();
        QJsonObject meta = findConfigParam(listParams, target);
        for (const QJsonValue &n : meta.value(QStringLiteral("enum")).toArray()) {
            if (n.toString() != origValue) { altValue = n.toString(); break; }
        }
        CHECK(!altValue.isEmpty(), "found alternate enum value");

        QTemporaryDir dir;
        QString paramsFile = dir.filePath(QStringLiteral("params.json"));
        QFile pf(paramsFile);
        if (!pf.open(QIODevice::WriteOnly)) { CHECK(false, "open pty slave"); }
        pf.write(QJsonDocument(QJsonObject{{target, altValue}}).toJson(QJsonDocument::Compact));
        pf.close();

        CliResult dry = dev.run({QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("motor"),
                                 QStringLiteral("--params-file"), paramsFile, QStringLiteral("--port"), port, QStringLiteral("--json")});
        CHECK(dry.exitCode == 0, "CLI config set dry-run exit 0");
        QJsonObject dryData = dry.doc.object().value(QStringLiteral("data")).toObject();
        CHECK(dryData.value(QStringLiteral("dry_run")).toBool() == true && dryData.value(QStringLiteral("applied")).toBool() == false, "CLI dry-run flags");
        CHECK(!dryData.value(QStringLiteral("changes")).toArray().isEmpty(), "CLI dry-run reports changes");
        CliResult still = dev.run({QStringLiteral("config"), QStringLiteral("get"), QStringLiteral("motor"), target, QStringLiteral("--port"), port, QStringLiteral("--compact")});
        CHECK(still.doc.object().value(QStringLiteral("data")).toObject().value(QStringLiteral("value")).toString() == origValue, "CLI dry-run did not write device");

        CliResult apply = dev.run({QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("motor"),
                                   QStringLiteral("--params-file"), paramsFile, QStringLiteral("--port"), port, QStringLiteral("--json"), QStringLiteral("--apply")});
        CHECK(apply.exitCode == 0, "CLI config set apply exit 0");
        QJsonObject applyData = apply.doc.object().value(QStringLiteral("data")).toObject();
        CHECK(applyData.value(QStringLiteral("applied")).toBool() && applyData.value(QStringLiteral("verified")).toBool(), "CLI apply flags");
        QString autoBackup = applyData.value(QStringLiteral("backup")).toString();
        CHECK(QFile::exists(autoBackup), "CLI auto backup exists");
        QJsonObject historyObj = applyData.value(QStringLiteral("history")).toObject();
        QString beforeCommit = historyObj.value(QStringLiteral("before_commits")).toObject().value(QStringLiteral("motor")).toString();
        QString afterCommit = historyObj.value(QStringLiteral("after_commits")).toObject().value(QStringLiteral("motor")).toString();
        CHECK(beforeCommit.size() == 40, "history BEFORE commit recorded");
        CHECK(afterCommit.size() == 40 && afterCommit != beforeCommit, "history AFTER commit recorded");
        CliResult branches = dev.run({QStringLiteral("history"), QStringLiteral("branches"), QStringLiteral("--compact")});
        CHECK(branches.exitCode == 0, "history branches exit 0");
        QJsonArray branchList = branches.doc.object().value(QStringLiteral("data")).toObject().value(QStringLiteral("branches")).toArray();
        bool hasMotorBranch = false;
        for (const QJsonValue &bv : branchList) {
            if (bv.toObject().value(QStringLiteral("branch")).toString() == QStringLiteral("device/0102030405060708090a0b0c/motor")) hasMotorBranch = true;
        }
        CHECK(hasMotorBranch, "history branch per device UUID and section");
        CliResult logRes = dev.run({QStringLiteral("history"), QStringLiteral("log"), QStringLiteral("--uuid"), QStringLiteral("0102030405060708090a0b0c"),
                                    QStringLiteral("motor"), QStringLiteral("--compact")});
        CHECK(logRes.exitCode == 0, "history log exit 0");
        QJsonArray commits = logRes.doc.object().value(QStringLiteral("data")).toObject().value(QStringLiteral("commits")).toArray();
        CHECK(commits.size() >= 2, "history log has BEFORE and AFTER commits");
        bool detailedMessage = false;
        for (const QJsonValue &cv : commits) {
            QString msg = cv.toObject().value(QStringLiteral("message")).toString();
            if (msg.contains(QStringLiteral("ЗАПРОС ПОЛЬЗОВАТЕЛЯ")) && msg.contains(QStringLiteral("ИЗМЕНЁННЫЕ ПАРАМЕТРЫ")) &&
                msg.contains(QStringLiteral("ПОСЛЕДСТВИЯ И РИСКИ")) && msg.contains(QStringLiteral("ВОССТАНОВЛЕНИЕ"))) detailedMessage = true;
        }
        CHECK(detailedMessage, "history commit message is detailed");
        CliResult verifyRes = dev.run({QStringLiteral("history"), QStringLiteral("verify"), QStringLiteral("--compact")});
        CHECK(verifyRes.exitCode == 0 && verifyRes.doc.object().value(QStringLiteral("data")).toObject().value(QStringLiteral("valid")).toBool(),
              "history verify reports valid repository");
        QString exportFile = dir.filePath(QStringLiteral("history-export.json"));
        CliResult expRes = dev.run({QStringLiteral("history"), QStringLiteral("export"), QStringLiteral("--commit"), afterCommit,
                                    QStringLiteral("--output"), exportFile, QStringLiteral("--compact")});
        CHECK(expRes.exitCode == 0 && QFile::exists(exportFile), "history export creates file");
        CliResult histDiff = dev.run({QStringLiteral("history"), QStringLiteral("diff"), QStringLiteral("--from"), beforeCommit,
                                      QStringLiteral("--to"), afterCommit, QStringLiteral("--compact")});
        CHECK(histDiff.exitCode == 0 && !histDiff.doc.object().value(QStringLiteral("data")).toObject().value(QStringLiteral("changes")).toArray().isEmpty(),
              "history diff reports changed parameters");
        CliResult histRestore = dev.run({QStringLiteral("history"), QStringLiteral("restore"), QStringLiteral("--commit"), beforeCommit,
                                         QStringLiteral("--port"), port, QStringLiteral("--compact")});
        CHECK(histRestore.exitCode == 0, "history restore dry-run exit 0");
        CliResult afterSet = dev.run({QStringLiteral("config"), QStringLiteral("get"), QStringLiteral("motor"), target, QStringLiteral("--port"), port, QStringLiteral("--compact")});
        CHECK(afterSet.doc.object().value(QStringLiteral("data")).toObject().value(QStringLiteral("value")).toString() == altValue, "CLI apply changed device");
        CliResult diag = dev.run({QStringLiteral("status"), QStringLiteral("--port"), port, QStringLiteral("--request-id"),
                                  QStringLiteral("diag-req-1"), QStringLiteral("--request-text"), QStringLiteral("Проверить статус"),
                                  QStringLiteral("--reason"), QStringLiteral("Плановая диагностика"), QStringLiteral("--compact")});
        if (diag.exitCode != 0) std::fprintf(stderr, "diag failed: %s\n", diag.out.constData());
        CHECK(diag.exitCode == 0, "CLI diagnostic command succeeds with history snapshot");
        CliResult diagLog = dev.run({QStringLiteral("history"), QStringLiteral("log"), QStringLiteral("--uuid"),
                                     QStringLiteral("0102030405060708090a0b0c"), QStringLiteral("motor"), QStringLiteral("--compact")});
        QJsonArray diagCommits = diagLog.doc.object().value(QStringLiteral("data")).toObject().value(QStringLiteral("commits")).toArray();
        bool foundDiag = false;
        for (const QJsonValue &cv : diagCommits) {
            QString msg = cv.toObject().value(QStringLiteral("message")).toString();
            if (msg.contains(QStringLiteral("diag-req-1")) && msg.contains(QStringLiteral("Проверить статус")) &&
                msg.contains(QStringLiteral("Плановая диагностика"))) foundDiag = true;
        }
        CHECK(foundDiag, "diagnostic command creates mandatory detailed history commit");
        CliResult historySchema = dev.run({QStringLiteral("schema"), QStringLiteral("history"), QStringLiteral("log"), QStringLiteral("--compact")});
        CHECK(historySchema.exitCode == 0 && !historySchema.doc.object().value(QStringLiteral("data")).toObject().value(QStringLiteral("properties")).toObject().isEmpty(),
              "history log schema has properties");

        CliResult backup = dev.run({QStringLiteral("config"), QStringLiteral("backup"), QStringLiteral("--output"), dir.filePath(QStringLiteral("backup.json")), QStringLiteral("--sections"), QStringLiteral("motor"), QStringLiteral("--port"), port, QStringLiteral("--json")});
        CHECK(backup.exitCode == 0 && QFile::exists(dir.filePath(QStringLiteral("backup.json"))), "CLI config backup creates file");
        QJsonObject backupData = backup.doc.object().value(QStringLiteral("data")).toObject();
        CHECK(backupData.value(QStringLiteral("device")).toObject().value(QStringLiteral("uuid")).toString() == QStringLiteral("0102030405060708090a0b0c"), "CLI backup device metadata");

        CliResult diff = dev.run({QStringLiteral("config"), QStringLiteral("diff"), autoBackup, QStringLiteral("--port"), port, QStringLiteral("--json")});
        CHECK(diff.exitCode == 0, "CLI config diff exit 0");
        QJsonArray motorChanges = diff.doc.object().value(QStringLiteral("data")).toObject().value(QStringLiteral("sections")).toObject()
                .value(QStringLiteral("motor")).toObject().value(QStringLiteral("changes")).toArray();
        bool foundChange = false;
        for (const QJsonValue &c : motorChanges) {
            QJsonObject co = c.toObject();
            if (co.value(QStringLiteral("name")).toString() == target &&
                co.value(QStringLiteral("old")).toString() == altValue &&
                co.value(QStringLiteral("new")).toString() == origValue) foundChange = true;
        }
        CHECK(foundChange, "CLI diff reports device->backup change");

        CliResult rdry = dev.run({QStringLiteral("config"), QStringLiteral("restore"), autoBackup, QStringLiteral("--port"), port, QStringLiteral("--json")});
        CHECK(rdry.exitCode == 0, "CLI restore dry-run exit 0");
        QJsonObject rdryData = rdry.doc.object().value(QStringLiteral("data")).toObject();
        CHECK(rdryData.value(QStringLiteral("dry_run")).toBool() && !rdryData.value(QStringLiteral("applied")).toBool(), "CLI restore dry-run flags");

        CliResult rapply = dev.run({QStringLiteral("config"), QStringLiteral("restore"), autoBackup, QStringLiteral("--port"), port, QStringLiteral("--json"), QStringLiteral("--apply")});
        CHECK(rapply.exitCode == 0, "CLI restore apply exit 0");
        QJsonObject rapplyData = rapply.doc.object().value(QStringLiteral("data")).toObject();
        CHECK(rapplyData.value(QStringLiteral("applied")).toBool() && rapplyData.value(QStringLiteral("verified")).toBool(), "CLI restore apply flags");
        CliResult afterRestore = dev.run({QStringLiteral("config"), QStringLiteral("get"), QStringLiteral("motor"), target, QStringLiteral("--port"), port, QStringLiteral("--compact")});
        CHECK(afterRestore.doc.object().value(QStringLiteral("data")).toObject().value(QStringLiteral("value")).toString() == origValue, "CLI restore reverted device");

        CliResult j = dev.run({QStringLiteral("config"), QStringLiteral("restore"), dir.filePath(QStringLiteral("backup.json")), QStringLiteral("--port"), port, QStringLiteral("--json")});
        CHECK(j.exitCode == 0, "CLI restore same backup exit 0");
    }

    CliResult mon = dev.run({QStringLiteral("monitor"), QStringLiteral("--port"), port, QStringLiteral("--count"), QStringLiteral("2"), QStringLiteral("--interval"), QStringLiteral("20"), QStringLiteral("--json")});
    CHECK(mon.exitCode == 0, "CLI monitor exit 0");
    QList<QByteArray> lines = mon.rawLines.trimmed().split('\n');
    CHECK(lines.size() == 3, "CLI monitor emits 2 samples + end");
    if (lines.size() >= 3) {
        QJsonObject s0 = QJsonDocument::fromJson(lines.at(0)).object();
        QJsonObject end = QJsonDocument::fromJson(lines.at(2)).object();
        CHECK(s0.value(QStringLiteral("type")).toString() == QStringLiteral("sample"), "CLI monitor sample type");
        CHECK(end.value(QStringLiteral("type")).toString() == QStringLiteral("end") &&
              end.value(QStringLiteral("data")).toObject().value(QStringLiteral("reason")).toString() == QStringLiteral("count"), "CLI monitor end count");
    }

    CliResult bad = dev.run({QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("motor"), QStringLiteral("--params-file"), QStringLiteral("/nonexistent.json"), QStringLiteral("--port"), port, QStringLiteral("--json")});
    CHECK(bad.exitCode == 2, "CLI missing params-file exit 2");
}

static void testCliNegativeScenarios() {
    // PROTOCOL_ERROR: corrupted motor config response must map to exit code 6.
    QTemporaryDir protoHistory;
    CHECK(protoHistory.isValid(), "protocol history temp dir created");
    qputenv("MOTOR_CLI_HISTORY_DIR", protoHistory.path().toUtf8());
    qputenv("LOCALAPPDATA", protoHistory.path().toUtf8());
    {
        PtyFakeDevice dev;
        CHECK(dev.isValid(), "protocol negative pty created");
        if (!dev.isValid()) return;
        dev.faults = FakeFaultCorruptMcConfig;
        CliResult r = dev.run({QStringLiteral("config"), QStringLiteral("get"), QStringLiteral("motor"),
                               QStringLiteral("--port"), dev.slave(), QStringLiteral("--request-id"),
                               QStringLiteral("neg-proto-1"), QStringLiteral("--compact")});
        QJsonObject root = r.doc.object();
        CHECK(r.exitCode == 6, "CLI corrupted config produces exit code 6");
        CHECK(!root.value(QStringLiteral("ok")).toBool() &&
              root.value(QStringLiteral("error")).toObject().value(QStringLiteral("code")).toString() == QStringLiteral("PROTOCOL_ERROR"),
              "CLI corrupted config reports PROTOCOL_ERROR");
    }
    // VERIFICATION_FAILED: controller ACKs the write but does not persist it; readback mismatches.
    {
        QTemporaryDir verifyHistory;
        CHECK(verifyHistory.isValid(), "verification history temp dir created");
        qputenv("MOTOR_CLI_HISTORY_DIR", verifyHistory.path().toUtf8());
        qputenv("LOCALAPPDATA", verifyHistory.path().toUtf8());
        PtyFakeDevice dev;
        CHECK(dev.isValid(), "verification negative pty created");
        if (!dev.isValid()) return;
        const QString port = dev.slave();
        CliResult list = dev.run({QStringLiteral("config"), QStringLiteral("list"), QStringLiteral("motor"), QStringLiteral("--port"), port, QStringLiteral("--compact")});
        CHECK(list.exitCode == 0, "negative setup config list succeeds");
        QJsonArray params = list.doc.object().value(QStringLiteral("data")).toObject().value(QStringLiteral("parameters")).toArray();
        QString target, value;
        for (const QJsonValue &v : params) {
            QJsonObject o = v.toObject();
            if (o.value(QStringLiteral("type")).toString() != QStringLiteral("double")) continue;
            double mn = o.value(QStringLiteral("min")).toDouble();
            double mx = o.value(QStringLiteral("max")).toDouble();
            if (mx <= mn + 0.2) continue;
            target = o.value(QStringLiteral("name")).toString();
            ConfigParam *p = dev.mc.getParam(target);
            double current = p ? p->valDouble : mn;
            double nv = (current <= (mn + mx) / 2.0) ? (mn + (mx - mn) * 0.75) : (mn + (mx - mn) * 0.25);
            nv = std::round(nv * 100.0) / 100.0;
            value = QString::number(nv, 'g', 12);
            if (value != QString::number(current, 'g', 12)) break;
            target.clear();
        }
        CHECK(!target.isEmpty() && !value.isEmpty(), "verification test finds writable double");
        if (!target.isEmpty()) {
            dev.faults = FakeFaultIgnoreMcWrite;
            CliResult r = dev.run({QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("motor"),
                                   target, value, QStringLiteral("--apply"), QStringLiteral("--port"), port,
                                   QStringLiteral("--request-id"), QStringLiteral("neg-verify-1"),
                                   QStringLiteral("--request-text"), QStringLiteral("Проверка negative-сценария"),
                                   QStringLiteral("--reason"), QStringLiteral("Автотест VERIFICATION_FAILED"),
                                   QStringLiteral("--compact")});
            QJsonObject root = r.doc.object();
            CHECK(r.exitCode == 10, "CLI readback mismatch produces exit code 10");
            CHECK(!root.value(QStringLiteral("ok")).toBool() &&
                  root.value(QStringLiteral("error")).toObject().value(QStringLiteral("code")).toString() == QStringLiteral("VERIFICATION_FAILED"),
                  "CLI readback mismatch reports VERIFICATION_FAILED");
        }
    }
}
#endif

struct HistoryCliResult {
    int exitCode = -1;
    QByteArray out;
    QByteArray err;
    QJsonDocument doc;
};

static HistoryCliResult runHistoryCli(const QStringList &args, const QString &pathOverride = QString()) {
    HistoryCliResult r;
    QProcess p;
    if (!pathOverride.isNull()) {
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.remove(QStringLiteral("PATH"));
        env.remove(QStringLiteral("Path"));
        env.insert(QStringLiteral("PATH"), pathOverride);
        p.setProcessEnvironment(env);
    }
    p.start(QStringLiteral(MOTOR_CLI_PATH), args);
    if (!p.waitForStarted(3000)) return r;
    if (!p.waitForFinished(20000)) {
        p.kill();
        p.waitForFinished(1000);
    }
    r.out = p.readAllStandardOutput();
    r.err = p.readAllStandardError();
    r.exitCode = p.exitCode();
    r.doc = QJsonDocument::fromJson(r.out);
    return r;
}

static QString pathWithoutGit() {
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    QString path = env.value(QStringLiteral("PATH"));
    if (path.isEmpty()) path = env.value(QStringLiteral("Path"));
    QStringList kept;
    for (const QString &entry : path.split(QDir::listSeparator(), Qt::SkipEmptyParts)) {
        const bool hasGit = QFileInfo::exists(QDir(entry).filePath(QStringLiteral("git.exe"))) ||
                            QFileInfo::exists(QDir(entry).filePath(QStringLiteral("git")));
        if (!hasGit) kept.append(entry);
    }
    if (kept.isEmpty()) kept.append(QDir::tempPath());
    return kept.join(QDir::listSeparator());
}

static QByteArray localGitConfig(const QString &root, const QString &key) {
    QProcess p;
    p.start(QStringLiteral("git"), QStringList{QStringLiteral("-C"), root, QStringLiteral("config"),
                                               QStringLiteral("--local"), QStringLiteral("--get"), key});
    if (!p.waitForStarted(3000) || !p.waitForFinished(5000)) return {};
    return p.readAllStandardOutput().trimmed();
}

static void testHistoryWindowsHost() {
    const QString uuid = QStringLiteral("0102030405060708090a0b0c");
    const QString section = QStringLiteral("motor");
    const QString branch = QStringLiteral("device/0102030405060708090a0b0c/motor");

    int globalNameBefore = -1, globalMailBefore = -1;
    QByteArray globalNameBeforeOut, globalMailBeforeOut;
    {
        QProcess p;
        p.start(QStringLiteral("git"), QStringList{QStringLiteral("config"), QStringLiteral("--global"), QStringLiteral("--get"), QStringLiteral("user.name")});
        if (p.waitForStarted(3000) && p.waitForFinished(5000)) {
            globalNameBefore = p.exitCode();
            globalNameBeforeOut = p.readAllStandardOutput().trimmed();
        }
        QProcess p2;
        p2.start(QStringLiteral("git"), QStringList{QStringLiteral("config"), QStringLiteral("--global"), QStringLiteral("--get"), QStringLiteral("user.email")});
        if (p2.waitForStarted(3000) && p2.waitForFinished(5000)) {
            globalMailBefore = p2.exitCode();
            globalMailBeforeOut = p2.readAllStandardOutput().trimmed();
        }
    }

    QTemporaryDir historyDir;
    CHECK(historyDir.isValid(), "history host temp dir created");
    if (!historyDir.isValid()) return;
    HistoryService svc(historyDir.path());
    bool initOk = true;
    try {
        svc.init();
    } catch (const AppError &e) {
        initOk = false;
        std::fprintf(stderr, "history init failed: %s (%s)\n", qPrintable(e.codeName()), qPrintable(e.message()));
    }
    CHECK(initOk && svc.isInitialized(), "history host init succeeds with git in PATH");
    CHECK(QFileInfo::exists(QDir(historyDir.path()).filePath(QStringLiteral(".git/HEAD"))), "history repository has .git/HEAD");
    CHECK(svc.branchName(QStringLiteral("0102030405060708090A0B0C"), section) == branch,
          "history branch name normalizes UUID and section");
    CHECK(localGitConfig(historyDir.path(), QStringLiteral("user.name")) == QByteArray("motor-cli"),
          "history uses local git identity user.name");
    CHECK(localGitConfig(historyDir.path(), QStringLiteral("user.email")) == QByteArray("motor-cli@localhost"),
          "history uses local git identity user.email");

    const QString xml = QStringLiteral("<xml version=\"1.0\"><root>test</root></xml>");
    HistoryService::SnapshotInput before;
    before.uuid = uuid;
    before.section = section;
    before.firmwareVersion = QStringLiteral("8.00");
    before.hardwareName = QStringLiteral("TestHW");
    before.xml = xml;
    before.parameters = QJsonObject{{QStringLiteral("a"), 1}};
    before.requestId = QStringLiteral("req-win-1");
    before.requestText = QStringLiteral("Проверить настройку");
    before.reason = QStringLiteral("Плановый снимок");
    before.action = QStringLiteral("Снимок состояния контроллера");
    before.phase = QStringLiteral("BEFORE");
    QString beforeCommit;
    bool beforeOk = true;
    try {
        beforeCommit = svc.snapshot(before);
    } catch (const AppError &e) {
        beforeOk = false;
        std::fprintf(stderr, "history BEFORE snapshot failed: %s (%s)\n", qPrintable(e.codeName()), qPrintable(e.message()));
    }
    CHECK(beforeOk && beforeCommit.size() == 40, "history BEFORE snapshot creates commit");
    CHECK(svc.branchExists(branch), "history BEFORE snapshot creates device branch");
    CHECK(svc.branchHead(branch) == beforeCommit, "history branch head points to BEFORE commit");

    HistoryService::SnapshotInput after = before;
    after.parameters = QJsonObject{{QStringLiteral("a"), 2}};
    after.requestId = QStringLiteral("req-win-2");
    after.requestText = QStringLiteral("Изменить настройку");
    after.reason = QStringLiteral("Тест изменения");
    after.phase = QStringLiteral("AFTER");
    after.changes = QJsonArray{QJsonObject{{QStringLiteral("name"), QStringLiteral("a")},
                                           {QStringLiteral("description"), QStringLiteral("Тестовый параметр")},
                                           {QStringLiteral("old"), 1},
                                           {QStringLiteral("new"), 2},
                                           {QStringLiteral("unit"), QStringLiteral("A")}}};
    QString afterCommit;
    bool afterOk = true;
    try {
        afterCommit = svc.snapshot(after);
    } catch (const AppError &e) {
        afterOk = false;
        std::fprintf(stderr, "history AFTER snapshot failed: %s (%s)\n", qPrintable(e.codeName()), qPrintable(e.message()));
    }
    CHECK(afterOk && afterCommit.size() == 40 && afterCommit != beforeCommit, "history AFTER snapshot creates new commit");
    CHECK(svc.branchHead(branch) == afterCommit, "history branch advances to AFTER commit");

    QJsonObject last = svc.lastSnapshot(uuid, section);
    CHECK(last.value(QStringLiteral("_commit")).toString() == afterCommit &&
          last.value(QStringLiteral("a")).toInt() == 2, "history lastSnapshot returns latest parameters");
    QJsonObject lastReq = svc.lastRequest(uuid, section);
    CHECK(lastReq.value(QStringLiteral("request_id")).toString() == QStringLiteral("req-win-2") &&
          lastReq.value(QStringLiteral("phase")).toString() == QStringLiteral("AFTER") &&
          lastReq.value(QStringLiteral("parent_commit")).toString() == beforeCommit,
          "history lastRequest records AFTER phase and parent commit");

    QJsonArray branches = svc.branches();
    bool foundBranch = false;
    for (const QJsonValue &v : branches) {
        QJsonObject o = v.toObject();
        if (o.value(QStringLiteral("branch")).toString() == branch &&
            o.value(QStringLiteral("uuid")).toString() == uuid &&
            o.value(QStringLiteral("section")).toString() == section &&
            o.value(QStringLiteral("commit")).toString() == afterCommit) foundBranch = true;
    }
    CHECK(foundBranch, "history branches lists device branch and head");
    QJsonArray devices = svc.devices();
    bool foundDevice = false;
    for (const QJsonValue &v : devices) {
        QJsonObject o = v.toObject();
        if (o.value(QStringLiteral("uuid")).toString() == uuid &&
            o.value(QStringLiteral("sections")).toArray().contains(QJsonValue(section))) foundDevice = true;
    }
    CHECK(foundDevice, "history devices lists device UUID and sections");

    QJsonObject log = svc.log(branch);
    QJsonArray commits = log.value(QStringLiteral("commits")).toArray();
    CHECK(commits.size() == 2, "history log contains BEFORE and AFTER commits");
    if (commits.size() >= 2) {
        QJsonObject head = commits.at(0).toObject();
        QJsonObject prev = commits.at(1).toObject();
        CHECK(head.value(QStringLiteral("commit")).toString() == afterCommit &&
              prev.value(QStringLiteral("commit")).toString() == beforeCommit, "history log is ordered newest first");
        const QString headMsg = head.value(QStringLiteral("message")).toString();
        const QString prevMsg = prev.value(QStringLiteral("message")).toString();
        CHECK(headMsg.contains(QStringLiteral("ЗАПРОС ПОЛЬЗОВАТЕЛЯ")) &&
              headMsg.contains(QStringLiteral("ИЗМЕНЁННЫЕ ПАРАМЕТРЫ")) &&
              headMsg.contains(QStringLiteral("ПОСЛЕДСТВИЯ И РИСКИ")) &&
              headMsg.contains(QStringLiteral("ПРОВЕРКА")) &&
              headMsg.contains(QStringLiteral("ВОССТАНОВЛЕНИЕ")) &&
              headMsg.contains(QStringLiteral("РЕЗУЛЬТАТ")),
              "history commit message contains all required sections");
        CHECK(headMsg.contains(QStringLiteral("Изменить настройку")) &&
              headMsg.contains(QStringLiteral("Тест изменения")) &&
              prevMsg.contains(QStringLiteral("Проверить настройку")) &&
              prevMsg.contains(QStringLiteral("Плановый снимок")),
              "history commit message contains request, request text and reason");
        CHECK(headMsg.contains(QStringLiteral("Абсолютная разница: 1")) &&
              headMsg.contains(QStringLiteral("Относительная разница: 100.0000%")),
              "history commit message contains computed differences");
    }

    QJsonObject shown = svc.show(afterCommit);
    CHECK(shown.value(QStringLiteral("commit")).toString() == afterCommit &&
          shown.value(QStringLiteral("request")).toObject().value(QStringLiteral("request_id")).toString() == QStringLiteral("req-win-2") &&
          shown.value(QStringLiteral("device")).toObject().value(QStringLiteral("uuid")).toString() == uuid &&
          shown.value(QStringLiteral("config")).toObject().value(QStringLiteral("a")).toInt() == 2 &&
          shown.value(QStringLiteral("message")).toString().contains(QStringLiteral("ПОЛЬЗОВАТЕЛЯ")),
          "history show returns commit metadata, config and message");

    QJsonObject diff = svc.diff(beforeCommit, afterCommit);
    QJsonArray changes = diff.value(QStringLiteral("changes")).toArray();
    CHECK(diff.value(QStringLiteral("identical")).toBool() == false && changes.size() == 1, "history diff reports one change");
    if (changes.size() == 1) {
        QJsonObject c = changes.at(0).toObject();
        CHECK(c.value(QStringLiteral("name")).toString() == QStringLiteral("a") &&
              c.value(QStringLiteral("old")).toInt() == 1 && c.value(QStringLiteral("new")).toInt() == 2,
              "history diff contains old and new values");
    }
    CHECK(svc.diff(afterCommit, afterCommit).value(QStringLiteral("identical")).toBool() == true,
          "history diff of identical commits is empty");

    QJsonObject verify = svc.verify();
    CHECK(verify.value(QStringLiteral("valid")).toBool() == true, "history verify reports valid repository");
    QJsonArray checked = verify.value(QStringLiteral("branches")).toArray();
    CHECK(checked.size() == 1 && checked.at(0).toObject().value(QStringLiteral("branch")).toString() == branch &&
          checked.at(0).toObject().value(QStringLiteral("checksums_valid")).toBool() == true,
          "history verify checks branch checksums");

    QString exportFile = historyDir.filePath(QStringLiteral("history-export.json"));
    bool exportOk = true;
    try {
        svc.exportSnapshot(afterCommit, exportFile);
    } catch (const AppError &e) {
        exportOk = false;
        std::fprintf(stderr, "history export failed: %s\n", qPrintable(e.message()));
    }
    QFile exported(exportFile);
    QJsonObject exportedObj;
    if (exported.open(QIODevice::ReadOnly)) exportedObj = QJsonDocument::fromJson(exported.readAll()).object();
    CHECK(exportOk && exportedObj.value(QStringLiteral("commit")).toString() == afterCommit &&
          exportedObj.value(QStringLiteral("config")).toObject().value(QStringLiteral("a")).toInt() == 2 &&
          exportedObj.value(QStringLiteral("config_xml")).toString() == xml &&
          exportedObj.value(QStringLiteral("request")).toObject().value(QStringLiteral("request_id")).toString() == QStringLiteral("req-win-2"),
          "history export writes snapshot with config, XML and request");

    // Offline CLI commands operate on the same repository without a connected controller.
    HistoryCliResult cliInit = runHistoryCli({QStringLiteral("history"), QStringLiteral("init"),
                                              QStringLiteral("--history-dir"), historyDir.path(), QStringLiteral("--compact")});
    CHECK(cliInit.exitCode == 0 && cliInit.doc.object().value(QStringLiteral("ok")).toBool() &&
          cliInit.doc.object().value(QStringLiteral("data")).toObject().value(QStringLiteral("initialized")).toBool(),
          "CLI history init succeeds offline");

    HistoryCliResult cliDevices = runHistoryCli({QStringLiteral("history"), QStringLiteral("devices"),
                                                 QStringLiteral("--history-dir"), historyDir.path(), QStringLiteral("--compact")});
    bool cliFoundDevice = false;
    for (const QJsonValue &v : cliDevices.doc.object().value(QStringLiteral("data")).toObject().value(QStringLiteral("devices")).toArray()) {
        if (v.toObject().value(QStringLiteral("uuid")).toString() == uuid) cliFoundDevice = true;
    }
    CHECK(cliDevices.exitCode == 0 && cliFoundDevice, "CLI history devices lists device offline");

    HistoryCliResult cliBranches = runHistoryCli({QStringLiteral("history"), QStringLiteral("branches"),
                                                  QStringLiteral("--history-dir"), historyDir.path(), QStringLiteral("--compact")});
    bool cliFoundBranch = false;
    for (const QJsonValue &v : cliBranches.doc.object().value(QStringLiteral("data")).toObject().value(QStringLiteral("branches")).toArray()) {
        if (v.toObject().value(QStringLiteral("branch")).toString() == branch) cliFoundBranch = true;
    }
    CHECK(cliBranches.exitCode == 0 && cliFoundBranch, "CLI history branches lists branch offline");

    HistoryCliResult cliLog = runHistoryCli({QStringLiteral("history"), QStringLiteral("log"), QStringLiteral("--history-dir"),
                                             historyDir.path(), QStringLiteral("--uuid"), uuid, section, QStringLiteral("--compact")});
    QJsonArray cliCommits = cliLog.doc.object().value(QStringLiteral("data")).toObject().value(QStringLiteral("commits")).toArray();
    CHECK(cliLog.exitCode == 0 && cliCommits.size() == 2, "CLI history log returns both commits offline");
    if (cliCommits.size() >= 1) {
        const QString msg = cliCommits.at(0).toObject().value(QStringLiteral("message")).toString();
        CHECK(msg.contains(QStringLiteral("ЗАПРОС ПОЛЬЗОВАТЕЛЯ")) && msg.contains(QStringLiteral("Изменить настройку")),
              "CLI history log returns detailed Russian commit message");
    }

    HistoryCliResult cliShow = runHistoryCli({QStringLiteral("history"), QStringLiteral("show"), QStringLiteral("--history-dir"),
                                              historyDir.path(), QStringLiteral("--commit"), afterCommit, QStringLiteral("--compact")});
    QJsonObject cliShowData = cliShow.doc.object().value(QStringLiteral("data")).toObject();
    CHECK(cliShow.exitCode == 0 && cliShowData.value(QStringLiteral("commit")).toString() == afterCommit &&
          cliShowData.value(QStringLiteral("request")).toObject().value(QStringLiteral("request_id")).toString() == QStringLiteral("req-win-2") &&
          cliShowData.value(QStringLiteral("config")).toObject().value(QStringLiteral("a")).toInt() == 2,
          "CLI history show returns commit data offline");

    HistoryCliResult cliDiff = runHistoryCli({QStringLiteral("history"), QStringLiteral("diff"), QStringLiteral("--history-dir"),
                                              historyDir.path(), QStringLiteral("--from"), beforeCommit, QStringLiteral("--to"), afterCommit,
                                              QStringLiteral("--compact")});
    CHECK(cliDiff.exitCode == 0 &&
          cliDiff.doc.object().value(QStringLiteral("data")).toObject().value(QStringLiteral("changes")).toArray().size() == 1,
          "CLI history diff reports change offline");

    HistoryCliResult cliVerify = runHistoryCli({QStringLiteral("history"), QStringLiteral("verify"), QStringLiteral("--history-dir"),
                                                historyDir.path(), QStringLiteral("--compact")});
    CHECK(cliVerify.exitCode == 0 &&
          cliVerify.doc.object().value(QStringLiteral("data")).toObject().value(QStringLiteral("valid")).toBool(),
          "CLI history verify succeeds offline");

    QString cliExportFile = historyDir.filePath(QStringLiteral("history-cli-export.json"));
    HistoryCliResult cliExport = runHistoryCli({QStringLiteral("history"), QStringLiteral("export"), QStringLiteral("--history-dir"),
                                                historyDir.path(), QStringLiteral("--commit"), afterCommit, QStringLiteral("--output"),
                                                cliExportFile, QStringLiteral("--compact")});
    QFile cliExported(cliExportFile);
    QJsonObject cliExportedObj;
    if (cliExported.open(QIODevice::ReadOnly)) cliExportedObj = QJsonDocument::fromJson(cliExported.readAll()).object();
    CHECK(cliExport.exitCode == 0 && QFileInfo::exists(cliExportFile) &&
          cliExportedObj.value(QStringLiteral("commit")).toString() == afterCommit &&
          cliExportedObj.value(QStringLiteral("config")).toObject().value(QStringLiteral("a")).toInt() == 2,
          "CLI history export writes snapshot offline");

    // Without git in PATH the history command must fail cleanly with GIT_NOT_FOUND.
    QTemporaryDir noGitHistory;
    CHECK(noGitHistory.isValid(), "history no-git temp dir created");
    HistoryCliResult noGit = runHistoryCli({QStringLiteral("history"), QStringLiteral("init"),
                                            QStringLiteral("--history-dir"), noGitHistory.path(), QStringLiteral("--compact")},
                                           pathWithoutGit());
    QJsonObject noGitErr = noGit.doc.object().value(QStringLiteral("error")).toObject();
    CHECK(noGit.exitCode == 1 && noGit.doc.object().value(QStringLiteral("ok")).toBool() == false &&
          noGitErr.value(QStringLiteral("code")).toString() == QStringLiteral("INTERNAL_ERROR") &&
          noGitErr.value(QStringLiteral("details")).toObject().value(QStringLiteral("reason")).toString() == QStringLiteral("GIT_NOT_FOUND"),
          "history init without git reports INTERNAL_ERROR/GIT_NOT_FOUND");
    CHECK(!QFileInfo::exists(QDir(noGitHistory.path()).filePath(QStringLiteral(".git/HEAD"))),
          "history init without git does not create repository");

    int globalNameAfter = -1, globalMailAfter = -1;
    QByteArray globalNameAfterOut, globalMailAfterOut;
    {
        QProcess p;
        p.start(QStringLiteral("git"), QStringList{QStringLiteral("config"), QStringLiteral("--global"), QStringLiteral("--get"), QStringLiteral("user.name")});
        if (p.waitForStarted(3000) && p.waitForFinished(5000)) {
            globalNameAfter = p.exitCode();
            globalNameAfterOut = p.readAllStandardOutput().trimmed();
        }
        QProcess p2;
        p2.start(QStringLiteral("git"), QStringList{QStringLiteral("config"), QStringLiteral("--global"), QStringLiteral("--get"), QStringLiteral("user.email")});
        if (p2.waitForStarted(3000) && p2.waitForFinished(5000)) {
            globalMailAfter = p2.exitCode();
            globalMailAfterOut = p2.readAllStandardOutput().trimmed();
        }
    }
    CHECK(globalNameBefore == globalNameAfter && globalNameBeforeOut == globalNameAfterOut &&
          globalMailBefore == globalMailAfter && globalMailBeforeOut == globalMailAfterOut,
          "history operations do not modify global git configuration");
}

class SilentTransport : public Transport {
public:
    bool open(QString *) override { m_open = true; return true; }
    void close() override { m_open = false; }
    bool isOpen() const override { return m_open; }
    bool write(const QByteArray &) override { return m_open; }
    QString portName() const override { return QStringLiteral("SILENT"); }
    void failNow() { emit transportFailed(QStringLiteral("device disconnected")); }
private:
    bool m_open = true;
};

static void testDeviceErrors() {
    // Timeout: transport stays open but the device never responds.
    {
        DeviceSession session;
        auto *silent = new SilentTransport;
        session.openTransport(std::unique_ptr<Transport>(silent), -1, 100);
        QElapsedTimer t; t.start();
        bool gotTimeout = false;
        try {
            session.requestFirmwareInfo(100);
        } catch (const AppError &e) {
            gotTimeout = (e.code() == ErrorCode::Timeout);
            if (!gotTimeout) std::fprintf(stderr, "timeout test got %s: %s\n", qPrintable(e.codeName()), qPrintable(e.message()));
        }
        CHECK(gotTimeout, "silent transport must produce TIMEOUT");
        CHECK(t.elapsed() >= 80 && t.elapsed() < 1500, "timeout wait must be bounded and use requested timeout");
    }
    // Disconnect during wait must map to CONNECTION_FAILED, not TIMEOUT.
    {
        DeviceSession session;
        auto *silent = new SilentTransport;
        session.openTransport(std::unique_ptr<Transport>(silent), -1, 200);
        QTimer::singleShot(30, silent, [silent]() { silent->failNow(); });
        bool gotConnectionFailed = false;
        try {
            session.requestFirmwareInfo(200);
        } catch (const AppError &e) {
            gotConnectionFailed = (e.code() == ErrorCode::ConnectionFailed);
        }
        CHECK(gotConnectionFailed, "transport failure during wait must produce CONNECTION_FAILED");
    }
    // Controller rejects write (non-OK ACK) -> WRITE_FAILED without automatic retry.
    {
        DeviceSession session;
        auto *silent = new SilentTransport;
        session.openTransport(std::unique_ptr<Transport>(silent), -1, 200);
        ConfigParams cfg;
        bool gotWriteFailed = false;
        QTimer::singleShot(10, session.commands(), [&session]() {
            QMetaObject::invokeMethod(session.commands(), "ackReceived", Qt::DirectConnection,
                                      Q_ARG(QString, QStringLiteral("Motor config write rejected")));
        });
        try {
            session.writeMotorConfig(&cfg, 200);
        } catch (const AppError &e) {
            gotWriteFailed = (e.code() == ErrorCode::WriteFailed && e.exitCode() == 9 &&
                              !e.details().value(QStringLiteral("ack")).toString().isEmpty());
        }
        CHECK(gotWriteFailed, "non-OK write ACK must produce WRITE_FAILED");
    }
    // Disconnect during write must not retry and must surface CONNECTION_FAILED.
    {
        DeviceSession session;
        auto *silent = new SilentTransport;
        session.openTransport(std::unique_ptr<Transport>(silent), -1, 150);
        ConfigParams cfg;
        bool gotConnectionFailed = false;
        try {
            session.writeMotorConfig(&cfg, 150);
        } catch (const AppError &e) {
            gotConnectionFailed = (e.code() == ErrorCode::ConnectionFailed || e.code() == ErrorCode::Timeout);
        }
        CHECK(gotConnectionFailed, "write wait failure must surface as an error");
    }
}

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    testSchemaAndJson();
    testMetadataAndValidation();
    testFakeDeviceProtocol();
    testDeviceErrors();
    testHistoryWindowsHost();
#ifdef Q_OS_UNIX
    testCliEndToEnd();
    testCliNegativeScenarios();
#endif
    std::printf("checks=%d failures=%d\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
