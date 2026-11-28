/**
 * @file EdgeUplink.cpp
 * @brief Implements buffering, retries and directive delivery in the network task.
 */

#include "EdgeUplink.h"
#include <esp_random.h>

EdgeUplink::EdgeUplink(Device& ownerDevice, EdgeGatewayClient& edgeGateway)
    : device(ownerDevice),
      gateway(edgeGateway),
      buffer{},
      head(0),
      count(0),
      droppedReadings(0),
      consecutiveFailures(0),
      nextAttemptMs(0),
      linkLostReported(false) {}

void EdgeUplink::bufferReading(const ReadingSample& sample) {
    if (count == AppConfig::READING_BUFFER_CAPACITY) {
        head = static_cast<uint16_t>((head + 1) % AppConfig::READING_BUFFER_CAPACITY);
        count--;
        droppedReadings++;
        Serial.printf("[Uplink] Buffer full: oldest reading dropped (%lu so far)\n",
                      static_cast<unsigned long>(droppedReadings));
    }
    const uint16_t tail = static_cast<uint16_t>((head + count) % AppConfig::READING_BUFFER_CAPACITY);
    buffer[tail] = sample;
    count++;
}

void EdgeUplink::service() {
    gateway.service();
    if (count == 0 || static_cast<int32_t>(millis() - nextAttemptMs) < 0) {
        return;
    }
    sendOldestReading();
}

void EdgeUplink::sendOldestReading() {
    const ReadingSample& sample = buffer[head];
    if (!gateway.isReachable()) {
        registerFailure(0);
        return;
    }

    const ReadingPackage package(sample);
    EdgeResponse response;
    gateway.postReading(package, response);

    if (response.isSuccess()) {
        Serial.printf("[Uplink] %d reading #%lu accepted (pending %u)\n", response.statusCode,
                      static_cast<unsigned long>(sample.sequence), static_cast<unsigned>(count - 1));
        head = static_cast<uint16_t>((head + 1) % AppConfig::READING_BUFFER_CAPACITY);
        count--;
        registerSuccess();
        forwardDirectives(response);
        nextAttemptMs = millis() + (count > 0 ? AppConfig::BACKLOG_DRAIN_GAP_MS : 0);
        return;
    }

    if (response.isPermanentRejection()) {
        // A payload the gateway will never accept must not block the buffer
        Serial.printf("[Uplink] %d reading #%lu rejected and dropped\n", response.statusCode,
                      static_cast<unsigned long>(sample.sequence));
        head = static_cast<uint16_t>((head + 1) % AppConfig::READING_BUFFER_CAPACITY);
        count--;
        registerSuccess(); // The gateway answered, so the link itself is healthy
        nextAttemptMs = millis() + AppConfig::BACKLOG_DRAIN_GAP_MS;
        return;
    }

    registerFailure(response.statusCode);
}

void EdgeUplink::sendButtonEvent(const ButtonEventPackage& package) {
    if (!gateway.isReachable()) {
        Serial.println("[Uplink] Button press not applied: gateway unreachable");
        forwardButtonFeedback(ButtonFeedback::NoLink);
        return;
    }
    EdgeResponse response;
    if (!gateway.postButtonEvent(package, response)) {
        Serial.printf("[Uplink] Button press not applied (status %d)\n", response.statusCode);
        forwardButtonFeedback(ButtonFeedback::NoLink);
        return;
    }
    Serial.printf("[Uplink] Button press delivered (status %d, origin %s, expires %s)\n",
                  response.statusCode, response.maintenanceOrigin, response.maintenanceExpiresAt);
    forwardDirectives(response);
    forwardButtonFeedback(response.feedback);
}

void EdgeUplink::registerFailure(const int statusCode) {
    if (consecutiveFailures < UINT8_MAX) {
        consecutiveFailures++;
    }
    const uint8_t exponent = consecutiveFailures > 7 ? 6 : static_cast<uint8_t>(consecutiveFailures - 1);
    uint32_t delayMs = AppConfig::INITIAL_BACKOFF_MS << exponent;
    if (delayMs > AppConfig::MAX_BACKOFF_MS) {
        delayMs = AppConfig::MAX_BACKOFF_MS;
    }
    delayMs += esp_random() % (AppConfig::BACKOFF_JITTER_MS + 1);
    nextAttemptMs = millis() + delayMs;
    Serial.printf("[Uplink] Failure %u (status %d); retry in %lu ms, %u readings buffered\n",
                  static_cast<unsigned>(consecutiveFailures), statusCode,
                  static_cast<unsigned long>(delayMs), static_cast<unsigned>(count));
    reportLinkState();
}

void EdgeUplink::registerSuccess() {
    consecutiveFailures = 0;
    reportLinkState();
}

void EdgeUplink::reportLinkState() {
    const bool linkLost = consecutiveFailures >= AppConfig::OFFLINE_FAILURE_THRESHOLD;
    if (linkLost == linkLostReported) {
        return;
    }
    linkLostReported = linkLost;
    device.enqueueCommand(&device, Command(DeviceCommands::LINK_STATE_CHANGED, linkLost ? 1 : 0));
}

void EdgeUplink::forwardDirectives(const EdgeResponse& response) {
    using namespace DeviceCommands::DirectiveFlags;
    int32_t flags = 0;
    if (response.hasAlarm) {
        flags |= HAS_ALARM;
        if (response.alarmActive) {
            flags |= ALARM_ACTIVE;
        }
    }
    if (response.hasBuzzerMuted) {
        flags |= HAS_BUZZER_MUTED;
        if (response.buzzerMuted) {
            flags |= BUZZER_MUTED;
        }
    }
    if (response.signalTest) {
        flags |= SIGNAL_TEST;
    }
    if (response.hasMaintenance) {
        flags |= HAS_MAINTENANCE;
        if (response.maintenanceActive) {
            flags |= MAINTENANCE_ACTIVE;
        }
    }
    device.enqueueCommand(&device, Command(DeviceCommands::DIRECTIVES_UPDATED, flags));
}

void EdgeUplink::forwardButtonFeedback(const ButtonFeedback feedback) {
    device.enqueueCommand(&device, Command(DeviceCommands::BUTTON_FEEDBACK, static_cast<int32_t>(feedback)));
}
