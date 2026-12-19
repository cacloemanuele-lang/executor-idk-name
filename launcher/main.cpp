#define NOMINMAX
#define WIN32_LEAN_AND_MEAN

#include <Windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <wininet.h>
#include <string>
#include <vector>
#include <fstream>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <cstdarg>
#include <cstddef>
#include <thread>
#include <atomic>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "kernel32.lib")
#pragma comment(lib, "msimg32.lib")
#pragma comment(lib, "wininet.lib")

#ifndef NTSTATUS
typedef LONG NTSTATUS;
#endif

static HINSTANCE g_hInst = nullptr;
static HWND g_hwnd = nullptr;
static HWND g_status = nullptr;
static HWND g_btnAttach = nullptr;
static HWND g_btnExec = nullptr;
static HWND g_log = nullptr;
static HWND g_editor = nullptr;
static HWND g_lblBrand = nullptr;
static HWND g_pill = nullptr;
static HWND g_lblSide = nullptr;
static HWND g_btnNavEditor = nullptr;
static HWND g_btnNavConsole = nullptr;
static HWND g_btnNavTheme = nullptr;
static HWND g_lblFolder = nullptr;
static HWND g_lblThemeTitle = nullptr;
static HWND g_lblThemeDesc = nullptr;
static HWND g_btnThemeNight = nullptr;
static HWND g_btnThemeViolet = nullptr;
static HWND g_btnThemeOcean = nullptr;
static HWND g_lblThemeHint = nullptr;
static HFONT g_font = nullptr;
static HFONT g_fontBold = nullptr;
static HFONT g_fontMono = nullptr;
static HFONT g_fontSmall = nullptr;
static HBRUSH g_brBg = nullptr;
static HBRUSH g_brEdit = nullptr;
static HBRUSH g_brSide = nullptr;
static HBRUSH g_brPanel = nullptr;
static HBRUSH g_brAccent = nullptr;
static HBRUSH g_brBtn = nullptr;
static std::wstring g_dllPath;
static std::atomic<bool> g_busy{false};
static std::atomic<bool> g_attached{false};
static int g_view = 0;
static int g_pillOk = 0;
static int g_theme = 0;

static const COLORREF C_BG     = RGB(10, 8, 16);
static const COLORREF C_SIDE   = RGB(11, 9, 18);
static const COLORREF C_PANEL  = RGB(16, 13, 26);
static const COLORREF C_EDIT   = RGB(9, 7, 15);
static const COLORREF C_BTN    = RGB(26, 22, 40);
static const COLORREF C_BORDER = RGB(42, 36, 60);
static const COLORREF C_TEXT   = RGB(243, 239, 255);
static const COLORREF C_MUTED  = RGB(139, 130, 163);
static COLORREF C_ACCENT = RGB(167, 139, 250);
static COLORREF C_ACC2   = RGB(196, 181, 253);
static const COLORREF C_OK     = RGB(74, 222, 128);
static const COLORREF C_ONACC  = RGB(10, 8, 18);

#define ID_ATTACH 1001
#define ID_EXEC 1002
#define ID_NAV_EDITOR 1101
#define ID_NAV_CONSOLE 1102
#define ID_NAV_THEME 1103
#define ID_THEME_NIGHT 1201
#define ID_THEME_VIOLET 1202
#define ID_THEME_OCEAN 1203
#define WM_LOG (WM_APP + 21)
#define WM_STATUS (WM_APP + 22)
#define WM_DONE (WM_APP + 20)
#define WM_PILL (WM_APP + 23)

#ifndef THREAD_CREATE_FLAGS_CREATE_SUSPENDED
#define THREAD_CREATE_FLAGS_CREATE_SUSPENDED 0x00000001
#endif

static wchar_t* WDup(const wchar_t* s) {
    size_t n = wcslen(s) + 1;
    auto* p = (wchar_t*)LocalAlloc(LMEM_FIXED, n * sizeof(wchar_t));
    if (p) memcpy(p, s, n * sizeof(wchar_t));
    return p;
}
static void UILog(const wchar_t* s) {
    if (g_hwnd) PostMessageW(g_hwnd, WM_LOG, 0, (LPARAM)WDup(s));
}
static void UIStatus(const wchar_t* s) {
    if (g_hwnd) PostMessageW(g_hwnd, WM_STATUS, 0, (LPARAM)WDup(s));
}
static void UIPill(const wchar_t* s, int ok) {
    if (g_hwnd) PostMessageW(g_hwnd, WM_PILL, ok, (LPARAM)WDup(s));
}

static void FileLog(const wchar_t* msg) {
    wchar_t path[MAX_PATH];
    GetTempPathW(MAX_PATH, path);
    lstrcatW(path, L"tracker_inject_log.txt");
    HANDLE h = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr,
                           OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    SYSTEMTIME st{};
    GetLocalTime(&st);
    wchar_t line[1024];
    swprintf_s(line, L"[%02d:%02d:%02d] %ls\r\n", st.wHour, st.wMinute, st.wSecond, msg);
    DWORD w = 0;
    WriteFile(h, line, (DWORD)(wcslen(line) * sizeof(wchar_t)), &w, nullptr);
    CloseHandle(h);
}
static void LogBoth(const wchar_t* m) {
    FileLog(m);
    UILog(m);
}
static void LogFmt(const wchar_t* fmt, ...) {
    wchar_t buf[1024];
    va_list args;
    va_start(args, fmt);
    _vsnwprintf_s(buf, _countof(buf), _TRUNCATE, fmt, args);
    va_end(args);
    LogBoth(buf);
}

static DWORD FindProcess(const wchar_t* name) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W pe{ sizeof(pe) };
    DWORD pid = 0;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, name) == 0) {
                pid = pe.th32ProcessID;
                break;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return pid;
}

static std::vector<uint8_t> ReadFileBytes(const wchar_t* path) {
    std::ifstream f(path, std::ios::binary);
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {});
}

static void ApplyRelocs(std::vector<uint8_t>& image, IMAGE_NT_HEADERS64* nt, uintptr_t newBase) {
    auto delta = (intptr_t)(newBase - nt->OptionalHeader.ImageBase);
    if (!delta) return;
    auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
    if (!dir.VirtualAddress || !dir.Size) return;
    auto* rel = (IMAGE_BASE_RELOCATION*)(image.data() + dir.VirtualAddress);
    auto* end = (IMAGE_BASE_RELOCATION*)((uint8_t*)rel + dir.Size);
    while (rel < end && rel->SizeOfBlock) {
        DWORD count = (rel->SizeOfBlock - sizeof(IMAGE_BASE_RELOCATION)) / sizeof(WORD);
        auto* list = (WORD*)(rel + 1);
        for (DWORD i = 0; i < count; i++) {
            WORD type = list[i] >> 12, off = list[i] & 0xFFF;
            if (type == IMAGE_REL_BASED_DIR64) {
                auto* p = (uint64_t*)(image.data() + rel->VirtualAddress + off);
                *p += delta;
            } else if (type == IMAGE_REL_BASED_HIGHLOW) {
                auto* p = (uint32_t*)(image.data() + rel->VirtualAddress + off);
                *p += (uint32_t)delta;
            }
        }
        rel = (IMAGE_BASE_RELOCATION*)((uint8_t*)rel + rel->SizeOfBlock);
    }
}

/* ---------- remote import resolution (con supporto forwarders) ---------- */

static bool ReadRemote(HANDLE hp, uintptr_t addr, void* buf, size_t size) {
    SIZE_T read = 0;
    return ReadProcessMemory(hp, (LPCVOID)addr, buf, size, &read) && read == size;
}

