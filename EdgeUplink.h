#ifndef ICETRACK_EDGE_UPLINK_H
#define ICETRACK_EDGE_UPLINK_H

/**
 * @file EdgeUplink.h
 * @brief Network-task side of the device: buffering, retries and directive delivery.
 */

#include <Device.h>
#include "DeviceCommands.h"
#include "EdgeGatewayClient.h"

/**
 * @class EdgeUplink
 * @brief Delivers readings and button events to the edge gateway from the network task.
 *
 * Readings are copied into a RAM ring buffer and sent oldest first. When a request fails
 * the uplink waits an exponentially growing delay with jitter and keeps the readings,
 * dropping the oldest one only when the buffer is full. Button events bypass the buffer
 * and are sent at once. Gateway directives and link transitions are marshalled back to
 * the sampler task through Device::enqueueCommand(), which owns the LED and the buzzer.
 */
class EdgeUplink {
private:
    Device& device;                 ///< Device that receives the marshalled commands.
    EdgeGatewayClient& gateway;     ///< Edge Service client.
    ReadingSample buffer[AppConfig::READING_BUFFER_CAPACITY]; ///< RAM ring buffer.
    uint16_t head;                  ///< Index of the oldest buffered reading.
    uint16_t count;                 ///< Buffered readings.
    uint32_t droppedReadings;       ///< Readings discarded because the buffer was full.
    uint8_t consecutiveFailures;    ///< Consecutive failed transmissions.
    uint32_t nextAttemptMs;         ///< Uptime of the next allowed transmission.
    bool linkLostReported;          ///< Link-lost state last reported to the sampler.

    /** @brief Sends the oldest buffered reading. */
    void sendOldestReading();

    /**
     * @brief Records a failed transmission and schedules the next attempt.
     * @param statusCode HTTP status of the failure, or 0 without response.
     */
    void registerFailure(int statusCode);

    /** @brief Clears the failure streak after a successful transmission. */
    void registerSuccess();

    /** @brief Reports a link-lost transition to the sampler task. */
    void reportLinkState();

    /**
     * @brief Marshals the directives of a response to the sampler task.
     * @param response Decoded gateway response.
     */
    void forwardDirectives(const EdgeResponse& response);

    /**
     * @brief Marshals the outcome of a button press to the sampler task.
     * @param feedback Outcome to signal.
     */
    void forwardButtonFeedback(ButtonFeedback feedback);

public:
    /**
     * @brief Builds the uplink.
     * @param ownerDevice Device that owns the actuators.
     * @param edgeGateway Edge Service client.
     */
    EdgeUplink(Device& ownerDevice, EdgeGatewayClient& edgeGateway);

    /**
     * @brief Buffers one reading for transmission.
     * @param sample Reading to buffer.
     */
    void bufferReading(const ReadingSample& sample);

    /**
     * @brief Sends one button event immediately.
     * @param package Button event to send.
     */
    void sendButtonEvent(const ButtonEventPackage& package);

    /** @brief Keeps the link alive and sends buffered readings when allowed. */
    void service();
};

#endif // ICETRACK_EDGE_UPLINK_H
