/**
 * @file StatusStrip.cpp
 * @brief Implements the WS2812 status strip.
 */

#include "StatusStrip.h"

StatusStrip::StatusStrip(const int dataGpioPin, const uint16_t pixelCount, const uint8_t brightness)
    : Actuator(dataGpioPin),
      pixels(pixelCount, static_cast<int16_t>(dataGpioPin), NEO_GRB + NEO_KHZ800) {
    pixels.setBrightness(brightness);
}

void StatusStrip::begin() {
    pixels.begin();
    pixels.clear();
    pixels.show();
}

void StatusStrip::executeCommand(const Command command) {
    if (command.identifier == SHOW_COLOR_COMMAND_IDENTIFIER) {
        const auto red = static_cast<uint8_t>((command.payload >> 16) & 0xFF);
        const auto green = static_cast<uint8_t>((command.payload >> 8) & 0xFF);
        const auto blue = static_cast<uint8_t>(command.payload & 0xFF);
        pixels.fill(Adafruit_NeoPixel::Color(red, green, blue));
        pixels.show();
    } else if (command.identifier == TURN_OFF_COMMAND_IDENTIFIER) {
        pixels.clear();
        pixels.show();
    }
}
