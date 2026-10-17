/**
 * @file PluginRegistry.h
 * @brief Zero-Malloc centralized plugin registration, lifecycle and selective tick management.
 *
 * @author Alberto Soncini <alberto@synergon-lab.xyz>
 * @copyright Copyright (c) 2012-2026 Alberto Soncini.
 * @license GPL-3.0-or-later
 *
 * This file is part of GGG.
 *
 * GGG is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * GGG is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with GGG. If not, see <https://www.gnu.org/licenses/>.
 */

#ifndef GGG_CORE_PLUGIN_REGISTRY_H
#define GGG_CORE_PLUGIN_REGISTRY_H

#include "ggg/core/IPlugin.h"
#include "ggg/system/SystemBus.h"
#include <stdint.h>
#include <stddef.h>

#if __has_include("autoconf.h")
#include "autoconf.h"
#endif

#ifndef CONFIG_GGG_MAX_PLUGINS
#define CONFIG_GGG_MAX_PLUGINS 16
#endif

#ifndef CONFIG_GGG_MAX_TICKABLE_PLUGINS
#define CONFIG_GGG_MAX_TICKABLE_PLUGINS 8
#endif

namespace ggg {
namespace core {

/**
 * @brief High-performance Zero-Malloc centralized registry for framework plugins.
 * 
 * Automatically subscribes registered plugins to the SystemBus and segregates
 * tick-requiring plugins from purely reactive plugins to completely eliminate
 * periodic function call overhead.
 */
class PluginRegistry {
public:
    static constexpr size_t MAX_PLUGINS          = CONFIG_GGG_MAX_PLUGINS;
    static constexpr size_t MAX_TICKABLE_PLUGINS = CONFIG_GGG_MAX_TICKABLE_PLUGINS;

    static PluginRegistry& getInstance() {
        static PluginRegistry instance;
        return instance;
    }

    PluginRegistry(const PluginRegistry&) = delete;
    PluginRegistry& operator=(const PluginRegistry&) = delete;

    /**
     * @brief Registers a plugin, automatically subscribing it to SystemBus.
     * If plugin->requiresTick() is true, it is also queued for periodic tickAll() execution.
     * @return true if successfully registered, false if capacity exceeded or already registered.
     */
    bool registerPlugin(IPlugin* plugin) {
        if (plugin == nullptr) {
            return false;
        }

        // Avoid duplicate registration
        for (size_t i = 0; i < _pluginCount; ++i) {
            if (_plugins[i] == plugin) {
                return true;
            }
        }

        if (_pluginCount >= MAX_PLUGINS) {
            return false;
        }

        _plugins[_pluginCount++] = plugin;
        system::SystemBus::getInstance().subscribe(plugin);

        if (plugin->requiresTick()) {
            if (_tickableCount < MAX_TICKABLE_PLUGINS) {
                _tickablePlugins[_tickableCount++] = plugin;
            }
        }

        return true;
    }

    /**
     * @brief Unregisters a previously registered plugin.
     */
    bool unregisterPlugin(IPlugin* plugin) {
        if (plugin == nullptr) {
            return false;
        }

        bool found = false;
        for (size_t i = 0; i < _pluginCount; ++i) {
            if (_plugins[i] == plugin) {
                system::SystemBus::getInstance().unsubscribe(plugin);
                for (size_t j = i; j < _pluginCount - 1; ++j) {
                    _plugins[j] = _plugins[j + 1];
                }
                _plugins[--_pluginCount] = nullptr;
                found = true;
                break;
            }
        }

        // Remove from tickable list if present
        for (size_t i = 0; i < _tickableCount; ++i) {
            if (_tickablePlugins[i] == plugin) {
                for (size_t j = i; j < _tickableCount - 1; ++j) {
                    _tickablePlugins[j] = _tickablePlugins[j + 1];
                }
                _tickablePlugins[--_tickableCount] = nullptr;
                break;
            }
        }

        return found;
    }

    /**
     * @brief Initializes all registered plugins by calling begin() in sequence.
     * @return true if all plugins initialized successfully.
     */
    bool beginAll() {
        bool allOk = true;
        for (size_t i = 0; i < _pluginCount; ++i) {
            if (_plugins[i] != nullptr) {
                if (!_plugins[i]->begin()) {
                    allOk = false;
                }
            }
        }
        return allOk;
    }

    /**
     * @brief Dispatches periodic tick() ONLY to plugins that declared requiresTick() == true.
     * Zero-overhead for purely reactive / event-driven plugins.
     */
    void tickAll() {
        for (size_t i = 0; i < _tickableCount; ++i) {
            if (_tickablePlugins[i] != nullptr) {
                _tickablePlugins[i]->tick();
            }
        }
    }

    size_t getPluginCount() const { return _pluginCount; }
    size_t getTickableCount() const { return _tickableCount; }

    void reset() {
        for (size_t i = 0; i < _pluginCount; ++i) {
            if (_plugins[i] != nullptr) {
                system::SystemBus::getInstance().unsubscribe(_plugins[i]);
                _plugins[i] = nullptr;
            }
        }
        _pluginCount = 0;

        for (size_t i = 0; i < _tickableCount; ++i) {
            _tickablePlugins[i] = nullptr;
        }
        _tickableCount = 0;
    }

private:
    PluginRegistry() : _pluginCount(0), _tickableCount(0) {
        for (size_t i = 0; i < MAX_PLUGINS; ++i) {
            _plugins[i] = nullptr;
        }
        for (size_t i = 0; i < MAX_TICKABLE_PLUGINS; ++i) {
            _tickablePlugins[i] = nullptr;
        }
    }

    ~PluginRegistry() = default;

    IPlugin* _plugins[MAX_PLUGINS];
    size_t   _pluginCount;

    IPlugin* _tickablePlugins[MAX_TICKABLE_PLUGINS];
    size_t   _tickableCount;
};

} // namespace core
} // namespace ggg

#endif // GGG_CORE_PLUGIN_REGISTRY_H
