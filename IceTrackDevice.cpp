/**
 * @file IceTrackDevice.cpp
 * @brief Implements the IceTrack device mediator.
 */

#include "IceTrackDevice.h"
#include <esp_random.h>
#include <memory>
#include "DeviceCommands.h"

IceTrackDevice::IceTrackDevice()
    : Device(AppConfig::BASE_TICK_MS),
      temperatureProbe(AppConfig::PIN_DHT, AppConfig::DHT_MODEL, this),
      lightSensor(AppConfig::PIN_LIGHT, AppConfig::LIGHT_FALLS_WITH_LIGHT, this),
      motionSensor(AppConfig::PIN_PIR, this),
      maintenanceButton(AppConfig::PIN_BUTTON, AppConfig::BUTTON_LONG_PRESS_MS,
                        AppConfig::BUTTON_DEBOUNCE_MS, AppConfig::BUTTON_ACTIVE_LOW, this),
      statusStrip(AppConfig::PIN_STATUS_STRIP, AppConfig::STATUS_STRIP_PIXELS,
                  AppConfig::STATUS_STRIP_BRIGHTNESS),
      statusBuzzer(AppConfig::PIN_BUZZER, AppConfig::BUZZER_IS_ACTIVE, AppConfig::BUZZER_TONE_HZ),
      signaler(statusStrip, statusBuzzer),
      characterLcd(AppConfig::LCD_I2C_ADDRESS, AppConfig::LCD_COLUMNS, AppConfig::LCD_ROWS),
      display(characterLcd, AppConfig::LCD_ENABLED),
      wirelessDriver(nullptr),
      gatewayClient(nullptr),
      uplink(nullptr),
      bootId(esp_random()),
      readingSequence(0),
      buttonSequence(0),
      probeFaulted(false),
      hasPlausibleValue(false),
      lastTemperature(0.0f),
      lastHumidity(0.0f),
      invalidSamples(0),
      presenceNow(false),
      presenceInInterval(false),
      waitingLogged(false) {
    // One failed read marks the probe as faulted; the next good read recovers it
    temperatureProbe.setFaultThreshold(1);

    // Registration must precede initializeAsynchronousEngine(). Slots that share the
    // reading period are staggered in registration order, so the probe and the light
    // level are always read one and two ticks before the reading is assembled.
    appendSensorToScheduler(&temperatureProbe, Sensor::MEASURE_DATA_REQUESTED_EVENT_IDENTIFIER,
                            AppConfig::READING_INTERVAL_MS,
                            DhtSensor::minimumSamplingIntervalFor(AppConfig::DHT_MODEL));
    // The minimum period is always explicit: a three-argument call with a Sensor pointer
    // is ambiguous with the deadband overload appendSensorToScheduler(Sensor*, int, float)
    appendSensorToScheduler(&lightSensor, Sensor::MEASURE_DATA_REQUESTED_EVENT_IDENTIFIER,
                            AppConfig::LIGHT_CALIBRATION_MODE ? AppConfig::LIGHT_CALIBRATION_INTERVAL_MS
                                                              : AppConfig::READING_INTERVAL_MS,
                            NO_MINIMUM_PERIOD_MS);
    appendSensorToScheduler(this, SAMPLE_TICK_EVENT_IDENTIFIER, AppConfig::READING_INTERVAL_MS,
                            NO_MINIMUM_PERIOD_MS);

    appendSensorToScheduler(&maintenanceButton, Sensor::MEASURE_DATA_REQUESTED_EVENT_IDENTIFIER,
                            AppConfig::BASE_TICK_MS, NO_MINIMUM_PERIOD_MS);
    appendSensorToScheduler(this, SIGNAL_TICK_EVENT_IDENTIFIER, AppConfig::BASE_TICK_MS,
                            NO_MINIMUM_PERIOD_MS);

    // The PIR is the only interrupt-driven sensor; the poll resynchronizes missed edges
    appendSensorToTriggeringScheduler(&motionSensor, Sensor::MEASURE_DATA_REQUESTED_EVENT_IDENTIFIER, CHANGE);
    appendSensorToScheduler(&motionSensor, Sensor::MEASURE_DATA_REQUESTED_EVENT_IDENTIFIER,
                            AppConfig::PIR_POLL_MS, NO_MINIMUM_PERIOD_MS);
}

