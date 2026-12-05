#ifndef ICETRACK_DEVICE_COMMANDS_H
#define ICETRACK_DEVICE_COMMANDS_H

/**
 * @file DeviceCommands.h
 * @brief Commands marshalled from the network task to the sampler task.
 *
 * Identifiers start at 1000 to stay clear of the framework ranges (the 300 range is
 * reserved by Device for its internal diagnostics command).
 */

#include <Arduino.h>

/**
 * @namespace DeviceCommands
 * @brief Command identifiers and payload encoding of the IceTrack device.
 */
namespace DeviceCommands {

/** @brief Gateway directives; the payload is a DirectiveFlags bit mask. */
constexpr int DIRECTIVES_UPDATED = 1000;

/** @brief Link state; the payload is 1 when the gateway is unreachable, 0 otherwise. */
constexpr int LINK_STATE_CHANGED = 1001;

/** @brief Button outcome; the payload is a ButtonFeedback value. */
constexpr int BUTTON_FEEDBACK = 1002;

/**
 * @brief Maintenance decided on the device while the gateway is unreachable; the payload is a
 * MaintenanceOverride value.
 */
constexpr int MAINTENANCE_OVERRIDE = 1003;

/**
 * @namespace MaintenanceOverride
 * @brief Payloads of MAINTENANCE_OVERRIDE.
 */
namespace MaintenanceOverride {
constexpr int32_t NONE = 0; ///< Follow the gateway again.
constexpr int32_t ON = 1;   ///< Maintenance on until the gateway confirms the press.
constexpr int32_t OFF = 2;  ///< Maintenance off until the gateway confirms the press.
} // namespace MaintenanceOverride

/**
 * @namespace DirectiveFlags
 * @brief Bits of the DIRECTIVES_UPDATED payload.
 */
namespace DirectiveFlags {
constexpr int32_t HAS_ALARM = 1 << 0;          ///< alarmActive was present.
constexpr int32_t ALARM_ACTIVE = 1 << 1;       ///< A local excursion is open.
constexpr int32_t HAS_BUZZER_MUTED = 1 << 2;   ///< buzzerMuted was present.
constexpr int32_t BUZZER_MUTED = 1 << 3;       ///< The buzzer is silenced.
constexpr int32_t SIGNAL_TEST = 1 << 4;        ///< Run the signalling test.
constexpr int32_t HAS_MAINTENANCE = 1 << 5;    ///< maintenanceMode was present.
constexpr int32_t MAINTENANCE_ACTIVE = 1 << 6; ///< A maintenance window is active.
} // namespace DirectiveFlags

} // namespace DeviceCommands

#endif // ICETRACK_DEVICE_COMMANDS_H
