#pragma once
#include <Windows.h>
#include <cstddef>
#include <cstdint>
#include <string>
#include "offsets.hpp"

struct lua_State;
using lua_CFunction = int(*)(lua_State*);

struct LuauApi {
    lua_State*(*newstate)() = nullptr;
    void(*openlibs)(lua_State*) = nullptr;
    int(*loadbuffer)(lua_State*, const char*, size_t, const char*) = nullptr;
    int(*pcall)(lua_State*, int, int, int) = nullptr;
    void(*settop)(lua_State*, int) = nullptr;
    void(*pushcclosure)(lua_State*, lua_CFunction, int) = nullptr;
    void(*setglobal)(lua_State*, const char*) = nullptr;
    void(*getglobal)(lua_State*, const char*) = nullptr;
    const char*(*tolstring)(lua_State*, int, size_t*) = nullptr;
};

// Risoluzione via export table (GetProcAddress).
void ResolveLuauApi(HMODULE roblox, LuauApi& out);

// Risoluzione via export + pattern scan di fallback.
// "off" può contenere LuauLoadSig / LuaPcallSig per forzare i pattern.
bool ResolveLuauApiBySignature(HMODULE roblox, const Offsets& off, LuauApi& out);