static bool WriteRemote(HANDLE hp, uintptr_t addr, const void* buf, size_t size) {
    SIZE_T written = 0;
    return WriteProcessMemory(hp, (LPVOID)addr, buf, size, &written) && written == size;
}

static uintptr_t GetRemoteModuleBase(DWORD pid, const char* dllName) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    MODULEENTRY32W me{ sizeof(me) };
    uintptr_t base = 0;
    if (Module32FirstW(snap, &me)) {
        do {
            char name[MAX_PATH];
            WideCharToMultiByte(CP_ACP, 0, me.szModule, -1, name, MAX_PATH, nullptr, nullptr);
            if (_stricmp(name, dllName) == 0) {
                base = (uintptr_t)me.modBaseAddr;
                break;
            }
        } while (Module32NextW(snap, &me));
    }
    CloseHandle(snap);
    return base;
}

static void EnsureDllExt(const char* in, char* out, size_t outSize) {
    if (strchr(in, '.')) {
        strncpy_s(out, outSize, in, _TRUNCATE);
    } else {
        _snprintf_s(out, outSize, _TRUNCATE, "%s.dll", in);
    }
}

static uintptr_t ResolveRemoteExportInternal(HANDLE hp, DWORD pid, uintptr_t moduleBase,
                                             const char* funcName, WORD ordinal,
                                             bool byOrdinal, int depth) {
    if (!moduleBase || depth > 8) return 0;

    IMAGE_DOS_HEADER dos{};
    if (!ReadRemote(hp, moduleBase, &dos, sizeof(dos)) || dos.e_magic != IMAGE_DOS_SIGNATURE) return 0;
    IMAGE_NT_HEADERS64 nt{};
    if (!ReadRemote(hp, moduleBase + dos.e_lfanew, &nt, sizeof(nt)) || nt.Signature != IMAGE_NT_SIGNATURE) return 0;
    auto& expDir = nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    if (!expDir.VirtualAddress || !expDir.Size) return 0;

    IMAGE_EXPORT_DIRECTORY exp{};
    if (!ReadRemote(hp, moduleBase + expDir.VirtualAddress, &exp, sizeof(exp))) return 0;
    if (exp.NumberOfFunctions == 0) return 0;

    DWORD rva = 0;
    if (byOrdinal) {
        if (ordinal < exp.Base || ordinal >= exp.Base + exp.NumberOfFunctions) return 0;
        if (!ReadRemote(hp, moduleBase + exp.AddressOfFunctions + (ordinal - exp.Base) * sizeof(DWORD), &rva, sizeof(rva)))
            return 0;
    } else {
        if (!funcName || !*funcName) return 0;
        if (exp.NumberOfNames > 65536) return 0;
        std::vector<DWORD> names(exp.NumberOfNames);
        if (!ReadRemote(hp, moduleBase + exp.AddressOfNames, names.data(), names.size() * sizeof(DWORD))) return 0;
        std::vector<WORD> ordinals(exp.NumberOfNames);
        if (!ReadRemote(hp, moduleBase + exp.AddressOfNameOrdinals, ordinals.data(), ordinals.size() * sizeof(WORD))) return 0;

        for (DWORD i = 0; i < exp.NumberOfNames; i++) {
            char name[256];
            if (!ReadRemote(hp, moduleBase + names[i], name, sizeof(name))) continue;
            name[255] = 0;
            if (strcmp(name, funcName) == 0) {
                WORD ord = ordinals[i];
                if (ord >= exp.NumberOfFunctions) return 0;
                if (!ReadRemote(hp, moduleBase + exp.AddressOfFunctions + ord * sizeof(DWORD), &rva, sizeof(rva)))
                    return 0;
                break;
            }
        }
    }

    if (rva == 0) return 0;

    if (rva >= expDir.VirtualAddress && rva < expDir.VirtualAddress + expDir.Size) {
        char fwd[256]{};
        if (!ReadRemote(hp, moduleBase + rva, fwd, sizeof(fwd) - 1)) return 0;
        char* dot = strchr(fwd, '.');
        if (!dot) return 0;
        *dot = 0;
        const char* fwdDll = fwd;
        const char* fwdFunc = dot + 1;

        char fwdDllExt[MAX_PATH];
        EnsureDllExt(fwdDll, fwdDllExt, sizeof(fwdDllExt));

        uintptr_t fwdBase = GetRemoteModuleBase(pid, fwdDllExt);
        if (!fwdBase) {
            LogFmt(L"forwarder target not found: %hs", fwdDllExt);
            return 0;
        }

        if (fwdFunc[0] == '#') {
            WORD fwdOrd = (WORD)atoi(fwdFunc + 1);
            return ResolveRemoteExportInternal(hp, pid, fwdBase, nullptr, fwdOrd, true, depth + 1);
        }
        return ResolveRemoteExportInternal(hp, pid, fwdBase, fwdFunc, 0, false, depth + 1);
    }

    return moduleBase + rva;
}

static void ResolveImportsRemote(std::vector<uint8_t>& image, IMAGE_NT_HEADERS64* nt, HANDLE hp, DWORD pid) {
    auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return;
    auto* imp = (IMAGE_IMPORT_DESCRIPTOR*)(image.data() + dir.VirtualAddress);
    for (; imp->Name; ++imp) {
        const char* dllName = (const char*)(image.data() + imp->Name);

        HMODULE localMod = LoadLibraryA(dllName);
        if (!localMod) {
            LogFmt(L"local LoadLibraryA fail: %hs", dllName);
            continue;
        }
        char path[MAX_PATH];
        GetModuleFileNameA(localMod, path, MAX_PATH);
        const char* baseName = strrchr(path, '\\');
        if (baseName) baseName++; else baseName = path;

        uintptr_t remoteBase = GetRemoteModuleBase(pid, baseName);
        if (!remoteBase) {
            LogFmt(L"remote module not found: %hs", baseName);
            continue;
        }

        auto* thunk = (IMAGE_THUNK_DATA64*)(image.data() +
            (imp->OriginalFirstThunk ? imp->OriginalFirstThunk : imp->FirstThunk));
        auto* iat = (IMAGE_THUNK_DATA64*)(image.data() + imp->FirstThunk);
        for (; thunk->u1.AddressOfData; ++thunk, ++iat) {
            uintptr_t addr = 0;
            if (IMAGE_SNAP_BY_ORDINAL64(thunk->u1.Ordinal)) {
                WORD ord = (WORD)(thunk->u1.Ordinal & 0xFFFF);
                addr = ResolveRemoteExportInternal(hp, pid, remoteBase, nullptr, ord, true, 0);
                if (!addr) {
                    LogFmt(L"ordinal not found: %hs!%u", baseName, (unsigned)ord);
                }
            } else {
                auto* ib = (IMAGE_IMPORT_BY_NAME*)(image.data() + thunk->u1.AddressOfData);
                addr = ResolveRemoteExportInternal(hp, pid, remoteBase, (const char*)ib->Name, 0, false, 0);
                if (!addr) {
                    LogFmt(L"export not found: %hs!%hs", baseName, (const char*)ib->Name);
                }
            }
            iat->u1.Function = addr;
        }
    }
}

/* ---------- Hyperion thread map bypass (scan + RVA) ---------- */

struct ThreadNode {
    uintptr_t next;
    uintptr_t prev;
    DWORD     tid;
    DWORD     pad0;
    uint64_t  timeCreated;
    uintptr_t startAddress;
    uintptr_t arg;
};

