#include "host/self_read.hpp"

#include <algorithm>
#include <cstring>
#include <string>

namespace uagfx::host::selfread {

bool readSelf(void*, uint64_t at, uint8_t* out, size_t size) {
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(uintptr_t(at)), out, size, &got) &&
           got == size;
}

bool wordAt(uint64_t at, uint64_t& out) { return readSelf(nullptr, at, reinterpret_cast<uint8_t*>(&out), 8); }

// The process's environment block (the 64-bit TEB's word at 0x60; NtCurrentTeb's intrinsic warns in GCC)
uint64_t pebNow() {
    uint64_t peb = 0;
    asm volatile("movq %%gs:0x60, %0" : "=r"(peb));
    return peb;
}

// The loaded images, read while the watched thread moves. 3.0.25-beta.18 (R-5CCAWA: the watch silent through 4.5 s in
// one CreateTexture while DLSS started in the background): read from the loader's own list as a debugger reads it
// (the PEB's list of loaded images by ReadProcessMemory, its 64-bit layout of every Windows since XP), never by the
// loader's lock - a library's start holds that for seconds, and a watch waiting for it tells nothing
std::vector<stackscan::Module> modulesNow() {
    std::vector<stackscan::Module> now;
    uint64_t ldr = 0, link = 0;
    const uint64_t peb = pebNow();
    if (!peb || !wordAt(peb + 0x18, ldr) || !ldr) return now;
    const uint64_t head = ldr + 0x10;  // PEB_LDR_DATA's InLoadOrderModuleList
    if (!wordAt(head, link)) return now;
    for (int n = 0; link && link != head && n < 2048; ++n) {
        uint8_t e[0x68];  // LDR_DATA_TABLE_ENTRY: its links first; DllBase 0x30, SizeOfImage 0x40, BaseDllName 0x58
        if (!readSelf(nullptr, link, e, sizeof e)) break;
        uint64_t next = 0, base = 0, buffer = 0;
        uint32_t size = 0;
        uint16_t length = 0;
        std::memcpy(&next, e, 8), std::memcpy(&base, e + 0x30, 8), std::memcpy(&size, e + 0x40, 4);
        std::memcpy(&length, e + 0x58, 2), std::memcpy(&buffer, e + 0x60, 8);
        wchar_t wide[95] = {};
        char name[96] = {};
        const size_t chars = std::min<size_t>(length / 2, 95);
        if (buffer && chars && readSelf(nullptr, buffer, reinterpret_cast<uint8_t*>(wide), chars * 2))
            WideCharToMultiByte(CP_UTF8, 0, wide, int(chars), name, int(sizeof name) - 1, nullptr, nullptr);
        if (base && size) now.push_back(stackscan::Module{base, size, name});
        link = next;
    }
    return now;
}

// 3.0.25-beta.18: the thread's processor time so far (kernel and user), ms
uint64_t cpuMsOf(HANDLE thread) {
    FILETIME made{}, ended{}, kernel{}, user{};
    if (!GetThreadTimes(thread, &made, &ended, &kernel, &user)) return 0;
    const auto ticks = [](const FILETIME& f) { return (uint64_t(f.dwHighDateTime) << 32) | f.dwLowDateTime; };
    return (ticks(kernel) + ticks(user)) / 10000;
}

}  // namespace uagfx::host::selfread
