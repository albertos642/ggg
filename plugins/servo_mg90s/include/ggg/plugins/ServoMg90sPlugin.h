/**
 * @file ServoMg90sPlugin.h
 * @brief Servo MG90S 50Hz PWM actuator plugin for GGG (Zero-Malloc).
 *
 * @author Alberto Soncini <alberto@synergon-lab.xyz>
 * @copyright Copyright (c) 2012-2026 Alberto Soncini.
 * @license GPL-3.0-or-later
 */

#ifndef GGG_SERVO_MG90S_PLUGIN_H
#define GGG_SERVO_MG90S_PLUGIN_H

#include <stdint.h>
#include <stddef.h>
#include "ggg/core/IPlugin.h"
#include "ggg/system/SystemBus.h"

namespace ggg {
namespace plugins {

class IServoHal {
public:
    virtual ~IServoHal() = default;
    virtual bool attach(uint32_t pin, uint16_t minUs, uint16_t maxUs) = 0;
    virtual void writeMicroseconds(uint16_t pulseUs) = 0;
    virtual void detach() = 0;
};

class MockServoHal : public IServoHal {
private:
    bool     _attached;
    uint32_t _pin;
    uint16_t _minUs;
    uint16_t _maxUs;
    uint16_t _lastPulseUs;
    uint32_t _writeCount;
    uint32_t _detachCount;

public:
    MockServoHal()
        : _attached(false), _pin(0), _minUs(500), _maxUs(2400),
          _lastPulseUs(1450), _writeCount(0), _detachCount(0) {}

    bool attach(uint32_t pin, uint16_t minUs, uint16_t maxUs) override {
        _pin = pin;
        _minUs = minUs;
        _maxUs = maxUs;
        _attached = true;
        return true;
    }

    void writeMicroseconds(uint16_t pulseUs) override {
        _lastPulseUs = pulseUs;
        _writeCount++;
    }

    void detach() override {
        _attached = false;
        _detachCount++;
    }

    bool isAttached() const { return _attached; }
    uint32_t getPin() const { return _pin; }
    uint16_t getLastPulseUs() const { return _lastPulseUs; }
    uint32_t getWriteCount() const { return _writeCount; }
    uint32_t getDetachCount() const { return _detachCount; }
};

class ServoMg90sPlugin : public core::IPlugin {
private:
    IServoHal* _hal;
    uint32_t   _pin;
    uint16_t   _minUs;
    uint16_t   _maxUs;
    uint8_t    _angleDeg;
    uint16_t   _lastPulseUs;
    uint32_t   _autoDetachMs;
    uint32_t   _idleElapsedMs;
    bool       _isPwmActive;
    bool       _initialized;
    uint32_t   _commandCount;

    uint16_t angleToPulseUs(uint8_t clampedDeg) const;

public:
    explicit ServoMg90sPlugin(IServoHal* hal = nullptr,
                              uint32_t pin = 6,
                              uint16_t minUs = 500,
                              uint16_t maxUs = 2400,
                              uint8_t defaultAngle = 90,
                              uint32_t autoDetachMs = 1500);
    ~ServoMg90sPlugin() override { end(); }

    bool begin() override;
    void end();
    void onEvent(const system::SystemEvent& event) override;
    bool requiresTick() const override { return true; }
    void tick() override;

    uint8_t setAngle(uint32_t angleDeg);
    uint8_t getAngle() const { return _angleDeg; }
    uint16_t getLastPulseUs() const { return _lastPulseUs; }
    bool isPwmActive() const { return _isPwmActive; }
    uint32_t getCommandCount() const { return _commandCount; }
};

} // namespace plugins
} // namespace ggg

#endif // GGG_SERVO_MG90S_PLUGIN_H
