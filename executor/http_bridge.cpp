#include <Windows.h>
#include <string>
#include <vector>
#include <cstdio>
#include "branding.hpp"

extern void* g_state;
extern int g_placeId;
void ExecuteScriptOnState(void* state, const std::string& script,
                          std::vector<std::string>& output, std::string& error);

static bool ReadExact(HANDLE h, void* buf, DWORD n) {
    BYTE* p = (BYTE*)buf;
    DWORD got = 0;
    while (got < n) {
        DWORD r = 0;
        if (!ReadFile(h, p + got, n - got, &r, nullptr) || r == 0) return false;
        got += r;
    }
    return true;
}

static bool WriteExact(HANDLE h, const void* buf, DWORD n) {
    const BYTE* p = (const BYTE*)buf;
    DWORD sent = 0;
    while (sent < n) {
        DWORD w = 0;
        if (!WriteFile(h, p + sent, n - sent, &w, nullptr) || w == 0) return false;
        sent += w;
    }
    return true;
}

static DWORD WINAPI PipeClientThread(LPVOID param) {
    HANDLE hPipe = (HANDLE)param;

    char cmd[4]{};
    if (!ReadExact(hPipe, cmd, 4)) goto cleanup;

    if (memcmp(cmd, "PING", 4) == 0) {
        WriteExact(hPipe, "PONG", 4);
        int32_t place = g_placeId;
        WriteExact(hPipe, &place, 4);
    } else if (memcmp(cmd, "EXEC", 4) == 0) {
        uint32_t len = 0;
        if (!ReadExact(hPipe, &len, 4)) goto cleanup;
        if (len > 4 * 1024 * 1024) goto cleanup;

        std::string script(len, '\0');
        if (len && !ReadExact(hPipe, script.data(), len)) goto cleanup;

        std::vector<std::string> output;
        std::string error;
        if (g_state) {
            ExecuteScriptOnState(g_state, script, output, error);
        } else {
            error = "state not ready";
        }

        bool ok = error.empty();
        const char* tag = ok ? "OKAY" : "ERR!";
        WriteExact(hPipe, tag, 4);

        std::string msg;
        if (!ok) msg = error;
        else {
            for (auto& s : output) {
                if (!msg.empty()) msg += "\n";
                msg += s;
            }
        }
        uint32_t mlen = (uint32_t)msg.size();
        WriteExact(hPipe, &mlen, 4);
        if (mlen) WriteExact(hPipe, msg.data(), mlen);
    }

cleanup:
    DisconnectNamedPipe(hPipe);
    CloseHandle(hPipe);
    return 0;
}

static DWORD WINAPI PipeServerThread(LPVOID) {
    for (;;) {
        HANDLE hPipe = CreateNamedPipeW(
            ASTRIX_PIPE_NAME,
            PIPE_ACCESS_DUPLEX,
            PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
            PIPE_UNLIMITED_INSTANCES,
            8192, 8192, 0, nullptr);
        if (hPipe == INVALID_HANDLE_VALUE) {
            Sleep(500);
            continue;
        }

        BOOL connected = ConnectNamedPipe(hPipe, nullptr) ? TRUE : (GetLastError() == ERROR_PIPE_CONNECTED);
        if (connected) {
            HANDLE th = CreateThread(nullptr, 0, PipeClientThread, hPipe, 0, nullptr);
            if (th) CloseHandle(th);
            else { DisconnectNamedPipe(hPipe); CloseHandle(hPipe); }
        } else {
            CloseHandle(hPipe);
        }
    }
    return 0;
}

void StartHttpBridge() {
    HANDLE th = CreateThread(nullptr, 0, PipeServerThread, nullptr, 0, nullptr);
    if (th) CloseHandle(th);
}
