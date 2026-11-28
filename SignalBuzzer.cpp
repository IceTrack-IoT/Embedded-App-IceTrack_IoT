/**
 * @file SignalBuzzer.cpp
 * @brief Implements the active or passive buzzer.
 */

#include "SignalBuzzer.h"
#include <Arduino.h>

SignalBuzzer::SignalBuzzer(const int signalGpioPin, const bool isActivePart, const uint16_t frequencyHertz)
    : Actuator(signalGpioPin),
      activePart(isActivePart),
      toneHertz(frequencyHertz) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
}

void SignalBuzzer::executeCommand(const Command command) {
    if (command.identifier == TURN_ON_COMMAND_IDENTIFIER) {
        if (activePart) {
            digitalWrite(pin, HIGH);
        } else {
            tone(pin, toneHertz);
        }
    } else if (command.identifier == TURN_OFF_COMMAND_IDENTIFIER) {
        if (!activePart) {
            noTone(pin);
        }
        digitalWrite(pin, LOW);
    }
}
