#include <Windows.h>
#include <string>
#include <vector>
#include <cstring>
#include "luau_api.hpp"
#include "offsets.hpp"

HMODULE g_hModule = nullptr;
int g_placeId = 0;
void* g_state = nullptr;

static LuauApi g_api{};

extern void StartHttpBridge();

static void DllLog(const char* s) {
    wchar_t p[MAX_PATH];
    GetTempPathW(MAX_PATH, p);
    lstrcatW(p, L"tracker_dll_log.txt");
    HANDLE h = CreateFileW(p, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr,
                           OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD w;
    WriteFile(h, s, (DWORD)strlen(s), &w, nullptr);
    WriteFile(h, "\r\n", 2, &w, nullptr);
    CloseHandle(h);
}

static bool SafeReadPtr(uintptr_t addr, void*& out) {
    out = nullptr;
    if (addr < 0x10000) return false;

    MEMORY_BASIC_INFORMATION mbi{};
    if (!VirtualQuery(reinterpret_cast<LPCVOID>(addr), &mbi, sizeof(mbi))) return false;
    if (mbi.State != MEM_COMMIT) return false;
    if (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) return false;

    void* val = nullptr;
    SIZE_T bytes = 0;
    if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<LPCVOID>(addr),
                           &val, sizeof(val), &bytes) || bytes != sizeof(val)) {
        return false;
    }

    out = val;
    return true;
}

static bool LooksLikeLuaState(uintptr_t candidate, void*& outG) {
    void* g = nullptr;
    for (uintptr_t gOff : { (uintptr_t)0x0, (uintptr_t)0x8,
                            (uintptr_t)0x10, (uintptr_t)0x18 }) {
        if (SafeReadPtr(candidate + gOff, g) && g) {
            void* back = nullptr;
            for (uintptr_t mOff : { (uintptr_t)0x0, (uintptr_t)0x8,
                                    (uintptr_t)0x70, (uintptr_t)0x78 }) {
                if (SafeReadPtr(reinterpret_cast<uintptr_t>(g) + mOff, back) &&
                    back == reinterpret_cast<void*>(candidate)) {
                    outG = g;
                    return true;
                }
            }
        }
    }
    return false;
}

static void* ResolveState(const Offsets& o) {
    HMODULE roblox = GetModuleHandleW(L"RobloxPlayerBeta.exe");
    if (!roblox) return nullptr;
    auto base = reinterpret_cast<uintptr_t>(roblox);

    void* fake = nullptr;
    if (!o.FakeDataModel || !SafeReadPtr(base + o.FakeDataModel, fake) || !fake)
        return nullptr;

    void* dm = nullptr;
    if (!o.DataModel || !SafeReadPtr(reinterpret_cast<uintptr_t>(fake) + o.DataModel, dm) || !dm)
        return nullptr;

    int64_t placeId = 0;
    SIZE_T pb = 0;
    if (ReadProcessMemory(GetCurrentProcess(),
            reinterpret_cast<LPCVOID>(reinterpret_cast<uintptr_t>(dm) + 0x1a8),
            &placeId, sizeof(placeId), &pb) && pb == sizeof(placeId)) {
        g_placeId = static_cast<int>(placeId);
    }

    void* sc = nullptr;
    if (o.ScriptContext) {
        SafeReadPtr(reinterpret_cast<uintptr_t>(dm) + o.ScriptContext, sc);
    }
    if (!sc) {
        for (uintptr_t off = 0x200; off <= 0x600; off += 8) {
            void* cand = nullptr;
            if (!SafeReadPtr(reinterpret_cast<uintptr_t>(dm) + off, cand) || !cand)
                continue;

            uint8_t disabled = 0;
            SIZE_T bytes = 0;
            if (ReadProcessMemory(GetCurrentProcess(),
                    reinterpret_cast<LPCVOID>(reinterpret_cast<uintptr_t>(cand) + 0xb0),
                    &disabled, sizeof(disabled), &bytes) && bytes == 1) {
                sc = cand;
                break;
            }
        }
    }
    if (!sc) return nullptr;

    void* state = nullptr;
    if (o.LuaState) {
        SafeReadPtr(reinterpret_cast<uintptr_t>(sc) + o.LuaState, state);
    }
    if (!state) {
        for (uintptr_t off = 0x100; off <= 0x600; off += 8) {
            void* cand = nullptr;
            void* g = nullptr;
            if (SafeReadPtr(reinterpret_cast<uintptr_t>(sc) + off, cand) && cand &&
                LooksLikeLuaState(reinterpret_cast<uintptr_t>(cand), g)) {
                state = cand;
                break;
            }
        }
    }

    return state;
}

void ExecuteScriptOnState(void* state, const std::string& script,
                          std::vector<std::string>& output, std::string& error) {
    auto L = reinterpret_cast<lua_State*>(state);
    if (!L || !g_api.loadbuffer || !g_api.pcall) {
        error = "Luau API non risolta (aggiungi LuauLoadSig/LuaPcallSig in offsets.json)";
        return;
    }

    if (g_api.loadbuffer(L, script.c_str(), script.size(), "=executor") != 0) {
        const char* e = g_api.tolstring ? g_api.tolstring(L, -1, nullptr) : nullptr;
        error = e ? e : "compile error";
        return;
    }

    if (g_api.pcall(L, 0, 0, 0) != 0) {
        const char* e = g_api.tolstring ? g_api.tolstring(L, -1, nullptr) : nullptr;
        error = e ? e : "runtime error";
    }
}

static DWORD WINAPI WorkerThread(LPVOID) {
    DllLog("thread started");
    HMODULE rb = GetModuleHandleW(L"RobloxPlayerBeta.exe");
    Offsets off = LoadOffsets();
    DllLog("offsets loaded");

    if (rb) {
        ResolveLuauApiBySignature(rb, off, g_api);
    }
    DllLog("luau api resolved");

    for (int i = 0; i < 60; ++i) {
        g_state = ResolveState(off);
        if (g_state) break;
        Sleep(1000);
    }
    DllLog(g_state ? "state found" : "state NOT found");

    StartHttpBridge();
    DllLog("bridge started");
    return 0;
}

static BOOL WINAPI InitDllInternal(HMODULE hModule) {
    DllLog("InitDllInternal entered");
    DisableThreadLibraryCalls(hModule);
    g_hModule = hModule;

    HMODULE roblox = GetModuleHandleW(L"RobloxPlayerBeta.exe");
    DllLog(roblox ? "roblox found" : "roblox NOT found");
    if (!roblox) return FALSE;

    DllLog("before CreateThread");
    HANDLE th = CreateThread(nullptr, 0, WorkerThread, nullptr, 0, nullptr);
    DllLog(th ? "CreateThread ok" : "CreateThread failed");
    if (th) CloseHandle(th);

    DllLog("after CreateThread — returning TRUE");
    return TRUE;
}

extern "C" __declspec(dllexport) BOOL WINAPI InitDll(HMODULE hModule) {
    DllLog("InitDll export called");
    return InitDllInternal(hModule);
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID) {
    DllLog("DllMain entered");
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DllLog("process attach");
    return InitDllInternal(hModule);
}
