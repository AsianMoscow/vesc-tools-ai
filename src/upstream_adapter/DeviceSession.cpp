#include "DeviceSession.h"
#include "SerialTransport.h"
#include "Error.h"
#include "vbytearray.h"
#include <QEventLoop>
#include <QJsonObject>
#include <QTimer>
#include <algorithm>

static DeviceInfo makeInfo(const QString &port, int canId, const FW_RX_PARAMS &p) {
    DeviceInfo info;
    info.port = port;
    info.canId = canId;
    info.uuid = DeviceSession::uuidToString(p.uuid);
    info.major = p.major;
    info.minor = p.minor;
    info.firmwareVersion = QStringLiteral("%1.%2").arg(p.major).arg(p.minor, 2, 10, QLatin1Char('0'));
    info.firmwareName = p.fwName;
    info.hasFirmwareName = !p.fwName.isEmpty();
    info.hardwareName = p.hw;
    info.customConfigNum = p.customConfigNum;
    info.hwConfCrc = p.hwConfCrc;
    info.hasHwConfCrc = p.hwConfCrc != 0;
    info.paired = p.isPaired;
    info.hasPaired = true;
    return info;
}

QJsonObject DeviceInfo::toJson() const {
    QJsonObject o;
    o.insert(QStringLiteral("port"), port.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(port));
    o.insert(QStringLiteral("can_id"), canId >= 0 ? QJsonValue(canId) : QJsonValue(QJsonValue::Null));
    o.insert(QStringLiteral("uuid"), uuid);
    o.insert(QStringLiteral("firmware_version"), firmwareVersion);
    o.insert(QStringLiteral("firmware_name"), hasFirmwareName ? QJsonValue(firmwareName) : QJsonValue(QJsonValue::Null));
    o.insert(QStringLiteral("hardware_name"), hardwareName);
    o.insert(QStringLiteral("hardware_version"), QJsonValue(QJsonValue::Null));
    if (hasHwConfCrc) o.insert(QStringLiteral("firmware_crc"), QString::number(hwConfCrc, 16).rightJustified(8, QLatin1Char('0')));
    else o.insert(QStringLiteral("firmware_crc"), QJsonValue(QJsonValue::Null));
    o.insert(QStringLiteral("paired"), hasPaired ? QJsonValue(paired) : QJsonValue(QJsonValue::Null));
    return o;
}

DeviceSession::DeviceSession(QObject *parent) : QObject(parent) {
    m_packet = new Packet(this);
    m_commands = new Commands(this);
    connect(m_commands, &Commands::dataToSend, m_packet, [this](QByteArray &data) {
        m_packet->sendPacket(data);
    });
    connect(m_packet, &Packet::packetReceived, m_commands, &Commands::processPacket);
}

DeviceSession::~DeviceSession() { close(); }

QJsonArray DeviceSession::listPorts() { return SerialTransport::listPorts(); }

QString DeviceSession::uuidToString(const QByteArray &uuid) {
    return QString::fromLatin1(uuid.toHex());
}

void DeviceSession::wireTransport() {
    connect(m_packet, &Packet::dataToSend, m_transport.get(), [this](QByteArray &data) {
        if (!m_transport->write(data)) {
            emit m_transport->transportFailed(QStringLiteral("Failed to write to serial port"));
        }
    });
    connect(m_transport.get(), &Transport::dataReceived, m_packet, &Packet::processData);
    connect(m_transport.get(), &Transport::transportFailed, this, [this](const QString &message) {
        if (!m_lostMessage.isEmpty()) return;
        m_lostMessage = message;
        if (m_activeLoop) m_activeLoop->quit();
    });
}

void DeviceSession::open(const QString &port, int canId, int timeoutMs) {
    close();
    m_timeoutMs = timeoutMs;
    m_canId = canId;
    m_lostMessage.clear();
    auto serial = std::make_unique<SerialTransport>(port, this);
    QString err;
    if (!serial->open(&err)) {
        throw AppError(ErrorCode::ConnectionFailed,
                       QStringLiteral("Could not open serial port %1: %2").arg(port, err),
                       QJsonObject{{QStringLiteral("port"), port}});
    }
    m_transport = std::move(serial);
    wireTransport();
    m_commands->setSendCan(canId >= 0, canId);
}

void DeviceSession::openTransport(std::unique_ptr<Transport> transport, int canId, int timeoutMs) {
    close();
    m_timeoutMs = timeoutMs;
    m_canId = canId;
    m_lostMessage.clear();
    m_transport = std::move(transport);
    wireTransport();
    m_commands->setSendCan(canId >= 0, canId);
}