static bool ValidateThreadNode(HANDLE hp, uintptr_t head, uintptr_t rbxDll, uintptr_t& outNext) {
    outNext = 0;
    if (head < 0x10000 || head > 0x7FFFFFFFFFFFULL) return false;
    MEMORY_BASIC_INFORMATION mbi{};
    if (!VirtualQueryEx(hp, (LPCVOID)head, &mbi, sizeof(mbi))) return false;
    if (mbi.State != MEM_COMMIT) return false;
    if (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) return false;

    ThreadNode n{};
    if (!ReadRemote(hp, head, &n, sizeof(n))) return false;
    if (n.tid < 4 || n.tid > 100000) return false;
    if (n.startAddress < rbxDll || n.startAddress > rbxDll + 0x20000000ULL) return false;
    outNext = n.next;
    return true;
}

static bool FindHyperionThreadMap(HANDLE hp, DWORD pid, uintptr_t& outMapAddr, uintptr_t& outHead) {
    uintptr_t rbxDll = GetRemoteModuleBase(pid, "RobloxPlayerBeta.dll");
    if (!rbxDll) { LogBoth(L"scan: RobloxPlayerBeta.dll base not found"); return false; }

    IMAGE_DOS_HEADER dos{};
    if (!ReadRemote(hp, rbxDll, &dos, sizeof(dos))) return false;
    IMAGE_NT_HEADERS64 nt{};
    if (!ReadRemote(hp, rbxDll + dos.e_lfanew, &nt, sizeof(nt))) return false;

    auto* sec = IMAGE_FIRST_SECTION(&nt);
    for (WORD i = 0; i < nt.FileHeader.NumberOfSections; i++, sec++) {
        char name[9]{};
        memcpy(name, sec->Name, 8);
        if (strcmp(name, ".data") != 0) continue;

        uintptr_t secStart = rbxDll + sec->VirtualAddress;
        size_t secSize = sec->Misc.VirtualSize ? sec->Misc.VirtualSize : sec->SizeOfRawData;
        if (secSize == 0 || secSize > 0x8000000) continue;

        std::vector<uint8_t> buf(secSize);
        if (!ReadRemote(hp, secStart, buf.data(), buf.size())) return false;

        for (size_t off = 0; off + 8 <= buf.size(); off += 8) {
            uint64_t val = 0;
            memcpy(&val, buf.data() + off, 8);
            if (val < 0x10000 || val > 0x7FFFFFFFFFFFULL) continue;

            uintptr_t next = 0;
            if (ValidateThreadNode(hp, (uintptr_t)val, rbxDll, next)) {
                outMapAddr = secStart + off;
                outHead = (uintptr_t)val;
                ThreadNode n{};
                ReadRemote(hp, outHead, &n, sizeof(n));
                LogFmt(L"scan: candidate map @ 0x%016llX head=0x%016llX tid0=%u start0=0x%016llX",
                       (unsigned long long)outMapAddr, (unsigned long long)outHead,
                       n.tid, (unsigned long long)n.startAddress);
                return true;
            }
        }
    }
    return false;
}

static bool InsertHyperionThreadMap(HANDLE hp, DWORD pid, DWORD tid, uintptr_t startAddr, uintptr_t mapRva) {
    uintptr_t rbxDll = GetRemoteModuleBase(pid, "RobloxPlayerBeta.dll");
    if (!rbxDll) { LogBoth(L"Hyperion bypass: RobloxPlayerBeta.dll base not found"); return false; }

    uintptr_t mapAddr = 0, head = 0;
    bool found = false;

    if (mapRva) {
        mapAddr = rbxDll + mapRva;
        if (ReadRemote(hp, mapAddr, &head, sizeof(head))) {
            uintptr_t next = 0;
            if (head == 0 || ValidateThreadNode(hp, head, rbxDll, next)) {
                LogFmt(L"Hyperion map via RVA 0x%llX -> head=0x%016llX",
                       (unsigned long long)mapRva, (unsigned long long)head);
                found = true;
            } else {
                LogFmt(L"Hyperion map via RVA 0x%llX -> head=0x%016llX (invalid, ignored)",
                       (unsigned long long)mapRva, (unsigned long long)head);
            }
        }
    }

    if (!found) {
        LogBoth(L"Hyperion bypass: scanning .data for map");
        if (FindHyperionThreadMap(hp, pid, mapAddr, head)) {
            found = true;
            LogFmt(L"Hyperion map via scan @ 0x%016llX -> head=0x%016llX",
                   (unsigned long long)mapAddr, (unsigned long long)head);
        }
    }

    if (!found) {
        LogBoth(L"Hyperion bypass: thread map not found (RVA wrong and scan failed)");
        return false;
    }

    uintptr_t node = (uintptr_t)VirtualAllocEx(hp, nullptr, 0x100, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!node) { LogBoth(L"Hyperion bypass: VirtualAllocEx node failed"); return false; }

    ThreadNode n{};
    n.next = head;
    n.prev = 0;
    n.tid = tid;
    n.timeCreated = GetTickCount64();
    n.startAddress = startAddr;

    if (!WriteRemote(hp, node, &n, sizeof(n))) { LogBoth(L"Hyperion bypass: write node failed"); return false; }
    if (head) {
        uintptr_t prevField = head + offsetof(ThreadNode, prev);
        WriteRemote(hp, prevField, &node, sizeof(node));
    }
    if (!WriteRemote(hp, mapAddr, &node, sizeof(node))) { LogBoth(L"Hyperion bypass: write map head failed"); return false; }

    LogFmt(L"Hyperion bypass: node @ 0x%016llX inserted (tid=%u, head=0x%016llX, mapAddr=0x%016llX)",
           (unsigned long long)node, tid, (unsigned long long)head, (unsigned long long)mapAddr);
    return true;
}

using PFN_NtCreateThreadEx = NTSTATUS(NTAPI*)(
    PHANDLE, ACCESS_MASK, PVOID, HANDLE, PVOID, PVOID,
    ULONG, SIZE_T, SIZE_T, SIZE_T, PVOID);

using PFN_RtlCreateUserThread = LONG(NTAPI*)(
    HANDLE, PVOID, BOOLEAN, ULONG, PSIZE_T, PSIZE_T,
    PVOID, PVOID, PHANDLE, PVOID);

static HANDLE CreateSuspendedRemoteThread(HANDLE hp, void* start, void* param, DWORD& outTid) {
    outTid = 0;

    auto ntCreate = (PFN_NtCreateThreadEx)GetProcAddress(
        GetModuleHandleW(L"ntdll.dll"), "NtCreateThreadEx");
    if (ntCreate) {
        HANDLE th = nullptr;
        NTSTATUS st = ntCreate(&th, THREAD_ALL_ACCESS, nullptr, hp, start, param,
                               THREAD_CREATE_FLAGS_CREATE_SUSPENDED, 0, 0, 0, nullptr);
        LogFmt(L"NtCreateThreadEx(suspended) status=0x%08X", (unsigned)st);
        if (st >= 0 && th) {
            outTid = GetThreadId(th);
            return th;
        }
    }

    auto rtlCreate = (PFN_RtlCreateUserThread)GetProcAddress(
        GetModuleHandleW(L"ntdll.dll"), "RtlCreateUserThread");
    if (rtlCreate) {
        HANDLE th = nullptr;
        LONG st = rtlCreate(hp, nullptr, TRUE, 0, nullptr, nullptr, start, param, &th, nullptr);
        LogFmt(L"RtlCreateUserThread(suspended) status=0x%08X", (unsigned)st);
        if (st >= 0 && th) {
            outTid = GetThreadId(th);
            return th;
        }
    }

    return nullptr;
}

