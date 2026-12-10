// Limits how often Revelations' main loop calls SteamAPI_RunCallbacks.
// Under FEX on Apple Silicon every call takes a steamclient lock whose word straddles a
// 16-byte boundary, so each lock/unlock traps; the loop calls it on every spin.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef void(__cdecl *RunCallbacksFn)(void);

static RunCallbacksFn *run_callbacks_slot = (RunCallbacksFn *)0xfbd468; // Revelations' steam_api import
static RunCallbacksFn real_run_callbacks; // Revelations 2: the import's original target
static LONGLONG min_ticks;   // 0 = no limit
static DWORD idle_sleep_ms; // sleep on a loop pass that skips the call; 0 = spin as the game does
static LONGLONG last_run;
static LONG calls, runs;
static LONGLONG next_report, report_ticks;
static FILE *log_file;
static int reports_left = 30;

static LONGLONG now(void)
{
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart;
}

static void __cdecl limited_run_callbacks(void)
{
    const LONGLONG t = now();
    calls++;
    if (!min_ticks || t - last_run >= min_ticks) {
        last_run = t;
        runs++;
        if (real_run_callbacks)
            real_run_callbacks();
        else
            (*run_callbacks_slot)();
    } else if (idle_sleep_ms) {
        // ponytail: the loop otherwise spins ~1M passes/s at the title; a 2 ms nap caps it near 500/s,
        // far above the 60-120 frames it paces. Set it to 1 or 0 if frame pacing judders.
        Sleep(idle_sleep_ms);
    }
    // ponytail: main-thread only (the game's loop), so plain counters are enough.
    if (log_file && t >= next_report) {
        fprintf(log_file, "calls/s=%ld runs/s=%ld\n", (long)(calls / 2), (long)(runs / 2));
        fflush(log_file);
        calls = runs = 0;
        next_report = t + report_ticks;
        if (--reports_left == 0) {
            fclose(log_file);
            log_file = NULL;
        }
    }
}

static void module_path(HINSTANCE module, const char *ext, char *out, DWORD size)
{
    DWORD n = GetModuleFileNameA(module, out, size);
    char *dot = strrchr(out, '.');
    if (n && dot)
        lstrcpyA(dot, ext);
}

// Revelations 2: SteamStub decrypts the code and fills the imports after the loader runs, so wait for the
// import slot to hold the real SteamAPI_RunCallbacks, then swap it for the wrapper in one aligned write.
static DWORD WINAPI hook_rev2_import(LPVOID unused)
{
    (void)unused;
    RunCallbacksFn *slot = (RunCallbacksFn *)0x123f49c;
    for (int tick = 0; tick < 1200; ++tick, Sleep(50)) {
        HMODULE steam_api = GetModuleHandleA("steam_api.dll");
        RunCallbacksFn real = steam_api ? (RunCallbacksFn)(void *)GetProcAddress(steam_api, "SteamAPI_RunCallbacks") : NULL;
        if (!real || *slot != real)
            continue;
        real_run_callbacks = real;
        DWORD old;
        if (!VirtualProtect(slot, sizeof *slot, PAGE_READWRITE, &old))
            break;
        InterlockedCompareExchangePointer((PVOID *)slot, (PVOID)limited_run_callbacks, (PVOID)real);
        VirtualProtect(slot, sizeof *slot, old, &old);
        if (log_file)
            fprintf(log_file, "import hooked after %d ms\n", tick * 50);
        return 0;
    }
    if (log_file)
        fprintf(log_file, "import not found, not hooked\n");
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason != DLL_PROCESS_ATTACH)
        return TRUE;
    DisableThreadLibraryCalls(module);

    const BYTE *base = (const void *)GetModuleHandleW(NULL);
    if (base != (const void *)0x400000)
        return TRUE;
    const IMAGE_NT_HEADERS32 *pe = (const void *)(base + ((const IMAGE_DOS_HEADER *)base)->e_lfanew);
    if (pe->FileHeader.Machine != IMAGE_FILE_MACHINE_I386)
        return TRUE;
    const BOOL rev1 = pe->FileHeader.TimeDateStamp == 0x65a78e7e && pe->OptionalHeader.SizeOfImage == 0xe1a000;
    const BOOL rev2 = pe->FileHeader.TimeDateStamp == 0x5c9057ac && pe->OptionalHeader.SizeOfImage == 0x1210000;
    if (!rev1 && !rev2)
        return TRUE;

    char path[MAX_PATH];
    module_path(module, ".ini", path, sizeof path);
    const UINT per_second = GetPrivateProfileIntA("SteamCallbacks", "MaxPerSecond", 120, path);
    LARGE_INTEGER freq;
    QueryPerformanceFrequency(&freq);
    min_ticks = per_second ? freq.QuadPart / per_second : 0;
    idle_sleep_ms = GetPrivateProfileIntA("SteamCallbacks", "IdleSleepMs", 2, path);
    report_ticks = freq.QuadPart * 2;
    next_report = now() + report_ticks;
    module_path(module, ".log", path, sizeof path);
    log_file = fopen(path, "w");
    if (log_file)
        fprintf(log_file, "SteamThrottle 0.3.0 MaxPerSecond=%u IdleSleepMs=%lu\n", per_second, (unsigned long)idle_sleep_ms);

    if (rev2) {
        HANDLE thread = CreateThread(NULL, 0, hook_rev2_import, NULL, 0, NULL);
        if (thread)
            CloseHandle(thread);
        return TRUE;
    }

    // Main loop: call dword ptr [SteamAPI_RunCallbacks] -> call limited_run_callbacks; nop
    BYTE *site = (BYTE *)0x9bca84;
    static const BYTE original[] = {0xff, 0x15, 0x68, 0xd4, 0xfb, 0x00};
    DWORD old;
    if (memcmp(site, original, sizeof original) ||
        !VirtualProtect(site, sizeof original, PAGE_EXECUTE_READWRITE, &old)) {
        if (log_file)
            fprintf(log_file, "call site not found, not patched\n");
        return TRUE;
    }
    const DWORD rel = (uintptr_t)limited_run_callbacks - ((uintptr_t)site + 5);
    site[0] = 0xe8;
    memcpy(site + 1, &rel, sizeof rel);
    site[5] = 0x90;
    FlushInstructionCache(GetCurrentProcess(), site, sizeof original);
    VirtualProtect(site, sizeof original, old, &old);
    return TRUE;
}
