#ifndef ICETRACK_STATUS_SIGNALER_H
#define ICETRACK_STATUS_SIGNALER_H

/**
 * @file StatusSignaler.h
 * @brief Physical status indication through the RGB LED and the buzzer.
 */

#include "EdgeResponse.h"
#include "SignalBuzzer.h"
#include "StatusStrip.h"

/**
 * @class StatusSignaler
 * @brief Turns the device state into status strip colours and buzzer patterns.
 *
 * Indications, from highest to lowest priority:
 * - Signalling test: colour sequence with chirps, then back to the real state.
 * - Maintenance: solid blue, alarm buzzer silenced, also while the gateway is unreachable.
 * - Link lost: solid amber; also shown from boot until the gateway accepts the first reading,
 *   because the device only counts as connected while its data reaches the gateway.
 * - Excursion: blinking red and intermittent buzzer unless silenced.
 * - Normal: solid green.
 *
 * Maintenance follows the gateway, except while a button press could not reach it: the device
 * then decides on its own (maintenance override) until the gateway confirms the press, or for at
 * most one BUTTON window.
 *
 * A short chirp acknowledges a long press as soon as it is detected. Button feedback beeps (two
 * for activation, one for deactivation, three short ones for a rejected press) play over any
 * indication. tick() must be called from the sampler task at the framework base tick.
 */
class StatusSignaler {
public:
    /**
     * @enum Indication
     * @brief Indication currently shown by the device.
     */
    enum class Indication : uint8_t {
        Normal,      ///< Solid green.
        Excursion,   ///< Blinking red.
        Maintenance, ///< Solid blue.
        LinkLost,    ///< Solid amber.
        SignalTest   ///< Diagnostic colour sequence.
    };

private:
    static constexpr uint32_t BLINK_HALF_PERIOD_MS = 500;   ///< Red blink half period.
    static constexpr uint32_t ALARM_BEEP_ON_MS = 400;       ///< Alarm beep length.
    static constexpr uint32_t ALARM_BEEP_PERIOD_MS = 1000;  ///< Alarm beep period.
    static constexpr uint32_t TEST_STEP_MS = 500;           ///< Duration of each test colour.
    static constexpr uint8_t TEST_STEPS = 8;                ///< Colours shown during the test.
    static constexpr uint32_t TEST_CHIRP_MS = 80;           ///< Chirp length at each test step.
    static constexpr uint32_t PRESS_CHIRP_MS = 60;          ///< Chirp that acknowledges a long press.

    StatusStrip& strip;     ///< WS2812 status strip.
    SignalBuzzer& buzzer;   ///< Active or passive buzzer.

    bool alarmActive;        ///< The gateway reports an open excursion.
    bool buzzerMuted;        ///< The technician silenced the buzzer.
    bool maintenanceActive;  ///< A maintenance window is active.
    bool linkLost;           ///< The gateway is unreachable or has not accepted a reading yet.
    bool everLinked;         ///< The gateway accepted at least one reading since boot.
    int32_t maintenanceOverride; ///< DeviceCommands::MaintenanceOverride value.
    uint32_t overrideStartedMs;  ///< Uptime when the override started.
    bool signalTestRunning;  ///< The diagnostic sequence is playing.
    uint32_t signalTestStartedMs; ///< Uptime when the sequence started.

    uint8_t beepsRemaining;  ///< Feedback beeps still to play.
    uint32_t beepOnMs;       ///< Feedback beep length.
    uint32_t beepOffMs;      ///< Feedback gap length.
    uint32_t beepPhaseStartedMs; ///< Uptime when the current beep phase began.
    bool beepPhaseOn;        ///< The current feedback phase is audible.

    Indication shownIndication; ///< Indication logged last.
    bool ledOn;              ///< Strip currently lit.
    StatusColor ledColor;    ///< Colour currently applied.
    bool buzzerOn;           ///< Buzzer currently sounding.

    /**
     * @brief Resolves the indication by priority.
     * @return The indication that must be shown now.
     */
    [[nodiscard]] Indication resolveIndication() const;

    /**
     * @brief Returns whether maintenance applies, the override taking precedence.
     * @return True while a maintenance window is active.
     */
    [[nodiscard]] bool isMaintenanceEffective() const;

    /**
     * @brief Applies a colour when it differs from the current one.
     * @param color Colour to show.
     * @param on False turns the LED off.
     */
    void showColor(const StatusColor& color, bool on);

    /**
     * @brief Switches the buzzer when its state changes.
     * @param on True to sound.
     */
    void driveBuzzer(bool on);

    /**
     * @brief Advances the feedback beep pattern.
     * @param nowMs Current uptime.
     * @return True while the pattern wants the buzzer on.
     */
    bool advanceFeedback(uint32_t nowMs);

    /**
     * @brief Names an indication for the serial log.
     * @param indication Indication to name.
     * @return Printable name.
     */
    static const char* indicationName(Indication indication);

public:
    /**
     * @brief Builds the signaler.
     * @param statusStrip WS2812 status strip.
     * @param statusBuzzer Active or passive buzzer.
     */
    StatusSignaler(StatusStrip& statusStrip, SignalBuzzer& statusBuzzer);

    /** @brief Shows the initial normal indication. */
    void begin();

    /**
     * @brief Applies gateway directives.
     * @param flags DeviceCommands::DirectiveFlags bit mask.
     */
    void applyDirectives(int32_t flags);

    /**
     * @brief Updates the link state.
     * @param lost True when the gateway is unreachable.
     */
    void setLinkLost(bool lost);

    /**
     * @brief Plays the feedback of a maintenance button press.
     * @param feedback Outcome reported by the uplink.
     */
    void playFeedback(ButtonFeedback feedback);

    /** @brief Chirps once so the technician knows the long press was detected. */
    void acknowledgePress();

    /**
     * @brief Decides maintenance on the device while a press could not reach the gateway.
     * @param mode DeviceCommands::MaintenanceOverride value; NONE follows the gateway again.
     */
    void setMaintenanceOverride(int32_t mode);

    /**
     * @brief Advances blinking, beeping and the diagnostic sequence.
     * @param nowMs Current uptime.
     */
    void tick(uint32_t nowMs);

    /**
     * @brief Returns the indication currently shown.
     * @return The indication resolved on the last tick.
     */
    [[nodiscard]] Indication getIndication() const { return shownIndication; }

    /**
     * @brief Tells whether the technician silenced the alarm buzzer.
     * @return True while the buzzer is silenced.
     */
    [[nodiscard]] bool isBuzzerMuted() const { return buzzerMuted; }

    /**
     * @brief Tells whether the gateway is unreachable right now.
     * @return True while no reading reaches the gateway.
     */
    [[nodiscard]] bool isLinkLost() const { return linkLost; }

    /**
     * @brief Tells whether the gateway ever accepted a reading since boot.
     * @return False while the device is still connecting.
     */
    [[nodiscard]] bool hasEverLinked() const { return everLinked; }
};

#endif // ICETRACK_STATUS_SIGNALER_H