static void* WriteStub(HANDLE hp, DWORD entryRva) {
    uint8_t stub[] = {
        0x48, 0x89, 0xC8, 0x48, 0xC7, 0xC2, 0x01, 0x00, 0x00, 0x00, 0x4D, 0x31, 0xC0,
        0x48, 0x05, 0, 0, 0, 0, 0x48, 0x83, 0xEC, 0x28, 0xFF, 0xD0, 0x48, 0x83, 0xC4, 0x28, 0xC3
    };
    memcpy(stub + 14, &entryRva, 4);
    void* m = VirtualAllocEx(hp, nullptr, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!m) return nullptr;
    SIZE_T w = 0;
    WriteProcessMemory(hp, m, stub, sizeof(stub), &w);
    DWORD old = 0;
    VirtualProtectEx(hp, m, 0x1000, PAGE_EXECUTE_READ, &old);
    return m;
}

static void* WriteStubForExport(HANDLE hp, DWORD exportRva) {
    uint8_t stub[] = {
        0x48, 0x89, 0xC8,
        0x48, 0x05, 0, 0, 0, 0,
        0x48, 0x83, 0xEC, 0x28,
        0xFF, 0xD0,
        0x48, 0x83, 0xC4, 0x28,
        0xC3
    };
    memcpy(stub + 5, &exportRva, 4);
    void* m = VirtualAllocEx(hp, nullptr, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!m) return nullptr;
    SIZE_T w = 0;
    WriteProcessMemory(hp, m, stub, sizeof(stub), &w);
    DWORD old = 0;
    VirtualProtectEx(hp, m, 0x1000, PAGE_EXECUTE_READ, &old);
    return m;
}

static DWORD GetExportRva(const std::vector<uint8_t>& image, IMAGE_NT_HEADERS64* nt, const char* name) {
    auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    if (!dir.VirtualAddress || !dir.Size) return 0;
    auto* exp = (IMAGE_EXPORT_DIRECTORY*)(image.data() + dir.VirtualAddress);
    auto* names = (DWORD*)(image.data() + exp->AddressOfNames);
    auto* ordinals = (WORD*)(image.data() + exp->AddressOfNameOrdinals);
    auto* funcs = (DWORD*)(image.data() + exp->AddressOfFunctions);
    for (DWORD i = 0; i < exp->NumberOfNames; i++) {
        const char* n = (const char*)(image.data() + names[i]);
        if (strcmp(n, name) == 0) {
            WORD ord = ordinals[i];
            return funcs[ord];
        }
    }
    return 0;
}

static bool RunStubWithHyperionBypass(HANDLE hp, DWORD pid, void* stub, void* param,
                                      uintptr_t mapRva, const wchar_t* label) {
    DWORD tid = 0;
    HANDLE th = CreateSuspendedRemoteThread(hp, stub, param, tid);
    if (!th) { LogFmt(L"%ls: suspended thread creation failed", label); return false; }

    LogFmt(L"%ls: suspended tid=%u — patching Hyperion map", label, tid);
    InsertHyperionThreadMap(hp, pid, tid, (uintptr_t)stub, mapRva);

    ResumeThread(th);
    WaitForSingleObject(th, 2500);
    DWORD ec = 0;
    GetExitCodeThread(th, &ec);
    CloseHandle(th);

    LogFmt(L"%ls: resumed, exit=0x%08X", label, ec);
    return ec != 0xC000071C && ec != 0xC0000005 && ec != 0xC0000409;
}

static bool RunDllMainRemote(HANDLE hp, DWORD pid, void* base, DWORD entryRva, DWORD initDllRva, uintptr_t mapRva) {
    void* stub = WriteStub(hp, entryRva);
    if (!stub) { LogBoth(L"stub alloc failed"); return false; }
    if (RunStubWithHyperionBypass(hp, pid, stub, base, mapRva, L"entry")) return true;

    if (initDllRva) {
        void* stub2 = WriteStubForExport(hp, initDllRva);
        if (stub2) {
            LogBoth(L"trying InitDll export directly (Hyperion bypass)");
            if (RunStubWithHyperionBypass(hp, pid, stub2, base, mapRva, L"InitDll")) return true;
        } else {
            LogBoth(L"InitDll stub alloc failed");
        }
    } else {
        LogBoth(L"no InitDll export — skipping direct call");
    }
    return false;
}

/* ---------- fetch HyperionThreadMapRva da offsets.json ---------- */

static std::string FetchString(const std::string& url) {
    HINTERNET net = InternetOpenA("launcher", INTERNET_OPEN_TYPE_PRECONFIG, nullptr, nullptr, 0);
    if (!net) return {};
    HINTERNET req = InternetOpenUrlA(net, url.c_str(), nullptr, 0, INTERNET_FLAG_RELOAD, 0);
    if (!req) { InternetCloseHandle(net); return {}; }
    std::string out;
    char buf[4096];
    DWORD read = 0;
    while (InternetReadFile(req, buf, sizeof(buf), &read) && read) out.append(buf, read);
    InternetCloseHandle(req);
    InternetCloseHandle(net);
    return out;
}

static std::string GetJsonField(const std::string& json, const char* key) {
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

static uintptr_t ParseHexStr(const std::string& s) {
    if (s.empty()) return 0;
    return static_cast<uintptr_t>(std::strtoull(s.c_str(), nullptr, 16));
}

static uintptr_t FetchHyperionMapRva() {
    const std::string url =
        "https://raw.githubusercontent.com/cacloemanuele-lang/executor-idk-name/refs/heads/main/offsets/offsets.json";
    std::string body = FetchString(url);
    if (body.empty()) return 0;
    return ParseHexStr(GetJsonField(body, "HyperionThreadMapRva"));
}

static bool MapDll(DWORD pid, const std::wstring& path) {
    wchar_t lp[MAX_PATH];
    GetTempPathW(MAX_PATH, lp);
    lstrcatW(lp, L"tracker_inject_log.txt");
    DeleteFileW(lp);
    LogBoth(L"Map start");

    HANDLE hp = OpenProcess(
        PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION | PROCESS_VM_WRITE |
            PROCESS_VM_READ | PROCESS_QUERY_INFORMATION | PROCESS_SUSPEND_RESUME,
        FALSE, pid);
    if (!hp) {
        LogFmt(L"OpenProcess err=%u", GetLastError());
        return false;
    }

    auto bytes = ReadFileBytes(path.c_str());
    if (bytes.size() < sizeof(IMAGE_DOS_HEADER)) {
        LogBoth(L"DLL read fail");
        CloseHandle(hp);
        return false;
    }

    auto* dos = (IMAGE_DOS_HEADER*)bytes.data();
    auto* nt = (IMAGE_NT_HEADERS64*)(bytes.data() + dos->e_lfanew);
    DWORD imageSize = nt->OptionalHeader.SizeOfImage;
    DWORD entry = nt->OptionalHeader.AddressOfEntryPoint;

    auto& tls = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_TLS];
    if (tls.VirtualAddress && tls.Size) {
        LogBoth(L"TLS directory present — manual map may crash CRT startup");
    } else {
        LogBoth(L"no TLS directory");
    }

    void* remote = VirtualAllocEx(hp, nullptr, imageSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!remote) {
        LogBoth(L"VirtualAllocEx fail");
        CloseHandle(hp);
        return false;
    }
    LogFmt(L"Remote @ 0x%016llX size=0x%X entry=0x%X",
           (unsigned long long)(uintptr_t)remote, imageSize, entry);

    std::vector<uint8_t> mapped(imageSize, 0);
    DWORD hc = nt->OptionalHeader.SizeOfHeaders;
    if (hc > bytes.size()) hc = (DWORD)bytes.size();
    memcpy(mapped.data(), bytes.data(), hc);
    auto* sec = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; i++, sec++) {
        if (sec->SizeOfRawData && sec->PointerToRawData + sec->SizeOfRawData <= bytes.size() &&
            sec->VirtualAddress + sec->SizeOfRawData <= imageSize)
            memcpy(mapped.data() + sec->VirtualAddress, bytes.data() + sec->PointerToRawData, sec->SizeOfRawData);
    }
    ApplyRelocs(mapped, nt, (uintptr_t)remote);
    ResolveImportsRemote(mapped, nt, hp, pid);

    DWORD initDllRva = GetExportRva(mapped, nt, "InitDll");
    if (initDllRva) {
        LogFmt(L"InitDll export RVA=0x%X", initDllRva);
    } else {
        LogBoth(L"InitDll export not found");
    }

    SIZE_T wr = 0;
    if (!WriteProcessMemory(hp, remote, mapped.data(), mapped.size(), &wr) || wr != mapped.size()) {
        LogBoth(L"WPM fail");
        VirtualFreeEx(hp, remote, 0, MEM_RELEASE);
        CloseHandle(hp);
        return false;
    }

    sec = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; i++, sec++) {
        DWORD prot = PAGE_READONLY;
        bool x = !!(sec->Characteristics & IMAGE_SCN_MEM_EXECUTE);
        bool w = !!(sec->Characteristics & IMAGE_SCN_MEM_WRITE);
        if (x && w) prot = PAGE_EXECUTE_READWRITE;
        else if (x) prot = PAGE_EXECUTE_READ;
        else if (w) prot = PAGE_READWRITE;
        DWORD old = 0;
        VirtualProtectEx(hp, (uint8_t*)remote + sec->VirtualAddress,
                         sec->Misc.VirtualSize ? sec->Misc.VirtualSize : sec->SizeOfRawData, prot, &old);
    }

    LogBoth(L"Image written — DllMain");
    uintptr_t mapRva = FetchHyperionMapRva();
    LogFmt(L"HyperionThreadMapRva from offsets.json = 0x%llX", (unsigned long long)mapRva);
    bool ok = RunDllMainRemote(hp, pid, remote, entry, initDllRva, mapRva);
    CloseHandle(hp);
    return ok;
}

