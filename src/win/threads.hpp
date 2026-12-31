#pragma once
#include <windows.h>

#include <cstdio>
#include <exception>
#include <new>

namespace uagfx::win {

// 3.0.29-beta.47 (the audit's task 12): every thread of ours starts here. It has a name - crash dumps, debuggers and
// our own logs show it - and what its body throws (no memory, most often: the game's address space is 32-bit) does not
// end the program: the log says which thread and why (threads::told), its part stays as it was, its exit code is
// kThrew. One that takes job after job off a queue starts `Again`: the job that threw is left, the next one is taken.
enum class Threw { Stops, Again };
constexpr DWORD kThrew = 0xE06D7363;

namespace threads {

constexpr int kMostAgain = 20;
// Where a throw is told: the driver's and the renderer's logs, from their opening on (win/log); none - nowhere
inline void (*told)(const char* name, const char* what, bool again) = nullptr;

struct Start {
    LPTHREAD_START_ROUTINE body;
    void* arg;
    const char* name;  // a literal
    Threw then;
};

// Windows 10 1607 has them, an older one no names
inline void describe(const char* name) {
    using Fn = HRESULT(WINAPI*)(HANDLE, PCWSTR);
    const Fn set = reinterpret_cast<Fn>(
        reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("kernel32.dll"), "SetThreadDescription")));
    if (!set) return;
    wchar_t wide[64] = {};
    for (int i = 0; i < 63 && name[i]; ++i) wide[i] = wchar_t(static_cast<unsigned char>(name[i]));
    set(GetCurrentThread(), wide);
}

// The name of a thread (opened to be asked), "" for none
inline void nameOf(HANDLE thread, char (&out)[64]) {
    out[0] = 0;
    using Fn = HRESULT(WINAPI*)(HANDLE, PWSTR*);
    const Fn get = reinterpret_cast<Fn>(
        reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("kernel32.dll"), "GetThreadDescription")));
    PWSTR wide = nullptr;
    if (!get || FAILED(get(thread, &wide)) || !wide) return;
    int i = 0;
    for (; i < 63 && wide[i]; ++i) out[i] = wide[i] < 128 ? char(wide[i]) : '?';
    out[i] = 0;
    LocalFree(wide);
}

}  // namespace threads

// A piece of a thread's work whose end someone waits for: false when it threw - told as a thread's own throw is -, and
// what comes after it (the answer, the flag put down) is done all the same
template <class Body>
bool attempt(const char* name, Body&& body, bool again = true) {
    char what[160] = "not an exception of C++'s library";
    try {
        body();
        return true;
    } catch (const std::exception& e) {
        std::snprintf(what, sizeof what, "%s", e.what());
    } catch (...) {
    }
    if (threads::told) threads::told(name, what, again);
    return false;
}

namespace threads {

// Windows gives a thread's first function a stack in steps of 4 bytes in a 32-bit program, what it calls counts on 16
__attribute__((force_align_arg_pointer)) inline DWORD WINAPI run(void* p) {
    const Start s = *static_cast<Start*>(p);
    delete static_cast<Start*>(p);
    describe(s.name);
    for (int n = 1;; ++n) {
        DWORD code = 0;
        const bool again = s.then == Threw::Again && n < kMostAgain;
        if (attempt(s.name, [&] { code = s.body(s.arg); }, again)) return code;
        if (!again) return kThrew;
        Sleep(20);
    }
}

}  // namespace threads

// As CreateThread: null when there is none (GetLastError why)
inline HANDLE startThread(const char* name, LPTHREAD_START_ROUTINE body, void* arg = nullptr, Threw then = Threw::Stops,
                          SIZE_T stack = 0, DWORD flags = 0, DWORD* id = nullptr) {
    auto* s = new (std::nothrow) threads::Start{body, arg, name, then};
    if (!s) {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return nullptr;
    }
    const HANDLE t = CreateThread(nullptr, stack, &threads::run, s, flags, id);
    if (!t) {
        const DWORD why = GetLastError();
        delete s;
        SetLastError(why);
    }
    return t;
}

}  // namespace uagfx::win
