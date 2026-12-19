#pragma once
#include <cstdint>

namespace Offsets {
    namespace LuauRva {
        inline constexpr uintptr_t lua_resume    = 0x24CA3F0;
        inline constexpr uintptr_t luau_load     = 0x24E5380;
        inline constexpr uintptr_t luaD_throw    = 0x24C7BA0;

        inline constexpr uintptr_t luaopen_task       = 0x21A99D0;
        inline constexpr uintptr_t task_synchronize   = 0x21AAC40;
        inline constexpr uintptr_t task_desynchronize = 0x21AB180;
        inline constexpr uintptr_t task_defer         = 0x21ABEA0;
        inline constexpr uintptr_t task_spawn         = 0x21AC380;
        inline constexpr uintptr_t task_delay         = 0x21AC890;
        inline constexpr uintptr_t task_wait          = 0x21ACB90;
        inline constexpr uintptr_t task_cancel        = 0x21ACE20;

        inline constexpr uintptr_t WinQoSCallbackExecutor = 0x54A1C50;
    }
}
