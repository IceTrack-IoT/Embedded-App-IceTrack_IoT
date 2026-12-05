#ifndef ICETRACK_STATUS_DISPLAY_H
#define ICETRACK_STATUS_DISPLAY_H

/**
 * @file StatusDisplay.h
 * @brief 16x2 character LCD showing the latest reading and the device state.
 */

#include <CharacterLcdDisplay.h>
#include "StatusSignaler.h"

/**
 * @class StatusDisplay
 * @brief Composes the two LCD lines and refreshes the screen only when they change.
 *
 * Line 1 shows temperature, humidity and light level, for example "  5.0C 60% L 12%";
 * an invalid probe reading shows "SENSOR?" instead of the values. Line 2 shows the
 * indication in plain text: NORMAL, EXCURSION (or EXCURSION SILENC when the buzzer is
 * silenced), MANTENIMIENTO (MANT. SIN ENLACE while the gateway is unreachable), SIN ENLACE,
 * CONECTANDO EDGE until the gateway accepts the first reading, or PRUEBA SENAL. The HD44780 has no accented
 * characters, so the texts are plain ASCII.
 *
 * Every method runs in the framework sampler task, the only task that drives actuators.
 */
class StatusDisplay {
private:
    static constexpr uint8_t COLUMNS = 16;        ///< Characters per line.
    static constexpr size_t LINE_BUFFER_SIZE = 17; ///< One line plus its terminator.

    CharacterLcdDisplay& lcd;              ///< Framework LCD actuator.
    const bool enabled;                    ///< False when no LCD is fitted.
    char readingLine[LINE_BUFFER_SIZE];    ///< Pending first line.
    char stateLine[LINE_BUFFER_SIZE];      ///< Pending second line.
    char shownReadingLine[LINE_BUFFER_SIZE]; ///< First line on the screen.
    char shownStateLine[LINE_BUFFER_SIZE];   ///< Second line on the screen.

public:
    /**
     * @brief Builds the display.
     * @param characterLcd Framework 16x2 LCD actuator.
     * @param lcdEnabled False to skip every I2C write when no LCD is fitted.
     */
    StatusDisplay(CharacterLcdDisplay& characterLcd, bool lcdEnabled);

    /**
     * @brief Shows the boot screen with the firmware version.
     * @param firmwareVersion Version printed on the first line.
     */
    void begin(const char* firmwareVersion);

    /**
     * @brief Composes the reading line.
     * @param hasValue False until the probe delivered a plausible value.
     * @param temperatureCelsius Last plausible temperature.
     * @param humidityPercent Last plausible relative humidity.
     * @param probeValid False when the latest probe read failed or was implausible.
     * @param lightPercent Light level 0-100 %, or -1 when unavailable.
     */
    void showReading(bool hasValue, float temperatureCelsius, float humidityPercent, bool probeValid,
                     int32_t lightPercent);

    /**
     * @brief Composes the state line.
     * @param indication Indication shown by the status strip.
     * @param buzzerMuted True while the technician silenced the buzzer.
     * @param linkLost True while no reading reaches the gateway.
     * @param everLinked False until the gateway accepted the first reading.
     */
    void showIndication(StatusSignaler::Indication indication, bool buzzerMuted, bool linkLost, bool everLinked);

    /** @brief Writes the pending lines to the LCD when they differ from the ones shown. */
    void refresh();
};

#endif // ICETRACK_STATUS_DISPLAY_H
