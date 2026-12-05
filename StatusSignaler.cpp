/**
 * @file StatusSignaler.cpp
 * @brief Implements the status strip and buzzer indication.
 */

#include "StatusSignaler.h"
#include "AppConfig.h"
#include "DeviceCommands.h"

namespace {
    using namespace StatusColors;
    constexpr StatusColor TEST_SEQUENCE[] = {RED, GREEN, BLUE, AMBER, RED, GREEN, BLUE, AMBER};
}

StatusSignaler::StatusSignaler(StatusStrip& statusStrip, SignalBuzzer& statusBuzzer)
    : strip(statusStrip),
      buzzer(statusBuzzer),
      alarmActive(false),
      buzzerMuted(false),
      maintenanceActive(false),
      linkLost(true),
      everLinked(false),
      maintenanceOverride(DeviceCommands::MaintenanceOverride::NONE),
      overrideStartedMs(0),
      signalTestRunning(false),
      signalTestStartedMs(0),
      beepsRemaining(0),
      beepOnMs(0),
      beepOffMs(0),
      beepPhaseStartedMs(0),
      beepPhaseOn(false),
      shownIndication(Indication::Normal),
      ledOn(false),
      ledColor{0, 0, 0},
      buzzerOn(false) {}

void StatusSignaler::begin() {
    // Not connected until the gateway accepts the first reading
    shownIndication = Indication::LinkLost;
    showColor(StatusColors::AMBER, true);
    driveBuzzer(false);
    Serial.printf("[Signal] LED -> %s\n", indicationName(Indication::LinkLost));
}

void StatusSignaler::applyDirectives(const int32_t flags) {
    using namespace DeviceCommands::DirectiveFlags;
    if ((flags & HAS_ALARM) != 0) {
        alarmActive = (flags & ALARM_ACTIVE) != 0;
    }
    if ((flags & HAS_BUZZER_MUTED) != 0) {
        buzzerMuted = (flags & BUZZER_MUTED) != 0;
    }
    if ((flags & HAS_MAINTENANCE) != 0) {
        maintenanceActive = (flags & MAINTENANCE_ACTIVE) != 0;
    }
    if ((flags & SIGNAL_TEST) != 0 && !signalTestRunning) {
        signalTestRunning = true;
        signalTestStartedMs = millis();
        Serial.println("[Signal] Signalling test requested by the technician");
    }
}

void StatusSignaler::setLinkLost(const bool lost) {
    linkLost = lost;
    if (!lost) {
        everLinked = true;
    }
}

void StatusSignaler::setMaintenanceOverride(const int32_t mode) {
    maintenanceOverride = mode;
    overrideStartedMs = millis();
    switch (mode) {
        case DeviceCommands::MaintenanceOverride::ON:
            Serial.println("[Signal] Gateway unreachable: maintenance started on the device");
            break;
        case DeviceCommands::MaintenanceOverride::OFF:
            Serial.println("[Signal] Gateway unreachable: maintenance closed on the device");
            break;
        default:
            Serial.println("[Signal] Maintenance follows the gateway again");
            break;
    }
}

bool StatusSignaler::isMaintenanceEffective() const {
    if (maintenanceOverride == DeviceCommands::MaintenanceOverride::ON) {
        return true;
    }
    if (maintenanceOverride == DeviceCommands::MaintenanceOverride::OFF) {
        return false;
    }
    return maintenanceActive;
}

void StatusSignaler::acknowledgePress() {
    if (beepsRemaining > 0) {
        return; // A feedback pattern is already playing
    }
    beepsRemaining = 1;
    beepOnMs = PRESS_CHIRP_MS;
    beepOffMs = 0;
    beepPhaseOn = true;
    beepPhaseStartedMs = millis();
}

void StatusSignaler::playFeedback(const ButtonFeedback feedback) {
    switch (feedback) {
        case ButtonFeedback::Activated:
            beepsRemaining = 2;
            beepOnMs = 150;
            beepOffMs = 150;
            Serial.println("[Signal] Maintenance activated: two beeps");
            break;
        case ButtonFeedback::Deactivated:
            beepsRemaining = 1;
            beepOnMs = 300;
            beepOffMs = 0;
            Serial.println("[Signal] Maintenance closed: one beep");
            break;
        case ButtonFeedback::RejectedDailyLimit:
        case ButtonFeedback::NoLink:
        case ButtonFeedback::None:
        default:
            beepsRemaining = 3;
            beepOnMs = 80;
            beepOffMs = 120;
            Serial.println("[Signal] Press not applied: three short beeps");
            break;
    }
    beepPhaseOn = true;
    beepPhaseStartedMs = millis();
}

