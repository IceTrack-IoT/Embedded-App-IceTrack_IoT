#ifndef ICETRACK_EDGE_RESPONSE_H
#define ICETRACK_EDGE_RESPONSE_H

/**
 * @file EdgeResponse.h
 * @brief Signalling directives returned by the IceTrack Edge Service.
 */

#include <Arduino.h>

/**
 * @enum ButtonFeedback
 * @brief Outcome of a maintenance button long press.
 */
enum class ButtonFeedback : uint8_t {
    None,               ///< No feedback in the response.
    Activated,          ///< A BUTTON maintenance window was opened.
    Deactivated,        ///< The active maintenance window was closed.
    RejectedDailyLimit, ///< The daily BUTTON activation limit was reached.
    NoLink              ///< The press could not be delivered to the gateway.
};

/**
 * @struct EdgeResponse
 * @brief Status and signalling directives of one gateway response.
 */
struct EdgeResponse {
    int statusCode = 0;                  ///< HTTP status, or 0 when no response arrived.
    bool hasAlarm = false;               ///< True when alarmActive was present.
    bool alarmActive = false;            ///< A local excursion is open for the equipment.
    bool hasBuzzerMuted = false;         ///< True when buzzerMuted was present.
    bool buzzerMuted = false;            ///< The technician silenced the buzzer.
    bool signalTest = false;             ///< A signalling test is pending for the device.
    bool hasMaintenance = false;         ///< True when maintenanceMode was present.
    bool maintenanceActive = false;      ///< A maintenance window is active.
    char maintenanceOrigin[8] = {0};     ///< Window origin: BUTTON or APP.
    char maintenanceExpiresAt[32] = {0}; ///< Window expiration (ISO 8601, UTC).
    ButtonFeedback feedback = ButtonFeedback::None; ///< Button outcome (button events only).

    /** @brief Returns true for a 2xx status. */
    [[nodiscard]] bool isSuccess() const { return statusCode >= 200 && statusCode < 300; }

    /**
     * @brief Returns true when the gateway permanently rejected the payload.
     *
     * Such a reading is dropped instead of blocking the buffer. Authentication failures
     * (401) are retried, because rotating the credential fixes them without data loss.
     */
    [[nodiscard]] bool isPermanentRejection() const {
        return statusCode == 400 || statusCode == 409 || statusCode == 413 ||
               statusCode == 415 || statusCode == 422;
    }
};

#endif // ICETRACK_EDGE_RESPONSE_H
