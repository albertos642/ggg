/**
 * @file SerialConsolePlugin.cpp
 * @brief Implementation of interactive serial console plugin.
 *
 * @author Alberto Soncini <alberto@synergon-lab.xyz>
 * @copyright Copyright (c) 2012-2026 Alberto Soncini.
 * @license GPL-3.0-or-later
 */

#include "ggg/plugins/SerialConsolePlugin.h"
#include <string.h>
#include <stdio.h>

namespace ggg {
namespace plugins {

SerialConsolePlugin::SerialConsolePlugin(hal::ISerialStream* stream)
    : _stream(stream),
      _commandCount(0),
      _isInitialized(false)
{
    clearCommands();

#if defined(CONFIG_GGG_CONSOLE_CMD1_ENABLE)
    registerCommand(CONFIG_GGG_CONSOLE_CMD1_CHAR[0],
                    static_cast<system::EventId_t>(CONFIG_GGG_CONSOLE_CMD1_EVENT_ID),
                    CONFIG_GGG_CONSOLE_CMD1_CODE);
#endif

#if defined(CONFIG_GGG_CONSOLE_CMD2_ENABLE)
    registerCommand(CONFIG_GGG_CONSOLE_CMD2_CHAR[0],
                    static_cast<system::EventId_t>(CONFIG_GGG_CONSOLE_CMD2_EVENT_ID),
                    CONFIG_GGG_CONSOLE_CMD2_CODE);
#endif

#if defined(CONFIG_GGG_CONSOLE_CMD3_ENABLE)
    registerCommand(CONFIG_GGG_CONSOLE_CMD3_CHAR[0],
                    static_cast<system::EventId_t>(CONFIG_GGG_CONSOLE_CMD3_EVENT_ID),
                    CONFIG_GGG_CONSOLE_CMD3_CODE);
#endif

#if defined(CONFIG_GGG_CONSOLE_CMD4_ENABLE)
    registerCommand(CONFIG_GGG_CONSOLE_CMD4_CHAR[0],
                    static_cast<system::EventId_t>(CONFIG_GGG_CONSOLE_CMD4_EVENT_ID),
                    CONFIG_GGG_CONSOLE_CMD4_CODE);
#endif
}

void SerialConsolePlugin::clearCommands() {
    for (size_t i = 0; i < CONFIG_GGG_CONSOLE_MAX_COMMANDS; ++i) {
        _commands[i].triggerChar = '\0';
        _commands[i].targetEventId = 0;
        _commands[i].payloadCode = 0;
        _commands[i].active = false;
    }
    _commandCount = 0;
}

bool SerialConsolePlugin::registerCommand(char triggerChar, system::EventId_t eventId, uint32_t payloadCode) {
    if (triggerChar == '\0' || _commandCount >= CONFIG_GGG_CONSOLE_MAX_COMMANDS) {
        return false;
    }
    // Update existing if present
    for (size_t i = 0; i < _commandCount; ++i) {
        if (_commands[i].active && _commands[i].triggerChar == triggerChar) {
            _commands[i].targetEventId = eventId;
            _commands[i].payloadCode = payloadCode;
            return true;
        }
    }
    _commands[_commandCount].triggerChar = triggerChar;
    _commands[_commandCount].targetEventId = eventId;
    _commands[_commandCount].payloadCode = payloadCode;
    _commands[_commandCount].active = true;
    _commandCount++;
    return true;
}

bool SerialConsolePlugin::begin() {
    _isInitialized = true;
    return system::SystemBus::getInstance().subscribe(this);
}

void SerialConsolePlugin::onEvent(const system::SystemEvent& event) {
    if (!_isInitialized || _stream == nullptr) {
        return;
    }

    if (event.type == system::GGG_EVT_CONSOLE_LOG) {
        const char* msg = static_cast<const char*>(event.payload.ptr);
        if (msg != nullptr) {
            size_t len = strlen(msg);
            _stream->write(reinterpret_cast<const uint8_t*>(msg), len);
            _stream->write(reinterpret_cast<const uint8_t*>("\r\n"), 2);
            _stream->flush();
        }
    }
}

void SerialConsolePlugin::tick() {
    if (!_isInitialized || _stream == nullptr) {
        return;
    }

    while (_stream->available() > 0) {
        int c = _stream->read();
        if (c < 0) break;

        char ch = static_cast<char>(c);
        if (ch == '\r' || ch == '\n' || ch == ' ') {
            continue;
        }

        // Search in registered commands
        bool matched = false;
        for (size_t i = 0; i < _commandCount; ++i) {
            if (_commands[i].active && _commands[i].triggerChar == ch) {
                system::SystemEvent ev = {};
                ev.type = _commands[i].targetEventId;
                ev.source = 0xFE; // Serial console module ID
                ev.priority = 100;
                ev.payload.u32[0] = _commands[i].payloadCode;
                system::SystemBus::getInstance().publish(ev);

                char feedback[64];
                snprintf(feedback, sizeof(feedback), "[Console] Command '%c' triggered -> Evt 0x%04X Code %u\r\n",
                         ch, _commands[i].targetEventId, (unsigned)_commands[i].payloadCode);
                _stream->write(reinterpret_cast<const uint8_t*>(feedback), strlen(feedback));
                _stream->flush();
                matched = true;
                break;
            }
        }

        if (!matched) {
            char warn[64];
            snprintf(warn, sizeof(warn), "[Console] Unknown command: '%c'\r\n", ch);
            _stream->write(reinterpret_cast<const uint8_t*>(warn), strlen(warn));
            _stream->flush();
        }
    }
}

void SerialConsolePlugin::print(const char* str) {
    if (_stream != nullptr && str != nullptr) {
        _stream->write(reinterpret_cast<const uint8_t*>(str), strlen(str));
        _stream->flush();
    }
}

void SerialConsolePlugin::println(const char* str) {
    if (_stream != nullptr) {
        if (str != nullptr) {
            _stream->write(reinterpret_cast<const uint8_t*>(str), strlen(str));
        }
        _stream->write(reinterpret_cast<const uint8_t*>("\r\n"), 2);
        _stream->flush();
    }
}

} // namespace plugins
} // namespace ggg
