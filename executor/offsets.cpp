#include "offsets.hpp"
#include <Windows.h>
#include <wininet.h>
#include <vector>
#include <cstdlib>
#include <cstdio>

#pragma comment(lib, "wininet.lib")

static std::string Fetch(const std::string& url) {
    HINTERNET net = InternetOpenA("executor", INTERNET_OPEN_TYPE_PRECONFIG,
                                  nullptr, nullptr, 0);
    if (!net) return {};
    HINTERNET req = InternetOpenUrlA(net, url.c_str(), nullptr, 0,
                                     INTERNET_FLAG_RELOAD, 0);
    if (!req) { InternetCloseHandle(net); return {}; }

    std::string out;
    char buf[4096];
    DWORD read = 0;
    while (InternetReadFile(req, buf, sizeof(buf), &read) && read) {
        out.append(buf, read);
    }

    InternetCloseHandle(req);
    InternetCloseHandle(net);
    return out;
}

// Estrae il valore stringa di una chiave JSON: "key": "value"
static std::string GetField(const std::string& json, const char* key) {
    std::string needle = std::string("\"") + key + "\"";
    auto p = json.find(needle);
    if (p == std::string::npos) return {};

    p = json.find(':', p + needle.size());
    if (p == std::string::npos) return {};

    p = json.find('"', p + 1);
    if (p == std::string::npos) return {};

    auto q = json.find('"', p + 1);
    if (q == std::string::npos) return {};

    return json.substr(p + 1, q - p - 1);
}

static uintptr_t ParseHex(const std::string& s) {
    if (s.empty()) return 0;
    return static_cast<uintptr_t>(std::strtoull(s.c_str(), nullptr, 16));
}

Offsets LoadOffsets() {
    Offsets o{};

    // Sostituisci <tuonome>/<repo> con il tuo username e nome repo GitHub
    const std::string url =
        "https://raw.githubusercontent.com/cacloemanuele-lang/executor-idk-name/refs/heads/main/offsets/offsets.json";

    std::string body = Fetch(url);
    if (body.empty()) return o;

    o.version       = GetField(body, "version");
    o.FakeDataModel = ParseHex(GetField(body, "FakeDataModel"));
    o.DataModel     = ParseHex(GetField(body, "DataModel"));
    o.ScriptContext = ParseHex(GetField(body, "ScriptContext"));
    o.LuaState      = ParseHex(GetField(body, "LuaState"));
    o.LuauLoadSig   = GetField(body, "LuauLoadSig");
    o.LuaPcallSig   = GetField(body, "LuaPcallSig");

    return o;
}
