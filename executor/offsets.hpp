#pragma once
#include <cstdint>
#include <string>

struct Offsets {
    std::string version;
    uintptr_t FakeDataModel = 0;
    uintptr_t DataModel = 0;
    uintptr_t ScriptContext = 0;
    uintptr_t LuaState = 0;
    uintptr_t Print = 0;
    std::string LuauLoadSig;
    std::string LuaPcallSig;
    std::string TaskDeferSig;
    uintptr_t HyperionThreadMapRva = 0;
};

Offsets LoadOffsets();
