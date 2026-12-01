#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>
#include <MinHook.h>
#include <cmath>
#include <cwchar>
#include <atomic>
#include "clock.hpp"

namespace {
using Qpc = BOOL (WINAPI*)(LARGE_INTEGER*);
using Tick = DWORD (WINAPI*)();
using Tick64 = ULONGLONG (WINAPI*)();
using SleepFn = VOID (WINAPI*)(DWORD);
using SdlDelay = void (__cdecl*)(unsigned int);

Qpc real_qpc = nullptr;
Tick real_tick = nullptr, real_mm = nullptr;
Tick64 real_tick64 = nullptr;
SleepFn real_sleep = nullptr;
SdlDelay real_sdl_delay = nullptr;
SRWLOCK clock_lock = SRWLOCK_INIT;
VirtualClock clock_state;
long long frequency = 0;
std::atomic<int> speed_value{1};
std::atomic<bool> ready{false};
DWORD game_thread = 0;
thread_local bool inside_clock = false;
thread_local bool inside_delay = false;

struct ClockGuard {
    ClockGuard() { inside_clock = true; AcquireSRWLockExclusive(&clock_lock); }
    ~ClockGuard() { ReleaseSRWLockExclusive(&clock_lock); inside_clock = false; }
};

long long raw_qpc() {
    LARGE_INTEGER n{};
    auto fn = real_qpc ? real_qpc : &QueryPerformanceCounter;
    fn(&n);
    return n.QuadPart;
}

BOOL WINAPI hook_qpc(LARGE_INTEGER* out) {
    if (inside_clock) return real_qpc(out);
    ClockGuard guard;
    const BOOL ok = real_qpc(out);
    if (ok) out->QuadPart = clock_state.ticks(out->QuadPart);
    return ok;
}
ULONGLONG offset_ms() {
    const double ms = clock_state.delta(raw_qpc()) * 1000.0 / static_cast<double>(frequency);
    return static_cast<ULONGLONG>(ms < 0.0 ? 0.0 : ms);
}
DWORD WINAPI hook_tick() {
    if (inside_clock) return real_tick();
    ClockGuard guard;
    return real_tick() + static_cast<DWORD>(offset_ms());
}
ULONGLONG WINAPI hook_tick64() {
    if (inside_clock) return real_tick64();
    ClockGuard guard;
    return real_tick64() + offset_ms();
}
DWORD WINAPI hook_mm() {
    if (inside_clock) return real_mm();
    ClockGuard guard;
    return real_mm() + static_cast<DWORD>(offset_ms());
}
DWORD scaled_wait(DWORD ms) {
    if (ms == INFINITE || ms == 0 || GetCurrentThreadId() != game_thread) return ms;
    return ms / static_cast<DWORD>(speed_value.load(std::memory_order_relaxed));
}
void WINAPI hook_sleep(DWORD ms) {
    if (inside_delay) { real_sleep(ms); return; }
    inside_delay = true;
    real_sleep(scaled_wait(ms));
    inside_delay = false;
}
void __cdecl hook_sdl_delay(unsigned int ms) {
    if (inside_delay) { real_sdl_delay(ms); return; }
    inside_delay = true;
    real_sdl_delay(scaled_wait(ms));
    inside_delay = false;
}
template<class T, class U>
bool add_hook(HMODULE module, const char* name, T replacement, U& original) {
    if (!module) return false;
    auto target = GetProcAddress(module, name);
    if (!target) return false;
    return MH_CreateHook(reinterpret_cast<LPVOID>(target),
        reinterpret_cast<LPVOID>(replacement), reinterpret_cast<LPVOID*>(&original)) == MH_OK;
}
bool is_noita() {
    wchar_t path[MAX_PATH]{};
    const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (!n || n >= MAX_PATH) return false;
    const wchar_t* name = wcsrchr(path, L'\\');
    name = name ? name + 1 : path;
    return _wcsicmp(name, L"noita.exe") == 0 || _wcsicmp(name, L"noita_dev.exe") == 0;
}
} // namespace

extern "C" int __cdecl nsh_init() {
    if (ready.load()) return 1;
    if (!is_noita()) return -1;
    LARGE_INTEGER f{};
    if (!QueryPerformanceFrequency(&f) || f.QuadPart <= 0) return -2;
    frequency = f.QuadPart;
    game_thread = GetCurrentThreadId();
    if (MH_Initialize() != MH_OK) return -3;
    auto kernel = GetModuleHandleW(L"kernel32.dll");
    if (!add_hook(kernel, "QueryPerformanceCounter", hook_qpc, real_qpc)) {
        MH_Uninitialize(); real_qpc = nullptr; return -4;
    }
    // Optional clock and frame-wait APIs. Do not double scale nested calls.
    add_hook(kernel, "GetTickCount", hook_tick, real_tick);
    add_hook(kernel, "GetTickCount64", hook_tick64, real_tick64);
    add_hook(GetModuleHandleW(L"winmm.dll"), "timeGetTime", hook_mm, real_mm);
    add_hook(kernel, "Sleep", hook_sleep, real_sleep);
    add_hook(GetModuleHandleW(L"SDL2.dll"), "SDL_Delay", hook_sdl_delay, real_sdl_delay);
    clock_state.anchor = raw_qpc();
    // Lua can release its FFI handle on a world restart. Keep hooks resident.
    HMODULE self{};
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
        reinterpret_cast<LPCWSTR>(&hook_qpc), &self)) {
        MH_Uninitialize(); real_qpc = nullptr; return -5;
    }
    if (MH_EnableHook(MH_ALL_HOOKS) != MH_OK) {
        MH_DisableHook(MH_ALL_HOOKS); MH_Uninitialize(); real_qpc = nullptr; return -6;
    }
    ready.store(true);
    return 1;
}

extern "C" void __cdecl nsh_set_speed(double next) {
    if (!ready.load() || !std::isfinite(next)) return;
    next = std::clamp(std::round(next), 1.0, 100.0);
    ClockGuard guard;
    clock_state.set(raw_qpc(), next);
    speed_value.store(static_cast<int>(next), std::memory_order_relaxed);
}
extern "C" double __cdecl nsh_real_seconds() {
    if (!ready.load()) return 0.0;
    ClockGuard guard;
    return static_cast<double>(raw_qpc()) / static_cast<double>(frequency);
}
extern "C" int __cdecl nsh_key_down(int key) {
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    if (pid != GetCurrentProcessId()) return 0;
    return (GetAsyncKeyState(key) & 0x8000) != 0;
}
