/**
 * @file StatusLedPlugin.cpp
 * @brief Implementation of Status LED plugin with pin arbitration.
 *
 * @author Alberto Soncini <alberto@synergon-lab.xyz>
 * @copyright Copyright (c) 2012-2026 Alberto Soncini.
 * @license GPL-3.0-or-later
 */

#include "ggg/plugins/StatusLedPlugin.h"

#if defined(ARDUINO) && !defined(TARGET_NATIVE) && !defined(GGG_TARGET_NATIVE)
#include <Arduino.h>
#define GET_MILLIS() millis()
#else
static uint32_t s_mockLedMillis = 1000;
#define GET_MILLIS() (s_mockLedMillis += 10)
#endif

namespace ggg {
namespace plugins {

StatusLedPlugin::StatusLedPlugin(uint8_t pin, bool activeHigh, uint32_t pulseDurationMs)
    : _pin(pin),
      _activeHigh(activeHigh),
      _baseState(false),
      _isPulsing(false),
      _pulseEndMs(0),
      _pulseDurationMs(pulseDurationMs),
      _isInitialized(false)
{
}

void StatusLedPlugin::writePin(bool on) {
#if defined(ARDUINO) && !defined(TARGET_NATIVE) && !defined(GGG_TARGET_NATIVE)
    bool high = _activeHigh ? on : !on;
    digitalWrite(_pin, high ? HIGH : LOW);
#else
    (void)on;
#endif
}

bool StatusLedPlugin::begin() {
#if defined(ARDUINO) && !defined(TARGET_NATIVE) && !defined(GGG_TARGET_NATIVE)
    pinMode(_pin, OUTPUT);
    writePin(_baseState);
#endif
    _isInitialized = true;
    return system::SystemBus::getInstance().subscribe(this);
}

void StatusLedPlugin::setBaseState(bool on) {
    _baseState = on;
    if (!_isPulsing) {
        writePin(_baseState);
    }
}

void StatusLedPlugin::pulse(uint32_t durationMs) {
    _isPulsing = true;
    _pulseEndMs = GET_MILLIS() + durationMs;
    // Invert the current pin state to show visual pulse
    writePin(!_baseState);
}

void StatusLedPlugin::onEvent(const system::SystemEvent& event) {
    if (!_isInitialized) {
        return;
    }

    if (event.type == system::GGG_EVT_STATUS_LED_REQ) {
        // payload.u32[0]: 0 = Force OFF, 1 = Force ON, 2 = Toggle Base, 3 = Pulse
        uint32_t req = event.payload.u32[0];
        if (req == 0) {
            setBaseState(false);
        } else if (req == 1) {
            setBaseState(true);
        } else if (req == 2) {
            setBaseState(!_baseState);
        } else if (req == 3) {
            uint32_t duration = (event.payload.u32[1] > 0) ? event.payload.u32[1] : _pulseDurationMs;
            pulse(duration);
        }
        return;
    }

    if (event.type == system::GGG_EVT_STARTUP) {
        pulse(150);
        return;
    }

    // Activity events from DTN or inputs
    if (event.type == 0x1001 || // MUON_EVT_RX_READY
        event.type == 0x1002 || // MUON_EVT_TX_SUCCESS
        event.type == 0x1003 || // MUON_EVT_TX_FAILURE
        event.type == 0x1005 || // MUON_EVT_BUNDLE_DELIVERED
        event.type == system::GGG_EVT_APP_TRIGGER)
    {
        pulse(_pulseDurationMs);
    }
}

void StatusLedPlugin::tick() {
    if (_isPulsing && GET_MILLIS() >= _pulseEndMs) {
        _isPulsing = false;
        // Cleanly restore base state after pulse completes (pin-sharing arbitration)
        writePin(_baseState);
    }
}

} // namespace plugins
} // namespace ggg