StatusSignaler::Indication StatusSignaler::resolveIndication() const {
    if (signalTestRunning) {
        return Indication::SignalTest;
    }
    if (isMaintenanceEffective()) {
        return Indication::Maintenance;
    }
    if (linkLost) {
        return Indication::LinkLost;
    }
    if (alarmActive) {
        return Indication::Excursion;
    }
    return Indication::Normal;
}

bool StatusSignaler::advanceFeedback(const uint32_t nowMs) {
    if (beepsRemaining == 0) {
        return false;
    }
    const uint32_t elapsed = nowMs - beepPhaseStartedMs;
    if (beepPhaseOn && elapsed >= beepOnMs) {
        beepPhaseOn = false;
        beepPhaseStartedMs = nowMs;
        beepsRemaining--;
    } else if (!beepPhaseOn && elapsed >= beepOffMs) {
        beepPhaseOn = true;
        beepPhaseStartedMs = nowMs;
    }
    return beepsRemaining > 0 && beepPhaseOn;
}

void StatusSignaler::tick(const uint32_t nowMs) {
    if (signalTestRunning && nowMs - signalTestStartedMs >= TEST_STEP_MS * TEST_STEPS) {
        signalTestRunning = false;
        Serial.println("[Signal] Signalling test finished; back to the real state");
    }
    if (maintenanceOverride == DeviceCommands::MaintenanceOverride::ON &&
        nowMs - overrideStartedMs >= AppConfig::LOCAL_MAINTENANCE_WINDOW_MS) {
        maintenanceOverride = DeviceCommands::MaintenanceOverride::NONE;
        Serial.println("[Signal] Maintenance started on the device expired");
    }

    const Indication indication = resolveIndication();
    if (indication != shownIndication) {
        shownIndication = indication;
        Serial.printf("[Signal] LED -> %s\n", indicationName(indication));
    }

    bool alarmTone = false;
    switch (indication) {
        case Indication::SignalTest: {
            const uint32_t elapsed = nowMs - signalTestStartedMs;
            showColor(TEST_SEQUENCE[(elapsed / TEST_STEP_MS) % TEST_STEPS], true);
            alarmTone = (elapsed % TEST_STEP_MS) < TEST_CHIRP_MS;
            break;
        }
        case Indication::LinkLost:
            showColor(StatusColors::AMBER, true);
            break;
        case Indication::Maintenance:
            showColor(StatusColors::BLUE, true);
            break;
        case Indication::Excursion:
            showColor(StatusColors::RED, (nowMs / BLINK_HALF_PERIOD_MS) % 2 == 0);
            alarmTone = !buzzerMuted && (nowMs % ALARM_BEEP_PERIOD_MS) < ALARM_BEEP_ON_MS;
            break;
        case Indication::Normal:
        default:
            showColor(StatusColors::GREEN, true);
            break;
    }

    const bool feedbackTone = advanceFeedback(nowMs);
    driveBuzzer(feedbackTone || alarmTone);
}

void StatusSignaler::showColor(const StatusColor& color, const bool on) {
    const bool sameColor = color.red == ledColor.red && color.green == ledColor.green &&
                           color.blue == ledColor.blue;
    if (on == ledOn && (sameColor || !on)) {
        return;
    }
    if (on) {
        strip.handle(Command(StatusStrip::SHOW_COLOR_COMMAND_IDENTIFIER, StatusStrip::pack(color)));
        ledColor = color;
    } else {
        strip.handle(Command(StatusStrip::TURN_OFF_COMMAND_IDENTIFIER));
    }
    ledOn = on;
}

void StatusSignaler::driveBuzzer(const bool on) {
    if (on == buzzerOn) {
        return;
    }
    buzzer.handle(on ? SignalBuzzer::TURN_ON_COMMAND : SignalBuzzer::TURN_OFF_COMMAND);
    buzzerOn = on;
}

const char* StatusSignaler::indicationName(const Indication indication) {
    switch (indication) {
        case Indication::Excursion: return "EXCURSION (blinking red)";
        case Indication::Maintenance: return "MAINTENANCE (solid blue)";
        case Indication::LinkLost: return "LINK LOST (solid amber)";
        case Indication::SignalTest: return "SIGNAL TEST (colour sequence)";
        case Indication::Normal:
        default: return "NORMAL (solid green)";
    }
}
