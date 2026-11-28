/**
 * @file LightLevelSensor.cpp
 * @brief Implements the analog light sensor.
 */

#include "LightLevelSensor.h"

LightLevelSensor::LightLevelSensor(const int analogGpioPin, const bool voltageFallsWithLight,
                                   EventHandler* parentHandler)
    : Sensor(analogGpioPin, parentHandler),
      fallsWithLight(voltageFallsWithLight),
      lightPercent(-1),
      lastRawReading(-1) {
    pinMode(pin, INPUT);
    analogReadResolution(12);
}

void LightLevelSensor::processEvent(Event& event) {
    if (event.identifier != MEASURE_DATA_REQUESTED_EVENT_IDENTIFIER) {
        return;
    }
    uint32_t total = 0;
    for (uint8_t sample = 0; sample < SAMPLES_PER_READ; sample++) {
        total += static_cast<uint32_t>(analogRead(pin));
    }
    const int average = static_cast<int>(total / SAMPLES_PER_READ);
    lastRawReading = average;
    const int32_t scaled = (static_cast<int32_t>(average) * 100 + ADC_MAXIMUM / 2) / ADC_MAXIMUM;
    const int32_t level = fallsWithLight ? 100 - scaled : scaled;
    const int32_t clamped = level < 0 ? 0 : (level > 100 ? 100 : level);

    if (clamped == lightPercent) {
        event.identifier = -1; // Unchanged: suppress propagation
        return;
    }
    lightPercent = clamped;
    event = Event(DATA_READ_EVENT_IDENTIFIER, pin);
}

uint32_t LightLevelSensor::getDefaultSamplingIntervalInMilliseconds() const {
    return DEFAULT_SAMPLING_INTERVAL_IN_MILLISECONDS;
}

uint32_t LightLevelSensor::getMinimalSamplingIntervalInMilliseconds() const {
    return MINIMUM_SAMPLING_INTERVAL_IN_MILLISECONDS;
}
