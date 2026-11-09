/**
 * @file GGGDebugPlugin.cpp
 * @brief Implementation of GGG diagnostic observer plugin.
 *
 * @author Alberto Soncini <alberto@synergon-lab.xyz>
 * @copyright Copyright (c) 2012-2026 Alberto Soncini.
 * @license GPL-3.0-or-later
 */

#include "ggg/plugins/GGGDebugPlugin.h"
#include <stdio.h>
#include <string.h>

#ifndef CONFIG_GGG_DEBUG_TARGET_EVENT_ID
#define CONFIG_GGG_DEBUG_TARGET_EVENT_ID 0x0020 // GGG_EVT_CONSOLE_LOG
#endif

namespace ggg {
namespace plugins {

GGGDebugPlugin::GGGDebugPlugin()
    : _targetEventId(CONFIG_GGG_DEBUG_TARGET_EVENT_ID),
      _isInitialized(false)
{
    _logBuffer[0] = '\0';
}

bool GGGDebugPlugin::begin() {
    _isInitialized = true;
    return system::SystemBus::getInstance().subscribe(this);
}

void GGGDebugPlugin::publishLog(const char* text) {
    if (text == nullptr || text[0] == '\0') {
        return;
    }
    system::SystemEvent ev = {};
    ev.type = _targetEventId;
    ev.source = 0xFD; // GGG Debug Plugin source ID
    ev.priority = 10;
    ev.payload.ptr = const_cast<char*>(text);
    system::SystemBus::getInstance().publish(ev);
}

void GGGDebugPlugin::onEvent(const system::SystemEvent& event) {
    if (!_isInitialized) {
        return;
    }

    // CRITICAL: strictly ignore console log events to prevent recursion/loops!
    if (event.type == system::GGG_EVT_CONSOLE_LOG || event.type == _targetEventId) {
        return;
    }

    switch (event.type) {
        case system::GGG_EVT_STARTUP:
            snprintf(_logBuffer, sizeof(_logBuffer), "[GGG] System startup complete (src=0x%02X)", event.source);
            publishLog(_logBuffer);
            break;

        case system::GGG_EVT_SYS_TICK:
            // Filtered to prevent bus flooding: only log if needed or ignore periodic ticks
            break;

        case system::GGG_EVT_HARDWARE_FAULT:
            snprintf(_logBuffer, sizeof(_logBuffer), "[GGG] HARDWARE FAULT: Code 0x%04X (src=0x%02X)",
                     (unsigned)event.payload.u32[0], event.source);
            publishLog(_logBuffer);
            break;

        case system::GGG_EVT_APP_TRIGGER:
            snprintf(_logBuffer, sizeof(_logBuffer), "[GGG] Input Trigger: Code %u (src=0x%02X)",
                     (unsigned)event.payload.u32[0], event.source);
            publishLog(_logBuffer);
            break;

        default:
            break;
    }
}

} // namespace plugins
} // namespace ggg