IceTrackDevice::~IceTrackDevice() {
    stopAsynchronousEngine();
    delete uplink;
    delete gatewayClient;
    delete wirelessDriver;
}

void IceTrackDevice::begin() {
    wirelessDriver = new WiFiConnectivityDriver(Provisioning::WIFI_SSID, Provisioning::WIFI_PASSWORD);
    gatewayClient = new EdgeGatewayClient(*wirelessDriver, Provisioning::EDGE_BASE_URL);
    uplink = new EdgeUplink(*this, *gatewayClient);
    statusStrip.begin();
    display.begin(AppConfig::FIRMWARE_VERSION);
    signaler.begin();
    wirelessDriver->connect();

    // The network objects exist before the tasks start, so no task sees them half built
    EngineConfiguration configuration;
    configuration.queueLength = AppConfig::TELEMETRY_QUEUE_LENGTH;
    configuration.networkStackBytes = AppConfig::NETWORK_STACK_BYTES;
    configuration.samplerStackBytes = AppConfig::SAMPLER_STACK_BYTES;
    initializeAsynchronousEngine(configuration);
}

void IceTrackDevice::on(const Event event) {
    switch (event.identifier) {
        case SIGNAL_TICK_EVENT_IDENTIFIER:
            signaler.tick(millis());
            display.showIndication(signaler.getIndication(), signaler.isBuzzerMuted(), signaler.isLinkLost(),
                                   signaler.hasEverLinked());
            display.refresh();
            return;
        case SAMPLE_TICK_EVENT_IDENTIFIER:
            assembleReading();
            return;
        case MaintenanceButton::LONG_PRESS_EVENT_IDENTIFIER:
            reportLongPress();
            return;
        case PassiveInfraredSensor::MOTION_DETECTED_EVENT_IDENTIFIER:
            presenceNow = true;
            presenceInInterval = true;
            Serial.println("[PIR] Presence detected");
            return;
        case PassiveInfraredSensor::MOTION_STOPPED_EVENT_IDENTIFIER:
            presenceNow = false;
            Serial.println("[PIR] Presence cleared");
            return;
        default:
            break;
    }

    if (event.sourceId == AppConfig::PIN_LIGHT) {
        if (AppConfig::LIGHT_CALIBRATION_MODE && event.identifier == Sensor::DATA_READ_EVENT_IDENTIFIER) {
            Serial.printf("[Light] raw=%d level=%ld %%\n", lightSensor.getLastRawReading(),
                          static_cast<long>(lightSensor.getLightPercent()));
        }
        return; // The light level is read again when the reading is assembled
    }
    if (event.sourceId != AppConfig::PIN_DHT) {
        return;
    }
    if (event.identifier == Sensor::SENSOR_FAULT_EVENT_IDENTIFIER) {
        probeFaulted = true;
        Serial.println("[DHT] Read failed; probe flagged as invalid");
    } else if (event.identifier == Sensor::SENSOR_RECOVERED_EVENT_IDENTIFIER ||
               event.identifier == Sensor::DATA_READ_EVENT_IDENTIFIER) {
        if (probeFaulted) {
            Serial.println("[DHT] Probe reads again");
        }
        probeFaulted = false;
    }
}

bool IceTrackDevice::probeValuesArePlausible() const {
    const float temperature = temperatureProbe.getTemperatureInCelsius();
    const float humidity = temperatureProbe.getRelativeHumidityInPercentage();
    return temperature >= AppConfig::MIN_VALID_TEMPERATURE_C &&
           temperature <= AppConfig::MAX_VALID_TEMPERATURE_C &&
           humidity >= AppConfig::MIN_VALID_HUMIDITY_PCT &&
           humidity <= AppConfig::MAX_VALID_HUMIDITY_PCT;
}

