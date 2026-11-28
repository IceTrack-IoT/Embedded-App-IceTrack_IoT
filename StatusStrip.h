#ifndef ICETRACK_STATUS_STRIP_H
#define ICETRACK_STATUS_STRIP_H

/**
 * @file StatusStrip.h
 * @brief Addressable RGB strip (WS2812 / NeoPixel) used as the status light.
 */

#include <Actuator.h>
#include <Adafruit_NeoPixel.h>

/**
 * @struct StatusColor
 * @brief 8-bit RGB colour shown on the status strip.
 */
struct StatusColor {
    uint8_t red;   ///< Red intensity 0-255.
    uint8_t green; ///< Green intensity 0-255.
    uint8_t blue;  ///< Blue intensity 0-255.
};

/**
 * @namespace StatusColors
 * @brief Colours of the device indications.
 */
namespace StatusColors {
constexpr StatusColor GREEN{0, 255, 0};   ///< Normal operation.
constexpr StatusColor RED{255, 0, 0};     ///< Thermal excursion.
constexpr StatusColor AMBER{255, 110, 0}; ///< Link to the gateway lost.
constexpr StatusColor BLUE{0, 0, 255};    ///< Maintenance window.
} // namespace StatusColors

/**
 * @class StatusStrip
 * @brief Shows one colour on every pixel of a WS2812 strip.
 *
 * Driven through framework commands: SHOW_COLOR_COMMAND_IDENTIFIER carries the colour
 * packed as 0xRRGGBB in the payload, TURN_OFF_COMMAND_IDENTIFIER blanks the strip.
 * Only the sampler task may send commands, because the strip is not thread safe.
 */
class StatusStrip : public Actuator {
private:
    Adafruit_NeoPixel pixels; ///< WS2812 driver (RMT based on the ESP32).

protected:
    void executeCommand(Command command) override;

public:
    /** @brief Shows the colour packed in the payload as 0xRRGGBB. */
    static constexpr int SHOW_COLOR_COMMAND_IDENTIFIER = 1300;

    /** @brief Turns every pixel off. */
    static constexpr int TURN_OFF_COMMAND_IDENTIFIER = 1301;

    /**
     * @brief Builds the strip driver.
     * @param dataGpioPin GPIO wired to the strip DIN input.
     * @param pixelCount Number of pixels on the strip.
     * @param brightness Global brightness 0-255 (limits the 5 V current).
     */
    StatusStrip(int dataGpioPin, uint16_t pixelCount, uint8_t brightness);

    /** @brief Initializes the driver and blanks the strip. */
    void begin();

    /**
     * @brief Packs a colour into a command payload.
     * @param color Colour to pack.
     * @return The colour as 0xRRGGBB.
     */
    static int32_t pack(const StatusColor& color) {
        return (static_cast<int32_t>(color.red) << 16) |
               (static_cast<int32_t>(color.green) << 8) |
               static_cast<int32_t>(color.blue);
    }
};

#endif // ICETRACK_STATUS_STRIP_H
