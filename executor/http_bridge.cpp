// Pipe IPC — no HTTP, no browser, no localhost ports.
#include <Windows.h>
#include <string>
#include <vector>
#include <mutex>
#include <queue>
#include <thread>
#include <cstring>

extern int g_placeId;
extern void* g_state;

extern void ExecuteScriptOnState(void* state, const std::string& script,
                                 std::vector<std::string>& output, std::string& error);

static std::mutex g_queueMutex;
static std::queue<std::string> g_pendingScripts;

static std::mutex g_outputMutex;
static std::vector<std::string> g_lastOutput;
static std::string g_lastError;

static const wchar_t* kPipeName = L"\\\\.\\pipe\\TrackerWorkspace";

// Called from Luau thread when ready to drain queue (optional hook).
bool TrackerPopScript(std::string& out) {
    std::lock_guard<std::mutex> lk(g_queueMutex);
    if (g_pendingScripts.empty()) return false;
    out = std::move(g_pendingScripts.front());
    g_pendingScripts.pop();
    return true;
}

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

static void WriteLine(HANDLE h, const std::string& s) {
    WriteExact(h, s.data(), (DWORD)s.size());
}

static void HandlePipeClient(HANDLE h) {
    char cmd[16]{};
    DWORD rd = 0;
    // First 4 bytes: "PING" or "EXEC"
    if (!ReadExact(h, cmd, 4)) return;

    if (memcmp(cmd, "PING", 4) == 0) {
        // reply: "PONG" + int32 placeId
        WriteExact(h, "PONG", 4);
        int32_t pid = g_placeId;
        WriteExact(h, &pid, 4);
        return;
    }

    if (memcmp(cmd, "EXEC", 4) == 0) {
        uint32_t len = 0;
        if (!ReadExact(h, &len, 4) || len > 8 * 1024 * 1024) {
            WriteExact(h, "ERR\0", 4);
            return;
        }
        std::string script(len, '\0');
        if (len && !ReadExact(h, script.data(), len)) {
            WriteExact(h, "ERR\0", 4);
            return;
        }

        std::vector<std::string> output;
        std::string error;

        if (g_state) {
            ExecuteScriptOnState(g_state, script, output, error);
        } else {
            std::lock_guard<std::mutex> lk(g_queueMutex);
            g_pendingScripts.push(std::move(script));
            error = "queued (state not ready)";
        }

        if (error.empty()) {
            WriteExact(h, "OKAY", 4);
            // optional: concat output
            std::string joined;
            for (size_t i = 0; i < output.size(); ++i) {
                if (i) joined += "\n";
                joined += output[i];
            }
            uint32_t ol = (uint32_t)joined.size();
            WriteExact(h, &ol, 4);
            if (ol) WriteExact(h, joined.data(), ol);
        } else {
            WriteExact(h, "ERR!", 4);
            uint32_t el = (uint32_t)error.size();
            WriteExact(h, &el, 4);
            if (el) WriteExact(h, error.data(), el);
        }
        return;
    }
}

void StartPipeBridge() {
    for (;;) {
        HANDLE h = CreateNamedPipeW(
            kPipeName,
            PIPE_ACCESS_DUPLEX,
            PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
            PIPE_UNLIMITED_INSTANCES,
            1 << 16, 1 << 16,
            0,
            nullptr);

        if (h == INVALID_HANDLE_VALUE) {
            Sleep(500);
            continue;
        }

        BOOL ok = ConnectNamedPipe(h, nullptr) ? TRUE : (GetLastError() == ERROR_PIPE_CONNECTED);
        if (ok) {
            HandlePipeClient(h);
            FlushFileBuffers(h);
            DisconnectNamedPipe(h);
        }
        CloseHandle(h);
    }
}

// Keep old name so dllmain still links if not updated
void StartHttpBridge() {
    StartPipeBridge();
}