void IceTrackDevice::assembleReading() {
    const bool valid = !probeFaulted && probeValuesArePlausible();
    if (valid) {
        lastTemperature = temperatureProbe.getTemperatureInCelsius();
        lastHumidity = temperatureProbe.getRelativeHumidityInPercentage();
        hasPlausibleValue = true;
        invalidSamples = 0;
    } else if (invalidSamples < UINT8_MAX) {
        invalidSamples++;
    }

    const bool presence = presenceInInterval || presenceNow;
    presenceInInterval = false;
    display.showReading(hasPlausibleValue, lastTemperature, lastHumidity, valid, lightSensor.getLightPercent());

    if (!hasPlausibleValue) {
        // The gateway requires a numeric temperature in range; never invent one
        if (!waitingLogged) {
            Serial.println("[Reading] Waiting for a first plausible probe value");
            waitingLogged = true;
        }
        return;
    }

    ReadingSample sample;
    sample.temperatureCelsius = lastTemperature;
    sample.humidityPercent = lastHumidity;
    sample.sensorValid = valid;
    sample.sensorFailures = invalidSamples;
    sample.lightPercent = lightSensor.getLightPercent();
    sample.presence = presence;
    sample.presenceAvailable = true;
    sample.sequence = ++readingSequence;
    sample.bootId = bootId;
    sample.uptimeMs = millis();
    sample.capturedEpoch = 0; // The gateway stamps the reception time

    Serial.printf("[Reading] #%lu T=%.1f C H=%.1f %% light=%ld %% presence=%d valid=%d\n",
                  static_cast<unsigned long>(sample.sequence), sample.temperatureCelsius,
                  sample.humidityPercent, static_cast<long>(sample.lightPercent),
                  sample.presence ? 1 : 0, sample.sensorValid ? 1 : 0);
    enqueueTelemetryPayload(std::make_unique<ReadingPackage>(sample));
}

void IceTrackDevice::reportLongPress() {
    ButtonEventSample sample;
    sample.eventNumber = ++buttonSequence;
    sample.bootId = bootId;
    sample.uptimeMs = millis();
    Serial.println("[Button] Long press detected; notifying the gateway now");
    signaler.acknowledgePress();
    enqueueHighPriorityPayload(std::make_unique<ButtonEventPackage>(sample));
}

void IceTrackDevice::handle(const Command command) {
    switch (command.identifier) {
        case DeviceCommands::DIRECTIVES_UPDATED:
            signaler.applyDirectives(command.payload);
            break;
        case DeviceCommands::LINK_STATE_CHANGED:
            signaler.setLinkLost(command.payload != 0);
            break;
        case DeviceCommands::BUTTON_FEEDBACK:
            signaler.playFeedback(static_cast<ButtonFeedback>(command.payload));
            break;
        case DeviceCommands::MAINTENANCE_OVERRIDE:
            signaler.setMaintenanceOverride(command.payload);
            break;
        default:
            break;
    }
}

void IceTrackDevice::processQueuedTelemetryData(const TelemetryPackage* rawQueueItemPayload) const {
    if (rawQueueItemPayload == nullptr || uplink == nullptr) {
        return;
    }
    // Only IceTrack packages are enqueued: the diagnostics command is never sent
    const auto* package = static_cast<const IceTrackPackage*>(rawQueueItemPayload);
    if (package->kind() == PackageKind::ButtonEvent) {
        uplink->sendButtonEvent(*static_cast<const ButtonEventPackage*>(package));
    } else {
        uplink->bufferReading(static_cast<const ReadingPackage*>(package)->getSample());
    }
}

void IceTrackDevice::maintainNetworkServices() const {
    if (uplink != nullptr) {
        uplink->service();
    }
}
