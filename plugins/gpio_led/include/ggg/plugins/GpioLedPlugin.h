/**
 * @file GpioLedPlugin.h
 * @brief Multi-channel digital GPIO LED actuator plugin for GGG (Zero-Malloc).
 *
 * @author Alberto Soncini <alberto@synergon-lab.xyz>
 * @copyright Copyright (c) 2012-2026 Alberto Soncini.
 * @license GPL-3.0-or-later
 */

#ifndef GGG_GPIO_LED_PLUGIN_H
#define GGG_GPIO_LED_PLUGIN_H

#include <stdint.h>
#include <stddef.h>
#include "ggg/core/IPlugin.h"
#include "ggg/system/SystemBus.h"

namespace ggg {
namespace plugins {

constexpr size_t GGG_GPIO_LED_MAX_CHANNELS = 8;

enum class GpioLedAction : uint32_t {
    OFF    = 0,
    ON     = 1,
    TOGGLE = 2
};

/**
 * @brief Hardware abstraction interface for multi-pin digital GPIO output.
 */
class IGpioLedHal {
public:
    virtual ~IGpioLedHal() = default;
    virtual void configurePin(uint32_t pin) = 0;
    virtual void writePin(uint32_t pin, bool levelHigh) = 0;
};

/**
 * @brief Deterministic mock HAL for native host testing.
 */
class MockGpioLedHal : public IGpioLedHal {
private:
    bool _configured[64];
    bool _levels[64];
    uint32_t _writeCount;

public:
    MockGpioLedHal() : _writeCount(0) {
        for (size_t i = 0; i < 64; ++i) {
            _configured[i] = false;
            _levels[i] = false;
        }
    }

    void configurePin(uint32_t pin) override {
        if (pin < 64) {
            _configured[pin] = true;
        }
    }

    void writePin(uint32_t pin, bool levelHigh) override {
        if (pin < 64) {
            _levels[pin] = levelHigh;
        }
        _writeCount++;
    }

    bool isConfigured(uint32_t pin) const { return (pin < 64) && _configured[pin]; }
    bool getPinLevel(uint32_t pin) const { return (pin < 64) && _levels[pin]; }
    uint32_t getWriteCount() const { return _writeCount; }
};

/**
 * @brief Listens for GGG_EVT_GPIO_LED_CMD (0x0200) and drives configured LED channels.
 */
class GpioLedPlugin : public core::IPlugin {
private:
    IGpioLedHal* _hal;
    uint32_t     _pins[GGG_GPIO_LED_MAX_CHANNELS];
    bool         _states[GGG_GPIO_LED_MAX_CHANNELS];
    bool         _configured[GGG_GPIO_LED_MAX_CHANNELS];
    bool         _activeHigh;
    size_t       _channelCount;
    bool         _initialized;
    uint32_t     _commandCount;

    void applyPhysicalState(size_t channel);

public:
    explicit GpioLedPlugin(IGpioLedHal* hal = nullptr, bool activeHigh = true);
    ~GpioLedPlugin() override { end(); }

    bool configureChannel(size_t channel, uint32_t pin, bool initialState = false);
    bool setChannelState(size_t channel, GpioLedAction action);

    bool begin() override;
    void end();
    void onEvent(const system::SystemEvent& event) override;
    bool requiresTick() const override { return false; }
    void tick() override {}

    bool getChannelState(size_t channel) const {
        return (channel < GGG_GPIO_LED_MAX_CHANNELS) && _states[channel];
    }
    bool isChannelConfigured(size_t channel) const {
        return (channel < GGG_GPIO_LED_MAX_CHANNELS) && _configured[channel];
    }
    size_t getChannelCount() const { return _channelCount; }
    uint32_t getCommandCount() const { return _commandCount; }
};

} // namespace plugins
} // namespace ggg

#endif // GGG_GPIO_LED_PLUGIN_H
