/**
 * @file Ws2812LedPlugin.cpp
 * @brief Implementation of WS2812B RGB LED actuator plugin for GGG.
 *
 * @author Alberto Soncini <alberto@synergon-lab.xyz>
 * @copyright Copyright (c) 2012-2026 Alberto Soncini.
 * @license GPL-3.0-or-later
 */

#include "ggg/plugins/Ws2812LedPlugin.h"

#if defined(__has_include)
#if __has_include("autoconf.h")
#include "autoconf.h"
#endif
#endif

#if defined(ARDUINO) && !defined(GGG_TARGET_NATIVE) && !defined(TARGET_NATIVE)
#include <Arduino.h>
#if __has_include(<Adafruit_NeoPixel.h>)
#include <Adafruit_NeoPixel.h>
#define GGG_HAS_ADAFRUIT_NEOPIXEL 1
#endif
#endif

namespace ggg {
namespace plugins {

class PlatformWs2812Hal : public IWs2812Hal {
private:
#if defined(GGG_HAS_ADAFRUIT_NEOPIXEL)
    Adafruit_NeoPixel _pixel;
    bool _ready = false;
#endif
    uint32_t _pin = 5;

public:
#if defined(GGG_HAS_ADAFRUIT_NEOPIXEL)
    PlatformWs2812Hal() : _pixel(1, 5, NEO_GRB + NEO_KHZ800) {}
#endif

    bool begin(uint32_t pin) override {
        _pin = pin;
#if defined(GGG_HAS_ADAFRUIT_NEOPIXEL)
        _pixel.setPin(static_cast<int16_t>(pin));
        _pixel.begin();
        _pixel.show();
        _ready = true;
        return true;
#else
        (void)_pin;
        return true;
#endif
    }

    void showRgb(uint8_t r, uint8_t g, uint8_t b) override {
#if defined(GGG_HAS_ADAFRUIT_NEOPIXEL)
        if (_ready) {
            _pixel.setPixelColor(0, _pixel.Color(r, g, b));
            _pixel.show();
        }
#else
        (void)r;
        (void)g;
        (void)b;
#endif
    }
};

static PlatformWs2812Hal s_defaultWs2812Hal;

Ws2812LedPlugin::Ws2812LedPlugin(IWs2812Hal* hal, uint32_t pin, uint8_t brightness)
    : _hal(hal ? hal : &s_defaultWs2812Hal),
      _pin(pin),
      _brightness(brightness == 0 ? 1 : brightness),
      _r(0),
      _g(0),
      _b(0),
      _mode(RgbLedMode::SOLID),
      _blinkPeriodMs(500),
      _elapsedMs(0),
      _blinkPhaseOn(true),
      _initialized(false),
      _commandCount(0)
{
#if defined(CONFIG_GGG_PLUGIN_WS2812_LED)
#if defined(CONFIG_GGG_WS2812_PIN)
    _pin = static_cast<uint32_t>(CONFIG_GGG_WS2812_PIN);
#endif
#if defined(CONFIG_GGG_WS2812_DEFAULT_BRIGHTNESS)
    _brightness = static_cast<uint8_t>(CONFIG_GGG_WS2812_DEFAULT_BRIGHTNESS);
#endif
#endif
}

bool Ws2812LedPlugin::begin() {
    if (_hal == nullptr || !_hal->begin(_pin)) {
        return false;
    }
    _initialized = true;
    flushColor(false);
    return system::SystemBus::getInstance().subscribe(this);
}

void Ws2812LedPlugin::end() {
    if (_initialized) {
        system::SystemBus::getInstance().unsubscribe(this);
        _initialized = false;
    }
}

void Ws2812LedPlugin::flushColor(bool on) {
    if (_hal == nullptr) {
        return;
    }
    if (!on) {
        _hal->showRgb(0, 0, 0);
        return;
    }
    uint8_t sr = static_cast<uint8_t>((static_cast<uint16_t>(_r) * _brightness) / 255U);
    uint8_t sg = static_cast<uint8_t>((static_cast<uint16_t>(_g) * _brightness) / 255U);
    uint8_t sb = static_cast<uint8_t>((static_cast<uint16_t>(_b) * _brightness) / 255U);
    _hal->showRgb(sr, sg, sb);
}

void Ws2812LedPlugin::setBrightness(uint8_t brightness) {
    _brightness = brightness;
    if (_initialized) {
        flushColor(_blinkPhaseOn || _mode == RgbLedMode::SOLID);
    }
}

void Ws2812LedPlugin::setColor(uint8_t r, uint8_t g, uint8_t b, RgbLedMode mode, uint32_t blinkPeriodMs) {
    _r = r;
    _g = g;
    _b = b;
    _mode = mode;
    _blinkPeriodMs = (blinkPeriodMs >= 50) ? blinkPeriodMs : 500;
    _elapsedMs = 0;
    _blinkPhaseOn = true;
    _commandCount++;
    if (_initialized) {
        flushColor(true);
    }
}

void Ws2812LedPlugin::onEvent(const system::SystemEvent& event) {
    if (!_initialized) {
        return;
    }
    if (event.type == system::GGG_EVT_RGB_LED_CMD) {
        uint8_t r = event.payload.bytes[0];
        uint8_t g = event.payload.bytes[1];
        uint8_t b = event.payload.bytes[2];
        RgbLedMode mode = (event.payload.bytes[3] == 1) ? RgbLedMode::BLINK : RgbLedMode::SOLID;
        uint32_t period = (event.payload.u32[1] >= 50) ? event.payload.u32[1] : 500;
        setColor(r, g, b, mode, period);
    }
}

void Ws2812LedPlugin::tick() {
    if (!_initialized || _mode != RgbLedMode::BLINK) {
        return;
    }
    _elapsedMs += 10;
    if (_elapsedMs >= _blinkPeriodMs) {
        _elapsedMs = 0;
        _blinkPhaseOn = !_blinkPhaseOn;
        flushColor(_blinkPhaseOn);
    }
}

} // namespace plugins
} // namespace ggg
