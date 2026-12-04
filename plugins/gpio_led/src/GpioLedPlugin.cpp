/**
 * @file GpioLedPlugin.cpp
 * @brief Implementation of multi-channel GPIO LED plugin for GGG.
 *
 * @author Alberto Soncini <alberto@synergon-lab.xyz>
 * @copyright Copyright (c) 2012-2026 Alberto Soncini.
 * @license GPL-3.0-or-later
 */

#include "ggg/plugins/GpioLedPlugin.h"
#include <string.h>

#if defined(__has_include)
#if __has_include("autoconf.h")
#include "autoconf.h"
#endif
#endif

#if defined(ARDUINO) && !defined(GGG_TARGET_NATIVE) && !defined(TARGET_NATIVE)
#include <Arduino.h>
#elif defined(ESP_PLATFORM)
#include <driver/gpio.h>
#endif

namespace ggg {
namespace plugins {

class PlatformGpioLedHal : public IGpioLedHal {
public:
    void configurePin(uint32_t pin) override {
#if defined(ARDUINO) && !defined(GGG_TARGET_NATIVE) && !defined(TARGET_NATIVE)
        pinMode(static_cast<int>(pin), OUTPUT);
#elif defined(ESP_PLATFORM)
        gpio_reset_pin(static_cast<gpio_num_t>(pin));
        gpio_set_direction(static_cast<gpio_num_t>(pin), GPIO_MODE_OUTPUT);
#else
        (void)pin;
#endif
    }

    void writePin(uint32_t pin, bool levelHigh) override {
#if defined(ARDUINO) && !defined(GGG_TARGET_NATIVE) && !defined(TARGET_NATIVE)
        digitalWrite(static_cast<int>(pin), levelHigh ? HIGH : LOW);
#elif defined(ESP_PLATFORM)
        gpio_set_level(static_cast<gpio_num_t>(pin), levelHigh ? 1 : 0);
#else
        (void)pin;
        (void)levelHigh;
#endif
    }
};

static PlatformGpioLedHal s_defaultGpioLedHal;

GpioLedPlugin::GpioLedPlugin(IGpioLedHal* hal, bool activeHigh)
    : _hal(hal ? hal : &s_defaultGpioLedHal),
      _activeHigh(activeHigh),
      _channelCount(0),
      _initialized(false),
      _commandCount(0)
{
    memset(_pins, 0, sizeof(_pins));
    memset(_states, 0, sizeof(_states));
    memset(_configured, 0, sizeof(_configured));

#if defined(CONFIG_GGG_PLUGIN_GPIO_LED)
#if defined(CONFIG_GGG_GPIO_LED_ACTIVE_HIGH)
    _activeHigh = true;
#else
    _activeHigh = false;
#endif
#if defined(CONFIG_GGG_GPIO_LED_CH0_PIN)
    configureChannel(0, static_cast<uint32_t>(CONFIG_GGG_GPIO_LED_CH0_PIN), false);
#endif
#if defined(CONFIG_GGG_GPIO_LED_CH1_PIN)
    configureChannel(1, static_cast<uint32_t>(CONFIG_GGG_GPIO_LED_CH1_PIN), false);
#endif
#if defined(CONFIG_GGG_GPIO_LED_CH2_PIN)
    configureChannel(2, static_cast<uint32_t>(CONFIG_GGG_GPIO_LED_CH2_PIN), false);
#endif
#endif
}

bool GpioLedPlugin::configureChannel(size_t channel, uint32_t pin, bool initialState) {
    if (channel >= GGG_GPIO_LED_MAX_CHANNELS) {
        return false;
    }
    if (!_configured[channel]) {
        _channelCount++;
    }
    _pins[channel] = pin;
    _states[channel] = initialState;
    _configured[channel] = true;
    if (_initialized && _hal != nullptr) {
        _hal->configurePin(pin);
        applyPhysicalState(channel);
    }
    return true;
}

void GpioLedPlugin::applyPhysicalState(size_t channel) {
    if (_hal == nullptr || channel >= GGG_GPIO_LED_MAX_CHANNELS || !_configured[channel]) {
        return;
    }
    bool levelHigh = _activeHigh ? _states[channel] : !_states[channel];
    _hal->writePin(_pins[channel], levelHigh);
}

bool GpioLedPlugin::begin() {
    if (_hal != nullptr) {
        for (size_t i = 0; i < GGG_GPIO_LED_MAX_CHANNELS; ++i) {
            if (_configured[i]) {
                _hal->configurePin(_pins[i]);
                applyPhysicalState(i);
            }
        }
    }
    _initialized = true;
    return system::SystemBus::getInstance().subscribe(this);
}

void GpioLedPlugin::end() {
    if (_initialized) {
        system::SystemBus::getInstance().unsubscribe(this);
        _initialized = false;
    }
}

bool GpioLedPlugin::setChannelState(size_t channel, GpioLedAction action) {
    if (channel >= GGG_GPIO_LED_MAX_CHANNELS || !_configured[channel]) {
        return false;
    }
    switch (action) {
        case GpioLedAction::OFF:
            _states[channel] = false;
            break;
        case GpioLedAction::ON:
            _states[channel] = true;
            break;
        case GpioLedAction::TOGGLE:
            _states[channel] = !_states[channel];
            break;
        default:
            return false;
    }
    _commandCount++;
    applyPhysicalState(channel);
    return true;
}

void GpioLedPlugin::onEvent(const system::SystemEvent& event) {
    if (!_initialized) {
        return;
    }
    if (event.type == system::GGG_EVT_GPIO_LED_CMD) {
        size_t ch = static_cast<size_t>(event.payload.u32[0]);
        GpioLedAction act = static_cast<GpioLedAction>(event.payload.u32[1]);
        setChannelState(ch, act);
    }
}

} // namespace plugins
} // namespace ggg