void DeviceSession::close() {
    if (m_transport) {
        m_transport->close();
        m_transport.reset();
    }
}

bool DeviceSession::isOpen() const {
    return m_transport && m_transport->isOpen();
}

QString DeviceSession::port() const {
    return m_transport ? m_transport->portName() : QString();
}

void DeviceSession::setCanId(int canId) {
    m_canId = canId;
    m_commands->setSendCan(canId >= 0, canId);
}

void DeviceSession::failWaitPublic(const QString &operation, int timeoutMs, const QString &lostMessage) {
    failWait(operation, timeoutMs, lostMessage);
}

[[noreturn]] void DeviceSession::failWait(const QString &operation, int timeoutMs, const QString &lostMessage) {
    if (!lostMessage.isEmpty()) {
        throw AppError(ErrorCode::ConnectionFailed,
                       QStringLiteral("Connection lost during %1: %2").arg(operation, lostMessage),
                       QJsonObject{{QStringLiteral("operation"), operation}, {QStringLiteral("port"), port()}});
    }
    throw AppError(ErrorCode::Timeout,
                   QStringLiteral("Timed out waiting for %1 response").arg(operation),
                   QJsonObject{{QStringLiteral("operation"), operation}, {QStringLiteral("timeout_ms"), timeoutMs}});
}

DeviceInfo DeviceSession::requestFirmwareInfo(int timeoutMs, bool updateCache) {
    if (!isOpen()) {
        throw AppError(ErrorCode::ConnectionFailed, QStringLiteral("Serial port is not open"));
    }
    m_lostMessage.clear();
    FW_RX_PARAMS params;
    bool got = false;
    QEventLoop loop;
    m_activeLoop = &loop;
    QTimer timer;
    timer.setSingleShot(true);
    connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    auto c1 = connect(m_commands, &Commands::fwVersionReceived, &loop, [&](FW_RX_PARAMS p) {
        params = p;
        got = true;
        loop.quit();
    });
    timer.start(timeoutMs);
    m_commands->getFwVersion();
    if (!got) loop.exec();
    m_activeLoop = nullptr;
    disconnect(c1);
    timer.stop();
    if (!got) failWait(QStringLiteral("firmware info"), timeoutMs, m_lostMessage);
    DeviceInfo info = makeInfo(port(), m_canId, params);
    if (updateCache) m_info = info;
    return info;
}

DeviceSession::AdcVoltages DeviceSession::readAdcVoltages(int timeoutMs) {
    if (!isOpen()) throw AppError(ErrorCode::ConnectionFailed, QStringLiteral("Serial port is not open"));
    m_lostMessage.clear();
    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    bool got = false;
    AdcVoltages voltages{};
    connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    connect(m_commands, &Commands::decodedAdcReceived, &loop, [&](double, double v1, double, double v2) {
        voltages = {v1, v2};
        got = true;
        loop.quit();
    });
    m_activeLoop = &loop;
    timer.start(timeoutMs);
    m_commands->getDecodedAdc();
    if (!got) loop.exec();
    m_activeLoop = nullptr;
    if (!got) failWait(QStringLiteral("adc"), timeoutMs, m_lostMessage);
    return voltages;
}

MC_VALUES DeviceSession::readValues(int timeoutMs) {
    if (!isOpen()) throw AppError(ErrorCode::ConnectionFailed, QStringLiteral("Serial port is not open"));
    m_lostMessage.clear();
    MC_VALUES values;
    bool got = false;
    QEventLoop loop;
    m_activeLoop = &loop;
    QTimer timer;
    timer.setSingleShot(true);
    connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    auto c1 = connect(m_commands, &Commands::valuesReceived, &loop, [&](MC_VALUES v, unsigned int) {
        values = v;
        got = true;
        loop.quit();
    });
    timer.start(timeoutMs);
    m_commands->getValues();
    if (!got) loop.exec();
    m_activeLoop = nullptr;
    disconnect(c1);
    timer.stop();
    if (!got) failWait(QStringLiteral("status"), timeoutMs, m_lostMessage);
    return values;
}

