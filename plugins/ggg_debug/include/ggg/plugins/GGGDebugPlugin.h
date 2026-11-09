/**
 * @file GGGDebugPlugin.h
 * @brief Diagnostic observer plugin translating GGG events into formatted log strings.
 *
 * @author Alberto Soncini <alberto@synergon-lab.xyz>
 * @copyright Copyright (c) 2012-2026 Alberto Soncini.
 * @license GPL-3.0-or-later
 */

#ifndef GGG_DEBUG_PLUGIN_H
#define GGG_DEBUG_PLUGIN_H

#include <stdint.h>
#include <stddef.h>
#include "ggg/core/IPlugin.h"
#include "ggg/system/SystemBus.h"

#if __has_include("autoconf.h")
#include "autoconf.h"
#endif

namespace ggg {
namespace plugins {

class GGGDebugPlugin : public core::IPlugin {
private:
    char _logBuffer[128];
    system::EventId_t _targetEventId;
    bool _isInitialized;

    void publishLog(const char* text);

public:
    GGGDebugPlugin();
    ~GGGDebugPlugin() override = default;

    bool begin() override;
    void onEvent(const system::SystemEvent& event) override;
    bool requiresTick() const override { return false; }
    void tick() override {}
};

} // namespace plugins
} // namespace ggg

#endif // GGG_DEBUG_PLUGIN_H
