#define NOMINMAX
#define WIN32_LEAN_AND_MEAN

#include <Windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <string>
#include <vector>
#include <fstream>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cwchar>
#include <cstdarg>
#include <cstddef>
#include <thread>
#include <atomic>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "kernel32.lib")
#pragma comment(lib, "msimg32.lib")

#ifndef NTSTATUS
typedef LONG NTSTATUS;
#endif
#ifndef SEC_IMAGE
#define SEC_IMAGE 0x01000000
#endif
#ifndef SECTION_ALL_ACCESS
#define SECTION_ALL_ACCESS 0xF001F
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
static HWND g_btnNavHome = nullptr;
static HWND g_btnHomeNew = nullptr;
static HWND g_btnHomeHub = nullptr;
static HWND g_btnHomeLaunch = nullptr;
static HWND g_btnHomeSettings = nullptr;
static HWND g_btnTbExec = nullptr;
static HWND g_btnTbClear = nullptr;
static HWND g_btnTbCopy = nullptr;
static HWND g_lblWelcome = nullptr;
static HWND g_lblWelcomeSub = nullptr;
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
static HANDLE    g_game = nullptr;
static DWORD     g_pid  = 0;
static uintptr_t g_base = 0;
static size_t    g_modSize = 0;
static uintptr_t g_datamodel = 0;

namespace ExtOff {
    // version-c1f9d027352b4852 - rbxoffsets.com 2026-12-19
    constexpr uintptr_t FakeDataModelPointer = 0x940D350;
    constexpr uintptr_t RealDataModel        = 0x1F8;
    constexpr uintptr_t PlaceId              = 0x1A8;
    constexpr uintptr_t GameId               = 0x1A0;
    constexpr uintptr_t CreatorId            = 0x198;
    // Instance
    constexpr uintptr_t NameContainer        = 0x68;
    constexpr uintptr_t Name                 = 0x0;   // within name container / string
    constexpr uintptr_t ChildrenStart        = 0x70;
    constexpr uintptr_t ChildrenEnd          = 0x8;   // end ptr at ChildrenStart+8 typically
    constexpr uintptr_t Parent               = 0x60;
    constexpr uintptr_t ClassDescriptor      = 0x18;
    constexpr uintptr_t ClassName            = 0x8;   // from ClassDescriptor
    // ModuleScript / ByteCode (from your Offsets.h — verify on live if writes fail)
    constexpr uintptr_t ModuleScriptByteCode = 0x120;
    constexpr uintptr_t ByteCodePointer      = 0x18;
    constexpr uintptr_t ByteCodeSize         = 0x28;
    constexpr uintptr_t VmState              = 0x138;
    constexpr uintptr_t VmFlags              = 0x12C;
    constexpr uintptr_t IsRobloxScript       = 0x130;
    constexpr uintptr_t Identity             = 0x8;
}

static int g_view = 3;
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
#define ID_HOME_NEW 1201
#define ID_HOME_HUB 1202
#define ID_HOME_LAUNCH 1203
#define ID_HOME_SETTINGS 1204
#define ID_TB_EXEC 1210
#define ID_TB_CLEAR 1211
#define ID_TB_COPY 1212
#define ID_NAV_HOME 1100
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
    lstrcatW(path, L"astrix_inject_log.txt");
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

static bool ReadRemote(HANDLE hp, uintptr_t addr, void* buf, size_t size) {
    SIZE_T read = 0;
    return ReadProcessMemory(hp, (LPCVOID)addr, buf, size, &read) && read == size;
}
static bool WriteRemote(HANDLE hp, uintptr_t addr, const void* buf, size_t size) {
    SIZE_T written = 0;
    return WriteProcessMemory(hp, (LPVOID)addr, buf, size, &written) && written == size;
}
static bool ReadRemoteString(HANDLE hp, uintptr_t addr, std::string& out, size_t maxLen = 260) {
    out.clear();
    for (size_t i = 0; i < maxLen; ++i) {
        char c = 0;
        if (!ReadRemote(hp, addr + i, &c, 1) || c == 0) break;
        out.push_back(c);
    }
    return !out.empty();
}

static bool GetRemoteModuleInfo(DWORD pid, const char* dllName, uintptr_t& outBase, size_t& outSize) {
    outBase = 0;
    outSize = 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (snap == INVALID_HANDLE_VALUE) return false;
    MODULEENTRY32W me{ sizeof(me) };
    bool found = false;
    if (Module32FirstW(snap, &me)) {
        do {
            char name[MAX_PATH];
            WideCharToMultiByte(CP_ACP, 0, me.szModule, -1, name, MAX_PATH, nullptr, nullptr);
            if (_stricmp(name, dllName) == 0) {
                outBase = (uintptr_t)me.modBaseAddr;
                outSize = me.modBaseSize;
                found = true;
                break;
            }
        } while (Module32NextW(snap, &me));
    }
    CloseHandle(snap);
    return found;
}

static uintptr_t GetRemoteModuleBase(DWORD pid, const char* dllName) {
    uintptr_t base = 0; size_t size = 0;
    GetRemoteModuleInfo(pid, dllName, base, size);
    return base;
}