static std::vector<BYTE> LoadRes(int id) {
    HRSRC r = FindResourceW(g_hInst, MAKEINTRESOURCEW(id), RT_RCDATA);
    if (!r) return {};
    DWORD n = SizeofResource(g_hInst, r);
    HGLOBAL g = LoadResource(g_hInst, r);
    if (!g) return {};
    auto* p = (const BYTE*)LockResource(g);
    if (!p) return {};
    return { p, p + n };
}
static bool WriteBytes(const std::wstring& path, const std::vector<BYTE>& b) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD w = 0;
    WriteFile(h, b.data(), (DWORD)b.size(), &w, nullptr);
    CloseHandle(h);
    return true;
}
static std::wstring ExtractDll() {
    wchar_t tmp[MAX_PATH];
    GetTempPathW(MAX_PATH, tmp);
    std::wstring root = std::wstring(tmp) + L"tracker-workspace\\";
    CreateDirectoryW(root.c_str(), nullptr);
    std::wstring dll = root + L"executor.dll";
    auto res = LoadRes(200);
    if (!res.empty()) WriteBytes(dll, res);
    if (GetFileAttributesW(dll.c_str()) == INVALID_FILE_ATTRIBUTES) {
        wchar_t exe[MAX_PATH]{};
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        std::wstring dir(exe);
        auto s = dir.find_last_of(L"\\/");
        if (s != std::wstring::npos) dir.resize(s + 1);
        for (auto* n : { L"executor.dll", L"tracker.dll" }) {
            auto side = dir + n;
            if (GetFileAttributesW(side.c_str()) != INVALID_FILE_ATTRIBUTES) return side;
        }
    }
    return dll;
}

static const wchar_t* kPipeName = L"\\\\.\\pipe\\TrackerWorkspace";

