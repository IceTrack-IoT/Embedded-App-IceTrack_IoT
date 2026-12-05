#ifndef ICETRACK_APP_CONFIG_H
#define ICETRACK_APP_CONFIG_H

/**
 * @file AppConfig.h
 * @brief Wiring, timing and plausibility constants of the IceTrack ESP32 monitoring device.
 *
 * Per-installation values (target, Wi-Fi, edge URL, identity) live in Provisioning.h.
 */

#include <Arduino.h>
#include <DhtSensor.h>
#include "Provisioning.h"

/**
 * @namespace AppConfig
 * @brief Firmware-wide constants of the IceTrack device.
 */
namespace AppConfig {

/** @name Identity */
//@{

/** @brief Firmware version reported in every reading. */
constexpr const char* FIRMWARE_VERSION = "2.0.0";

/** @brief True for the Wokwi simulation build, false for the physical device. */
constexpr bool SIMULATION = Provisioning::SIMULATION;

//@} // Identity

/** @name GPIO Wiring (LAFVIN ESP32 expansion board ports, must match diagram.json) */
//@{

constexpr int PIN_DHT = 15;          ///< Port IO15: DHT11/DHT22 data line.
constexpr int PIN_LIGHT = 34;        ///< Port IO34: light sensor analog output (ADC1, input only).
constexpr int PIN_PIR = 33;          ///< Port IO33: PIR motion sensor digital output.
constexpr int PIN_BUTTON = 32;       ///< Port IO32: maintenance push button.
constexpr int PIN_STATUS_STRIP = 26; ///< Port IO26: WS2812 RGB strip data input.
constexpr int PIN_BUZZER = 25;       ///< Port IO25: buzzer signal input.

/** @brief I2C address of the 16x2 LCD backpack (either I2C port: SDA GPIO 21, SCL GPIO 22). */
constexpr uint8_t LCD_I2C_ADDRESS = 0x27;

/** @brief DHT model: Wokwi only provides the DHT22 part; the product uses a DHT11. */
constexpr uint8_t DHT_MODEL = SIMULATION ? DhtSensor::SENSOR_MODEL_DHT22
                                         : DhtSensor::SENSOR_MODEL_DHT11;

//@} // GPIO Wiring

/** @name Module Behaviour */
//@{

/** @brief False when no LCD is fitted; skips every I2C write. */
constexpr bool LCD_ENABLED = true;

/** @brief LCD characters per line. */
constexpr uint8_t LCD_COLUMNS = 16;

/** @brief LCD lines. */
constexpr uint8_t LCD_ROWS = 2;

/** @brief Pixels on the WS2812 status strip. */
constexpr uint16_t STATUS_STRIP_PIXELS = 8;

/** @brief Strip brightness 0-255; keeps the 5 V draw low (about 8 mA per lit pixel). */
constexpr uint8_t STATUS_STRIP_BRIGHTNESS = 40;

/**
 * @brief True for an active buzzer (sounds with a steady high level), false for a passive one.
 *
 * The LAFVIN buzzer module is active; the Wokwi buzzer needs a tone.
 */
constexpr bool BUZZER_IS_ACTIVE = !SIMULATION;

/** @brief Tone frequency used for a passive buzzer. */
constexpr uint16_t BUZZER_TONE_HZ = 2000;

/**
 * @brief True when the button reads LOW while pressed.
 *
 * The Wokwi button is wired to GND; the LAFVIN button module outputs HIGH while pressed.
 * Check it with the "[Button]" log: a long press must report a single event.
 */
constexpr bool BUTTON_ACTIVE_LOW = SIMULATION;

/**
 * @brief True when the light sensor voltage falls as light increases.
 *
 * The Wokwi light sensor part falls with light; the LAFVIN light sensor module rises.
 * Check it with the "[Reading]" log: covering the sensor must give a low light level.
 */
constexpr bool LIGHT_FALLS_WITH_LIGHT = SIMULATION;

//@} // Module Behaviour

/** @name Timing */
//@{

/** @brief Framework base tick; drives the button, LED blinking and buzzer patterns. */
constexpr uint32_t BASE_TICK_MS = 50;

/** @brief Period between two readings sent to the edge gateway. */
constexpr uint32_t READING_INTERVAL_MS = 10000;

/**
 * @brief Maintenance window opened by the button while the gateway is unreachable; it matches the
 * gateway's BUTTON window.
 */
constexpr uint32_t LOCAL_MAINTENANCE_WINDOW_MS = 30UL * 60UL * 1000UL;

/** @brief Long press that toggles the maintenance window. */
constexpr uint32_t BUTTON_LONG_PRESS_MS = 3000;

/** @brief Contact debounce for the maintenance button. */
constexpr uint32_t BUTTON_DEBOUNCE_MS = 50;

/**
 * @brief Light sensor calibration mode.
 *
 * When true the light sensor is read every second and every change is printed as
 * "[Light] raw=<ADC 0-4095> level=<0-100> %", to measure the door closed and open before
 * choosing the door threshold. Leave it false in normal operation.
 */
constexpr bool LIGHT_CALIBRATION_MODE = false;

/** @brief Light sensor period in calibration mode. */
constexpr uint32_t LIGHT_CALIBRATION_INTERVAL_MS = 1000;

/** @brief PIR resynchronization poll (the PIR is also interrupt driven). */
constexpr uint32_t PIR_POLL_MS = 1000;

/**
 * @brief Consecutive failed transmissions that switch the LED to amber.
 *
 * With the 3 s timeout and the 1 s first retry, an unreachable gateway shows in about 7 s.
 */
constexpr uint8_t OFFLINE_FAILURE_THRESHOLD = 2;

/** @brief First retry delay; it doubles on every consecutive failure. */
constexpr uint32_t INITIAL_BACKOFF_MS = 1000;

/**
 * @brief Retry delay ceiling: one reading interval, so a gateway that is back is noticed within
 * about 10 s however long the outage lasted.
 */
constexpr uint32_t MAX_BACKOFF_MS = 10000;

/** @brief Upper bound of the random jitter added to every retry delay. */
constexpr uint32_t BACKOFF_JITTER_MS = 250;

/** @brief Gap between buffered readings while draining a backlog. */
constexpr uint32_t BACKLOG_DRAIN_GAP_MS = 300;

/**
 * @brief HTTP connection and response timeout. A gateway on the local network answers well within 3 s.
 * The Wokwi simulation reaches the gateway over HTTPS through a Cloudflare tunnel, whose TLS handshake
 * can take longer, so it gets 10 s; otherwise the first attempts fail and the link shows as lost.
 */
constexpr uint32_t HTTP_TIMEOUT_MS = SIMULATION ? 10000 : 3000;

/** @brief RAM buffer for link outages: 360 readings is one hour at 10 s. */
constexpr uint16_t READING_BUFFER_CAPACITY = 360;

/** @brief Network task stack; TLS handshakes through the tunnel need the extra room. */
constexpr uint32_t NETWORK_STACK_BYTES = 16384;

/** @brief Sampler task stack. */
constexpr uint32_t SAMPLER_STACK_BYTES = 6144;

/** @brief Depth of the framework telemetry queue between the two tasks. */
constexpr uint8_t TELEMETRY_QUEUE_LENGTH = 8;

//@} // Timing

/** @name Sensor Plausibility (DHT11 Physical Range) */
//@{

constexpr float MIN_VALID_TEMPERATURE_C = 0.0f;   ///< Lowest valid temperature.
constexpr float MAX_VALID_TEMPERATURE_C = 50.0f;  ///< Highest valid temperature.
constexpr float MIN_VALID_HUMIDITY_PCT = 20.0f;   ///< Lowest valid relative humidity.
constexpr float MAX_VALID_HUMIDITY_PCT = 90.0f;   ///< Highest valid relative humidity.

//@} // Sensor Plausibility

} // namespace AppConfig

#endif // ICETRACK_APP_CONFIG_H
