#pragma once
#include <QByteArray>
#include <QJsonObject>
#include <QObject>
#include <QString>

class Transport : public QObject {
    Q_OBJECT
public:
    explicit Transport(QObject *parent = nullptr) : QObject(parent) {}
    ~Transport() override = default;
    virtual bool open(QString *error) = 0;
    virtual void close() = 0;
    virtual bool isOpen() const = 0;
    virtual bool write(const QByteArray &data) = 0;
    virtual QString portName() const = 0;

signals:
    void dataReceived(QByteArray data);
    void transportFailed(const QString &message);
};
