/**
 * @file Ws2812LedPlugin.h
 * @brief WS2812B RGB LED actuator plugin for GGG (Zero-Malloc).
 *
 * @author Alberto Soncini <alberto@synergon-lab.xyz>
 * @copyright Copyright (c) 2012-2026 Alberto Soncini.
 * @license GPL-3.0-or-later
 */

#ifndef GGG_WS2812_LED_PLUGIN_H
#define GGG_WS2812_LED_PLUGIN_H

#include <stdint.h>
#include <stddef.h>
#include "ggg/core/IPlugin.h"
#include "ggg/system/SystemBus.h"

namespace ggg {
namespace plugins {

enum class RgbLedMode : uint8_t {
    SOLID = 0,
    BLINK = 1
};

class IWs2812Hal {
public:
    virtual ~IWs2812Hal() = default;
    virtual bool begin(uint32_t pin) = 0;
    virtual void showRgb(uint8_t r, uint8_t g, uint8_t b) = 0;
};

class MockWs2812Hal : public IWs2812Hal {
private:
    bool _initialized;
    uint32_t _pin;
    uint8_t _r;
    uint8_t _g;
    uint8_t _b;
    uint32_t _updateCount;

public:
    MockWs2812Hal() : _initialized(false), _pin(0), _r(0), _g(0), _b(0), _updateCount(0) {}

    bool begin(uint32_t pin) override {
        _pin = pin;
        _initialized = true;
        return true;
    }

    void showRgb(uint8_t r, uint8_t g, uint8_t b) override {
        _r = r;
        _g = g;
        _b = b;
        _updateCount++;
    }

    bool isInitialized() const { return _initialized; }
    uint32_t getPin() const { return _pin; }
    uint8_t getR() const { return _r; }
    uint8_t getG() const { return _g; }
    uint8_t getB() const { return _b; }
    uint32_t getUpdateCount() const { return _updateCount; }
};

class Ws2812LedPlugin : public core::IPlugin {
private:
    IWs2812Hal* _hal;
    uint32_t    _pin;
    uint8_t     _brightness;
    uint8_t     _r;
    uint8_t     _g;
    uint8_t     _b;
    RgbLedMode  _mode;
    uint32_t    _blinkPeriodMs;
    uint32_t    _elapsedMs;
    bool        _blinkPhaseOn;
    bool        _initialized;
    uint32_t    _commandCount;

    void flushColor(bool on);

public:
    explicit Ws2812LedPlugin(IWs2812Hal* hal = nullptr, uint32_t pin = 5, uint8_t brightness = 128);
    ~Ws2812LedPlugin() override { end(); }

    bool begin() override;
    void end();
    void onEvent(const system::SystemEvent& event) override;
    bool requiresTick() const override { return true; }
    void tick() override;

    void setColor(uint8_t r, uint8_t g, uint8_t b, RgbLedMode mode = RgbLedMode::SOLID, uint32_t blinkPeriodMs = 500);
    void setBrightness(uint8_t brightness);

    uint8_t getR() const { return _r; }
    uint8_t getG() const { return _g; }
    uint8_t getB() const { return _b; }
    RgbLedMode getMode() const { return _mode; }
    uint32_t getCommandCount() const { return _commandCount; }
};

} // namespace plugins
} // namespace ggg

#endif // GGG_WS2812_LED_PLUGIN_H