static HANDLE OpenPipe(DWORD waitMs = 2000) {
    DWORD start = GetTickCount();
    for (;;) {
        HANDLE h = CreateFileW(kPipeName, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            DWORD mode = PIPE_READMODE_BYTE;
            SetNamedPipeHandleState(h, &mode, nullptr, nullptr);
            return h;
        }
        if (GetLastError() != ERROR_PIPE_BUSY) {
            if (GetTickCount() - start >= waitMs) return INVALID_HANDLE_VALUE;
            Sleep(50);
            continue;
        }
        if (!WaitNamedPipeW(kPipeName, 200)) {
            if (GetTickCount() - start >= waitMs) return INVALID_HANDLE_VALUE;
        }
    }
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
static bool PingBridge() {
    HANDLE h = OpenPipe(300);
    if (h == INVALID_HANDLE_VALUE) return false;
    bool ok = WriteExact(h, "PING", 4);
    char resp[4]{};
    if (ok) ok = ReadExact(h, resp, 4) && memcmp(resp, "PONG", 4) == 0;
    if (ok) {
        int32_t place = 0;
        ReadExact(h, &place, 4);
    }
    CloseHandle(h);
    return ok;
}
static bool PostScript(const std::string& script) {
    HANDLE h = OpenPipe(2000);
    if (h == INVALID_HANDLE_VALUE) return false;
    if (!WriteExact(h, "EXEC", 4)) { CloseHandle(h); return false; }
    uint32_t len = (uint32_t)script.size();
    if (!WriteExact(h, &len, 4)) { CloseHandle(h); return false; }
    if (len && !WriteExact(h, script.data(), len)) { CloseHandle(h); return false; }
    char tag[4]{};
    if (!ReadExact(h, tag, 4)) { CloseHandle(h); return false; }
    uint32_t ol = 0;
    ReadExact(h, &ol, 4);
    if (ol > 0 && ol < 4 * 1024 * 1024) {
        std::string msg(ol, '\0');
        ReadExact(h, msg.data(), ol);
        std::wstring w;
        for (unsigned char c : msg) {
            if (c == '\n') break;
            if (c >= 32 && c < 127) w.push_back((wchar_t)c);
        }
        if (!w.empty()) UILog(w.c_str());
    }
    CloseHandle(h);
    return memcmp(tag, "OKAY", 4) == 0 || memcmp(tag, "ERR!", 4) == 0;
}

static void AttachWorker() {
    UIStatus(L"Attaching...");
    UILog(L"--- Attach ---");
    DWORD pid = FindProcess(L"RobloxPlayerBeta.exe");
    if (!pid) {
        UIStatus(L"Roblox not found");
        UILog(L"Start Roblox and join a place");
        UIPill(L"Not attached", 0);
        PostMessageW(g_hwnd, WM_DONE, 0, 0);
        return;
    }
    LogFmt(L"PID %u", pid);
    if (PingBridge()) {
        g_attached = true;
        UIStatus(L"Already attached");
        UIPill(L"Attached", 1);
        UILog(L"Pipe up");
        PostMessageW(g_hwnd, WM_DONE, 1, 0);
        return;
    }
    if (g_dllPath.empty() || GetFileAttributesW(g_dllPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
        UIStatus(L"executor.dll missing");
        UILog(L"Place executor.dll next to TrackerWorkspace.exe");
        UIPill(L"Not attached", 0);
        PostMessageW(g_hwnd, WM_DONE, 0, 0);
        return;
    }
    LogFmt(L"DLL %ls", g_dllPath.c_str());
    if (!MapDll(pid, g_dllPath)) {
        UIStatus(L"Inject failed");
        UIPill(L"Not attached", 0);
        PostMessageW(g_hwnd, WM_DONE, 0, 0);
        return;
    }
    UIStatus(L"Waiting for pipe...");
    bool ready = false;
    for (int i = 0; i < 80 && !ready; i++) {
        if (PingBridge()) ready = true;
        else Sleep(100);
    }
    if (!ready) {
        UIStatus(L"Pipe not responding");
        UILog(L"DllMain blocked by Hyperion (no hijack — Roblox stays up)");
        UIPill(L"Not attached", 0);
        PostMessageW(g_hwnd, WM_DONE, 0, 0);
        return;
    }
    g_attached = true;
    UIStatus(L"Attached");
    UIPill(L"Attached", 1);
    UILog(L"Pipe online");
    PostMessageW(g_hwnd, WM_DONE, 1, 0);
}

/* ---------- GUI ---------- */

static void FillRoundRect(HDC hdc, RECT rc, int r, HBRUSH br) {
    HBRUSH old = (HBRUSH)SelectObject(hdc, br);
    HPEN pen = CreatePen(PS_SOLID, 1, C_BORDER);
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, r, r);
    SelectObject(hdc, oldPen);
    SelectObject(hdc, old);
    DeleteObject(pen);
}

static void ApplyTheme(int t) {
    g_theme = t;
    if (t == 1) {
        C_ACCENT = RGB(232, 121, 249);
        C_ACC2   = RGB(240, 171, 252);
    } else if (t == 2) {
        C_ACCENT = RGB(56, 189, 248);
        C_ACC2   = RGB(125, 211, 252);
    } else {
        C_ACCENT = RGB(167, 139, 250);
        C_ACC2   = RGB(196, 181, 253);
    }
    if (g_brAccent) { DeleteObject(g_brAccent); g_brAccent = CreateSolidBrush(C_ACCENT); }
    if (g_hwnd) {
        InvalidateRect(g_hwnd, nullptr, TRUE);
        if (g_btnAttach) InvalidateRect(g_btnAttach, nullptr, TRUE);
        if (g_btnExec) InvalidateRect(g_btnExec, nullptr, TRUE);
        if (g_btnNavEditor) InvalidateRect(g_btnNavEditor, nullptr, TRUE);
        if (g_btnNavConsole) InvalidateRect(g_btnNavConsole, nullptr, TRUE);
        if (g_btnNavTheme) InvalidateRect(g_btnNavTheme, nullptr, TRUE);
        if (g_btnThemeNight) InvalidateRect(g_btnThemeNight, nullptr, TRUE);
        if (g_btnThemeViolet) InvalidateRect(g_btnThemeViolet, nullptr, TRUE);
        if (g_btnThemeOcean) InvalidateRect(g_btnThemeOcean, nullptr, TRUE);
    }
}

static void DrawOwnerButton(DRAWITEMSTRUCT* dis, bool primary, bool nav, bool navActive, bool themeCard, bool themeActive) {
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;
    bool disabled = (dis->itemState & ODS_DISABLED) != 0;
    bool pressed = (dis->itemState & ODS_SELECTED) != 0;

    COLORREF bg, fg, border;
    if (themeCard) {
        bg = themeActive ? RGB(30, 24, 52) : C_BTN;
        fg = C_TEXT;
        border = themeActive ? C_ACCENT : C_BORDER;
    } else if (nav) {
        bg = navActive ? RGB(30, 24, 52) : C_SIDE;
        fg = navActive ? C_ACC2 : C_MUTED;
        border = navActive ? RGB(60, 48, 100) : C_SIDE;
    } else if (primary) {
        bg = disabled ? RGB(60, 50, 90) : (pressed ? C_ACC2 : C_ACCENT);
        fg = C_ONACC;
        border = bg;
    } else {
        bg = disabled ? RGB(20, 16, 30) : (pressed ? RGB(36, 30, 55) : C_BTN);
        fg = disabled ? RGB(80, 70, 100) : C_TEXT;
        border = C_BORDER;
    }

    HBRUSH br = CreateSolidBrush(bg);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HBRUSH oldBr = (HBRUSH)SelectObject(hdc, br);
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    int rad = themeCard ? 12 : (nav ? 10 : 8);
    RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, rad, rad);
    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);
    DeleteObject(br);
    DeleteObject(pen);

    if (themeCard) {
        int id = (int)dis->CtlID;
        COLORREF sw = C_ACCENT;
        if (id == ID_THEME_VIOLET) sw = RGB(232, 121, 249);
        else if (id == ID_THEME_OCEAN) sw = RGB(56, 189, 248);
        else sw = RGB(167, 139, 250);
        int cx = (rc.left + rc.right) / 2;
        int cy = rc.top + 28;
        HBRUSH sbr = CreateSolidBrush(sw);
        HPEN spen = CreatePen(PS_SOLID, 2, RGB(255, 255, 255));
        SelectObject(hdc, sbr);
        SelectObject(hdc, spen);
        Ellipse(hdc, cx - 14, cy - 14, cx + 14, cy + 14);
        DeleteObject(sbr);
        DeleteObject(spen);

        wchar_t text[64]{};
        GetWindowTextW(dis->hwndItem, text, 64);
        RECT tr = rc;
        tr.top = cy + 20;
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, fg);
        HFONT oldF = (HFONT)SelectObject(hdc, themeActive ? g_fontBold : g_font);
        DrawTextW(hdc, text, -1, &tr, DT_CENTER | DT_TOP | DT_SINGLELINE);
        SelectObject(hdc, oldF);
        return;
    }

    wchar_t text[64]{};
    GetWindowTextW(dis->hwndItem, text, 64);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, fg);
    HFONT font = (primary || navActive) ? g_fontBold : g_font;
    HFONT oldF = (HFONT)SelectObject(hdc, font);
    DrawTextW(hdc, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, oldF);
}

