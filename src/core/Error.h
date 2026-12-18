#pragma once
#include <QJsonObject>
#include <QString>
#include <stdexcept>

enum class ErrorCode {
    InternalError,
    InvalidArgument,
    DeviceNotFound,
    ConnectionFailed,
    Timeout,
    ProtocolError,
    UnsupportedFirmware,
    InvalidConfiguration,
    WriteFailed,
    VerificationFailed
};

class AppError : public std::exception {
public:
    AppError(ErrorCode code, const QString &message, const QJsonObject &details = {});
    ErrorCode code() const { return m_code; }
    const QString &message() const { return m_message; }
    const QJsonObject &details() const { return m_details; }
    QString codeName() const;
    int exitCode() const;
    bool retryable() const;
    QJsonObject toJson() const;
    const char *what() const noexcept override;

private:
    ErrorCode m_code;
    QString m_message;
    QJsonObject m_details;
};

[[noreturn]] void throwError(ErrorCode code, const QString &message, const QJsonObject &details = {});
