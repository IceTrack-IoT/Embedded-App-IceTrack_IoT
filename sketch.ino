/**
 * @file sketch.ino
 * @brief Entry point of the IceTrack ESP32 refrigeration monitoring device.
 *
 * Target board: ESP32 DevKit V1 (ESP32-WROOM-32), physical or simulated in Wokwi.
 * Framework: Modest IoT Nano Framework. All work runs in the framework sampler and
 * network tasks; loop() only yields.
 */

#include <Arduino.h>
#include "AppConfig.h"
#include "IceTrackDevice.h"

/** @brief Serial monitor speed. */
static constexpr unsigned long SERIAL_BAUD_RATE = 115200;

/** @brief Idle delay of the Arduino loop task. */
static constexpr uint32_t MAIN_LOOP_DELAY_MS = 1000;

/** @brief The device; created in setup() once the Arduino core is initialized. */
static IceTrackDevice* iceTrackDevice = nullptr;

/**
 * @brief Prints the provisioning summary and starts the device.
 */
void setup() {
    Serial.begin(SERIAL_BAUD_RATE);
    delay(100);
    Serial.println();
    Serial.println("IceTrack refrigeration monitoring device");
    Serial.printf("Firmware %s, target %s\n", AppConfig::FIRMWARE_VERSION,
                  AppConfig::SIMULATION ? "Wokwi simulation (DHT22)" : "physical device (DHT11)");
    Serial.printf("Device %s, edge %s\n", Provisioning::DEVICE_ID, Provisioning::EDGE_BASE_URL);
    Serial.printf("Wi-Fi %s, reading every %lu ms\n", Provisioning::WIFI_SSID,
                  static_cast<unsigned long>(AppConfig::READING_INTERVAL_MS));
    if (AppConfig::LIGHT_CALIBRATION_MODE) {
        Serial.println("Light sensor calibration mode: cover and uncover the sensor, note the levels");
    }

    Device::setFirmwareVersion(AppConfig::FIRMWARE_VERSION);
    iceTrackDevice = new IceTrackDevice();
    iceTrackDevice->begin();
}

/**
 * @brief Yields; the framework tasks do the work.
 */
void loop() {
    vTaskDelay(pdMS_TO_TICKS(MAIN_LOOP_DELAY_MS));
}
