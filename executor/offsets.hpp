#pragma once
#include <cstdint>
#include <string>

struct Offsets {
    uintptr_t FakeDataModel = 0;
    uintptr_t DataModel     = 0;
    uintptr_t ScriptContext = 0;
    uintptr_t LuaState      = 0;

    std::string LuauLoadSig;
    std::string LuaPcallSig;

    std::string version;
};

Offsets LoadOffsets();
