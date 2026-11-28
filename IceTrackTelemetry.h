#ifndef ICETRACK_TELEMETRY_H
#define ICETRACK_TELEMETRY_H

/**
 * @file IceTrackTelemetry.h
 * @brief Telemetry contract between the IceTrack device and the IceTrack Edge Service.
 *
 * The sampler task builds the packages and the framework moves them to the network task
 * through its queues: readings use the standard queue and maintenance button events use
 * the high-priority queue, so a press reaches the gateway without waiting for the next
 * reading.
 *
 * The Edge Service rejects unknown fields, so the HTTP body is produced by serializeBody(),
 * which writes only the contract fields and omits the framework envelope metadata.
 */

#include <Arduino.h>
#include <JsonTelemetryWriter.h>
#include <TelemetryPackage.h>
#include <cstring>
#include "AppConfig.h"

/**
 * @struct ReadingSample
 * @brief One periodic sample of the refrigeration equipment, copied into the RAM buffer.
 */
struct ReadingSample {
    float temperatureCelsius = 0.0f; ///< Last plausible temperature (raw; the edge calibrates it).
    float humidityPercent = 0.0f;    ///< Last plausible relative humidity.
    bool sensorValid = false;        ///< False when the latest probe read failed or was implausible.
    uint8_t sensorFailures = 0;      ///< Consecutive samples with an invalid probe read.
    int32_t lightPercent = -1;       ///< Light level 0-100 %, or -1 when unavailable.
    bool presence = false;           ///< Motion detected near the equipment during the interval.
    bool presenceAvailable = true;   ///< False when the PIR state cannot be interpreted.
    uint32_t sequence = 0;           ///< Reading number since boot.
    uint32_t bootId = 0;             ///< Random boot session identifier.
    uint32_t uptimeMs = 0;           ///< Capture time relative to boot.
    uint32_t capturedEpoch = 0;      ///< UTC capture time, or 0 when the clock is not synchronized.
};

/**
 * @struct ButtonEventSample
 * @brief Maintenance button long press captured by the sampler task.
 */
struct ButtonEventSample {
    uint32_t eventNumber = 0;   ///< Button event number since boot.
    uint32_t bootId = 0;        ///< Random boot session identifier.
    uint32_t uptimeMs = 0;      ///< Capture time relative to boot.
    uint32_t capturedEpoch = 0; ///< UTC capture time, or 0 when the clock is not synchronized.
};

/**
 * @enum PackageKind
 * @brief Discriminates IceTrack packages in the network task without RTTI.
 */
enum class PackageKind : uint8_t {
    Reading,     ///< Periodic equipment reading.
    ButtonEvent  ///< Maintenance button long press.
};

/**
 * @class IceTrackPackage
 * @brief Base class of every IceTrack telemetry package.
 */
class IceTrackPackage : public TelemetryPackage {
protected:
    /**
     * @brief Converts an uptime to a non-negative 32-bit JSON integer.
     * @param uptimeMs Uptime in milliseconds.
     * @return The uptime folded into the positive int32 range.
     */
    static int32_t toJsonUptime(const uint32_t uptimeMs) {
        return static_cast<int32_t>(uptimeMs & 0x7FFFFFFFUL);
    }

public:
    /** @brief Returns the concrete package kind. */
    [[nodiscard]] virtual PackageKind kind() const = 0;

    /**
     * @brief Serializes only the contract fields, without the framework envelope.
     * @param buffer Destination buffer.
     * @param bufferSize Capacity of the destination buffer.
     * @return Length written, or 0 when the payload does not fit.
     */
    size_t serializeBody(char* buffer, const size_t bufferSize) const {
        JsonTelemetryWriter writer;
        write(writer);
        writer.finalize();
        if (writer.hasOverflow()) {
            return 0;
        }
        const char* json = writer.getString();
        const size_t length = strlen(json);
        if (length >= bufferSize) {
            return 0;
        }
        memcpy(buffer, json, length + 1);
        return length;
    }
};

