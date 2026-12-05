#include "win/heap_check.hpp"

#include <windows.h>

#include <cstdint>
#include <cstdio>

#include "win/log.hpp"

namespace uagfx::win {
namespace {
// msvcrt.dll's own heap - looked up, not imported (a msvcrt.dll without it still loads ddraw.dll)
HANDLE driverHeap() {
    using Fn = intptr_t(__cdecl*)();
    const HMODULE crt = GetModuleHandleA("msvcrt.dll");
    const Fn fn = crt ? reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(crt, "_get_heap_handle")))
                      : nullptr;
    return fn ? reinterpret_cast<HANDLE>(fn()) : nullptr;
}
}  // namespace

void logHeapCheck(const char* where, bool everyHeap) {
    const HANDLE mine = driverHeap(), process = GetProcessHeap();
    HANDLE heaps[512];
    DWORD count = 0;
    if (everyHeap) {
        count = GetProcessHeaps(DWORD(sizeof heaps / sizeof heaps[0]), heaps);
        if (count > sizeof heaps / sizeof heaps[0]) count = 0;  // more than these: none stored
    } else {
        if (mine) heaps[count++] = mine;
        if (process != mine) heaps[count++] = process;
    }
    const ULONGLONG since = GetTickCount64();
    char broken[700] = "";
    size_t used = 0, bad = 0;
    for (DWORD i = 0; i < count; ++i) {
        if (HeapValidate(heaps[i], 0, nullptr)) continue;
        ++bad;
        const char* const whose = heaps[i] == mine ? " (the driver's)" : heaps[i] == process ? " (the process's)" : "";
        const int n = std::snprintf(broken + used, sizeof broken - used, "%s0x%08X%s", used ? ", " : "",
                                    unsigned(uintptr_t(heaps[i])), whose);
        if (n > 0 && used + size_t(n) < sizeof broken) used += size_t(n);
    }
    const unsigned long long ms = GetTickCount64() - since;
    if (!bad)
        LOG_INFO("heap check (%s): %lu heaps whole, %llu ms - the driver's 0x%08X%s", where, count, ms,
                 unsigned(uintptr_t(mine)), mine == process ? ", the process's own" : "");
    else
        LOG_ERROR("heap check (%s): %zu of %lu heaps BROKEN - %s; %llu ms", where, bad, count, broken, ms);
}

}  // namespace uagfx::win
