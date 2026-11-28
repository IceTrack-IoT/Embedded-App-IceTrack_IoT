#ifndef ICETRACK_DEVICE_H
#define ICETRACK_DEVICE_H

/**
 * @file IceTrackDevice.h
 * @brief IceTrack refrigeration monitoring device built on the Modest IoT Nano Framework.
 */

#include <Device.h>
#include <DhtSensor.h>
#include <PassiveInfraredSensor.h>
#include <WiFiConnectivityDriver.h>
#include "EdgeGatewayClient.h"
#include "EdgeUplink.h"
#include "LightLevelSensor.h"
#include "MaintenanceButton.h"
#include "SignalBuzzer.h"
#include "StatusSignaler.h"
#include "StatusDisplay.h"
#include "StatusStrip.h"

/**
 * @class IceTrackDevice
 * @brief Mediator of the IceTrack device.
 *
 * Sampler task (framework scheduler and interrupts):
 * - DHT probe, light sensor level and the 10 s reading assembly.
 * - PIR presence, interrupt driven with a periodic resynchronization poll.
 * - Maintenance button polled every base tick for the long press.
 * - Status strip and buzzer through StatusSignaler, also advanced every base tick.
 * - 16x2 LCD with the latest reading and the state, refreshed only when its text changes.
 *
 * Network task: readings and button events leave through the framework queues and
 * EdgeUplink delivers them to the IceTrack Edge Service. Gateway directives come back as
 * commands handled by handle() in the sampler task, so only that task touches actuators.
 */
class IceTrackDevice : public Device {
private:
    static constexpr int SAMPLE_TICK_EVENT_IDENTIFIER = 1200; ///< Assembles and enqueues a reading.
    static constexpr int SIGNAL_TICK_EVENT_IDENTIFIER = 1201; ///< Advances the LED and the buzzer.
    static constexpr uint32_t NO_MINIMUM_PERIOD_MS = 0;       ///< Scheduler slot without minimum period.

    DhtSensor temperatureProbe;      ///< DHT11 (device) or DHT22 (Wokwi) probe.
    LightLevelSensor lightSensor;    ///< Door context through the light level.
    PassiveInfraredSensor motionSensor; ///< Presence near the equipment.
    MaintenanceButton maintenanceButton; ///< Long press toggles the maintenance window.
    StatusStrip statusStrip;         ///< WS2812 status strip.
    SignalBuzzer statusBuzzer;       ///< Active or passive buzzer.
    StatusSignaler signaler;         ///< Status strip and buzzer state machine.
    CharacterLcdDisplay characterLcd; ///< Framework 16x2 I2C LCD.
    StatusDisplay display;           ///< Reading and state shown on the LCD.

    WiFiConnectivityDriver* wirelessDriver; ///< Site Wi-Fi, created in begin().
    EdgeGatewayClient* gatewayClient;       ///< Edge Service client, created in begin().
    EdgeUplink* uplink;                     ///< Network task logic, created in begin().

    uint32_t bootId;          ///< Random boot session identifier.
    uint32_t readingSequence; ///< Readings assembled since boot.
    uint32_t buttonSequence;  ///< Button events since boot.
    bool probeFaulted;        ///< The latest probe read failed.
    bool hasPlausibleValue;   ///< A plausible temperature was read at least once.
    float lastTemperature;    ///< Last plausible temperature.
    float lastHumidity;       ///< Last plausible humidity.
    uint8_t invalidSamples;   ///< Consecutive readings with an invalid probe value.
    bool presenceNow;         ///< Current PIR output.
    bool presenceInInterval;  ///< Motion seen since the previous reading.
    bool waitingLogged;       ///< The wait for a first plausible value was logged.

    /** @brief Builds the reading of the current interval and enqueues it. */
    void assembleReading();

    /** @brief Enqueues a maintenance button long press with high priority. */
    void reportLongPress();

    /**
     * @brief Returns true when the cached probe values are inside the physical range.
     * @return Plausibility of the cached temperature and humidity.
     */
    [[nodiscard]] bool probeValuesArePlausible() const;

protected:
    void processQueuedTelemetryData(const TelemetryPackage* rawQueueItemPayload) const override;
    void maintainNetworkServices() const override;

public:
    /** @brief Builds the sensors and actuators and registers them with the scheduler. */
    IceTrackDevice();

    /** @brief Stops the engine before the members are destroyed. */
    ~IceTrackDevice() override;

    /** @brief Creates the network objects and starts the asynchronous engine. */
    void begin();

    /**
     * @brief Handles sensor events and scheduler ticks in the sampler task.
     * @param event Event raised by a sensor or the scheduler.
     */
    void on(Event event) override;

    /**
     * @brief Handles commands marshalled from the network task.
     * @param command Command to apply.
     */
    void handle(Command command) override;
};

#endif // ICETRACK_DEVICE_H
