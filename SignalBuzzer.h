#ifndef ICETRACK_SIGNAL_BUZZER_H
#define ICETRACK_SIGNAL_BUZZER_H

/**
 * @file SignalBuzzer.h
 * @brief Buzzer that supports both active and passive parts.
 */

#include <Actuator.h>

/**
 * @class SignalBuzzer
 * @brief Switches a buzzer on and off.
 *
 * An active buzzer has its own oscillator and sounds with a steady high level; a passive
 * buzzer (and the Wokwi part) needs a square wave, produced here with tone().
 */
class SignalBuzzer : public Actuator {
private:
    const bool activePart;        ///< True for an active buzzer, false for a passive one.
    const uint16_t toneHertz;     ///< Frequency used for a passive buzzer.

protected:
    void executeCommand(Command command) override;

public:
    /** @brief Starts sounding. */
    static constexpr int TURN_ON_COMMAND_IDENTIFIER = 1310;

    /** @brief Stops sounding. */
    static constexpr int TURN_OFF_COMMAND_IDENTIFIER = 1311;

    /** @brief Starts sounding. */
    static constexpr Command TURN_ON_COMMAND{TURN_ON_COMMAND_IDENTIFIER};

    /** @brief Stops sounding. */
    static constexpr Command TURN_OFF_COMMAND{TURN_OFF_COMMAND_IDENTIFIER};

    /**
     * @brief Builds the buzzer and silences it.
     * @param signalGpioPin GPIO wired to the buzzer signal input.
     * @param isActivePart True for an active buzzer, false for a passive one.
     * @param frequencyHertz Tone frequency for a passive buzzer.
     */
    SignalBuzzer(int signalGpioPin, bool isActivePart, uint16_t frequencyHertz);
};

#endif // ICETRACK_SIGNAL_BUZZER_H
