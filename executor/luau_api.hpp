#pragma once
#include <cstdint>
#include <Windows.h>
#include "offsets.hpp" // per Offsets (FakeDataModel/DataModel/...)

struct lua_State;

using LuaNewStateFn    = lua_State*(*)(void);
using LuaOpenLibsFn    = void(*)(lua_State*);
using LuauLoadFn       = int(*)(lua_State*, const char*, const char*, size_t, int);
using LuaResumeFn      = int(*)(lua_State*, lua_State*, int);
using LuaSetTopFn      = void(*)(lua_State*, int);
using LuaPushCClosureFn= void(*)(lua_State*, void(*)(lua_State*), int, const char*);
using LuaSetGlobalFn   = void(*)(lua_State*, const char*);
using LuaGetGlobalFn   = void(*)(lua_State*, const char*);
using LuaToStringFn    = const char*(*)(lua_State*, int, size_t*);

struct LuauApi {
    LuaNewStateFn     newstate = nullptr;
    LuaOpenLibsFn     openlibs = nullptr;
    LuauLoadFn        luau_load = nullptr;
    LuaResumeFn       resume = nullptr;
    LuaSetTopFn       settop = nullptr;
    LuaPushCClosureFn pushcclosure = nullptr;
    LuaSetGlobalFn    setglobal = nullptr;
    LuaGetGlobalFn    getglobal = nullptr;
    LuaToStringFn     tolstring = nullptr;
};

void ResolveLuauApi(HMODULE robloxExe, LuauApi& out);
bool ResolveLuauApiBySignature(HMODULE robloxExe, const Offsets& off, LuauApi& out);
