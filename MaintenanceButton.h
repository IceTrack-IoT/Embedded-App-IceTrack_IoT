#ifndef ICETRACK_MAINTENANCE_BUTTON_H
#define ICETRACK_MAINTENANCE_BUTTON_H

/**
 * @file MaintenanceButton.h
 * @brief Push button that reports a sustained long press.
 */

#include <Sensor.h>

/**
 * @class MaintenanceButton
 * @brief Push button polled by the framework scheduler.
 *
 * Supports buttons that read LOW while pressed (contact to GND, internal pull-up) and
 * modules that read HIGH while pressed (internal pull-down).
 *
 * Emits LONG_PRESS_EVENT once when the contact stays closed for the configured time,
 * and nothing more until the button is released. Short presses are ignored.
 */
class MaintenanceButton : public Sensor {
private:
    static constexpr uint32_t DEFAULT_SAMPLING_INTERVAL_IN_MILLISECONDS = 50;  ///< Default poll period.
    static constexpr uint32_t MINIMUM_SAMPLING_INTERVAL_IN_MILLISECONDS = 10;  ///< Fastest poll period.

    const uint32_t longPressDurationInMilliseconds; ///< Hold time that triggers the event.
    const uint32_t debounceDelayInMilliseconds;     ///< Contact debounce.
    const bool pressedLevelIsLow;                   ///< True when the input reads LOW while pressed.
    bool rawPressed;               ///< Last raw contact state.
    uint32_t rawChangedAtMs;       ///< Uptime of the last raw change.
    bool stablePressed;            ///< Debounced contact state.
    uint32_t pressStartedAtMs;     ///< Uptime when the debounced press began.
    bool longPressReported;        ///< The current hold already produced an event.

protected:
    void processEvent(Event& event) override;
    [[nodiscard]] uint32_t getDefaultSamplingIntervalInMilliseconds() const override;
    [[nodiscard]] uint32_t getMinimalSamplingIntervalInMilliseconds() const override;

public:
    /** @brief Identifier of the long press event. */
    static constexpr int LONG_PRESS_EVENT_IDENTIFIER = 1100;

    /**
     * @brief Builds the button and enables the matching internal pull resistor.
     * @param signalGpioPin GPIO wired to the button signal.
     * @param longPressMs Hold time that triggers the event.
     * @param debounceMs Contact debounce.
     * @param activeLow True when the input reads LOW while pressed.
     * @param parentHandler Handler that receives the events.
     */
    MaintenanceButton(int signalGpioPin, uint32_t longPressMs, uint32_t debounceMs, bool activeLow,
                      EventHandler* parentHandler = nullptr);

    /** @brief Returns true while the debounced contact is closed. */
    [[nodiscard]] bool isPressed() const { return stablePressed; }
};

#endif // ICETRACK_MAINTENANCE_BUTTON_H
