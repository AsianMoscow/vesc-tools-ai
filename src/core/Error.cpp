#include "Error.h"
#include <QByteArray>

AppError::AppError(ErrorCode code, const QString &message, const QJsonObject &details)
    : m_code(code), m_message(message), m_details(details) {}

QString AppError::codeName() const {
    switch (m_code) {
    case ErrorCode::InternalError: return QStringLiteral("INTERNAL_ERROR");
    case ErrorCode::InvalidArgument: return QStringLiteral("INVALID_ARGUMENT");
    case ErrorCode::DeviceNotFound: return QStringLiteral("DEVICE_NOT_FOUND");
    case ErrorCode::ConnectionFailed: return QStringLiteral("CONNECTION_FAILED");
    case ErrorCode::Timeout: return QStringLiteral("TIMEOUT");
    case ErrorCode::ProtocolError: return QStringLiteral("PROTOCOL_ERROR");
    case ErrorCode::UnsupportedFirmware: return QStringLiteral("UNSUPPORTED_FIRMWARE");
    case ErrorCode::InvalidConfiguration: return QStringLiteral("INVALID_CONFIGURATION");
    case ErrorCode::WriteFailed: return QStringLiteral("WRITE_FAILED");
    case ErrorCode::VerificationFailed: return QStringLiteral("VERIFICATION_FAILED");
    }
    return QStringLiteral("INTERNAL_ERROR");
}

int AppError::exitCode() const {
    switch (m_code) {
    case ErrorCode::InternalError: return 1;
    case ErrorCode::InvalidArgument: return 2;
    case ErrorCode::DeviceNotFound: return 3;
    case ErrorCode::ConnectionFailed: return 4;
    case ErrorCode::Timeout: return 5;
    case ErrorCode::ProtocolError: return 6;
    case ErrorCode::UnsupportedFirmware: return 7;
    case ErrorCode::InvalidConfiguration: return 8;
    case ErrorCode::WriteFailed: return 9;
    case ErrorCode::VerificationFailed: return 10;
    }
    return 1;
}

bool AppError::retryable() const {
    switch (m_code) {
    case ErrorCode::DeviceNotFound:
    case ErrorCode::ConnectionFailed:
    case ErrorCode::Timeout:
        return true;
    default:
        return false;
    }
}

QJsonObject AppError::toJson() const {
    QJsonObject o;
    o.insert(QStringLiteral("code"), codeName());
    o.insert(QStringLiteral("message"), m_message);
    o.insert(QStringLiteral("retryable"), retryable());
    if (!m_details.isEmpty()) o.insert(QStringLiteral("details"), m_details);
    return o;
}

const char *AppError::what() const noexcept {
    static thread_local QByteArray msg;
    msg = m_message.toUtf8();
    return msg.constData();
}

void throwError(ErrorCode code, const QString &message, const QJsonObject &details) {
    throw AppError(code, message, details);
}
