#pragma once
#include <QJsonArray>
#include <QEventLoop>
#include <QObject>
#include <QString>
#include <QVector>
#include <memory>
#include "commands.h"
#include "packet.h"
#include "Transport.h"

struct DeviceInfo {
    QString port;
    int canId = -1;
    QString uuid;
    QString firmwareVersion;
    QString firmwareName;
    QString hardwareName;
    bool hasFirmwareName = false;
    bool hasPaired = false;
    bool paired = false;
    int customConfigNum = 0;
    int major = -1;
    int minor = -1;
    quint32 hwConfCrc = 0;
    bool hasHwConfCrc = false;
    QJsonObject toJson() const;
};

class DeviceSession : public QObject {
    Q_OBJECT
public:
    explicit DeviceSession(QObject *parent = nullptr);
    ~DeviceSession() override;
    static QJsonArray listPorts();
    static QString uuidToString(const QByteArray &uuid);

    void open(const QString &port, int canId, int timeoutMs);
    void openTransport(std::unique_ptr<Transport> transport, int canId, int timeoutMs);
    void setInfoForTests(const DeviceInfo &info) { m_info = info; }
    void close();
    bool isOpen() const;
    void setCanId(int canId);
    int canId() const { return m_canId; }
    QString port() const;

    DeviceInfo requestFirmwareInfo(int timeoutMs, bool updateCache = true);
    const DeviceInfo &info() const { return m_info; }
    MC_VALUES readValues(int timeoutMs);
    struct AdcVoltages { double adc1; double adc2; };
    AdcVoltages readAdcVoltages(int timeoutMs);
    void readMotorConfig(ConfigParams *config, int timeoutMs);
    void readAppConfig(ConfigParams *config, int timeoutMs);
    void writeMotorConfig(ConfigParams *config, int timeoutMs);
    void writeAppConfig(ConfigParams *config, int timeoutMs);
    QByteArray fetchCustomParamsXmlCompressed(int confInd, int timeoutMs);
    void readCustomConfig(int confInd, ConfigParams *config, int timeoutMs);
    void writeCustomConfig(int confInd, ConfigParams *config, int timeoutMs);
    QVector<int> scanCan(int timeoutMs);

    Commands *commands() const { return m_commands; }
    void setActiveLoop(QEventLoop *loop) { m_activeLoop = loop; }
    [[noreturn]] void failWaitPublic(const QString &operation, int timeoutMs, const QString &lostMessage);
    const QString &lostMessage() const { return m_lostMessage; }

private:
    void wireTransport();
    [[noreturn]] void failWait(const QString &operation, int timeoutMs, const QString &lostMessage);

    std::unique_ptr<Transport> m_transport;
    Packet *m_packet = nullptr;
    Commands *m_commands = nullptr;
    DeviceInfo m_info;
    int m_canId = -1;
    int m_timeoutMs = 2000;
    QString m_lostMessage;
    QEventLoop *m_activeLoop = nullptr;
};
