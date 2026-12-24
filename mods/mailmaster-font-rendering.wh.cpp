// ==WindhawkMod==
// @id              mailmaster-font-rendering
// @name            MailMaster Font Rendering
// @description     Improves MailMaster text rendering with the installed hinted MiSans fonts and Qt's native DirectWrite path, without changing its files.
// @version         1.1.0
// @author          EastMG
// @github          https://github.com/EastMG
// @license         MIT
// @include         mailmaster.exe
// @architecture    x86
// @compilerOptions -lkernel32 -luser32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# MailMaster Font Rendering

Memory-only font rendering correction for 32-bit NetEase MailMaster on Windows.
It makes the app use the hinted MiSans fonts that you installed system-wide,
with DirectWrite fractional positioning and proper regular/bold face selection.

## What it does

At process startup, in memory only:

- switches MailMaster's Qt font engine from the bundled FreeType path to native
  DirectWrite;
- changes DirectWrite's antialiasing mode to `NATURAL_SYMMETRIC` (mode 5);
- repairs the theme's malformed family string `Microsoft YaHei, NSimSun` to
  `Microsoft YaHei UI`, preserving the original CSS weight.

MailMaster's DLLs, theme resource and shortcuts are never modified. Every
process starts from the official files; edits disappear when it exits.

## Requirements

- Windows 10 or 11 with Windhawk 1.7.3 or newer.
- NetEase MailMaster 32-bit. Verified with **5.7.5.1011** and **5.7.6.1003**.
- The system-wide hinted MiSans replacement for Microsoft YaHei UI must already
  be installed. This mod does not install or modify fonts.

## Compatibility and diagnostics

The mod matches runtime signatures and validates the expected bytes before
writing. It works on MailMaster processes launched by any method, including
after an in-app official update. Only the UI main process is modified; Chromium
helper processes are skipped.

If a future MailMaster update changes the Qt engine branches or theme data, the
affected patch is skipped safely and a diagnostic log is written to
`%TEMP%\MailMasterFontRendering.log`. A mod update may then be needed.

There are no mod settings. After disabling or removing the mod, restart
MailMaster to return the process to its original in-memory state.

Source, design notes and validation: https://github.com/EastMG/mailmaster-font-rendering
*/
// ==/WindhawkModReadme==

#include <windhawk_api.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

// This mod is for the 32-bit main MailMaster process. Windhawk also injects
// into its --type= helper processes because they share the executable name;
// those processes do not own the UI and are left completely untouched.
static volatile LONG g_active = 0;
static volatile LONG g_stop = 0;
static HANDLE g_thread = nullptr;
static PVOID g_notifyCookie = nullptr;
static volatile LONG g_masterDone = 0;
static volatile LONG g_qwinDone = 0;
static volatile LONG g_themeDone = 0;
static DWORD g_startTick = 0;
static WCHAR g_logPath[MAX_PATH];

static void InitLogPath() {
    WCHAR temp[MAX_PATH];
    DWORD n = GetTempPathW(MAX_PATH, temp);
    if (n > 0 && n + 34 < MAX_PATH) {
        wcscpy_s(g_logPath, temp);
        wcscat_s(g_logPath, L"MailMasterFontRendering.log");
    }
}

static void FileLog(const char* text) {
    if (!g_logPath[0]) return;
    HANDLE h = CreateFileW(g_logPath, FILE_APPEND_DATA,
                           FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    SYSTEMTIME st;
    GetLocalTime(&st);
    char line[1024];
    int n = snprintf(line, sizeof(line), "%04u-%02u-%02u %02u:%02u:%02u.%03u [%lu] %s\r\n",
                     st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
                     st.wMilliseconds, (unsigned long)GetCurrentProcessId(), text);
    if (n > 0) {
        DWORD written = 0;
        if (n > (int)sizeof(line)) n = (int)sizeof(line);
        WriteFile(h, line, (DWORD)n, &written, nullptr);
    }
    CloseHandle(h);
}

static void LogFmt(const char* fmt, ...) {
    char message[760];
    va_list args;
    va_start(args, fmt);
    vsnprintf(message, sizeof(message), fmt, args);
    va_end(args);
    FileLog(message);
}

static bool WriteMemory(void* address, const void* source, size_t length, DWORD protect) {
    DWORD oldProtect = 0;
    if (!VirtualProtect(address, length, protect, &oldProtect)) {
        LogFmt("VirtualProtect(%p,%u) failed err=%lu", address, (unsigned)length, GetLastError());
        return false;
    }
    memcpy(address, source, length);
    DWORD ignored = 0;
    VirtualProtect(address, length, oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), address, length);
    return true;
}

