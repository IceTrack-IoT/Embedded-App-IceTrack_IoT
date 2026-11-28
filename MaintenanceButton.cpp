/**
 * @file MaintenanceButton.cpp
 * @brief Implements the long-press maintenance button.
 */

#include "MaintenanceButton.h"

MaintenanceButton::MaintenanceButton(const int signalGpioPin, const uint32_t longPressMs,
                                     const uint32_t debounceMs, const bool activeLow,
                                     EventHandler* parentHandler)
    : Sensor(signalGpioPin, parentHandler),
      longPressDurationInMilliseconds(longPressMs),
      debounceDelayInMilliseconds(debounceMs),
      pressedLevelIsLow(activeLow),
      rawPressed(false),
      rawChangedAtMs(0),
      stablePressed(false),
      pressStartedAtMs(0),
      longPressReported(false) {
    pinMode(pin, activeLow ? INPUT_PULLUP : INPUT_PULLDOWN);
}

void MaintenanceButton::processEvent(Event& event) {
    if (event.identifier != MEASURE_DATA_REQUESTED_EVENT_IDENTIFIER) {
        return;
    }
    const uint32_t now = millis();
    const bool pressed = (digitalRead(pin) == LOW) == pressedLevelIsLow;

    if (pressed != rawPressed) {
        rawPressed = pressed;
        rawChangedAtMs = now;
    }
    if (rawPressed != stablePressed && now - rawChangedAtMs >= debounceDelayInMilliseconds) {
        stablePressed = rawPressed;
        pressStartedAtMs = now;
        longPressReported = false;
    }

    if (stablePressed && !longPressReported && now - pressStartedAtMs >= longPressDurationInMilliseconds) {
        longPressReported = true;
        event = Event(LONG_PRESS_EVENT_IDENTIFIER, pin);
        return;
    }
    event.identifier = -1; // Suppress propagation
}

uint32_t MaintenanceButton::getDefaultSamplingIntervalInMilliseconds() const {
    return DEFAULT_SAMPLING_INTERVAL_IN_MILLISECONDS;
}

uint32_t MaintenanceButton::getMinimalSamplingIntervalInMilliseconds() const {
    return MINIMUM_SAMPLING_INTERVAL_IN_MILLISECONDS;
}
