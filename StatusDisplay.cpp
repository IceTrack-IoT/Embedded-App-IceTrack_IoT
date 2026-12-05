/**
 * @file StatusDisplay.cpp
 * @brief Implements the 16x2 status LCD.
 */

#include "StatusDisplay.h"
#include <cstring>

StatusDisplay::StatusDisplay(CharacterLcdDisplay& characterLcd, const bool lcdEnabled)
    : lcd(characterLcd),
      enabled(lcdEnabled),
      readingLine{},
      stateLine{},
      shownReadingLine{},
      shownStateLine{} {}

void StatusDisplay::begin(const char* firmwareVersion) {
    snprintf(readingLine, sizeof(readingLine), "IceTrack v%s", firmwareVersion);
    snprintf(stateLine, sizeof(stateLine), "Conectando...");
    refresh();
}

void StatusDisplay::showReading(const bool hasValue, const float temperatureCelsius, const float humidityPercent,
                                const bool probeValid, const int32_t lightPercent) {
    char light[8];
    if (lightPercent >= 0) {
        snprintf(light, sizeof(light), "L%3ld%%", static_cast<long>(lightPercent));
    } else {
        snprintf(light, sizeof(light), "L --%%");
    }
    if (!hasValue) {
        snprintf(readingLine, sizeof(readingLine), "--.-C --%% %s", light);
    } else if (!probeValid) {
        snprintf(readingLine, sizeof(readingLine), "SENSOR?   %s", light);
    } else {
        snprintf(readingLine, sizeof(readingLine), "%5.1fC %2.0f%% %s", temperatureCelsius, humidityPercent, light);
    }
}

void StatusDisplay::showIndication(const StatusSignaler::Indication indication, const bool buzzerMuted,
                                   const bool linkLost, const bool everLinked) {
    const char* text;
    switch (indication) {
        case StatusSignaler::Indication::Excursion:
            text = buzzerMuted ? "EXCURSION SILENC" : "EXCURSION";
            break;
        case StatusSignaler::Indication::Maintenance:
            text = linkLost ? "MANT. SIN ENLACE" : "MANTENIMIENTO";
            break;
        case StatusSignaler::Indication::LinkLost:
            text = everLinked ? "SIN ENLACE" : "CONECTANDO EDGE";
            break;
        case StatusSignaler::Indication::SignalTest:
            text = "PRUEBA SENAL";
            break;
        case StatusSignaler::Indication::Normal:
        default:
            text = "NORMAL";
            break;
    }
    snprintf(stateLine, sizeof(stateLine), "%s", text);
}

void StatusDisplay::refresh() {
    if (!enabled) {
        return;
    }
    if (strcmp(readingLine, shownReadingLine) == 0 && strcmp(stateLine, shownStateLine) == 0) {
        return;
    }
    lcd.setLineBuffer(0, readingLine);
    lcd.setLineBuffer(1, stateLine);
    lcd.handle(CharacterLcdDisplay::UPDATE_TEXT_COMMAND);
    memcpy(shownReadingLine, readingLine, sizeof(shownReadingLine));
    memcpy(shownStateLine, stateLine, sizeof(shownStateLine));
}
