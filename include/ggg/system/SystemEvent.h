/**
 * @file SystemEvent.h
 * @brief Type-safe fixed-size System Event data structure with 8-byte payload.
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

#ifndef GGG_SYSTEM_EVENT_H
#define GGG_SYSTEM_EVENT_H

#include <stdint.h>
#include <stddef.h>

namespace ggg {
namespace system {

typedef uint16_t EventId_t;
typedef uint8_t  ModuleId_t;

// Standard Native GGG Kernel Events (0x0000 - 0x0FFF reserved for GGG kernel)
constexpr EventId_t GGG_EVT_STARTUP        = 0x0001; // Emitted after system initialization
constexpr EventId_t GGG_EVT_SYS_TICK       = 0x0002; // Periodic tick event (payload.u32[0] = uptime sec)
constexpr EventId_t GGG_EVT_HARDWARE_FAULT = 0x000A; // Critical hardware fault (payload.u32[0] = error code)
constexpr EventId_t GGG_EVT_CONSOLE_LOG    = 0x0020; // Console log message (payload.ptr = const char*, payload.u32[1] = length)
constexpr EventId_t GGG_EVT_STATUS_LED_REQ = 0x0030; // Status LED pulse/state request (payload.u32[0] = pattern/duration)
constexpr EventId_t GGG_EVT_APP_TRIGGER    = 0x0100; // Generic input trigger (payload.u32[0] = trigger ID)

// Hardware Actuator Command Events (0x0200 - 0x02FF)
// 0x0200: u32[0] = channelIndex (0..7), u32[1] = action (0=OFF, 1=ON, 2=TOGGLE)
constexpr EventId_t GGG_EVT_GPIO_LED_CMD   = 0x0200;
// 0x0201: bytes[0]=R, bytes[1]=G, bytes[2]=B, bytes[3]=mode (0=SOLID, 1=BLINK), u32[1]=periodMs/channel
constexpr EventId_t GGG_EVT_RGB_LED_CMD    = 0x0201;
// 0x0202: u32[0] = channelIndex (0..3), u32[1] = angleDeg (0..180)
constexpr EventId_t GGG_EVT_SERVO_CMD      = 0x0202;

struct SystemEvent {
    EventId_t  type;       // Unique event identifier
    ModuleId_t source;     // Source module ID (e.g. 0x01 for Plugin A)
    uint8_t    priority;   // 0 = Low, 255 = Critical

    // Polymorphic Zero-Malloc payload. Maximum 8 bytes.
    union {
        uint32_t  u32[2];
        int32_t   i32[2];
        float     f32[2];
        uint8_t   bytes[8];
        void*     ptr;     // Pointer to STATIC or PRE-ALLOCATED storage memory. NEVER HEAP!
    } payload;
};

} // namespace system
} // namespace ggg

#endif // GGG_SYSTEM_EVENT_H