static void EnsureDllExt(const char* in, char* out, size_t outSize) {
    if (strchr(in, '.')) strncpy_s(out, outSize, in, _TRUNCATE);
    else _snprintf_s(out, outSize, _TRUNCATE, "%s.dll", in);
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
        if (!funcName || !*funcName || exp.NumberOfNames > 65536) return 0;
        std::vector<DWORD> names(exp.NumberOfNames);
        if (!ReadRemote(hp, moduleBase + exp.AddressOfNames, names.data(), names.size() * sizeof(DWORD))) return 0;
        std::vector<WORD> ordinals(exp.NumberOfNames);
        if (!ReadRemote(hp, moduleBase + exp.AddressOfNameOrdinals, ordinals.data(), ordinals.size() * sizeof(WORD))) return 0;

        for (DWORD i = 0; i < exp.NumberOfNames; i++) {
            std::string name;
            if (!ReadRemoteString(hp, moduleBase + names[i], name, 256)) continue;
            if (name == funcName) {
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
        std::string fwd;
        if (!ReadRemoteString(hp, moduleBase + rva, fwd, 256)) return 0;
        auto dot = fwd.find('.');
        if (dot == std::string::npos) return 0;
        std::string fwdDll = fwd.substr(0, dot);
        std::string fwdFunc = fwd.substr(dot + 1);
        char fwdDllExt[MAX_PATH];
        EnsureDllExt(fwdDll.c_str(), fwdDllExt, sizeof(fwdDllExt));
        uintptr_t fwdBase = GetRemoteModuleBase(pid, fwdDllExt);
        if (!fwdBase) {
            LogFmt(L"forwarder target not found: %hs", fwdDllExt);
            return 0;
        }
        if (fwdFunc[0] == '#') {
            WORD fwdOrd = (WORD)atoi(fwdFunc.c_str() + 1);
            return ResolveRemoteExportInternal(hp, pid, fwdBase, nullptr, fwdOrd, true, depth + 1);
        }
        return ResolveRemoteExportInternal(hp, pid, fwdBase, fwdFunc.c_str(), 0, false, depth + 1);
    }
    return moduleBase + rva;
}

static void ApplyRelocsRemote(HANDLE hp, uintptr_t base, IMAGE_NT_HEADERS64* nt, uintptr_t newBase) {
    int64_t delta = (int64_t)(newBase - nt->OptionalHeader.ImageBase);
    if (!delta) return;
    auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
    if (!dir.VirtualAddress || !dir.Size) return;
    uint32_t off = dir.VirtualAddress;
    uint32_t end = dir.VirtualAddress + dir.Size;
    while (off + sizeof(IMAGE_BASE_RELOCATION) <= end) {
        IMAGE_BASE_RELOCATION blk{};
        if (!ReadRemote(hp, base + off, &blk, sizeof(blk))) break;
        if (blk.SizeOfBlock < sizeof(IMAGE_BASE_RELOCATION)) break;
        uint32_t count = (blk.SizeOfBlock - sizeof(IMAGE_BASE_RELOCATION)) / sizeof(WORD);
        for (uint32_t i = 0; i < count; ++i) {
            WORD entry = 0;
            if (!ReadRemote(hp, base + off + sizeof(IMAGE_BASE_RELOCATION) + i * 2, &entry, 2)) break;
            WORD type = entry >> 12;
            WORD rvaOff = entry & 0xFFF;
            if (type == IMAGE_REL_BASED_DIR64) {
                uint64_t v = 0;
                if (ReadRemote(hp, base + blk.VirtualAddress + rvaOff, &v, 8)) {
                    v = (uint64_t)((int64_t)v + delta);
                    WriteRemote(hp, base + blk.VirtualAddress + rvaOff, &v, 8);
                }
            } else if (type == IMAGE_REL_BASED_HIGHLOW) {
                uint32_t v = 0;
                if (ReadRemote(hp, base + blk.VirtualAddress + rvaOff, &v, 4)) {
                    v = (uint32_t)((int64_t)v + delta);
                    WriteRemote(hp, base + blk.VirtualAddress + rvaOff, &v, 4);
                }
            }
        }
        off += blk.SizeOfBlock;
    }
}

static void ResolveImportsRemoteInPlace(HANDLE hp, DWORD pid, uintptr_t base, IMAGE_NT_HEADERS64* nt) {
    auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return;
    uint32_t descOff = 0;
    for (;;) {
        IMAGE_IMPORT_DESCRIPTOR imp{};
        if (!ReadRemote(hp, base + dir.VirtualAddress + descOff, &imp, sizeof(imp))) break;
        if (!imp.Name) break;

        std::string dllName;
        if (!ReadRemoteString(hp, base + imp.Name, dllName, 260)) {
            descOff += sizeof(imp);
            continue;
        }

        HMODULE localMod = LoadLibraryA(dllName.c_str());
        const char* baseName = dllName.c_str();
        if (localMod) {
            char path[MAX_PATH];
            GetModuleFileNameA(localMod, path, MAX_PATH);
            const char* bn = strrchr(path, '\\');
            if (bn) baseName = bn + 1;
        }

        uintptr_t remoteBase = GetRemoteModuleBase(pid, baseName);
        if (!remoteBase) {
            LogFmt(L"remote module not found: %hs", baseName);
            descOff += sizeof(imp);
            continue;
        }

        uint32_t thunkRva = imp.OriginalFirstThunk ? imp.OriginalFirstThunk : imp.FirstThunk;
        uint32_t iatRva = imp.FirstThunk;
        for (uint32_t i = 0;; ++i) {
            IMAGE_THUNK_DATA64 thunk{};
            if (!ReadRemote(hp, base + thunkRva + i * 8, &thunk, 8) || !thunk.u1.AddressOfData) break;
            uintptr_t addr = 0;
            if (IMAGE_SNAP_BY_ORDINAL64(thunk.u1.Ordinal)) {
                WORD ord = (WORD)(thunk.u1.Ordinal & 0xFFFF);
                addr = ResolveRemoteExportInternal(hp, pid, remoteBase, nullptr, ord, true, 0);
                if (!addr) LogFmt(L"ordinal not found: %hs!%u", baseName, (unsigned)ord);
            } else {
                std::string funcName;
                if (ReadRemoteString(hp, base + (thunk.u1.AddressOfData + 2), funcName, 256)) {
                    addr = ResolveRemoteExportInternal(hp, pid, remoteBase, funcName.c_str(), 0, false, 0);
                    if (!addr) LogFmt(L"export not found: %hs!%hs", baseName, funcName.c_str());
                }
            }
            WriteRemote(hp, base + iatRva + i * 8, &addr, 8);
        }
        descOff += sizeof(imp);
    }
}

static DWORD GetExportRvaRemote(HANDLE hp, uintptr_t base, const char* name) {
    IMAGE_DOS_HEADER dos{};
    if (!ReadRemote(hp, base, &dos, sizeof(dos)) || dos.e_magic != IMAGE_DOS_SIGNATURE) return 0;
    IMAGE_NT_HEADERS64 nt{};
    if (!ReadRemote(hp, base + dos.e_lfanew, &nt, sizeof(nt)) || nt.Signature != IMAGE_NT_SIGNATURE) return 0;
    auto& dir = nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    if (!dir.VirtualAddress || !dir.Size) return 0;
    IMAGE_EXPORT_DIRECTORY exp{};
    if (!ReadRemote(hp, base + dir.VirtualAddress, &exp, sizeof(exp))) return 0;

    std::vector<DWORD> names(exp.NumberOfNames);
    if (!ReadRemote(hp, base + exp.AddressOfNames, names.data(), names.size() * sizeof(DWORD))) return 0;
    std::vector<WORD> ordinals(exp.NumberOfNames);
    if (!ReadRemote(hp, base + exp.AddressOfNameOrdinals, ordinals.data(), ordinals.size() * sizeof(WORD))) return 0;
    std::vector<DWORD> funcs(exp.NumberOfFunctions);
    if (!ReadRemote(hp, base + exp.AddressOfFunctions, funcs.data(), funcs.size() * sizeof(DWORD))) return 0;

    for (DWORD i = 0; i < exp.NumberOfNames; ++i) {
        std::string n;
        if (!ReadRemoteString(hp, base + names[i], n, 256)) continue;
        if (n == name) {
            WORD ord = ordinals[i];
            if (ord < funcs.size()) return funcs[ord];
        }
    }
    return 0;
}

using PFN_NtCreateSection = NTSTATUS(NTAPI*)(PHANDLE, ACCESS_MASK, PVOID, PLARGE_INTEGER, ULONG, ULONG, HANDLE);
using PFN_NtMapViewOfSection = NTSTATUS(NTAPI*)(HANDLE, HANDLE, PVOID*, ULONG_PTR, SIZE_T, PLARGE_INTEGER, PSIZE_T, DWORD, ULONG, ULONG);
using PFN_NtQueryInformationThread = NTSTATUS(NTAPI*)(HANDLE, int, PVOID, ULONG, PULONG);

static PFN_NtQueryInformationThread GetNtQueryInformationThread() {
    static PFN_NtQueryInformationThread fn = nullptr;
    if (!fn) {
        fn = (PFN_NtQueryInformationThread)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationThread");
    }
    return fn;
}

// Drop-in replacement for HijackThreadToInitDll in launcher/main.cpp
// Fixes that make Roblox die:
//  1) RWX stub page (Hyperion loves killing those)
//  2) RSP not 16-byte call-aligned
//  3) jmp $ burns a game thread; race on Suspend/restore
//  4) first thread in snapshot is often the main/render thread
//  5) freeing stub while RIP still inside it

static bool HijackThreadToInitDll(HANDLE hp, DWORD pid, uintptr_t dllBase, DWORD initDllRva) {
    uintptr_t exeBase = 0;
    size_t exeSize = 0;
    if (!GetRemoteModuleInfo(pid, "RobloxPlayerBeta.exe", exeBase, exeSize)) {
        LogBoth(L"Hijack: cannot find RobloxPlayerBeta.exe");
        return false;
    }

    auto ntQuery = GetNtQueryInformationThread();
    if (!ntQuery) {
        LogBoth(L"Hijack: NtQueryInformationThread not available");
        return false;
    }

    struct Candidate {
        DWORD tid;
        uint64_t start;
        HANDLE handle;
    };
    std::vector<Candidate> cands;

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snap == INVALID_HANDLE_VALUE) {
        LogBoth(L"Hijack: CreateToolhelp32Snapshot failed");
        return false;
    }

    THREADENTRY32 te{ sizeof(te) };
    if (Thread32First(snap, &te)) {
        do {
            if (te.th32OwnerProcessID != pid) continue;
            HANDLE th = OpenThread(
                THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT |
                THREAD_SET_CONTEXT | THREAD_QUERY_INFORMATION,
                FALSE, te.th32ThreadID);
            if (!th) continue;

            uint64_t startAddr = 0;
            NTSTATUS st = ntQuery(
                th, 9 /* ThreadQuerySetWin32StartAddress */,
                &startAddr, sizeof(startAddr), nullptr);

            // Prefer threads whose start is inside the game module.
            if (st >= 0 && startAddr >= exeBase && startAddr < exeBase + exeSize) {
                cands.push_back({ te.th32ThreadID, startAddr, th });
            } else {
                CloseHandle(th);
            }
        } while (Thread32Next(snap, &te));
    }
    CloseHandle(snap);

    if (cands.empty()) {
        LogBoth(L"Hijack: no thread with StartAddress in RobloxPlayerBeta.exe");
        return false;
    }

    // Skip the first candidate when possible - often main/render.
    // Prefer a later worker-like thread.
    size_t pick = cands.size() > 1 ? 1 : 0;
    // Close unused handles
    for (size_t i = 0; i < cands.size(); ++i) {
        if (i != pick) CloseHandle(cands[i].handle);
    }
    HANDLE hThread = cands[pick].handle;
    DWORD chosenTid = cands[pick].tid;
    uint64_t chosenStart = cands[pick].start;
    LogFmt(L"Hijack: chosen tid=%u start=0x%016llX (cand %u/%u)",
           chosenTid, (unsigned long long)chosenStart,
           (unsigned)pick + 1, (unsigned)cands.size());

    // Allocate RW first, then flip stub to RX (avoid RWX private).
    uintptr_t stub = (uintptr_t)VirtualAllocEx(
        hp, nullptr, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    uintptr_t newStack = (uintptr_t)VirtualAllocEx(
        hp, nullptr, 0x10000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    uintptr_t signalPage = (uintptr_t)VirtualAllocEx(
        hp, nullptr, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);

    if (!stub || !newStack || !signalPage) {
        LogBoth(L"Hijack: VirtualAllocEx failed");
        if (stub) VirtualFreeEx(hp, (void*)stub, 0, MEM_RELEASE);
        if (newStack) VirtualFreeEx(hp, (void*)newStack, 0, MEM_RELEASE);
        if (signalPage) VirtualFreeEx(hp, (void*)signalPage, 0, MEM_RELEASE);
        CloseHandle(hThread);
        return false;
    }

    uint8_t zero = 0;
    WriteRemote(hp, signalPage, &zero, 1);

    // Shellcode:
    //   sub  rsp, 28h
    //   mov  rcx, dllBase
    //   mov  rax, InitDll
    //   call rax
    //   mov  rax, signalPage
    //   mov  byte ptr [rax], 1
    // .spin:
    //   pause
    //   jmp  .spin
    uint8_t code[64] = {};
    uint8_t* p = code;

    *p++ = 0x48; *p++ = 0x83; *p++ = 0xEC; *p++ = 0x28; // sub rsp, 0x28

    *p++ = 0x48; *p++ = 0xB9;                               // mov rcx, imm64
    memcpy(p, &dllBase, 8); p += 8;

    uint64_t initDllAddr = (uint64_t)dllBase + initDllRva;
    *p++ = 0x48; *p++ = 0xB8;                               // mov rax, imm64
    memcpy(p, &initDllAddr, 8); p += 8;

    *p++ = 0xFF; *p++ = 0xD0;                               // call rax

    *p++ = 0x48; *p++ = 0xB8;                               // mov rax, signalPage
    uint64_t sp = signalPage;
    memcpy(p, &sp, 8); p += 8;

    *p++ = 0xC6; *p++ = 0x00; *p++ = 0x01;                   // mov byte [rax], 1

    // soft spin (pause; jmp $-3)
    *p++ = 0xF3; *p++ = 0x90;                               // pause
    *p++ = 0xEB; *p++ = 0xFC;                               // jmp back to pause

    if (!WriteRemote(hp, stub, code, (size_t)(p - code))) {
        LogBoth(L"Hijack: write stub failed");
        VirtualFreeEx(hp, (void*)stub, 0, MEM_RELEASE);
        VirtualFreeEx(hp, (void*)newStack, 0, MEM_RELEASE);
        VirtualFreeEx(hp, (void*)signalPage, 0, MEM_RELEASE);
        CloseHandle(hThread);
        return false;
    }

    DWORD oldProt = 0;
    VirtualProtectEx(hp, (void*)stub, 0x1000, PAGE_EXECUTE_READ, &oldProt);

    if (SuspendThread(hThread) == (DWORD)-1) {
        LogBoth(L"Hijack: SuspendThread failed");
        VirtualFreeEx(hp, (void*)stub, 0, MEM_RELEASE);
        VirtualFreeEx(hp, (void*)newStack, 0, MEM_RELEASE);
        VirtualFreeEx(hp, (void*)signalPage, 0, MEM_RELEASE);
        CloseHandle(hThread);
        return false;
    }

    CONTEXT ctx{};
    ctx.ContextFlags = CONTEXT_FULL;
    if (!GetThreadContext(hThread, &ctx)) {
        LogBoth(L"Hijack: GetThreadContext failed");
        ResumeThread(hThread);
        VirtualFreeEx(hp, (void*)stub, 0, MEM_RELEASE);
        VirtualFreeEx(hp, (void*)newStack, 0, MEM_RELEASE);
        VirtualFreeEx(hp, (void*)signalPage, 0, MEM_RELEASE);
        CloseHandle(hThread);
        return false;
    }

    CONTEXT origCtx = ctx;

    // x64: before CALL, RSP % 16 must be 8 after the return address is pushed.
    // We set RSP 16-aligned, then shellcode does sub rsp,0x28 -> aligned for call.
    uint64_t rsp = (uint64_t)(newStack + 0x10000);
    rsp &= ~0xFull;          // align 16
    rsp -= 8;                // so CALL leaves 16-aligned frame
    ctx.Rip = stub;
    ctx.Rsp = rsp;
    ctx.Rcx = dllBase;

    if (!SetThreadContext(hThread, &ctx)) {
        LogBoth(L"Hijack: SetThreadContext failed");
        ResumeThread(hThread);
        VirtualFreeEx(hp, (void*)stub, 0, MEM_RELEASE);
        VirtualFreeEx(hp, (void*)newStack, 0, MEM_RELEASE);
        VirtualFreeEx(hp, (void*)signalPage, 0, MEM_RELEASE);
        CloseHandle(hThread);
        return false;
    }

    ResumeThread(hThread);

    bool signaled = false;
    for (int i = 0; i < 500; ++i) {
        uint8_t val = 0;
        ReadRemote(hp, signalPage, &val, 1);
        if (val == 1) {
            signaled = true;
            break;
        }
        Sleep(10);
    }

    // Let InitDll / CreateThread finish before ripping the context back.
    Sleep(50);

    // Suspend may need a few tries if the thread is in a syscall.
    for (int i = 0; i < 20; ++i) {
        if (SuspendThread(hThread) != (DWORD)-1) break;
        Sleep(5);
    }

    // Only restore if RIP is still inside our stub page (safety).
    CONTEXT now{};
    now.ContextFlags = CONTEXT_FULL;
    if (GetThreadContext(hThread, &now)) {
        if (now.Rip >= stub && now.Rip < stub + 0x1000) {
            SetThreadContext(hThread, &origCtx);
            LogBoth(L"Hijack: context restored");
        } else {
            LogFmt(L"Hijack: RIP left stub (0x%016llX) - not restoring",
                   (unsigned long long)now.Rip);
        }
    }

    ResumeThread(hThread);

    // Free after resume so we never free under RIP.
    Sleep(20);
    VirtualFreeEx(hp, (void*)stub, 0, MEM_RELEASE);
    VirtualFreeEx(hp, (void*)newStack, 0, MEM_RELEASE);
    VirtualFreeEx(hp, (void*)signalPage, 0, MEM_RELEASE);
    CloseHandle(hThread);

    LogFmt(L"Hijack: %ls", signaled ? L"InitDll signaled" : L"timeout waiting for signal");
    return signaled;
}

static bool MapDllAsImage(DWORD pid, const std::wstring& path) {
    wchar_t lp[MAX_PATH];
    GetTempPathW(MAX_PATH, lp);
    lstrcatW(lp, L"astrix_inject_log.txt");
    DeleteFileW(lp);
    LogBoth(L"Map(SEC_IMAGE) start");

    HANDLE hp = OpenProcess(
        PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION | PROCESS_VM_WRITE |
            PROCESS_VM_READ | PROCESS_QUERY_INFORMATION | PROCESS_SUSPEND_RESUME,
        FALSE, pid);
    if (!hp) {
        LogFmt(L"OpenProcess err=%u", GetLastError());
        return false;
    }

    HANDLE hFile = CreateFileW(path.c_str(),
                               GENERIC_READ | DELETE,
                               FILE_SHARE_READ | FILE_SHARE_DELETE,
                               nullptr,
                               OPEN_EXISTING,
                               FILE_ATTRIBUTE_NORMAL | FILE_FLAG_DELETE_ON_CLOSE,
                               nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        LogFmt(L"CreateFileW(%ls) err=%u", path.c_str(), GetLastError());
        CloseHandle(hp);
        return false;
    }

    auto NtCreateSec = (PFN_NtCreateSection)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtCreateSection");
    auto NtMapView = (PFN_NtMapViewOfSection)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtMapViewOfSection");
    if (!NtCreateSec || !NtMapView) {
        LogBoth(L"NtCreateSection/NtMapViewOfSection missing");
        CloseHandle(hFile);
        CloseHandle(hp);
        return false;
    }

    HANDLE hSection = nullptr;
    NTSTATUS st = NtCreateSec(&hSection, SECTION_ALL_ACCESS, nullptr, nullptr,
                              PAGE_READONLY, SEC_IMAGE, hFile);
    CloseHandle(hFile);
    if (st < 0) {
        LogFmt(L"NtCreateSection(SEC_IMAGE) status=0x%08X", (unsigned)st);
        CloseHandle(hp);
        return false;
    }

    PVOID remoteBase = nullptr;
    SIZE_T viewSize = 0;
    st = NtMapView(hSection, hp, &remoteBase, 0, 0, nullptr, &viewSize, 1, 0, PAGE_READONLY);
    if (st < 0 || !remoteBase) {
        LogFmt(L"NtMapViewOfSection status=0x%08X", (unsigned)st);
        CloseHandle(hSection);
        CloseHandle(hp);
        return false;
    }

    uintptr_t base = (uintptr_t)remoteBase;
    LogFmt(L"Mapped SEC_IMAGE @ 0x%016llX size=0x%llX", (unsigned long long)base, (unsigned long long)viewSize);

    IMAGE_DOS_HEADER dos{};
    if (!ReadRemote(hp, base, &dos, sizeof(dos))) { LogBoth(L"ReadRemote DOS fail"); return false; }
    IMAGE_NT_HEADERS64 nt{};
    if (!ReadRemote(hp, base + dos.e_lfanew, &nt, sizeof(nt))) { LogBoth(L"ReadRemote NT fail"); return false; }

    auto* sec = IMAGE_FIRST_SECTION(&nt);
    for (WORD i = 0; i < nt.FileHeader.NumberOfSections; ++i, ++sec) {
        DWORD old = 0;
        VirtualProtectEx(hp, (uint8_t*)base + sec->VirtualAddress,
                         sec->Misc.VirtualSize ? sec->Misc.VirtualSize : sec->SizeOfRawData,
                         PAGE_EXECUTE_READWRITE, &old);
    }

    ApplyRelocsRemote(hp, base, &nt, base);
    ResolveImportsRemoteInPlace(hp, pid, base, &nt);

    sec = IMAGE_FIRST_SECTION(&nt);
    for (WORD i = 0; i < nt.FileHeader.NumberOfSections; ++i, ++sec) {
        DWORD prot = PAGE_READONLY;
        bool x = !!(sec->Characteristics & IMAGE_SCN_MEM_EXECUTE);
        bool w = !!(sec->Characteristics & IMAGE_SCN_MEM_WRITE);
        if (x && w) prot = PAGE_EXECUTE_READWRITE;
        else if (x) prot = PAGE_EXECUTE_READ;
        else if (w) prot = PAGE_READWRITE;
        DWORD old = 0;
        VirtualProtectEx(hp, (uint8_t*)base + sec->VirtualAddress,
                         sec->Misc.VirtualSize ? sec->Misc.VirtualSize : sec->SizeOfRawData,
                         prot, &old);
    }

    DWORD initDllRva = GetExportRvaRemote(hp, base, "InitDll");
    if (!initDllRva) {
        LogBoth(L"InitDll export not found in mapped image");
        CloseHandle(hSection);
        CloseHandle(hp);
        return false;
    }
    LogFmt(L"InitDll RVA=0x%X - hijacking thread", initDllRva);

    bool ok = HijackThreadToInitDll(hp, pid, base, initDllRva);

    CloseHandle(hSection);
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
static std::vector<BYTE> ReadFileAll(const std::wstring& path) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return {};
    LARGE_INTEGER sz{};
    GetFileSizeEx(h, &sz);
    std::vector<BYTE> buf((size_t)sz.QuadPart);
    DWORD r = 0;
    if (!buf.empty()) ReadFile(h, buf.data(), (DWORD)buf.size(), &r, nullptr);
    CloseHandle(h);
    return buf;
}
static std::wstring ExtractDll() {
    wchar_t tmp[MAX_PATH];
    GetTempPathW(MAX_PATH, tmp);
    std::wstring root = std::wstring(tmp) + L"Astrix\\";
    CreateDirectoryW(root.c_str(), nullptr);
    std::wstring dst = root + L"Astrix.dll";

    auto res = LoadRes(200);
    if (!res.empty()) {
        WriteBytes(dst, res);
        return dst;
    }

    wchar_t exe[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring dir(exe);
    auto s = dir.find_last_of(L"\\/");
    if (s != std::wstring::npos) dir.resize(s + 1);

    for (auto* n : { L"Astrix.dll" }) {
        auto side = dir + n;
        auto bytes = ReadFileAll(side);
        if (!bytes.empty()) {
            WriteBytes(dst, bytes);
            return dst;
        }
    }
    return dst;
}

static const wchar_t* kPipeName = L"\\\\.\\pipe\\AstrixBridge";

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


static void ExtClose() {
    if (g_game) { CloseHandle(g_game); g_game = nullptr; }
    g_pid = 0; g_base = 0; g_modSize = 0; g_datamodel = 0; g_attached = false;
}

static uintptr_t ExtModuleBase(DWORD pid, const wchar_t* modName) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    MODULEENTRY32W me{ sizeof(me) };
    uintptr_t base = 0;
    if (Module32FirstW(snap, &me)) {
        do {
            if (_wcsicmp(me.szModule, modName) == 0) {
                base = (uintptr_t)me.modBaseAddr;
                break;
            }
        } while (Module32NextW(snap, &me));
    }
    CloseHandle(snap);
    return base;
}

static bool ExtRead(uintptr_t addr, void* buf, size_t n) {
    if (!g_game || !addr || !buf || !n) return false;
    SIZE_T got = 0;
    return ReadProcessMemory(g_game, (LPCVOID)addr, buf, n, &got) && got == n;
}

static bool ExtWrite(uintptr_t addr, const void* buf, size_t n) {
    if (!g_game || !addr || !buf || !n) return false;
    SIZE_T put = 0;
    return WriteProcessMemory(g_game, (LPVOID)addr, buf, n, &put) && put == n;
}


template<typename T>
static T ExtReadT(uintptr_t addr) {
    T v{};
    ExtRead(addr, &v, sizeof(T));
    return v;
}

static bool ExtLooksLikeHeapPtr(uintptr_t p) {
    // Typical Win64 user heap for game processes: 0x000001........ .. 0x00004F........
    if (p < 0x0000010000000000ULL || p > 0x00004FFFFFFFFFFFULL) return false;
    if (g_base && g_modSize && p >= g_base && p < g_base + g_modSize) return false;
    return true;
}

static uintptr_t ExtReadU64(uintptr_t addr) {
    uintptr_t v = 0;
    ExtRead(addr, &v, sizeof(v));
    return v;
}

static std::wstring ExtReadCString(uintptr_t addr, size_t maxLen = 96) {
    if (!addr) return L"";
    char buf[128]{};
    size_t n = maxLen < 127 ? maxLen : 127;
    if (!ExtRead(addr, buf, n)) return L"";
    std::wstring out;
    for (size_t i = 0; i < n && buf[i]; i++) {
        unsigned char c = (unsigned char)buf[i];
        if (c >= 32 && c < 127) out.push_back((wchar_t)c);
        else break;
    }
    return out;
}

static std::wstring ExtReadRobloxString(uintptr_t p) {
    if (!p) return L"";
    // 1) direct c-string in module or heap
    std::wstring s = ExtReadCString(p);
    if (s.size() >= 2 && s.size() < 80) return s;
    // 2) pointer at +0
    uintptr_t p0 = ExtReadU64(p);
    if (p0) {
        s = ExtReadCString(p0);
        if (s.size() >= 2 && s.size() < 80) return s;
    }
    // 3) pointer at +0x10 (some string layouts)
    uintptr_t p10 = ExtReadU64(p + 0x10);
    if (p10) {
        s = ExtReadCString(p10);
        if (s.size() >= 2 && s.size() < 80) return s;
    }
    return L"";
}

static std::wstring ExtInstanceName(uintptr_t inst) {
    if (!ExtLooksLikeHeapPtr(inst)) return L"";
    // NameContainer at +0x68 -> string object; Name offset 0 within container layouts vary
    uintptr_t nc = ExtReadU64(inst + ExtOff::NameContainer);
    std::wstring n = ExtReadRobloxString(nc);
    if (n.size() >= 1 && n.size() < 64) return n;
    n = ExtReadRobloxString(inst + ExtOff::NameContainer);
    if (n.size() >= 1 && n.size() < 64) return n;
    // ClassName via ClassDescriptor
    uintptr_t cd = ExtReadU64(inst + ExtOff::ClassDescriptor);
    if (ExtLooksLikeHeapPtr(cd)) {
        uintptr_t cn = ExtReadU64(cd + ExtOff::ClassName);
        n = ExtReadRobloxString(cn);
        if (n.size() >= 1 && n.size() < 64) return n;
    }
    return L"";
}

// Find ASCII string in module, return RVA or 0
static uintptr_t ExtFindModuleString(const char* needle) {
    if (!g_base || !g_modSize || !needle) return 0;
    const size_t nlen = strlen(needle);
    const size_t chunk = 0x100000;
    std::vector<char> buf(chunk + nlen);
    for (size_t off = 0; off < g_modSize; off += chunk) {
        size_t n = chunk + nlen;
        if (off + n > g_modSize) n = g_modSize - off;
        if (n < nlen) break;
        if (!ExtRead(g_base + off, buf.data(), n)) continue;
        for (size_t i = 0; i + nlen < n; i++) {
            if (memcmp(buf.data() + i, needle, nlen) == 0)
                return off + i;
        }
    }
    return 0;
}

// Scan .data for a QWORD that equals target pointer
static uintptr_t ExtFindPtrInData(uintptr_t target) {
    if (!target || !g_base) return 0;
    IMAGE_DOS_HEADER dos{};
    if (!ExtRead(g_base, &dos, sizeof(dos)) || dos.e_magic != 0x5A4D) return 0;
    IMAGE_NT_HEADERS64 nt{};
    if (!ExtRead(g_base + dos.e_lfanew, &nt, sizeof(nt))) return 0;
    uintptr_t secAddr = g_base + dos.e_lfanew + 4 + sizeof(IMAGE_FILE_HEADER) + nt.FileHeader.SizeOfOptionalHeader;
    WORD nsec = nt.FileHeader.NumberOfSections;
    if (nsec > 24) nsec = 24;
    for (WORD si = 0; si < nsec; si++) {
        IMAGE_SECTION_HEADER sec{};
        if (!ExtRead(secAddr + si * sizeof(sec), &sec, sizeof(sec))) continue;
        if (!(sec.Characteristics & IMAGE_SCN_MEM_WRITE) && !(sec.Characteristics & IMAGE_SCN_CNT_INITIALIZED_DATA))
            continue;
        uintptr_t start = g_base + sec.VirtualAddress;
        size_t size = sec.Misc.VirtualSize;
        if (size > 0x600000) size = 0x600000;
        const size_t chunk = 0x10000;
        std::vector<uint8_t> buf(chunk);
        for (size_t off = 0; off + 8 <= size; off += chunk) {
            size_t n = chunk;
            if (off + n > size) n = size - off;
            if (!ExtRead(start + off, buf.data(), n)) continue;
            for (size_t i = 0; i + 8 <= n; i += 8) {
                uintptr_t v = *reinterpret_cast<uintptr_t*>(buf.data() + i);
                if (v == target) return (start + off + i) - g_base;
            }
        }
    }
    return 0;
}



static uintptr_t ExtTryDataModel() {
    if (!g_base || !g_game) return 0;

    uintptr_t fake = ExtReadU64(g_base + ExtOff::FakeDataModelPointer);
    LogFmt(L"[scan] FakeDM @ base+0x%X = 0x%016llX",
           (unsigned)ExtOff::FakeDataModelPointer, (unsigned long long)fake);
    if (!ExtLooksLikeHeapPtr(fake)) {
        UILog(L"[scan] FakeDM null — join a place and wait for load");
        return 0;
    }

    uintptr_t dm = ExtReadU64(fake + ExtOff::RealDataModel);
    LogFmt(L"[scan] RealDM FakeDM+0x%X = 0x%016llX",
           (unsigned)ExtOff::RealDataModel, (unsigned long long)dm);
    if (!ExtLooksLikeHeapPtr(dm)) {
        UILog(L"[scan] Real DataModel invalid");
        return 0;
    }

    uint64_t place = ExtReadU64(dm + ExtOff::PlaceId);
    uint64_t gameId = ExtReadU64(dm + ExtOff::GameId);
    LogFmt(L"[scan] PlaceId=%llu GameId=%llu",
           (unsigned long long)place, (unsigned long long)gameId);

    std::wstring name = ExtInstanceName(dm);
    if (!name.empty())
        LogFmt(L"[scan] DM name: %s", name.c_str());

    // LuaApp = home/menu DataModel. Game session is usually "Ugc" with non-zero PlaceId.
    if (name == L"LuaApp" || (place == 0 && gameId == 0)) {
        UILog(L"[warn] Menu DataModel (LuaApp) — fully join a place, then Attach again");
    }

    LogFmt(L"DataModel OK dm=0x%016llX", (unsigned long long)dm);
    return dm;
}



// Instance layout - version-f5a604 style + brute probe
namespace InstOff {
    constexpr uintptr_t Name = 0xB0;          // often shared string*
    constexpr uintptr_t NameAlt = 0x48;
    constexpr uintptr_t NameAlt2 = 0x28;
    constexpr uintptr_t ChildrenStart = 0x78; // vector begin
    constexpr uintptr_t ChildrenEndOff = 0x8; // end = start_container+8? or ChildrenStart+8
    constexpr uintptr_t Parent = 0x68;
    constexpr uintptr_t ClassDescriptor = 0x18;
    constexpr uintptr_t ClassNameInDesc = 0x8;
}



// Roblox std::string-like / shared string probe




static void ExtDumpStructStrings(uintptr_t inst, uintptr_t from, uintptr_t to) {
    for (uintptr_t off = from; off <= to; off += 8) {
        uintptr_t p = ExtReadU64(inst + off);
        if (!p) continue;
        std::wstring s = ExtReadRobloxString(p);
        if (s.size() >= 3 && s.size() < 64)
            LogFmt(L"  str@+0x%X -> \"%s\"", (unsigned)off, s.c_str());
    }
}

static void ExtDumpChildren(uintptr_t inst, int maxN) {
    if (!ExtLooksLikeHeapPtr(inst)) return;

    auto tryVector = [&](uintptr_t begin, uintptr_t end, const wchar_t* tag) -> bool {
        if (!ExtLooksLikeHeapPtr(begin) || end <= begin) return false;
        size_t bytes = (size_t)(end - begin);
        if (bytes > 0x20000) return false;
        for (size_t stride : { (size_t)16, (size_t)8 }) {
            size_t count = bytes / stride;
            if (count == 0 || count > 512) continue;
            int shown = 0;
            for (size_t i = 0; i < count && shown < maxN; i++) {
                uintptr_t child = ExtReadU64(begin + i * stride);
                if (!ExtLooksLikeHeapPtr(child)) continue;
                std::wstring name = ExtInstanceName(child);
                if (name.empty()) name = L"?";
                if (shown == 0)
                    LogFmt(L"Children %s stride=%u count~%u", tag, (unsigned)stride, (unsigned)count);
                LogFmt(L"  [%u] %s @0x%016llX", (unsigned)shown, name.c_str(),
                       (unsigned long long)child);
                shown++;
            }
            if (shown > 0) return true;
        }
        return false;
    };

    // Layout B (confirmed on c1f9): container at +0x70 -> {begin, end}
    uintptr_t container = ExtReadU64(inst + ExtOff::ChildrenStart);
    if (ExtLooksLikeHeapPtr(container)) {
        uintptr_t b = ExtReadU64(container);
        uintptr_t e = ExtReadU64(container + 0x8);
        LogFmt(L"vec B container=0x%016llX begin=0x%016llX end=0x%016llX",
               (unsigned long long)container, (unsigned long long)b, (unsigned long long)e);
        if (tryVector(b, e, L"B")) return;
    }

    // Fallbacks
    uintptr_t b70 = ExtReadU64(inst + 0x70);
    uintptr_t e78 = ExtReadU64(inst + 0x78);
    if (tryVector(b70, e78, L"A")) return;
    uintptr_t b78 = ExtReadU64(inst + 0x78);
    uintptr_t e80 = ExtReadU64(inst + 0x80);
    if (tryVector(b78, e80, L"C")) return;

    UILog(L"Children walk: no valid vector layout");
}


// External execute entry - bytecode pipeline hooks here later
static std::wstring ExtClassName(uintptr_t inst) {
    if (!ExtLooksLikeHeapPtr(inst)) return L"";
    uintptr_t cd = ExtReadU64(inst + ExtOff::ClassDescriptor);
    if (!ExtLooksLikeHeapPtr(cd)) return L"";
    uintptr_t cn = ExtReadU64(cd + ExtOff::ClassName);
    return ExtReadRobloxString(cn);
}

static uintptr_t ExtFindChild(uintptr_t parent, const wchar_t* name) {
    if (!ExtLooksLikeHeapPtr(parent) || !name) return 0;
    uintptr_t container = ExtReadU64(parent + ExtOff::ChildrenStart);
    if (!ExtLooksLikeHeapPtr(container)) return 0;
    uintptr_t begin = ExtReadU64(container);
    uintptr_t end = ExtReadU64(container + 0x8);
    if (!ExtLooksLikeHeapPtr(begin) || end <= begin) return 0;
    size_t bytes = (size_t)(end - begin);
    if (bytes > 0x20000) return 0;
    for (size_t stride : { (size_t)16, (size_t)8 }) {
        size_t count = bytes / stride;
        if (count == 0 || count > 512) continue;
        for (size_t i = 0; i < count; i++) {
            uintptr_t child = ExtReadU64(begin + i * stride);
            if (!ExtLooksLikeHeapPtr(child)) continue;
            if (ExtInstanceName(child) == name) return child;
        }
    }
    return 0;
}

static uintptr_t ExtFindChildClass(uintptr_t parent, const wchar_t* className, int depth) {
    if (!ExtLooksLikeHeapPtr(parent) || depth < 0) return 0;
    if (ExtClassName(parent) == className) return parent;
    uintptr_t container = ExtReadU64(parent + ExtOff::ChildrenStart);
    if (!ExtLooksLikeHeapPtr(container)) return 0;
    uintptr_t begin = ExtReadU64(container);
    uintptr_t end = ExtReadU64(container + 0x8);
    if (!ExtLooksLikeHeapPtr(begin) || end <= begin) return 0;
    size_t bytes = (size_t)(end - begin);
    if (bytes > 0x20000) return 0;
    size_t stride = 16;
    size_t count = bytes / stride;
    if (count == 0 || count > 512) {
        stride = 8;
        count = bytes / stride;
    }
    if (count == 0 || count > 512) return 0;
    for (size_t i = 0; i < count; i++) {
        uintptr_t child = ExtReadU64(begin + i * stride);
        if (!ExtLooksLikeHeapPtr(child)) continue;
        if (ExtClassName(child) == className) return child;
        if (depth > 0) {
            uintptr_t hit = ExtFindChildClass(child, className, depth - 1);
            if (hit) return hit;
        }
    }
    return 0;
}

// Resolve a CoreGui ModuleScript donor used by many externals
static uintptr_t ExtFindDonorModuleScript() {
    uintptr_t dm = g_datamodel;
    if (!dm) return 0;
    // CoreGui.RobloxGui.Modules.PlayerList.PlayerListManager
    uintptr_t coreGui = ExtFindChild(dm, L"CoreGui");
    if (!coreGui) {
        // service may not be named child of DM the same way — scan class
        coreGui = ExtFindChildClass(dm, L"CoreGui", 1);
    }
    if (coreGui) {
        uintptr_t rg = ExtFindChild(coreGui, L"RobloxGui");
        if (rg) {
            uintptr_t mods = ExtFindChild(rg, L"Modules");
            if (mods) {
                uintptr_t pl = ExtFindChild(mods, L"PlayerList");
                if (pl) {
                    uintptr_t mgr = ExtFindChild(pl, L"PlayerListManager");
                    if (mgr) {
                        LogFmt(L"Donor PlayerListManager @0x%016llX class=%s",
                               (unsigned long long)mgr, ExtClassName(mgr).c_str());
                        return mgr;
                    }
                }
                uintptr_t common = ExtFindChild(mods, L"Common");
                if (common) {
                    uintptr_t ev = ExtFindChild(common, L"EventConnection");
                    if (ev) {
                        LogFmt(L"Donor EventConnection @0x%016llX class=%s",
                               (unsigned long long)ev, ExtClassName(ev).c_str());
                        return ev;
                    }
                }
            }
        }
    }
    // Fallback: first ModuleScript under DM (depth limited)
    uintptr_t ms = ExtFindChildClass(dm, L"ModuleScript", 4);
    if (ms)
        LogFmt(L"Donor ModuleScript scan @0x%016llX name=%s",
               (unsigned long long)ms, ExtInstanceName(ms).c_str());
    return ms;
}

static bool ExtSetModuleBytecode(uintptr_t script, const void* data, size_t size) {
    if (!ExtLooksLikeHeapPtr(script) || !data || !size) return false;

    uintptr_t embedded = ExtReadU64(script + ExtOff::ModuleScriptByteCode);
    LogFmt(L"ModuleScriptByteCode field @ +0x%X = 0x%016llX",
           (unsigned)ExtOff::ModuleScriptByteCode, (unsigned long long)embedded);
    if (!ExtLooksLikeHeapPtr(embedded)) {
        UILog(L"[err] Embedded bytecode object null — offset ModuleScriptByteCode may be wrong");
        return false;
    }

    uintptr_t oldPtr = ExtReadU64(embedded + ExtOff::ByteCodePointer);
    uint64_t oldSize = 0;
    ExtRead(embedded + ExtOff::ByteCodeSize, &oldSize, sizeof(oldSize));
    LogFmt(L"Old bytecode ptr=0x%016llX size=%llu",
           (unsigned long long)oldPtr, (unsigned long long)oldSize);

    LPVOID remote = VirtualAllocEx(g_game, nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!remote) {
        LogFmt(L"[err] VirtualAllocEx failed err=%u", GetLastError());
        return false;
    }
    if (!ExtWrite((uintptr_t)remote, data, size)) {
        UILog(L"[err] WriteProcessMemory bytecode failed");
        VirtualFreeEx(g_game, remote, 0, MEM_RELEASE);
        return false;
    }

    // Clear VM state so script can reload
    uint32_t vmNotRunning = 0;
    ExtWrite(script + ExtOff::VmState, &vmNotRunning, sizeof(vmNotRunning));
    uint64_t maxFlags = 0x100000000ull;
    ExtWrite(script + ExtOff::VmFlags, &maxFlags, sizeof(maxFlags));
    uint8_t isRbx = 1;
    ExtWrite(script + ExtOff::IsRobloxScript, &isRbx, 1);

    uintptr_t newPtr = (uintptr_t)remote;
    uint64_t newSize = (uint64_t)size;
    if (!ExtWrite(embedded + ExtOff::ByteCodePointer, &newPtr, sizeof(newPtr)) ||
        !ExtWrite(embedded + ExtOff::ByteCodeSize, &newSize, sizeof(newSize))) {
        UILog(L"[err] Failed to patch bytecode pointer/size");
        VirtualFreeEx(g_game, remote, 0, MEM_RELEASE);
        return false;
    }

    LogFmt(L"Bytecode installed ptr=0x%016llX size=%u", (unsigned long long)newPtr, (unsigned)size);
    return true;
}

/*
 * Compile path: full Luau + opcode*227 + sign + zstd needs Luau/zstd/xxhash/signer
 * linked into this binary. Until then we cannot produce a VM-accepted blob.
 * This function is the hook point for luau_compilebytecode from your LCompileBytecode.h.
 */
static bool ExtCompileBytecode(const std::string& source, std::string& outBlob) {
    (void)source;
    outBlob.clear();
    UILog(L"[err] Compile not linked: need Luau + signer + zstd in this target");
    UILog(L"[info] Drop LCompileBytecode + signer into the project and wire ExtCompileBytecode");
    return false;
}

static bool ExternalExecute(const std::string& source) {
    if (!g_game || !g_datamodel) {
        UILog(L"[err] No DataModel — Attach in a place first");
        return false;
    }
    LogFmt(L"ExternalExecute src=%u bytes dm=0x%016llX",
           (unsigned)source.size(), (unsigned long long)g_datamodel);

    std::wstring rootName = ExtInstanceName(g_datamodel);
    if (!rootName.empty())
        LogFmt(L"DM name: %s", rootName.c_str());
    if (rootName == L"LuaApp") {
        UILog(L"[err] Menu DataModel — join a place first");
        return false;
    }

    UILog(L"--- DataModel children (probe) ---");
    ExtDumpChildren(g_datamodel, 12);

    UILog(L"--- Resolve donor ModuleScript ---");
    uintptr_t donor = ExtFindDonorModuleScript();
    if (!donor) {
        UILog(L"[err] No ModuleScript donor found");
        return false;
    }

    std::string blob;
    if (!ExtCompileBytecode(source, blob)) {
        // Still probe donor structure so offsets can be verified
        uintptr_t embedded = ExtReadU64(donor + ExtOff::ModuleScriptByteCode);
        LogFmt(L"Donor embedded=0x%016llX", (unsigned long long)embedded);
        if (ExtLooksLikeHeapPtr(embedded)) {
            uintptr_t bp = ExtReadU64(embedded + ExtOff::ByteCodePointer);
            uint64_t bs = 0;
            ExtRead(embedded + ExtOff::ByteCodeSize, &bs, sizeof(bs));
            LogFmt(L"Donor bytecode ptr=0x%016llX size=%llu",
                   (unsigned long long)bp, (unsigned long long)bs);
        }
        return false;
    }

    if (!ExtSetModuleBytecode(donor, blob.data(), blob.size()))
        return false;

    UILog(L"[ok] Bytecode written — trigger/reload path still needs dispatch");
    return true;
}


static void AttachWorker() {
    UIStatus(L"Attaching...");
    UILog(L"--- Attach (external) ---");
    ExtClose();

    DWORD pid = FindProcess(L"RobloxPlayerBeta.exe");
    if (!pid) {
        UIStatus(L"Roblox not found");
        UILog(L"Start Roblox, join a place, then Attach");
        UIPill(L"Not attached", 0);
        PostMessageW(g_hwnd, WM_DONE, 0, 0);
        return;
    }
    LogFmt(L"PID %u", pid);

    HANDLE hp = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ |
                            PROCESS_VM_WRITE | PROCESS_VM_OPERATION, FALSE, pid);
    if (!hp)
        hp = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);
    if (!hp) {
        LogFmt(L"OpenProcess failed err=%u", GetLastError());
        UIStatus(L"OpenProcess failed");
        UILog(L"Run as admin if needed");
        UIPill(L"Not attached", 0);
        PostMessageW(g_hwnd, WM_DONE, 0, 0);
        return;
    }

    uintptr_t base = ExtModuleBase(pid, L"RobloxPlayerBeta.exe");
    if (!base) {
        UILog(L"Module base not found");
        CloseHandle(hp);
        UIStatus(L"No module base");
        UIPill(L"Not attached", 0);
        PostMessageW(g_hwnd, WM_DONE, 0, 0);
        return;
    }
    LogFmt(L"Base 0x%016llX", (unsigned long long)base);
    {
        wchar_t ipath[MAX_PATH]{};
        DWORD n = MAX_PATH;
        if (QueryFullProcessImageNameW(hp, 0, ipath, &n))
            LogFmt(L"Path %ls", ipath);
    }

    g_game = hp;
    g_pid = pid;
    g_base = base;
    {
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
        g_modSize = 0;
        if (snap != INVALID_HANDLE_VALUE) {
            MODULEENTRY32W me{ sizeof(me) };
            if (Module32FirstW(snap, &me)) {
                do {
                    if (_wcsicmp(me.szModule, L"RobloxPlayerBeta.exe") == 0) {
                        g_modSize = (size_t)me.modBaseSize;
                        break;
                    }
                } while (Module32NextW(snap, &me));
            }
            CloseHandle(snap);
        }
        LogFmt(L"Module size 0x%X", (unsigned)g_modSize);
    }

    uintptr_t dm = ExtTryDataModel();
    g_datamodel = dm;
    if (dm) {
        LogFmt(L"DataModel 0x%016llX", (unsigned long long)dm);
        // dump a few fields to confirm layout
        for (unsigned off = 0x180; off <= 0x1C0; off += 8) {
            uint64_t v = 0;
            ExtRead(dm + off, &v, sizeof(v));
            if (v) LogFmt(L"  dm+0x%X = 0x%016llX (%llu)", off, (unsigned long long)v, (unsigned long long)v);
        }
        UILog(L"DataModel OK (heap)");
    } else {
        UILog(L"DataModel not resolved (join place / update ExtOff)");
        UILog(L"Attach still OK for external R/W");
    }

    g_attached = true;
    UIStatus(L"Attached (external)");
    UIPill(L"Attached", 1);
    if (g_btnExec) EnableWindow(g_btnExec, TRUE);
    UILog(L"External attach ready - no DLL inject");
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
    if (t == 1) { C_ACCENT = RGB(232, 121, 249); C_ACC2 = RGB(240, 171, 252); }
    else if (t == 2) { C_ACCENT = RGB(56, 189, 248); C_ACC2 = RGB(125, 211, 252); }
    else { C_ACCENT = RGB(167, 139, 250); C_ACC2 = RGB(196, 181, 253); }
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

static void FillRoundRect(HDC hdc, RECT rc, int radius, COLORREF fill, COLORREF border, int borderW) {
    HBRUSH br = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, borderW, border);
    HGDIOBJ oldB = SelectObject(hdc, br);
    HGDIOBJ oldP = SelectObject(hdc, pen);
    RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, radius, radius);
    SelectObject(hdc, oldB);
    SelectObject(hdc, oldP);
    DeleteObject(br);
    DeleteObject(pen);
}

