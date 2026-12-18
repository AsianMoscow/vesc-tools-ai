// Adapter shim for the minimal non-GUI subset of upstream VESC Tool.
// Upstream file: utility.h (Utility class). Only the few non-GUI helpers used by
// configparams.cpp, commands.cpp and datatypes.cpp are provided here.
#ifndef MOTOR_CLI_UTILITY_SHIM_H
#define MOTOR_CLI_UTILITY_SHIM_H

#include <QByteArray>
#include <QObject>
#include <QString>
#include <cstdint>

class Utility
{
public:
    // Identical algorithm to upstream Utility::crc32c (Castagnoli).
    static uint32_t crc32c(uint8_t *data, uint32_t len)
    {
        uint32_t crc = 0xFFFFFFFF;
        for (uint32_t i = 0; i < len; i++) {
            uint32_t byte = data[i];
            crc = crc ^ byte;
            for (int j = 7; j >= 0; j--) {
                uint32_t mask = -(crc & 1);
                crc = (crc >> 1) ^ (0x82F63B78 & mask);
            }
        }
        return ~crc;
    }

    // Upstream blocks in its own event loop. CLI never calls the *Ack helpers
    // that use this function; a non-blocking false keeps them safe if reached.
    static bool waitSignal(QObject *, QString, int)
    {
        return false;
    }

    // Used only by VescPackage::iconSrc(), which the CLI never calls.
    static bool isDarkMode() { return false; }
    static QString getThemePath() { return QStringLiteral(":/res/"); }
};

#endif