static void Layout(HWND hwnd) {
    RECT rc{};
    GetClientRect(hwnd, &rc);
    int W = rc.right, H = rc.bottom;
    if (W < 200 || H < 200) return;

    const int side = 196;
    const int top = 54;
    const int bot = 30;

    MoveWindow(g_lblBrand, 18, 15, 280, 24, TRUE);
    MoveWindow(g_btnAttach, W - 348, 11, 104, 32, TRUE);
    MoveWindow(g_btnExec, W - 236, 11, 104, 32, TRUE);
    MoveWindow(g_pill, W - 120, 14, 104, 26, TRUE);

    MoveWindow(g_lblSide, 18, top + 10, side - 36, 18, TRUE);
    MoveWindow(g_btnNavEditor, 14, top + 36, side - 28, 36, TRUE);
    MoveWindow(g_btnNavConsole, 14, top + 78, side - 28, 36, TRUE);
    MoveWindow(g_btnNavTheme, 14, top + 120, side - 28, 36, TRUE);
    MoveWindow(g_lblFolder, 18, H - bot - 36, side - 36, 20, TRUE);

    int contentH = H - top - bot;
    int mainX = side;
    int mainW = W - side;

    auto showTheme = [&](bool on) {
        int cmd = on ? SW_SHOW : SW_HIDE;
        if (g_lblThemeTitle) ShowWindow(g_lblThemeTitle, cmd);
        if (g_lblThemeDesc) ShowWindow(g_lblThemeDesc, cmd);
        if (g_btnThemeNight) ShowWindow(g_btnThemeNight, cmd);
        if (g_btnThemeViolet) ShowWindow(g_btnThemeViolet, cmd);
        if (g_btnThemeOcean) ShowWindow(g_btnThemeOcean, cmd);
        if (g_lblThemeHint) ShowWindow(g_lblThemeHint, cmd);
    };

    if (g_view == 0) {
        int edH = (contentH * 2) / 3;
        if (edH < 120) edH = contentH - 100;
        MoveWindow(g_editor, mainX, top, mainW, edH, TRUE);
        MoveWindow(g_log, mainX, top + edH, mainW, contentH - edH, TRUE);
        ShowWindow(g_editor, SW_SHOW);
        ShowWindow(g_log, SW_SHOW);
        showTheme(false);
    } else if (g_view == 1) {
        MoveWindow(g_editor, mainX, top, mainW, 1, TRUE);
        MoveWindow(g_log, mainX, top, mainW, contentH, TRUE);
        ShowWindow(g_editor, SW_HIDE);
        ShowWindow(g_log, SW_SHOW);
        showTheme(false);
    } else {
        MoveWindow(g_editor, mainX, top, mainW, 1, TRUE);
        MoveWindow(g_log, mainX, top, mainW, 1, TRUE);
        ShowWindow(g_editor, SW_HIDE);
        ShowWindow(g_log, SW_HIDE);
        showTheme(true);
        int tx = mainX + 36;
        int ty = top + 28;
        MoveWindow(g_lblThemeTitle, tx, ty, 420, 28, TRUE);
        MoveWindow(g_lblThemeDesc, tx, ty + 34, 480, 40, TRUE);
        int cardY = ty + 90;
        int cardW = 120, cardH = 110, gap = 16;
        MoveWindow(g_btnThemeNight, tx, cardY, cardW, cardH, TRUE);
        MoveWindow(g_btnThemeViolet, tx + cardW + gap, cardY, cardW, cardH, TRUE);
        MoveWindow(g_btnThemeOcean, tx + 2 * (cardW + gap), cardY, cardW, cardH, TRUE);
        MoveWindow(g_lblThemeHint, tx, cardY + cardH + 18, 480, 24, TRUE);
    }

    MoveWindow(g_status, 16, H - 24, W - 32, 18, TRUE);

    HWND all[] = { g_lblBrand, g_btnAttach, g_btnExec, g_pill, g_lblSide,
                   g_btnNavEditor, g_btnNavConsole, g_btnNavTheme, g_lblFolder,
                   g_status };
    for (HWND k : all)
        if (k) ShowWindow(k, SW_SHOW);

    InvalidateRect(hwnd, nullptr, TRUE);
    HWND inv[] = { g_btnNavEditor, g_btnNavConsole, g_btnNavTheme, g_btnAttach, g_btnExec,
                   g_btnThemeNight, g_btnThemeViolet, g_btnThemeOcean };
    for (HWND k : inv)
        if (k) InvalidateRect(k, nullptr, TRUE);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        g_brBg = CreateSolidBrush(C_BG);
        g_brEdit = CreateSolidBrush(C_EDIT);
        g_brSide = CreateSolidBrush(C_SIDE);
        g_brPanel = CreateSolidBrush(C_PANEL);
        g_brAccent = CreateSolidBrush(C_ACCENT);
        g_brBtn = CreateSolidBrush(C_BTN);

        g_font = CreateFontW(15, 0, 0, 0, FW_MEDIUM, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        g_fontBold = CreateFontW(15, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        g_fontMono = CreateFontW(14, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, FIXED_PITCH, L"Consolas");
        g_fontSmall = CreateFontW(12, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");

        auto mkStatic = [&](const wchar_t* text) {
            HWND h = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE | SS_LEFT,
                                     0, 0, 80, 20, hwnd, nullptr, g_hInst, nullptr);
            SendMessageW(h, WM_SETFONT, (WPARAM)g_font, TRUE);
            return h;
        };
        auto mkBtn = [&](const wchar_t* text, int id) {
            HWND h = CreateWindowExW(0, L"BUTTON", text,
                                     WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                     0, 0, 80, 28, hwnd, (HMENU)(INT_PTR)id, g_hInst, nullptr);
            return h;
        };

        g_lblBrand = mkStatic(L"Tracker Workspace");
        SendMessageW(g_lblBrand, WM_SETFONT, (WPARAM)g_fontBold, TRUE);
        g_btnAttach = mkBtn(L"Attach", ID_ATTACH);
        g_btnExec = mkBtn(L"Execute", ID_EXEC);
        EnableWindow(g_btnExec, FALSE);
        g_pill = mkStatic(L"Not attached");
        SendMessageW(g_pill, WM_SETFONT, (WPARAM)g_fontSmall, TRUE);
        g_lblSide = mkStatic(L"WORKSPACE");
        SendMessageW(g_lblSide, WM_SETFONT, (WPARAM)g_fontSmall, TRUE);
        g_btnNavEditor = mkBtn(L"  Editor", ID_NAV_EDITOR);
        g_btnNavConsole = mkBtn(L"  Console", ID_NAV_CONSOLE);
        g_btnNavTheme = mkBtn(L"  Theme", ID_NAV_THEME);
        g_lblFolder = mkStatic(L"Local project");
        SendMessageW(g_lblFolder, WM_SETFONT, (WPARAM)g_fontSmall, TRUE);

        g_lblThemeTitle = mkStatic(L"Color accents");
        SendMessageW(g_lblThemeTitle, WM_SETFONT, (WPARAM)g_fontBold, TRUE);
        g_lblThemeDesc = mkStatic(L"Three palettes from the Tracker preview. Accent only — layout stays locked.");
        SendMessageW(g_lblThemeDesc, WM_SETFONT, (WPARAM)g_font, TRUE);
        g_btnThemeNight = mkBtn(L"Night", ID_THEME_NIGHT);
        g_btnThemeViolet = mkBtn(L"Violet", ID_THEME_VIOLET);
        g_btnThemeOcean = mkBtn(L"Ocean", ID_THEME_OCEAN);
        g_lblThemeHint = mkStatic(L"Click a card to switch. Night is the default.");
        SendMessageW(g_lblThemeHint, WM_SETFONT, (WPARAM)g_fontSmall, TRUE);
        ShowWindow(g_lblThemeTitle, SW_HIDE);
        ShowWindow(g_lblThemeDesc, SW_HIDE);
        ShowWindow(g_btnThemeNight, SW_HIDE);
        ShowWindow(g_btnThemeViolet, SW_HIDE);
        ShowWindow(g_btnThemeOcean, SW_HIDE);
        ShowWindow(g_lblThemeHint, SW_HIDE);

        g_editor = CreateWindowExW(0, L"EDIT",
            L"-- Tracker / Workspace\r\n-- Demo file — Attach Roblox, then Execute\r\n\r\n"
            L"local project = {\r\n  name  = \"Tracker UI\",\r\n  theme = \"Night\",\r\n  mode  = \"preview\"\r\n}\r\n\r\n"
            L"print(\"Hello from Tracker\")\r\n",
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN,
            0, 0, 100, 100, hwnd, nullptr, g_hInst, nullptr);
        SendMessageW(g_editor, WM_SETFONT, (WPARAM)g_fontMono, TRUE);

        g_log = CreateWindowExW(0, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY,
            0, 0, 100, 100, hwnd, nullptr, g_hInst, nullptr);
        SendMessageW(g_log, WM_SETFONT, (WPARAM)g_fontMono, TRUE);

        g_status = mkStatic(L"Ready");
        SendMessageW(g_status, WM_SETFONT, (WPARAM)g_fontSmall, TRUE);

        Layout(hwnd);
        UILog(L"[ok] Tracker Workspace ready");
        UILog(L"[info] 1) Start Roblox and join a place");
        UILog(L"[info] 2) Attach   3) Execute");
        if (!g_dllPath.empty()) UILog((L"[info] DLL " + g_dllPath).c_str());
        return 0;
    }
    case WM_SIZE:
        Layout(hwnd);
        return 0;
    case WM_DRAWITEM: {
        auto* dis = (DRAWITEMSTRUCT*)lp;
        if (dis->CtlType != ODT_BUTTON) break;
        int id = (int)dis->CtlID;
        bool nav = (id == ID_NAV_EDITOR || id == ID_NAV_CONSOLE || id == ID_NAV_THEME);
        bool navActive = (id == ID_NAV_EDITOR && g_view == 0) ||
                         (id == ID_NAV_CONSOLE && g_view == 1) ||
                         (id == ID_NAV_THEME && g_view == 2);
        bool themeCard = (id == ID_THEME_NIGHT || id == ID_THEME_VIOLET || id == ID_THEME_OCEAN);
        bool themeActive = (id == ID_THEME_NIGHT && g_theme == 0) ||
                           (id == ID_THEME_VIOLET && g_theme == 1) ||
                           (id == ID_THEME_OCEAN && g_theme == 2);
        if (id == ID_ATTACH) {
            DrawOwnerButton(dis, true, false, false, false, false);
        } else if (id == ID_EXEC) {
            DrawOwnerButton(dis, false, false, false, false, false);
        } else if (themeCard) {
            DrawOwnerButton(dis, false, false, false, true, themeActive);
        } else {
            DrawOwnerButton(dis, false, nav, navActive, false, false);
        }
        return TRUE;
    }
    case WM_LOG: {
        wchar_t* s = (wchar_t*)lp;
        if (s && g_log) {
            if (!wcsstr(s, L"[theme]") && !wcsstr(s, L"[Theme]")) {
                int n = GetWindowTextLengthW(g_log);
                SendMessageW(g_log, EM_SETSEL, n, n);
                std::wstring line = s;
                line += L"\r\n";
                SendMessageW(g_log, EM_REPLACESEL, 0, (LPARAM)line.c_str());
            }
        }
        if (s) LocalFree(s);
        return 0;
    }
    case WM_STATUS: {
        wchar_t* s = (wchar_t*)lp;
        if (s && g_status) SetWindowTextW(g_status, s);
        if (s) LocalFree(s);
        return 0;
    }
    case WM_PILL: {
        wchar_t* s = (wchar_t*)lp;
        g_pillOk = (int)wp;
        if (s && g_pill) SetWindowTextW(g_pill, s);
        if (s) LocalFree(s);
        InvalidateRect(g_pill, nullptr, TRUE);
        return 0;
    }
    case WM_DONE:
        g_busy = false;
        EnableWindow(g_btnAttach, TRUE);
        if (wp) EnableWindow(g_btnExec, TRUE);
        InvalidateRect(g_btnAttach, nullptr, TRUE);
        InvalidateRect(g_btnExec, nullptr, TRUE);
        return 0;
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == ID_NAV_EDITOR) { g_view = 0; Layout(hwnd); UIStatus(L"Editor"); return 0; }
        if (id == ID_NAV_CONSOLE) { g_view = 1; Layout(hwnd); UIStatus(L"Console"); return 0; }
        if (id == ID_NAV_THEME) { g_view = 2; Layout(hwnd); UIStatus(L"Theme"); return 0; }
        if (id == ID_THEME_NIGHT) { ApplyTheme(0); UIStatus(L"Theme · Night"); return 0; }
        if (id == ID_THEME_VIOLET) { ApplyTheme(1); UIStatus(L"Theme · Violet"); return 0; }
        if (id == ID_THEME_OCEAN) { ApplyTheme(2); UIStatus(L"Theme · Ocean"); return 0; }
        if (id == ID_ATTACH) {
            if (g_busy.exchange(true)) return 0;
            EnableWindow(g_btnAttach, FALSE);
            InvalidateRect(g_btnAttach, nullptr, TRUE);
            std::thread([] { AttachWorker(); }).detach();
            return 0;
        }
        if (id == ID_EXEC) {
            if (!g_attached && !PingBridge()) {
                UILog(L"[err] Attach first");
                return 0;
            }
            int n = GetWindowTextLengthW(g_editor);
            std::wstring w(n + 1, 0);
            GetWindowTextW(g_editor, &w[0], n + 1);
            w.resize(n);
            std::string script;
            script.reserve(w.size());
            for (wchar_t c : w) {
                if (c == L'\r') continue;
                script.push_back(c < 128 ? (char)c : '?');
            }
            UILog(L"[info] Execute...");
            bool ok = PostScript(script);
            UILog(ok ? L"[ok] Script sent" : L"[err] Execute failed (pipe?)");
            UIStatus(ok ? L"Executed" : L"Execute failed");
            return 0;
        }
        break;
    }
    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wp;
        HWND ctrl = (HWND)lp;
        SetBkMode(hdc, TRANSPARENT);
        if (ctrl == g_pill && g_pillOk) SetTextColor(hdc, C_OK);
        else if (ctrl == g_lblSide || ctrl == g_lblFolder || ctrl == g_status ||
                 ctrl == g_lblThemeDesc || ctrl == g_lblThemeHint) SetTextColor(hdc, C_MUTED);
        else SetTextColor(hdc, C_TEXT);
        POINT pt{};
        MapWindowPoints(ctrl, hwnd, &pt, 1);
        if (pt.x < 196) return (LRESULT)g_brSide;
        return (LRESULT)g_brBg;
    }
    case WM_CTLCOLOREDIT: {
        HDC hdc = (HDC)wp;
        SetTextColor(hdc, C_TEXT);
        SetBkColor(hdc, C_EDIT);
        return (LRESULT)g_brEdit;
    }
    case WM_ERASEBKGND: {
        HDC hdc = (HDC)wp;
        RECT rc;
        GetClientRect(hwnd, &rc);
        FillRect(hdc, &rc, g_brBg);
        RECT side{ 0, 54, 196, rc.bottom - 30 };
        FillRect(hdc, &side, g_brSide);
        RECT top{ 0, 0, rc.right, 54 };
        HBRUSH topBr = CreateSolidBrush(RGB(14, 12, 22));
        FillRect(hdc, &top, topBr);
        DeleteObject(topBr);
        HPEN pen = CreatePen(PS_SOLID, 1, C_BORDER);
        HPEN old = (HPEN)SelectObject(hdc, pen);
        MoveToEx(hdc, 0, 53, nullptr);
        LineTo(hdc, rc.right, 53);
        MoveToEx(hdc, 196, 54, nullptr);
        LineTo(hdc, 196, rc.bottom - 30);
        MoveToEx(hdc, 0, rc.bottom - 30, nullptr);
        LineTo(hdc, rc.right, rc.bottom - 30);
        SelectObject(hdc, old);
        DeleteObject(pen);
        return 1;
    }
    case WM_DESTROY:
        if (g_font) DeleteObject(g_font);
        if (g_fontBold) DeleteObject(g_fontBold);
        if (g_fontMono) DeleteObject(g_fontMono);
        if (g_fontSmall) DeleteObject(g_fontSmall);
        if (g_brBg) DeleteObject(g_brBg);
        if (g_brEdit) DeleteObject(g_brEdit);
        if (g_brSide) DeleteObject(g_brSide);
        if (g_brPanel) DeleteObject(g_brPanel);
        if (g_brAccent) DeleteObject(g_brAccent);
        if (g_brBtn) DeleteObject(g_brBtn);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, PWSTR, int show) {
    g_hInst = hi;
    g_dllPath = ExtractDll();

    WNDCLASSEXW wc{ sizeof(wc) };
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hi;
    wc.lpszClassName = L"TrackerWorkspace";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    RegisterClassExW(&wc);

    int sw = GetSystemMetrics(SM_CXSCREEN);
    int sh = GetSystemMetrics(SM_CYSCREEN);
    int w = 1100, h = 700;
    g_hwnd = CreateWindowExW(0, wc.lpszClassName, L"Tracker Workspace",
        WS_OVERLAPPEDWINDOW,
        (sw - w) / 2, (sh - h) / 2, w, h,
        nullptr, nullptr, hi, nullptr);
    if (!g_hwnd) return 1;

    ShowWindow(g_hwnd, show);
    Layout(g_hwnd);
    UpdateWindow(g_hwnd);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