static void DrawGlowDot(HDC hdc, int cx, int cy, int r, COLORREF c) {
    for (int i = 3; i >= 1; --i) {
        int rr = r + i * 3;
        int a = 18 * i;
        COLORREF g = RGB(
            (GetRValue(c) * a) / 255,
            (GetGValue(c) * a) / 255,
            (GetBValue(c) * a) / 255);
        HBRUSH br = CreateSolidBrush(g);
        HPEN pen = (HPEN)GetStockObject(NULL_PEN);
        HGDIOBJ oldB = SelectObject(hdc, br);
        HGDIOBJ oldP = SelectObject(hdc, pen);
        Ellipse(hdc, cx - rr, cy - rr, cx + rr, cy + rr);
        SelectObject(hdc, oldB);
        SelectObject(hdc, oldP);
        DeleteObject(br);
    }
    HBRUSH br = CreateSolidBrush(c);
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(255, 255, 255));
    HGDIOBJ oldB = SelectObject(hdc, br);
    HGDIOBJ oldP = SelectObject(hdc, pen);
    Ellipse(hdc, cx - r, cy - r, cx + r, cy + r);
    SelectObject(hdc, oldB);
    SelectObject(hdc, oldP);
    DeleteObject(br);
    DeleteObject(pen);
}

static void DrawOwnerButton(DRAWITEMSTRUCT* dis, bool primary, bool nav, bool navActive, bool themeCard, bool themeActive) {
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;
    const bool disabled = (dis->itemState & ODS_DISABLED) != 0;
    const bool pressed = (dis->itemState & ODS_SELECTED) != 0;
    const bool hot = (dis->itemState & ODS_FOCUS) != 0;
    const int id = (int)dis->CtlID;

    // soft clear
    HBRUSH clear = CreateSolidBrush(C_BG);
    FillRect(hdc, &rc, clear);
    DeleteObject(clear);

    COLORREF bg, fg, border;
    if (themeCard) {
        bg = themeActive ? RGB(28, 22, 48) : RGB(20, 16, 34);
        fg = C_TEXT;
        border = themeActive ? C_ACCENT : C_BORDER;
    } else if (primary) {
        bg = disabled ? RGB(70, 58, 110) : (pressed ? C_ACC2 : C_ACCENT);
        fg = RGB(255, 255, 255);
        border = bg;
    } else if (nav) {
        if (id == ID_HOME_NEW || id == ID_HOME_HUB || id == ID_HOME_LAUNCH || id == ID_HOME_SETTINGS) {
            // home cards
            bg = pressed ? RGB(30, 24, 52) : RGB(22, 17, 38);
            fg = C_TEXT;
            border = hot || pressed ? C_ACCENT : RGB(48, 40, 72);
        } else {
            bg = navActive ? RGB(36, 28, 62) : (pressed ? RGB(28, 22, 44) : RGB(16, 12, 28));
            fg = navActive ? C_ACC2 : C_MUTED;
            border = navActive ? C_ACCENT : RGB(16, 12, 28);
        }
    } else {
        bg = disabled ? RGB(28, 24, 40) : (pressed ? RGB(40, 32, 64) : RGB(26, 20, 44));
        fg = disabled ? C_MUTED : C_TEXT;
        border = RGB(52, 42, 78);
    }

    // card shadow (home cards)
    bool homeCard = (id == ID_HOME_NEW || id == ID_HOME_HUB || id == ID_HOME_LAUNCH || id == ID_HOME_SETTINGS);
    if (homeCard) {
        RECT sh = rc;
        OffsetRect(&sh, 0, 3);
        FillRoundRect(hdc, sh, 18, RGB(6, 4, 12), RGB(6, 4, 12), 1);
    }

    FillRoundRect(hdc, rc, homeCard ? 18 : (nav ? 14 : 12), bg, border, themeActive || navActive || homeCard ? 2 : 1);

    // left accent bar for active nav
    if (nav && navActive && !homeCard) {
        HBRUSH abr = CreateSolidBrush(C_ACCENT);
        RECT ar{ rc.left + 2, rc.top + 8, rc.left + 5, rc.bottom - 8 };
        FillRect(hdc, &ar, abr);
        DeleteObject(abr);
    }

    if (themeCard) {
        COLORREF sw = C_ACCENT;
        if (id == ID_THEME_VIOLET) sw = RGB(232, 121, 249);
        else if (id == ID_THEME_OCEAN) sw = RGB(56, 189, 248);
        else sw = RGB(167, 139, 250);
        int cx = (rc.left + rc.right) / 2;
        int cy = rc.top + 30;
        DrawGlowDot(hdc, cx, cy, 12, sw);
        wchar_t text[64]{};
        GetWindowTextW(dis->hwndItem, text, 64);
        RECT tr = rc;
        tr.top = cy + 22;
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, fg);
        HFONT oldF = (HFONT)SelectObject(hdc, themeActive ? g_fontBold : g_font);
        DrawTextW(hdc, text, -1, &tr, DT_CENTER | DT_TOP | DT_SINGLELINE);
        SelectObject(hdc, oldF);
        return;
    }

    if (homeCard) {
        COLORREF dots[] = {
            RGB(167, 139, 250), RGB(232, 121, 249),
            RGB(56, 189, 248), RGB(167, 139, 250)
        };
        COLORREF dc = dots[0];
        if (id == ID_HOME_HUB) dc = dots[1];
        else if (id == ID_HOME_LAUNCH) dc = dots[2];
        else if (id == ID_HOME_SETTINGS) dc = dots[3];
        int cx = (rc.left + rc.right) / 2;
        int cy = rc.top + 26;
        DrawGlowDot(hdc, cx, cy, 10, dc);

        const wchar_t* title = L"";
        const wchar_t* sub = L"";
        if (id == ID_HOME_NEW) { title = L"Nuovo script"; sub = L"Inizia con un file vuoto"; }
        else if (id == ID_HOME_HUB) { title = L"Hub degli script"; sub = L"Script della community"; }
        else if (id == ID_HOME_LAUNCH) { title = L"Avvia"; sub = L"Apri e collega il client"; }
        else if (id == ID_HOME_SETTINGS) { title = L"Impostazioni"; sub = L"Tema e preferenze"; }

        SetBkMode(hdc, TRANSPARENT);
        RECT tr = rc;
        tr.top = cy + 18;
        tr.bottom = rc.bottom - 28;
        SetTextColor(hdc, C_TEXT);
        HFONT oldF = (HFONT)SelectObject(hdc, g_fontBold);
        DrawTextW(hdc, title, -1, &tr, DT_CENTER | DT_TOP | DT_SINGLELINE);
        SelectObject(hdc, g_fontSmall ? g_fontSmall : g_font);
        RECT sr = rc;
        sr.top = rc.bottom - 28;
        sr.bottom = rc.bottom - 10;
        SetTextColor(hdc, C_MUTED);
        DrawTextW(hdc, sub, -1, &sr, DT_CENTER | DT_TOP | DT_SINGLELINE);
        SelectObject(hdc, oldF);
        return;
    }

    wchar_t text[64]{};
    GetWindowTextW(dis->hwndItem, text, 64);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, fg);
    HFONT font = (primary || navActive) ? g_fontBold : g_font;
    HFONT oldF = (HFONT)SelectObject(hdc, font);
    UINT fmt = DT_CENTER | DT_VCENTER | DT_SINGLELINE;
    if (nav && !primary) {
        RECT tr = rc;
        tr.left += 16;
        fmt = DT_LEFT | DT_VCENTER | DT_SINGLELINE;
        DrawTextW(hdc, text, -1, &tr, fmt);
    } else {
        DrawTextW(hdc, text, -1, &rc, fmt);
    }
    SelectObject(hdc, oldF);
}

