/**
 * @file ServoMg90sPlugin.cpp
 * @brief Implementation of MG90S Servo actuator plugin for GGG.
 *
 * @author Alberto Soncini <alberto@synergon-lab.xyz>
 * @copyright Copyright (c) 2012-2026 Alberto Soncini.
 * @license GPL-3.0-or-later
 */

#include "ggg/plugins/ServoMg90sPlugin.h"

#if defined(__has_include)
#if __has_include("autoconf.h")
#include "autoconf.h"
#endif
#endif

#if defined(ARDUINO) && !defined(GGG_TARGET_NATIVE) && !defined(TARGET_NATIVE)
#include <Arduino.h>
#if __has_include(<Servo.h>)
#include <Servo.h>
#define GGG_HAS_ARDUINO_SERVO 1
#endif
#endif

namespace ggg {
namespace plugins {

class PlatformServoHal : public IServoHal {
private:
#if defined(GGG_HAS_ARDUINO_SERVO)
    Servo _servo;
#endif
    uint32_t _pin = 6;
    uint16_t _minUs = 500;
    uint16_t _maxUs = 2400;

public:
    bool attach(uint32_t pin, uint16_t minUs, uint16_t maxUs) override {
        _pin = pin;
        _minUs = minUs;
        _maxUs = maxUs;
#if defined(GGG_HAS_ARDUINO_SERVO)
        _servo.attach(static_cast<int>(pin), minUs, maxUs);
        return _servo.attached();
#else
        return true;
#endif
    }

    void writeMicroseconds(uint16_t pulseUs) override {
#if defined(GGG_HAS_ARDUINO_SERVO)
        _servo.writeMicroseconds(pulseUs);
#else
        (void)pulseUs;
#endif
    }

    void detach() override {
#if defined(GGG_HAS_ARDUINO_SERVO)
        _servo.detach();
#endif
    }
};

static PlatformServoHal s_defaultServoHal;

ServoMg90sPlugin::ServoMg90sPlugin(IServoHal* hal,
                                   uint32_t pin,
                                   uint16_t minUs,
                                   uint16_t maxUs,
                                   uint8_t defaultAngle,
                                   uint32_t autoDetachMs)
    : _hal(hal ? hal : &s_defaultServoHal),
      _pin(pin),
      _minUs(minUs),
      _maxUs(maxUs > minUs ? maxUs : (minUs + 1000)),
      _angleDeg(defaultAngle > 180 ? 180 : defaultAngle),
      _lastPulseUs(1450),
      _autoDetachMs(autoDetachMs),
      _idleElapsedMs(0),
      _isPwmActive(false),
      _initialized(false),
      _commandCount(0)
{
#if defined(CONFIG_GGG_PLUGIN_SERVO_MG90S)
#if defined(CONFIG_GGG_SERVO_PIN)
    _pin = static_cast<uint32_t>(CONFIG_GGG_SERVO_PIN);
#endif
#if defined(CONFIG_GGG_SERVO_MIN_US)
    _minUs = static_cast<uint16_t>(CONFIG_GGG_SERVO_MIN_US);
#endif
#if defined(CONFIG_GGG_SERVO_MAX_US)
    _maxUs = static_cast<uint16_t>(CONFIG_GGG_SERVO_MAX_US);
#endif
#if defined(CONFIG_GGG_SERVO_DEFAULT_ANGLE)
    _angleDeg = (CONFIG_GGG_SERVO_DEFAULT_ANGLE > 180) ? 180 : static_cast<uint8_t>(CONFIG_GGG_SERVO_DEFAULT_ANGLE);
#endif
#if defined(CONFIG_GGG_SERVO_AUTO_DETACH_MS)
    _autoDetachMs = static_cast<uint32_t>(CONFIG_GGG_SERVO_AUTO_DETACH_MS);
#endif
#endif
    _lastPulseUs = angleToPulseUs(_angleDeg);
}

uint16_t ServoMg90sPlugin::angleToPulseUs(uint8_t clampedDeg) const {
    uint32_t span = static_cast<uint32_t>(_maxUs - _minUs);
    return static_cast<uint16_t>(_minUs + (span * clampedDeg) / 180UL);
}

bool ServoMg90sPlugin::begin() {
    if (_hal == nullptr) {
        return false;
    }
    _initialized = true;
    setAngle(_angleDeg);
    return system::SystemBus::getInstance().subscribe(this);
}

void ServoMg90sPlugin::end() {
    if (_initialized) {
        system::SystemBus::getInstance().unsubscribe(this);
        if (_isPwmActive && _hal != nullptr) {
            _hal->detach();
            _isPwmActive = false;
        }
        _initialized = false;
    }
}

uint8_t ServoMg90sPlugin::setAngle(uint32_t angleDeg) {
    uint8_t clamped = (angleDeg > 180UL) ? 180U : static_cast<uint8_t>(angleDeg);
    _angleDeg = clamped;
    _lastPulseUs = angleToPulseUs(clamped);
    _idleElapsedMs = 0;

    if (_initialized && _hal != nullptr) {
        if (!_isPwmActive) {
            if (_hal->attach(_pin, _minUs, _maxUs)) {
                _isPwmActive = true;
            }
        }
        if (_isPwmActive) {
            _hal->writeMicroseconds(_lastPulseUs);
        }
    }
    _commandCount++;
    return clamped;
}

void ServoMg90sPlugin::onEvent(const system::SystemEvent& event) {
    if (!_initialized) {
        return;
    }
    if (event.type == system::GGG_EVT_SERVO_CMD) {
        setAngle(event.payload.u32[1]);
    }
}

void ServoMg90sPlugin::tick() {
    if (!_initialized || !_isPwmActive || _autoDetachMs == 0 || _hal == nullptr) {
        return;
    }
    _idleElapsedMs += 10;
    if (_idleElapsedMs >= _autoDetachMs) {
        _hal->detach();
        _isPwmActive = false;
        _idleElapsedMs = 0;
    }
}

} // namespace plugins
} // namespace ggg