static size_t ImageSize(HMODULE module) {
    auto base = (const unsigned char*)module;
    auto dos = (const IMAGE_DOS_HEADER*)base;
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return 0;
    auto nt = (const IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return 0;
    return nt->OptionalHeader.SizeOfImage;
}

// qwindows.dll: the 37-byte signature covers both branches which choose the
// DirectWrite antialiasing mode. It deliberately excludes the relocated IAT
// address, so the same signature works at any load address.
static const unsigned char kQPattern[] = {
    0x84, 0xC0, 0x74, 0x04, 0x85, 0xF6, 0x74, 0x11, 0x83, 0xEE, 0x01, 0x74,
    0x13, 0x83, 0xEE, 0x01, 0x74, 0x07, 0xBA, 0x02, 0x00, 0x00, 0x00, 0xEB,
    0x0C, 0xBA, 0x04, 0x00, 0x00, 0x00, 0xEB, 0x05, 0xBA, 0x05, 0x00, 0x00,
    0x00
};
static const size_t kQOpcodeRel = 7;      // RVA 0x60b00 / 0x61c45 in the tested build
static const size_t kQImmediateRel = 19;  // RVA 0x60b0c / 0x61c51

static void PatchQwindows() {
    if (InterlockedCompareExchange(&g_qwinDone, 0, 0)) return;
    HMODULE module = GetModuleHandleW(L"qwindows.dll");
    if (!module) return;
    size_t size = ImageSize(module);
    auto base = (unsigned char*)module;
    if (!size || size < sizeof(kQPattern)) {
        InterlockedExchange(&g_qwinDone, 1);
        LogFmt("QWINDOWS failed: invalid image size %u", (unsigned)size);
        return;
    }
    int hits = 0;
    unsigned char* sites[4] = {};
    for (size_t i = 0; i + sizeof(kQPattern) <= size; ++i) {
        if (base[i] == kQPattern[0] && memcmp(base + i, kQPattern, sizeof(kQPattern)) == 0) {
            if (hits < 4) sites[hits] = base + i;
            ++hits;
            i += sizeof(kQPattern) - 1;
        }
    }
    if (hits != 2) {
        InterlockedExchange(&g_qwinDone, 1);
        LogFmt("QWINDOWS unsupported: signature hits=%d (expected 2), module base=%p size=%u",
               hits, base, (unsigned)size);
        return;
    }
    bool anyOriginal = false;
    for (int k = 0; k < 2; ++k) {
        unsigned char opcode = sites[k][kQOpcodeRel];
        unsigned char immediate = sites[k][kQImmediateRel];
        if (opcode == 0x11 && immediate == 0x02) anyOriginal = true;
        else if (!(opcode == 0x0A && immediate == 0x05)) {
            InterlockedExchange(&g_qwinDone, 1);
            LogFmt("QWINDOWS unsupported branch bytes at %p: opcode=%02x immediate=%02x",
                   sites[k], opcode, immediate);
            return;
        }
    }
    if (!anyOriginal) {
        InterlockedExchange(&g_qwinDone, 1);
        LogFmt("QWINDOWS already mode5 in memory");
        return;
    }
    const unsigned char op5 = 0x0A;
    const unsigned char imm5 = 0x05;
    bool ok = true;
    for (int k = 0; k < 2; ++k) {
        if (sites[k][kQOpcodeRel] == 0x11) ok &= WriteMemory(sites[k] + kQOpcodeRel, &op5, 1, PAGE_EXECUTE_READWRITE);
        if (sites[k][kQImmediateRel] == 0x02) ok &= WriteMemory(sites[k] + kQImmediateRel, &imm5, 1, PAGE_EXECUTE_READWRITE);
    }
    InterlockedExchange(&g_qwinDone, 1);
    LogFmt("QWINDOWS %s: directwrite mode 5 at %p (opcode) / %p (immediate); base=%p size=%u",
           ok ? "PATCHED" : "FAILED", sites[0] + kQOpcodeRel, sites[0] + kQImmediateRel,
           base, (unsigned)size);
}

static void PatchMastercore() {
    if (InterlockedCompareExchange(&g_masterDone, 0, 0)) return;
    HMODULE module = GetModuleHandleW(L"mastercore.dll");
    if (!module) return;
    size_t size = ImageSize(module);
    auto base = (unsigned char*)module;
    static const char kOrig[] = "windows:fontengine=freetype";
    static const char kNative[] = "windows:fontengine=native";
    if (!size || size < sizeof(kOrig)) {
        InterlockedExchange(&g_masterDone, 1);
        LogFmt("MASTERCORE failed: invalid image size %u", (unsigned)size);
        return;
    }
    const size_t origLen = sizeof(kOrig) - 1;
    int hits = 0;
    unsigned char* site = nullptr;
    for (size_t i = 0; i + origLen <= size; ++i) {
        if (base[i] == 'w' && memcmp(base + i, kOrig, origLen) == 0) {
            if (!site) site = base + i;
            ++hits;
            i += origLen - 1;
        }
    }
    if (hits != 1 || !site) {
        InterlockedExchange(&g_masterDone, 1);
        LogFmt("MASTERCORE unsupported: pattern hits=%d module base=%p size=%u", hits, base, (unsigned)size);
        return;
    }
    // Both source and destination are the same length: freetype -> native\0\0.
    const size_t engineValueOffset = sizeof("windows:fontengine=") - 1; // 19
    unsigned char replacement[8];
    memcpy(replacement, kNative + engineValueOffset, 6); // "native"
    replacement[6] = 0;
    replacement[7] = 0;
    bool ok = WriteMemory(site + engineValueOffset, replacement, 8, PAGE_READWRITE);
    InterlockedExchange(&g_masterDone, 1);
    LogFmt("MASTERCORE %s: %s -> native at RVA 0x%x (base=%p, elapsed=%lu ms)",
           ok ? "PATCHED" : "FAILED", kOrig, (unsigned)(site - base), base, GetTickCount() - g_startTick);
}

typedef struct _MY_UNICODE_STRING {
    USHORT Length;
    USHORT MaximumLength;
    PWSTR Buffer;
} MY_UNICODE_STRING;
typedef struct _MY_LDR_DLL_NOTIFICATION_DATA {
    ULONG Flags;
    const MY_UNICODE_STRING* FullDllName;
    const MY_UNICODE_STRING* BaseDllName;
    PVOID DllBase;
    ULONG SizeOfImage;
} MY_LDR_DLL_NOTIFICATION_DATA;
typedef VOID (NTAPI *MY_PLDR_NOTIFY_FUNCTION)(ULONG, const MY_LDR_DLL_NOTIFICATION_DATA*, PVOID);
typedef LONG (NTAPI *MY_PLDR_REGISTER_FUNCTION)(ULONG, MY_PLDR_NOTIFY_FUNCTION, PVOID, PVOID*);
typedef LONG (NTAPI *MY_PLDR_UNREGISTER_FUNCTION)(PVOID);
static MY_PLDR_UNREGISTER_FUNCTION g_unregisterNotification = nullptr;

static bool NameEquals(const MY_UNICODE_STRING* name, const wchar_t* literal) {
    if (!name || !name->Buffer) return false;
    size_t n = wcslen(literal);
    if (name->Length != n * sizeof(wchar_t)) return false;
    return _wcsnicmp(name->Buffer, literal, n) == 0;
}

static VOID NTAPI DllNotification(ULONG reason, const MY_LDR_DLL_NOTIFICATION_DATA* data, PVOID) {
    if (reason != 1 || !data || !data->BaseDllName) return; // 1 = loaded
    if (NameEquals(data->BaseDllName, L"mastercore.dll")) {
        PatchMastercore();
    } else if (NameEquals(data->BaseDllName, L"qwindows.dll")) {
        PatchQwindows();
    }
}

// The original theme literal lives in the heap copy of res/themes/default.rcc
// loaded by Qt. Patch it in place in that buffer before/while it is parsed.
static const char kOldCss[] = "font-family: \"Microsoft YaHei, NSimSun\";";
static const char kNewCss[] = "font-family: \"Microsoft YaHei UI\";      ";

static bool TryPatchTheme() {
    const size_t oldLen = sizeof(kOldCss) - 1;
    if (oldLen != 40 || sizeof(kNewCss) - 1 != oldLen) return false;
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    uintptr_t cursor = (uintptr_t)si.lpMinimumApplicationAddress;
    uintptr_t highest = (uintptr_t)si.lpMaximumApplicationAddress;
    int candidates = 0;
    unsigned char* foundSite = nullptr;
    DWORD foundProtect = 0;
    while (cursor < highest) {
        MEMORY_BASIC_INFORMATION mbi;
        if (!VirtualQuery((LPCVOID)cursor, &mbi, sizeof(mbi))) break;
        uintptr_t base = (uintptr_t)mbi.BaseAddress;
        size_t regionSize = mbi.RegionSize;
        if (regionSize == 0) break;
        DWORD p = mbi.Protect & 0xFF;
        bool writable = p == PAGE_READWRITE || p == PAGE_WRITECOPY ||
                        p == PAGE_EXECUTE_READWRITE || p == PAGE_EXECUTE_WRITECOPY;
        // The RCC allocation is an 8.06 MiB standalone region. Keep the hot
        // path narrow; retry with a wider filter in the caller after startup.
        if (mbi.State == MEM_COMMIT && writable && !(mbi.Protect & PAGE_GUARD) &&
            regionSize >= 8u * 1024 * 1024 && regionSize <= 64u * 1024 * 1024) {
            ++candidates;
            auto bytes = (unsigned char*)base;
            for (size_t i = 0; i + oldLen <= regionSize; ++i) {
                if (bytes[i] == 'f' && memcmp(bytes + i, kOldCss, oldLen) == 0) {
                    foundSite = bytes + i;
                    foundProtect = mbi.Protect;
                    break;
                }
            }
        }
        uintptr_t next = base + regionSize;
        if (next <= cursor) break;
        cursor = next;
        if (foundSite) break;
    }
    if (!foundSite) return false;
    if (memcmp(kNewCss, kOldCss, oldLen) == 0) return false;
    if (!WriteMemory(foundSite, kNewCss, oldLen, PAGE_READWRITE)) return false;
    InterlockedExchange(&g_themeDone, 1);
    LogFmt("THEME PATCHED in-memory RCC declaration at %p; candidates=%d elapsed=%lu ms",
           foundSite, candidates, GetTickCount() - g_startTick);
    return true;
}

static DWORD WINAPI ThemeWatcher(void*) {
    unsigned attempts = 0;
    while (!InterlockedCompareExchange(&g_stop, 0, 0) && !InterlockedCompareExchange(&g_themeDone, 0, 0)) {
        if (TryPatchTheme()) break;
        ++attempts;
        if (attempts == 2000) {
            LogFmt("THEME not found after %u attempts (%lu ms); giving up without changing memory",
                   attempts, GetTickCount() - g_startTick);
            break;
        }
        Sleep(attempts < 50 ? 1 : 2);
    }
    return 0;
}

static bool IsMainUiProcess() {
    const wchar_t* cmd = GetCommandLineW();
    return cmd && !wcsstr(cmd, L"--type=");
}

BOOL Wh_ModInit() {
    g_startTick = GetTickCount();
    InitLogPath();
    if (!IsMainUiProcess()) return FALSE;
    g_active = 1;
    LogFmt("INIT uid main process");
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (ntdll) {
        auto reg = (MY_PLDR_REGISTER_FUNCTION)GetProcAddress(ntdll, "LdrRegisterDllNotification");
        g_unregisterNotification = (MY_PLDR_UNREGISTER_FUNCTION)GetProcAddress(ntdll, "LdrUnregisterDllNotification");
        if (reg) {
            LONG status = reg(0, DllNotification, nullptr, &g_notifyCookie);
            LogFmt("DllNotification register status=0x%lx cookie=%p", (unsigned long)status, g_notifyCookie);
        } else {
            LogFmt("DllNotification register API missing");
        }
    }
    // Modules may already be present if Windhawk attached later than loader.
    PatchMastercore();
    PatchQwindows();
    g_thread = CreateThread(nullptr, 0, ThemeWatcher, nullptr, 0, nullptr);
    LogFmt("ThemeWatcher thread=%p", g_thread);
    return TRUE;
}

void Wh_ModUninit() {
    if (!g_active) return;
    InterlockedExchange(&g_stop, 1);
    if (g_notifyCookie && g_unregisterNotification) {
        g_unregisterNotification(g_notifyCookie);
        g_notifyCookie = nullptr;
    }
    if (g_thread) {
        WaitForSingleObject(g_thread, 3000);
        CloseHandle(g_thread);
        g_thread = nullptr;
    }
    LogFmt("UNINIT (in-memory changes remain until process exit)");
}
