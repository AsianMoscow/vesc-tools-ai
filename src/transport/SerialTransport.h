#pragma once
#include "Transport.h"
#include <QSerialPort>

class SerialTransport : public Transport {
    Q_OBJECT
public:
    explicit SerialTransport(const QString &portName, QObject *parent = nullptr);
    ~SerialTransport() override;
    bool open(QString *error) override;
    void close() override;
    bool isOpen() const override;
    bool write(const QByteArray &data) override;
    QString portName() const override { return m_portName; }
    static QJsonArray listPorts();

private slots:
    void onReadyRead();
    void onError(QSerialPort::SerialPortError error);

private:
    QString m_portName;
    QSerialPort m_serial;
    bool m_open = false;
};
