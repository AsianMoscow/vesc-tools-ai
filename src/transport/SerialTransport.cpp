#include "SerialTransport.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QSerialPortInfo>

SerialTransport::SerialTransport(const QString &portName, QObject *parent)
    : Transport(parent), m_portName(portName) {
    connect(&m_serial, &QSerialPort::readyRead, this, &SerialTransport::onReadyRead);
    connect(&m_serial, &QSerialPort::errorOccurred, this, &SerialTransport::onError);
}

SerialTransport::~SerialTransport() { close(); }

bool SerialTransport::open(QString *error) {
    if (m_open) return true;
    m_serial.setPortName(m_portName);
    m_serial.setBaudRate(115200);
    m_serial.setDataBits(QSerialPort::Data8);
    m_serial.setParity(QSerialPort::NoParity);
    m_serial.setStopBits(QSerialPort::OneStop);
    m_serial.setFlowControl(QSerialPort::NoFlowControl);
    if (!m_serial.open(QIODevice::ReadWrite)) {
        if (error) *error = m_serial.errorString();
        return false;
    }
    m_open = true;
    return true;
}

void SerialTransport::close() {
    if (m_serial.isOpen()) m_serial.close();
    m_open = false;
}

bool SerialTransport::isOpen() const { return m_open && m_serial.isOpen(); }

bool SerialTransport::write(const QByteArray &data) {
    if (!isOpen()) return false;
    qint64 written = m_serial.write(data);
    if (written != data.size()) return false;
    return m_serial.flush();
}

void SerialTransport::onReadyRead() {
    QByteArray data = m_serial.readAll();
    if (!data.isEmpty()) emit dataReceived(data);
}

void SerialTransport::onError(QSerialPort::SerialPortError error) {
    if (error == QSerialPort::NoError) return;
    // Errors during open() are reported synchronously by open().
    if (!m_open) return;
    if (error == QSerialPort::TimeoutError) return;
    emit transportFailed(m_serial.errorString());
}

QJsonArray SerialTransport::listPorts() {
    QJsonArray arr;
    const auto infos = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &info : infos) {
        QJsonObject o;
        o.insert(QStringLiteral("port"), info.portName());
        auto optString = [](const QString &s) -> QJsonValue {
            return s.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(s);
        };
        o.insert(QStringLiteral("description"), optString(info.description()));
        o.insert(QStringLiteral("manufacturer"), optString(info.manufacturer()));
        o.insert(QStringLiteral("serial_number"), optString(info.serialNumber()));
        if (info.hasVendorIdentifier()) o.insert(QStringLiteral("vid"), int(info.vendorIdentifier()));
        else o.insert(QStringLiteral("vid"), QJsonValue(QJsonValue::Null));
        if (info.hasProductIdentifier()) o.insert(QStringLiteral("pid"), int(info.productIdentifier()));
        else o.insert(QStringLiteral("pid"), QJsonValue(QJsonValue::Null));
        arr.append(o);
    }
    return arr;
}
