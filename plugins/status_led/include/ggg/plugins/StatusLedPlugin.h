/**
 * @file StatusLedPlugin.h
 * @brief Status LED activity and diagnostic indicator plugin with pin-sharing arbitration.
 *
 * @author Alberto Soncini <alberto@synergon-lab.xyz>
 * @copyright Copyright (c) 2012-2026 Alberto Soncini.
 * @license GPL-3.0-or-later
 */

#ifndef GGG_STATUS_LED_PLUGIN_H
#define GGG_STATUS_LED_PLUGIN_H

#include <stdint.h>
#include <stddef.h>
#include "ggg/core/IPlugin.h"
#include "ggg/system/SystemBus.h"

#if __has_include("autoconf.h")
#include "autoconf.h"
#endif

#ifndef CONFIG_GGG_STATUS_LED_PIN
#define CONFIG_GGG_STATUS_LED_PIN 13
#endif

#ifndef CONFIG_GGG_STATUS_LED_PULSE_MS
#define CONFIG_GGG_STATUS_LED_PULSE_MS 60
#endif

namespace ggg {
namespace plugins {

class StatusLedPlugin : public core::IPlugin {
private:
    uint8_t  _pin;
    bool     _activeHigh;
    bool     _baseState;         // Persistent state set by actuator/user
    bool     _isPulsing;
    uint32_t _pulseEndMs;
    uint32_t _pulseDurationMs;
    bool     _isInitialized;

    void writePin(bool high);

public:
    explicit StatusLedPlugin(uint8_t pin = CONFIG_GGG_STATUS_LED_PIN,
                             bool activeHigh = true,
                             uint32_t pulseDurationMs = CONFIG_GGG_STATUS_LED_PULSE_MS);
    ~StatusLedPlugin() override = default;

    bool begin() override;
    void onEvent(const system::SystemEvent& event) override;
    bool requiresTick() const override { return true; }
    void tick() override;

    void setBaseState(bool on);
    void pulse(uint32_t durationMs = CONFIG_GGG_STATUS_LED_PULSE_MS);
    bool getBaseState() const { return _baseState; }
};

} // namespace plugins
} // namespace ggg

#endif // GGG_STATUS_LED_PLUGIN_H
