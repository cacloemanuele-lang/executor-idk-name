#include "luau_api.hpp"
#include "offsets.hpp"
#include <vector>
#include <string>
#include <cstring>
#include <algorithm>

// ---------- utilità pattern scan -------------------------------------------

struct PatternByte {
    uint8_t value;
    bool wildcard;
};

static bool ParsePattern(const char* sig, std::vector<PatternByte>& out) {
    out.clear();
    const char* p = sig;
    while (*p) {
        while (*p == ' ') ++p;
        if (!*p) break;

        if (*p == '?') {
            out.push_back({ 0, true });
            ++p;
            if (*p == '?') ++p;
        } else {
            auto hex = [](char c) -> int {
                if (c >= '0' && c <= '9') return c - '0';
                if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                if (c >= 'A' && c <= 'F') return c - 'A' + 10;
                return -1;
            };
            int hi = hex(*p++);
            int lo = hex(*p++);
            if (hi < 0 || lo < 0) return false;
            out.push_back({ (uint8_t)((hi << 4) | lo), false });
        }
    }
    return !out.empty();
}

static uintptr_t ScanPattern(uintptr_t start, size_t size,
                             const std::vector<PatternByte>& pat) {
    if (!start || size < pat.size()) return 0;

    const uint8_t* base = reinterpret_cast<const uint8_t*>(start);
    for (size_t i = 0; i + pat.size() <= size; ++i) {
        bool ok = true;
        for (size_t j = 0; j < pat.size(); ++j) {
            if (!pat[j].wildcard && base[i + j] != pat[j].value) {
                ok = false;
                break;
            }
        }
        if (ok) return reinterpret_cast<uintptr_t>(base + i);
    }
    return 0;
}

static uintptr_t ScanModule(HMODULE mod, const char* sig) {
    if (!mod || !sig || !*sig) return 0;

    std::vector<PatternByte> pat;
    if (!ParsePattern(sig, pat)) return 0;

    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(mod);
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(
        reinterpret_cast<uint8_t*>(mod) + dos->e_lfanew);

    uintptr_t base = reinterpret_cast<uintptr_t>(mod);
    size_t imageSize = nt->OptionalHeader.SizeOfImage;

    return ScanPattern(base, imageSize, pat);
}

// ---------- risoluzione via export -----------------------------------------

void ResolveLuauApi(HMODULE roblox, LuauApi& out) {
    if (!roblox) return;

    auto get = [roblox](const char* name) -> void* {
        return reinterpret_cast<void*>(GetProcAddress(roblox, name));
    };

    out.newstate    = reinterpret_cast<decltype(out.newstate)>(get("luaL_newstate"));
    out.openlibs    = reinterpret_cast<decltype(out.openlibs)>(get("luaL_openlibs"));
    out.loadbuffer  = reinterpret_cast<decltype(out.loadbuffer)>(get("luaL_loadbuffer"));
    out.pcall       = reinterpret_cast<decltype(out.pcall)>(get("lua_pcall"));
    out.settop      = reinterpret_cast<decltype(out.settop)>(get("lua_settop"));
    out.pushcclosure= reinterpret_cast<decltype(out.pushcclosure)>(get("lua_pushcclosure"));
    out.setglobal   = reinterpret_cast<decltype(out.setglobal)>(get("lua_setglobal"));
    out.getglobal   = reinterpret_cast<decltype(out.getglobal)>(get("lua_getglobal"));
    out.tolstring   = reinterpret_cast<decltype(out.tolstring)>(get("lua_tolstring"));
}

// ---------- risoluzione con pattern scan di fallback -----------------------

bool ResolveLuauApiBySignature(HMODULE roblox, const Offsets& off, LuauApi& out) {
    // 1. Prima tentiamo gli export.
    ResolveLuauApi(roblox, out);

    // 2. Se mancano loadbuffer o pcall, proviamo i pattern.
    auto need = [&](auto ptr) { return ptr == nullptr; };

    if (need(out.loadbuffer)) {
        const char* sig = off.LuauLoadSig.empty()
            ? "55 48 89 E5 48 83 EC ?? 48 89 4C 24 ?? 4C 89 44 24 ?? 4C 89 4C 24 ??"
            : off.LuauLoadSig.c_str();

        uintptr_t addr = ScanModule(roblox, sig);
        if (addr) out.loadbuffer = reinterpret_cast<decltype(out.loadbuffer)>(addr);
    }

    if (need(out.pcall)) {
        const char* sig = off.LuaPcallSig.empty()
            ? ""  // nessun pattern di default: va fornito in offsets.json
            : off.LuaPcallSig.c_str();

        if (sig && *sig) {
            uintptr_t addr = ScanModule(roblox, sig);
            if (addr) out.pcall = reinterpret_cast<decltype(out.pcall)>(addr);
        }
    }

    // 3. Se mancano ancora, possiamo provare a risolvere pcall tramite
    //    xref alla stringa "attempt to call" o simile, ma è complesso.
    //    Per ora restituiamo false se i due puntatori critici sono nulli.
    return out.loadbuffer != nullptr && out.pcall != nullptr;
}
