#ifndef ICETRACK_LIGHT_LEVEL_SENSOR_H
#define ICETRACK_LIGHT_LEVEL_SENSOR_H

/**
 * @file LightLevelSensor.h
 * @brief Analog light sensor module read as a 0-100 % light level.
 */

#include <Sensor.h>

/**
 * @class LightLevelSensor
 * @brief Analog light sensor module read as a light level.
 *
 * The ADC reading is scaled to 0-100 % and inverted when the module output falls as light
 * increases, so a dark equipment interior always reads close to 0 % and an open door in a
 * lit room reads well above 30 %. Several ADC samples are averaged to reduce noise.
 */
class LightLevelSensor : public Sensor {
private:
    static constexpr uint32_t DEFAULT_SAMPLING_INTERVAL_IN_MILLISECONDS = 1000; ///< Default poll period.
    static constexpr uint32_t MINIMUM_SAMPLING_INTERVAL_IN_MILLISECONDS = 100;  ///< Fastest poll period.
    static constexpr int ADC_MAXIMUM = 4095;       ///< 12-bit ESP32 ADC full scale.
    static constexpr uint8_t SAMPLES_PER_READ = 8; ///< ADC samples averaged per reading.

    const bool fallsWithLight; ///< True when the module voltage falls as light increases.
    int32_t lightPercent;      ///< Last light level, or -1 before the first read.
    int lastRawReading;        ///< Last averaged ADC value (0-4095), or -1 before the first read.

protected:
    void processEvent(Event& event) override;
    [[nodiscard]] uint32_t getDefaultSamplingIntervalInMilliseconds() const override;
    [[nodiscard]] uint32_t getMinimalSamplingIntervalInMilliseconds() const override;

public:
    /**
     * @brief Builds the sensor.
     * @param analogGpioPin ADC1 GPIO wired to the module analog output.
     * @param voltageFallsWithLight True when the module voltage falls as light increases.
     * @param parentHandler Handler that receives the events.
     */
    LightLevelSensor(int analogGpioPin, bool voltageFallsWithLight, EventHandler* parentHandler = nullptr);

    /** @brief Returns the last light level 0-100 %, or -1 before the first read. */
    [[nodiscard]] int32_t getLightPercent() const { return lightPercent; }

    /** @brief Returns the last averaged ADC value (0-4095), or -1 before the first read. */
    [[nodiscard]] int getLastRawReading() const { return lastRawReading; }
};

#endif // ICETRACK_LIGHT_LEVEL_SENSOR_H
