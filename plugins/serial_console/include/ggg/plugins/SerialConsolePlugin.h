/**
 * @file SerialConsolePlugin.h
 * @brief Interactive serial console and diagnostic stream output plugin for GGG.
 *
 * Translates serial commands into SystemBus events and renders GGG_EVT_CONSOLE_LOG events.
 *
 * @author Alberto Soncini <alberto@synergon-lab.xyz>
 * @copyright Copyright (c) 2012-2026 Alberto Soncini.
 * @license GPL-3.0-or-later
 */

#ifndef GGG_SERIAL_CONSOLE_PLUGIN_H
#define GGG_SERIAL_CONSOLE_PLUGIN_H

#include <stdint.h>
#include <stddef.h>
#include "ggg/core/IPlugin.h"
#include "ggg/hal/IStream.h"
#include "ggg/system/SystemBus.h"

#if defined(ARDUINO)
#include <Arduino.h>
#endif

#if __has_include("autoconf.h")
#include "autoconf.h"
#endif

#ifndef CONFIG_GGG_CONSOLE_MAX_COMMANDS
#define CONFIG_GGG_CONSOLE_MAX_COMMANDS 8
#endif

namespace ggg {
namespace plugins {

struct SerialCommandMapping {
    char triggerChar;
    system::EventId_t targetEventId;
    uint32_t payloadCode;
    bool active;
};

class SerialConsolePlugin : public core::IPlugin {
private:
    hal::ISerialStream* _stream;
    SerialCommandMapping _commands[CONFIG_GGG_CONSOLE_MAX_COMMANDS];
    size_t _commandCount;
    bool _isInitialized;

public:
    explicit SerialConsolePlugin(hal::ISerialStream* stream = nullptr);
    ~SerialConsolePlugin() override = default;

    void setStream(hal::ISerialStream* stream) { _stream = stream; }
    hal::ISerialStream* getStream() const { return _stream; }

    bool registerCommand(char triggerChar, system::EventId_t eventId, uint32_t payloadCode);
    void clearCommands();

    bool begin() override;
    void onEvent(const system::SystemEvent& event) override;
    bool requiresTick() const override { return true; }
    void tick() override;

    void print(const char* str);
    void println(const char* str);
};

#if defined(ARDUINO)
class ArduinoSerialStream : public hal::ISerialStream {
private:
    Stream& _stream;
public:
    explicit ArduinoSerialStream(Stream& stream) : _stream(stream) {}
    size_t write(uint8_t b) override { return _stream.write(b); }
    size_t write(const uint8_t* buffer, size_t size) override { return _stream.write(buffer, size); }
    void flush() override { _stream.flush(); }
    size_t available() override { return _stream.available(); }
    int read() override { return _stream.read(); }
    void flushRX() override { while (_stream.available() > 0) { _stream.read(); } }
};
#endif

} // namespace plugins
} // namespace ggg

#endif // GGG_SERIAL_CONSOLE_PLUGIN_H