static void Layout(HWND hwnd) {
    RECT rc{};
    GetClientRect(hwnd, &rc);
    int W = rc.right, H = rc.bottom;
    if (W < 200 || H < 200) return;

    const int side = 200;
    const int top = 56;
    const int bot = 28;
    const int toolbarH = (g_view == 0 || g_view == 1) ? 44 : 0;

    MoveWindow(g_lblBrand, 16, 14, 260, 24, TRUE);
    MoveWindow(g_btnAttach, W - 348, 10, 100, 32, TRUE);
    MoveWindow(g_btnExec, W - 236, 10, 100, 32, TRUE);
    MoveWindow(g_pill, W - 120, 14, 100, 24, TRUE);

    // sidebar nav
    int ny = top + 8;
    if (g_lblSide) MoveWindow(g_lblSide, 16, ny, side - 32, 18, TRUE);
    ny += 28;
    if (g_btnNavHome) MoveWindow(g_btnNavHome, 12, ny, side - 24, 34, TRUE);
    ny += 40;
    if (g_btnNavEditor) MoveWindow(g_btnNavEditor, 12, ny, side - 24, 34, TRUE);
    ny += 40;
    if (g_btnNavConsole) MoveWindow(g_btnNavConsole, 12, ny, side - 24, 34, TRUE);
    ny += 40;
    if (g_btnNavTheme) MoveWindow(g_btnNavTheme, 12, ny, side - 24, 34, TRUE);
    if (g_lblFolder) MoveWindow(g_lblFolder, 16, H - bot - 36, side - 32, 20, TRUE);

    int mainX = side;
    int mainW = W - side;
    int mainTop = top + toolbarH;
    int contentH = H - mainTop - bot;

    auto show = [](HWND h, bool on) { if (h) ShowWindow(h, on ? SW_SHOW : SW_HIDE); };

    // toolbar only for editor/console
    bool tb = (g_view == 0 || g_view == 1);
    show(g_btnTbExec, tb);
    show(g_btnTbClear, tb);
    show(g_btnTbCopy, tb);
    if (tb) {
        MoveWindow(g_btnTbExec, mainX + 12, top + 6, 80, 30, TRUE);
        MoveWindow(g_btnTbClear, mainX + 100, top + 6, 80, 30, TRUE);
        MoveWindow(g_btnTbCopy, mainX + 188, top + 6, 80, 30, TRUE);
    }

    // home cards
    bool home = (g_view == 3);
    show(g_lblWelcome, home);
    show(g_lblWelcomeSub, home);
    show(g_btnHomeNew, home);
    show(g_btnHomeHub, home);
    show(g_btnHomeLaunch, home);
    show(g_btnHomeSettings, home);
    if (home) {
        MoveWindow(g_lblWelcome, mainX + 32, top + 24, 400, 28, TRUE);
        MoveWindow(g_lblWelcomeSub, mainX + 32, top + 54, 400, 20, TRUE);
        int cx = mainX + 40, cy = top + 110, cw = (mainW - 96) / 2, ch = 112, gap = 18;
        if (cw > 340) cw = 340;
        MoveWindow(g_btnHomeNew, cx, cy, cw, ch, TRUE);
        MoveWindow(g_btnHomeHub, cx + cw + gap, cy, cw, ch, TRUE);
        MoveWindow(g_btnHomeLaunch, cx, cy + ch + gap, cw, ch, TRUE);
        MoveWindow(g_btnHomeSettings, cx + cw + gap, cy + ch + gap, cw, ch, TRUE);
    }

    // theme panel
    bool theme = (g_view == 2);
    show(g_lblThemeTitle, theme);
    show(g_lblThemeDesc, theme);
    show(g_btnThemeNight, theme);
    show(g_btnThemeViolet, theme);
    show(g_btnThemeOcean, theme);
    show(g_lblThemeHint, theme);
    if (theme) {
        int tx = mainX + 32, ty = top + 24;
        MoveWindow(g_lblThemeTitle, tx, ty, 400, 28, TRUE);
        MoveWindow(g_lblThemeDesc, tx, ty + 36, 480, 40, TRUE);
        MoveWindow(g_btnThemeNight, tx, ty + 100, 120, 100, TRUE);
        MoveWindow(g_btnThemeViolet, tx + 136, ty + 100, 120, 100, TRUE);
        MoveWindow(g_btnThemeOcean, tx + 272, ty + 100, 120, 100, TRUE);
        MoveWindow(g_lblThemeHint, tx, ty + 220, 480, 40, TRUE);
    }

    if (g_view == 0) {
        int edH = (contentH * 2) / 3;
        MoveWindow(g_editor, mainX, mainTop, mainW, edH, TRUE);
        MoveWindow(g_log, mainX, mainTop + edH, mainW, contentH - edH, TRUE);
        show(g_editor, true);
        show(g_log, true);
    } else if (g_view == 1) {
        MoveWindow(g_editor, mainX, mainTop, mainW, 1, TRUE);
        MoveWindow(g_log, mainX, mainTop, mainW, contentH, TRUE);
        show(g_editor, false);
        show(g_log, true);
    } else {
        show(g_editor, false);
        show(g_log, false);
    }

    if (g_status) MoveWindow(g_status, 12, H - 22, W - 24, 18, TRUE);

    // force paint
    HWND inv[] = {
        g_btnNavHome, g_btnNavEditor, g_btnNavConsole, g_btnNavTheme,
        g_btnAttach, g_btnExec, g_btnHomeNew, g_btnHomeHub, g_btnHomeLaunch, g_btnHomeSettings,
        g_btnTbExec, g_btnTbClear, g_btnTbCopy
    };
    for (HWND h : inv) if (h) { ShowWindow(h, SW_SHOW); InvalidateRect(h, nullptr, TRUE); }
    // re-hide those that should be hidden
    if (!home) {
        show(g_btnHomeNew, false); show(g_btnHomeHub, false);
        show(g_btnHomeLaunch, false); show(g_btnHomeSettings, false);
        show(g_lblWelcome, false); show(g_lblWelcomeSub, false);
    }
    if (!tb) { show(g_btnTbExec, false); show(g_btnTbClear, false); show(g_btnTbCopy, false); }
    if (!theme) {
        show(g_lblThemeTitle, false); show(g_lblThemeDesc, false);
        show(g_btnThemeNight, false); show(g_btnThemeViolet, false);
        show(g_btnThemeOcean, false); show(g_lblThemeHint, false);
    }
    if (g_view != 0) show(g_editor, g_view == 0);
    if (g_view == 0) { show(g_editor, true); show(g_log, true); }
    else if (g_view == 1) { show(g_editor, false); show(g_log, true); }
    else { show(g_editor, false); show(g_log, false); }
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
            return CreateWindowExW(0, L"BUTTON", text,
                                   WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                   0, 0, 80, 28, hwnd, (HMENU)(INT_PTR)id, g_hInst, nullptr);
        };

        g_lblBrand = mkStatic(L"ASTRIX");
        SendMessageW(g_lblBrand, WM_SETFONT, (WPARAM)g_fontBold, TRUE);
        g_btnAttach = mkBtn(L"Attach", ID_ATTACH);
        g_btnExec = mkBtn(L"Execute", ID_EXEC);
        EnableWindow(g_btnExec, FALSE);
        g_pill = mkStatic(L"Not attached");
        SendMessageW(g_pill, WM_SETFONT, (WPARAM)g_fontSmall, TRUE);
        g_lblSide = mkStatic(L"WORKSPACE");
        SendMessageW(g_lblSide, WM_SETFONT, (WPARAM)g_fontSmall, TRUE);
        g_btnNavHome = mkBtn(L"  Home", ID_NAV_HOME);
        g_btnNavEditor = mkBtn(L"  Editor", ID_NAV_EDITOR);
        g_btnNavConsole = mkBtn(L"  Console", ID_NAV_CONSOLE);
        g_btnNavTheme = mkBtn(L"  Theme", ID_NAV_THEME);
        g_lblFolder = mkStatic(L"Local project");

        g_btnTbExec = CreateWindowExW(0, L"BUTTON", L"Esegui",
            WS_CHILD | BS_PUSHBUTTON, 0, 0, 80, 28, hwnd, (HMENU)ID_TB_EXEC, g_hInst, nullptr);
        g_btnTbClear = CreateWindowExW(0, L"BUTTON", L"Svuota",
            WS_CHILD | BS_PUSHBUTTON, 0, 0, 80, 28, hwnd, (HMENU)ID_TB_CLEAR, g_hInst, nullptr);
        g_btnTbCopy = CreateWindowExW(0, L"BUTTON", L"Copia",
            WS_CHILD | BS_PUSHBUTTON, 0, 0, 80, 28, hwnd, (HMENU)ID_TB_COPY, g_hInst, nullptr);
        SendMessageW(g_btnTbExec, WM_SETFONT, (WPARAM)g_font, TRUE);
        SendMessageW(g_btnTbClear, WM_SETFONT, (WPARAM)g_font, TRUE);
        SendMessageW(g_btnTbCopy, WM_SETFONT, (WPARAM)g_font, TRUE);

        g_lblWelcome = mkStatic(L"Benvenuto in Astrix");
        SendMessageW(g_lblWelcome, WM_SETFONT, (WPARAM)g_fontBold, TRUE);
        g_lblWelcomeSub = mkStatic(L"Editor  |  client  |  script hub");
        SendMessageW(g_lblWelcomeSub, WM_SETFONT, (WPARAM)g_font, TRUE);

        g_btnHomeNew = mkBtn(L"Nuovo script", ID_HOME_NEW);
        g_btnHomeHub = mkBtn(L"Hub degli script", ID_HOME_HUB);
        g_btnHomeLaunch = mkBtn(L"Avvia", ID_HOME_LAUNCH);
        g_btnHomeSettings = mkBtn(L"Impostazioni", ID_HOME_SETTINGS);
        SendMessageW(g_lblFolder, WM_SETFONT, (WPARAM)g_fontSmall, TRUE);

        g_lblThemeTitle = mkStatic(L"Color accents");
        SendMessageW(g_lblThemeTitle, WM_SETFONT, (WPARAM)g_fontBold, TRUE);
        g_lblThemeDesc = mkStatic(L"Three palettes from the Astrix preview. Accent only - layout stays locked.");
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
            L"-- Astrix / Workspace\r\n-- Demo file - Attach Roblox, then Execute\r\n\r\n"
            L"local project = {\r\n  name  = \"Astrix UI\",\r\n  theme = \"Night\",\r\n  mode  = \"preview\"\r\n}\r\n\r\n"
            L"print(\"Hello from Astrix\")\r\n",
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
        g_view = 3;
        Layout(hwnd);
        UILog(L"[ok] Astrix ready");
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
        bool nav = (id == ID_NAV_HOME || id == ID_NAV_EDITOR || id == ID_NAV_CONSOLE || id == ID_NAV_THEME
            || id == ID_HOME_NEW || id == ID_HOME_HUB || id == ID_HOME_LAUNCH || id == ID_HOME_SETTINGS);
        bool navActive = (id == ID_NAV_HOME && g_view == 3) ||
                         (id == ID_NAV_EDITOR && g_view == 0) ||
                         (id == ID_NAV_CONSOLE && g_view == 1) ||
                         (id == ID_NAV_THEME && g_view == 2);
        bool themeCard = (id == ID_THEME_NIGHT || id == ID_THEME_VIOLET || id == ID_THEME_OCEAN);
        bool themeActive = (id == ID_THEME_NIGHT && g_theme == 0) ||
                           (id == ID_THEME_VIOLET && g_theme == 1) ||
                           (id == ID_THEME_OCEAN && g_theme == 2);
        if (id == ID_ATTACH) DrawOwnerButton(dis, true, false, false, false, false);
        else if (id == ID_EXEC) DrawOwnerButton(dis, false, false, false, false, false);
        else if (themeCard) DrawOwnerButton(dis, false, false, false, true, themeActive);
        else DrawOwnerButton(dis, false, nav, navActive, false, false);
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
        
        if (id == ID_NAV_HOME) { g_view = 3; Layout(hwnd); UIStatus(L"Home"); return 0; }
        if (id == ID_HOME_NEW) {
            g_view = 0;
            SetWindowTextW(g_editor, L"-- Astrix\r\nprint(\"Hello from Astrix\")\r\n");
            Layout(hwnd); UIStatus(L"Nuovo script"); return 0;
        }
        if (id == ID_HOME_HUB) { UIStatus(L"Hub (presto)"); UILog(L"Hub non collegato"); return 0; }
        if (id == ID_HOME_LAUNCH || id == ID_TB_EXEC) {
            // same as attach-ish / exec
        }
        if (id == ID_HOME_SETTINGS) { g_view = 2; Layout(hwnd); UIStatus(L"Tema / impostazioni"); return 0; }
        if (id == ID_TB_CLEAR) {
            SetWindowTextW(g_editor, L"");
            UIStatus(L"Svuotato");
            return 0;
        }
        if (id == ID_TB_COPY) {
            int n = GetWindowTextLengthW(g_editor);
            std::wstring w(n + 1, 0);
            GetWindowTextW(g_editor, &w[0], n + 1);
            if (OpenClipboard(hwnd)) {
                EmptyClipboard();
                HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, (n + 1) * sizeof(wchar_t));
                if (h) {
                    memcpy(GlobalLock(h), w.c_str(), (n + 1) * sizeof(wchar_t));
                    GlobalUnlock(h);
                    SetClipboardData(CF_UNICODETEXT, h);
                }
                CloseClipboard();
                UIStatus(L"Copiato");
            }
            return 0;
        }
        if (id == ID_TB_EXEC) {
            // fall through to execute by posting
            PostMessageW(hwnd, WM_COMMAND, ID_EXEC, 0);
            return 0;
        }

        if (id == ID_NAV_EDITOR) { g_view = 0; Layout(hwnd); UIStatus(L"Editor"); return 0; }
        if (id == ID_NAV_CONSOLE) { g_view = 1; Layout(hwnd); UIStatus(L"Console"); return 0; }
        if (id == ID_NAV_THEME) { g_view = 2; Layout(hwnd); UIStatus(L"Theme"); return 0; }
        if (id == ID_THEME_NIGHT) { ApplyTheme(0); UIStatus(L"Theme - Night"); return 0; }
        if (id == ID_THEME_VIOLET) { ApplyTheme(1); UIStatus(L"Theme - Violet"); return 0; }
        if (id == ID_THEME_OCEAN) { ApplyTheme(2); UIStatus(L"Theme - Ocean"); return 0; }
        if (id == ID_ATTACH) {
            if (g_busy.exchange(true)) return 0;
            EnableWindow(g_btnAttach, FALSE);
            InvalidateRect(g_btnAttach, nullptr, TRUE);
            std::thread([] { AttachWorker(); }).detach();
            return 0;
        }
        if (id == ID_EXEC) {
            if (!g_attached) { UILog(L"[err] Attach first"); return 0; }
            int n = GetWindowTextLengthW(g_editor);
            std::wstring w(n + 1, 0);
            GetWindowTextW(g_editor, &w[0], n + 1);
            w.resize(n);
            std::string script;
            script.reserve(w.size());
            for (wchar_t c : w) {
                if (c == 0x0D) continue;
                script.push_back(c < 128 ? (char)c : '?');
            }
            UILog(L"[info] Execute (external)...");
            LogFmt(L"Script %u bytes", (unsigned)script.size());
            if (g_datamodel)
                LogFmt(L"DataModel 0x%016llX", (unsigned long long)g_datamodel);
            else
                UILog(L"[warn] DataModel unknown");

            if (g_game && g_base) {
                UILog(L"[info] External path active - no pipe");
                bool ok = ExternalExecute(script);
                UIStatus(ok ? L"Executed" : L"Execute incomplete");
                return 0;
            }

            bool ok = PostScript(script);
            UILog(ok ? L"[ok] Script sent (pipe)" : L"[err] Execute failed (no pipe)");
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
        // deep base
        HBRUSH base = CreateSolidBrush(RGB(10, 8, 16));
        FillRect(hdc, &rc, base);
        DeleteObject(base);
        // top bar
        RECT top{ 0, 0, rc.right, 56 };
        HBRUSH topBr = CreateSolidBrush(RGB(12, 10, 20));
        FillRect(hdc, &top, topBr);
        DeleteObject(topBr);
        // sidebar
        RECT side{ 0, 56, 200, rc.bottom - 28 };
        HBRUSH sideBr = CreateSolidBrush(RGB(12, 9, 20));
        FillRect(hdc, &side, sideBr);
        DeleteObject(sideBr);
        // subtle accent wash on home content
        if (g_view == 3) {
            RECT wash{ 200, 56, rc.right, rc.bottom - 28 };
            HBRUSH wbr = CreateSolidBrush(RGB(14, 10, 24));
            FillRect(hdc, &wash, wbr);
            DeleteObject(wbr);
        }
        // separators
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(38, 32, 58));
        HPEN old = (HPEN)SelectObject(hdc, pen);
        MoveToEx(hdc, 0, 55, nullptr); LineTo(hdc, rc.right, 55);
        MoveToEx(hdc, 199, 56, nullptr); LineTo(hdc, 199, rc.bottom - 28);
        MoveToEx(hdc, 0, rc.bottom - 28, nullptr); LineTo(hdc, rc.right, rc.bottom - 28);
        SelectObject(hdc, old);
        DeleteObject(pen);
        // top accent line
        HPEN ap = CreatePen(PS_SOLID, 2, C_ACCENT);
        old = (HPEN)SelectObject(hdc, ap);
        MoveToEx(hdc, 0, 0, nullptr); LineTo(hdc, rc.right, 0);
        SelectObject(hdc, old);
        DeleteObject(ap);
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
    wc.lpszClassName = L"AstrixWorkspace";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    RegisterClassExW(&wc);

    int sw = GetSystemMetrics(SM_CXSCREEN);
    int sh = GetSystemMetrics(SM_CYSCREEN);
    int w = 1100, h = 700;
    g_hwnd = CreateWindowExW(0, wc.lpszClassName, L"Astrix",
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
