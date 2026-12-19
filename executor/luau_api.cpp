#include "luau_api.hpp"
#include "luau_rvas.hpp"
#include <vector>
#include <string>
#include <cstring>

void ResolveLuauApi(HMODULE robloxExe, LuauApi& out) {
    if (!robloxExe) return;
    uintptr_t base = reinterpret_cast<uintptr_t>(robloxExe);

    // Prima prova gli export (nel caso esistano ancora)
    auto get = [robloxExe](const char* name) -> void* {
        return reinterpret_cast<void*>(GetProcAddress(robloxExe, name));
    };

    out.newstate     = reinterpret_cast<LuaNewStateFn>(get("luaL_newstate"));
    out.openlibs     = reinterpret_cast<LuaOpenLibsFn>(get("luaL_openlibs"));
    out.settop       = reinterpret_cast<LuaSetTopFn>(get("lua_settop"));
    out.pushcclosure = reinterpret_cast<LuaPushCClosureFn>(get("lua_pushcclosure"));
    out.setglobal    = reinterpret_cast<LuaSetGlobalFn>(get("lua_setglobal"));
    out.getglobal    = reinterpret_cast<LuaGetGlobalFn>(get("lua_getglobal"));
    out.tolstring    = reinterpret_cast<LuaToStringFn>(get("lua_tolstring"));

    // Poi gli RVA noti (fonte primaria per questa build)
    out.luau_load = reinterpret_cast<LuauLoadFn>(base + Offsets::LuauRva::luau_load);
    out.resume    = reinterpret_cast<LuaResumeFn>(base + Offsets::LuauRva::lua_resume);

    // Fallback per loadbuffer se qualcuno lo usa ancora via luaL_loadbuffer
    if (!out.luau_load) {
        auto f = get("luaL_loadbuffer");
        if (f) out.luau_load = reinterpret_cast<LuauLoadFn>(f);
    }
}

bool ResolveLuauApiBySignature(HMODULE robloxExe, const Offsets&, LuauApi& out) {
    ResolveLuauApi(robloxExe, out);
    return out.luau_load != nullptr && out.resume != nullptr;
}