static void readConfigGeneric(DeviceSession *self, Commands *commands, ConfigParams *config,
                              bool motor, int timeoutMs, const QString &operation, const QString &lost) {
    bool got = false;
    bool deserializeFailed = false;
    QEventLoop loop;
    self->setActiveLoop(&loop);
    QTimer timer;
    timer.setSingleShot(true);
    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    auto c1 = QObject::connect(config, &ConfigParams::updated, &loop, [&]() {
        got = true;
        loop.quit();
    });
    auto c2 = QObject::connect(commands, &Commands::deserializeConfigFailed, &loop, [&](bool mc, bool app) {
        if ((motor && mc) || (!motor && app)) {
            deserializeFailed = true;
            loop.quit();
        }
    });
    timer.start(timeoutMs);
    if (motor) commands->getMcconf();
    else commands->getAppConf();
    if (!got && !deserializeFailed) loop.exec();
    self->setActiveLoop(nullptr);
    QObject::disconnect(c1);
    QObject::disconnect(c2);
    timer.stop();
    if (deserializeFailed) {
        throw AppError(ErrorCode::ProtocolError,
                       QStringLiteral("Device returned an incompatible %1 configuration").arg(operation),
                       QJsonObject{{QStringLiteral("operation"), operation}});
    }
    if (!got) self->failWaitPublic(operation, timeoutMs, lost);
}

void DeviceSession::readMotorConfig(ConfigParams *config, int timeoutMs) {
    if (!isOpen()) throw AppError(ErrorCode::ConnectionFailed, QStringLiteral("Serial port is not open"));
    m_lostMessage.clear();
    readConfigGeneric(this, m_commands, config, true, timeoutMs, QStringLiteral("motor configuration"), m_lostMessage);
}

void DeviceSession::readAppConfig(ConfigParams *config, int timeoutMs) {
    if (!isOpen()) throw AppError(ErrorCode::ConnectionFailed, QStringLiteral("Serial port is not open"));
    m_lostMessage.clear();
    readConfigGeneric(this, m_commands, config, false, timeoutMs, QStringLiteral("app configuration"), m_lostMessage);
}

static void writeConfigGeneric(DeviceSession *self, Commands *commands, ConfigParams *config,
                               bool motor, int timeoutMs) {
    bool got = false;
    QString ackText;
    QEventLoop loop;
    self->setActiveLoop(&loop);
    QTimer timer;
    timer.setSingleShot(true);
    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    auto c1 = QObject::connect(commands, &Commands::ackReceived, &loop, [&](QString ack) {
        ackText = ack;
        got = true;
        loop.quit();
    });
    timer.start(timeoutMs);
    if (motor) commands->setMcconf(false);
    else commands->setAppConf();
    if (!got) loop.exec();
    self->setActiveLoop(nullptr);
    QObject::disconnect(c1);
    timer.stop();
    const QString operation = motor ? QStringLiteral("motor configuration write") : QStringLiteral("app configuration write");
    if (!got) self->failWaitPublic(operation, timeoutMs, self->lostMessage());
    if (!ackText.contains(QStringLiteral("OK"), Qt::CaseInsensitive)) {
        throw AppError(ErrorCode::WriteFailed,
                       QStringLiteral("Controller rejected %1: %2").arg(operation, ackText),
                       QJsonObject{{QStringLiteral("operation"), operation},
                                   {QStringLiteral("ack"), ackText}});
    }
    Q_UNUSED(config);
}

void DeviceSession::writeMotorConfig(ConfigParams *config, int timeoutMs) {
    if (!isOpen()) throw AppError(ErrorCode::ConnectionFailed, QStringLiteral("Serial port is not open"));
    m_lostMessage.clear();
    writeConfigGeneric(this, m_commands, config, true, timeoutMs);
}

void DeviceSession::writeAppConfig(ConfigParams *config, int timeoutMs) {
    if (!isOpen()) throw AppError(ErrorCode::ConnectionFailed, QStringLiteral("Serial port is not open"));
    m_lostMessage.clear();
    writeConfigGeneric(this, m_commands, config, false, timeoutMs);
}