/**
 * @class ReadingPackage
 * @brief Periodic reading posted to the readings endpoint.
 */
class ReadingPackage : public IceTrackPackage {
private:
    ReadingSample sample; ///< Sample carried by the package.

public:
    /**
     * @brief Builds a reading package.
     * @param readingSample Sample to carry.
     */
    explicit ReadingPackage(const ReadingSample& readingSample) : sample(readingSample) {}

    /** @brief Returns the carried sample. */
    [[nodiscard]] const ReadingSample& getSample() const { return sample; }

    [[nodiscard]] PackageKind kind() const override { return PackageKind::Reading; }

    /**
     * @brief Writes the reading fields.
     * @param writer Destination writer.
     *
     * The light level and the presence are null when unavailable, so the gateway never
     * mistakes a missing value for a real one.
     */
    void write(TelemetryWriter& writer) const override {
        char readingUid[64];
        snprintf(readingUid, sizeof(readingUid), "%s-%08lx-%lu", Provisioning::DEVICE_ID,
                 static_cast<unsigned long>(sample.bootId), static_cast<unsigned long>(sample.sequence));
        writer.field("deviceId", Provisioning::DEVICE_ID);
        writer.field("firmwareVersion", AppConfig::FIRMWARE_VERSION);
        writer.field("readingUid", readingUid);
        writer.field("temperature", sample.temperatureCelsius);
        writer.field("humidity", sample.humidityPercent);
        if (sample.lightPercent >= 0) {
            writer.field("lightLevel", sample.lightPercent);
        } else {
            writer.field("lightLevel", static_cast<const char*>(nullptr));
        }
        if (sample.presenceAvailable) {
            writer.field("presence", sample.presence);
        } else {
            writer.field("presence", static_cast<const char*>(nullptr));
        }
        writer.field("presenceAvailable", sample.presenceAvailable);
        writer.field("sensorValid", sample.sensorValid);
        writer.field("sensorFailures", static_cast<int32_t>(sample.sensorFailures));
        writer.field("sequence", static_cast<int32_t>(sample.sequence));
        writer.field("uptimeMs", toJsonUptime(sample.uptimeMs));
        writer.field("capturedAt", static_cast<int32_t>(sample.capturedEpoch));
    }
};

/**
 * @class ButtonEventPackage
 * @brief Long press posted to the button events endpoint.
 */
class ButtonEventPackage : public IceTrackPackage {
private:
    ButtonEventSample sample; ///< Event carried by the package.

public:
    /**
     * @brief Builds a button event package.
     * @param eventSample Event to carry.
     */
    explicit ButtonEventPackage(const ButtonEventSample& eventSample) : sample(eventSample) {}

    /** @brief Returns the carried event. */
    [[nodiscard]] const ButtonEventSample& getSample() const { return sample; }

    [[nodiscard]] PackageKind kind() const override { return PackageKind::ButtonEvent; }

    /**
     * @brief Writes the button event fields.
     * @param writer Destination writer.
     */
    void write(TelemetryWriter& writer) const override {
        char eventUid[64];
        snprintf(eventUid, sizeof(eventUid), "%s-%08lx-btn-%lu", Provisioning::DEVICE_ID,
                 static_cast<unsigned long>(sample.bootId), static_cast<unsigned long>(sample.eventNumber));
        const int32_t uptime = toJsonUptime(sample.uptimeMs);
        writer.field("deviceId", Provisioning::DEVICE_ID);
        writer.field("pressType", "LONG");
        writer.field("eventUid", eventUid);
        writer.field("timestamp", sample.capturedEpoch > 0 ? static_cast<int32_t>(sample.capturedEpoch) : uptime);
        writer.field("capturedAt", static_cast<int32_t>(sample.capturedEpoch));
        writer.field("uptimeMs", uptime);
    }
};

#endif // ICETRACK_TELEMETRY_H