QByteArray DeviceSession::fetchCustomParamsXmlCompressed(int confInd, int timeoutMs) {
    if (!isOpen()) throw AppError(ErrorCode::ConnectionFailed, QStringLiteral("Serial port is not open"));
    QByteArray configData;
    int totalLen = -1;
    auto getChunk = [&](int len, int offset) {
        m_lostMessage.clear();
        bool got = false;
        QEventLoop loop;
        m_activeLoop = &loop;
        QTimer timer;
        timer.setSingleShot(true);
        connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
        auto c1 = connect(m_commands, &Commands::customConfigChunkRx, &loop,
                          [&](int ind, int lenConf, int ofsConf, QByteArray data) {
            if (ind != confInd) return;
            totalLen = lenConf;
            if (configData.size() <= ofsConf) configData.append(data);
            got = true;
            loop.quit();
        });
        timer.start(timeoutMs);
        m_commands->customConfigGetChunk(confInd, len, offset);
        if (!got) loop.exec();
        m_activeLoop = nullptr;
        disconnect(c1);
        timer.stop();
        if (!got) failWait(QStringLiteral("custom configuration metadata"), timeoutMs, m_lostMessage);
    };
    getChunk(10, 0);
    while (totalLen > 0 && configData.size() < totalLen) {
        int left = totalLen - configData.size();
        getChunk(left > 400 ? 400 : left, configData.size());
    }
    if (totalLen <= 0 || configData.size() != totalLen) {
        throw AppError(ErrorCode::ProtocolError, QStringLiteral("Incomplete custom configuration metadata"));
    }
    return configData;
}

void DeviceSession::readCustomConfig(int confInd, ConfigParams *config, int timeoutMs) {
    if (!isOpen()) throw AppError(ErrorCode::ConnectionFailed, QStringLiteral("Serial port is not open"));
    m_lostMessage.clear();
    bool got = false;
    bool deserializeFailed = false;
    QEventLoop loop;
    m_activeLoop = &loop;
    QTimer timer;
    timer.setSingleShot(true);
    connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    auto c1 = connect(m_commands, &Commands::customConfigRx, &loop, [&](int ind, QByteArray data, bool isDefault) {
        if (ind != confInd) return;
        VByteArray vb(data);
        if (!config->deSerialize(vb)) {
            deserializeFailed = true;
            loop.quit();
            return;
        }
        if (!isDefault) config->storeReference();
        config->updateDone();
        got = true;
        loop.quit();
    });
    timer.start(timeoutMs);
    m_commands->customConfigGet(confInd, false);
    if (!got && !deserializeFailed) loop.exec();
    m_activeLoop = nullptr;
    disconnect(c1);
    timer.stop();
    if (deserializeFailed) throw AppError(ErrorCode::ProtocolError, QStringLiteral("Could not deserialize custom configuration"));
    if (!got) failWait(QStringLiteral("custom configuration"), timeoutMs, m_lostMessage);
}

void DeviceSession::writeCustomConfig(int confInd, ConfigParams *config, int timeoutMs) {
    if (!isOpen()) throw AppError(ErrorCode::ConnectionFailed, QStringLiteral("Serial port is not open"));
    m_lostMessage.clear();
    bool got = false;
    QEventLoop loop;
    m_activeLoop = &loop;
    QTimer timer;
    timer.setSingleShot(true);
    connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    auto c1 = connect(m_commands, &Commands::customConfigAckReceived, &loop, [&](int ackId) {
        if (ackId != confInd) return;
        got = true;
        loop.quit();
    });
    timer.start(timeoutMs);
    m_commands->customConfigSet(confInd, config);
    if (!got) loop.exec();
    m_activeLoop = nullptr;
    disconnect(c1);
    timer.stop();
    if (!got) failWait(QStringLiteral("custom configuration write"), timeoutMs, m_lostMessage);
}

QVector<int> DeviceSession::scanCan(int timeoutMs) {
    if (!isOpen()) throw AppError(ErrorCode::ConnectionFailed, QStringLiteral("Serial port is not open"));
    m_lostMessage.clear();
    // CAN scan is performed from the directly connected controller.
    m_commands->setSendCan(false, -1);
    QVector<int> devs;
    bool got = false;
    QEventLoop loop;
    m_activeLoop = &loop;
    QTimer timer;
    timer.setSingleShot(true);
    connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    auto c1 = connect(m_commands, &Commands::pingCanRx, &loop, [&](QVector<int> d, bool isTimeout) {
        if (isTimeout) return;
        for (int id : d) if (!devs.contains(id)) devs.append(id);
        got = true;
        loop.quit();
    });
    timer.start(timeoutMs);
    m_commands->pingCan();
    if (!got) loop.exec();
    m_activeLoop = nullptr;
    disconnect(c1);
    timer.stop();
    m_commands->setSendCan(m_canId >= 0, m_canId);
    if (!got) failWait(QStringLiteral("CAN scan"), timeoutMs, m_lostMessage);
    std::sort(devs.begin(), devs.end());
    return devs;
}
