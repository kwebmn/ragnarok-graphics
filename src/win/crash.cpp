#include "win/crash.hpp"

#include <windows.h>

#include <dbghelp.h>

#include <cstdint>
#include <cstdlib>
#include <exception>
#include <string>

#include "core/exception_words.hpp"
#include "core/process_exit.hpp"
#include "win/log.hpp"

namespace uagfx::win {
namespace {

LPTOP_LEVEL_EXCEPTION_FILTER g_previous = nullptr;
std::terminate_handler g_previousTerminate = nullptr;
char g_dump[MAX_PATH] = {};
volatile bool g_crashDumped = false;  // 3.0.18-beta.145: a crash's dump written this run
LONG g_once = 0;
volatile bool g_processEnds = false;  // 3.0.24-beta.150

LONG WINAPI onCrash(EXCEPTION_POINTERS* e) {
    if (InterlockedExchange(&g_once, 1) == 0 && e && e->ExceptionRecord) {
        const EXCEPTION_RECORD* r = e->ExceptionRecord;
        HMODULE module = nullptr;
        char name[MAX_PATH] = "?";
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               static_cast<LPCSTR>(r->ExceptionAddress), &module) &&
            module) {
            char path[MAX_PATH];
            const DWORD n = GetModuleFileNameA(module, path, MAX_PATH);
            const char* slash = path;
            for (DWORD i = 0; i < n; ++i)
                if (path[i] == '\\' || path[i] == '/') slash = path + i + 1;
            lstrcpynA(name, n ? slash : "?", MAX_PATH);
        }
        const unsigned long offset = static_cast<unsigned long>(reinterpret_cast<uintptr_t>(r->ExceptionAddress) -
                                                                reinterpret_cast<uintptr_t>(module));
        LOG_ERROR("crash: exception 0x%08lx at %s+0x%lx (thread %lu)", static_cast<unsigned long>(r->ExceptionCode),
                  name, module ? offset : 0ul, GetCurrentThreadId());
        if (r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && r->NumberParameters >= 2)  // 3.0.18-beta.145
            LOG_ERROR("crash: %s at 0x%08lx", r->ExceptionInformation[0] == 1   ? "a write"
                                                : r->ExceptionInformation[0] == 8 ? "an execution"
                                                                                  : "a read",
                      static_cast<unsigned long>(r->ExceptionInformation[1]));
        using WriteFn = BOOL(WINAPI*)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE, PMINIDUMP_EXCEPTION_INFORMATION,
                                      PMINIDUMP_USER_STREAM_INFORMATION, PMINIDUMP_CALLBACK_INFORMATION);
        HMODULE help = LoadLibraryA("dbghelp.dll");
        const auto write = help ? reinterpret_cast<WriteFn>(
                                      reinterpret_cast<void*>(GetProcAddress(help, "MiniDumpWriteDump")))
                                : nullptr;
        HANDLE file = write ? CreateFileA(g_dump, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                                          nullptr)
                            : INVALID_HANDLE_VALUE;
        if (file != INVALID_HANDLE_VALUE) {
            MINIDUMP_EXCEPTION_INFORMATION info{};
            info.ThreadId = GetCurrentThreadId();
            info.ExceptionPointers = e;
            info.ClientPointers = FALSE;
            const BOOL ok = write(GetCurrentProcess(), GetCurrentProcessId(), file,
                                  MINIDUMP_TYPE(MiniDumpNormal | MiniDumpWithThreadInfo), &info, nullptr, nullptr);
            CloseHandle(file);
            if (ok) g_crashDumped = true;  // 3.0.18-beta.145: a hang after it keeps it (the cause is in it)
            if (ok)
                LOG_ERROR("crash: a minidump is in %s", g_dump);
            else
                DeleteFileA(g_dump);
        }
    }
    // 3.0.24-beta.150: not the game's dialog when the process ends; and a filter that hands back here - once
    static volatile LONG chaining = 0;
    if (g_processEnds || !g_previous || InterlockedExchange(&chaining, 1) != 0) return EXCEPTION_CONTINUE_SEARCH;
    const LONG answer = g_previous(e);
    InterlockedExchange(&chaining, 0);
    return answer;
}

// 3.0.21-beta.14 (R-DP7PVN: a game ended a second after a picture's load and its log said nothing - no exception
// for onCrash, its DLLs told of the exit): a C++ exception out of the driver's code meets the game's own frames, which
// have no unwinding for it, and std::terminate ends the game (msvcrt's abort: «Runtime Error!», exit code 3). Now the
// log says what left and a dump is written; the end is as before.
[[noreturn]] void onTerminate() {
    static LONG once = 0;
    if (InterlockedExchange(&once, 1) == 0) {
        const std::string what = exceptionWords(std::current_exception());
        LOG_ERROR("crash: a C++ exception left the driver's code - %s (thread %lu); the game ends", what.c_str(),
                  GetCurrentThreadId());
        if (writeHangDump()) LOG_ERROR("crash: a minidump is in %s", g_dump);
    }
    if (g_previousTerminate) g_previousTerminate();
    std::abort();
}

}  // namespace

using WriteDumpFn = BOOL(WINAPI*)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE, PMINIDUMP_EXCEPTION_INFORMATION,
                                  PMINIDUMP_USER_STREAM_INFORMATION, PMINIDUMP_CALLBACK_INFORMATION);
static WriteDumpFn g_writeDump = nullptr;  // 3.0.22-beta.8: found ahead (prepareHangDump)

static WriteDumpFn writeDumpFn() {
    if (g_writeDump) return g_writeDump;
    HMODULE help = LoadLibraryA("dbghelp.dll");
    void* found = help ? reinterpret_cast<void*>(GetProcAddress(help, "MiniDumpWriteDump")) : nullptr;
    g_writeDump = reinterpret_cast<WriteDumpFn>(found);
    return g_writeDump;
}

bool prepareHangDump() { return writeDumpFn() != nullptr; }

// 3.0.25-beta.18 (R-5CCAWA): the dump's threads but two - one standing inside a system call that keeps it (its
// registers' look would wait there) and the one waiting for that look; the rest as dbghelp's own defaults, a memory
// read that fails passed over
static BOOL CALLBACK leaveOut(PVOID param, const PMINIDUMP_CALLBACK_INPUT in, PMINIDUMP_CALLBACK_OUTPUT out) {
    if (!in || !out) return FALSE;
    const DWORD* skip = static_cast<const DWORD*>(param);
    switch (in->CallbackType) {
        case IncludeThreadCallback:
            return in->IncludeThread.ThreadId != skip[0] && in->IncludeThread.ThreadId != skip[1];
        case IncludeModuleCallback:
        case ModuleCallback:
        case ThreadCallback:
        case ThreadExCallback: return TRUE;
        case ReadMemoryFailureCallback: out->Status = S_OK; return TRUE;
        default: return FALSE;
    }
}

bool writeHangDump(unsigned long skipThread, unsigned long skipAlso) {
    if (!g_dump[0] || g_crashDumped) return false;  // 3.0.18-beta.145: the crash's dump kept
    const WriteDumpFn write = writeDumpFn();
    if (!write) return false;
    HANDLE file = CreateFileA(g_dump, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD skip[2] = {DWORD(skipThread), DWORD(skipAlso)};
    MINIDUMP_CALLBACK_INFORMATION callback{};
    callback.CallbackRoutine = leaveOut;
    callback.CallbackParam = skip;
    const BOOL ok = write(GetCurrentProcess(), GetCurrentProcessId(), file,
                          MINIDUMP_TYPE(MiniDumpNormal | MiniDumpWithThreadInfo), nullptr, nullptr,
                          skip[0] || skip[1] ? &callback : nullptr);
    CloseHandle(file);
    if (!ok) DeleteFileA(g_dump);
    return ok != FALSE;
}

void installCrashHandler(const std::string& gameDir, const char* dumpName) {
    static bool installed = false;
    if (installed) return;
    installed = true;
    const std::string folder = gameDir + "\\uaro-graphics";
    CreateDirectoryA(folder.c_str(), nullptr);
    lstrcpynA(g_dump, (folder + "\\" + dumpName).c_str(), MAX_PATH);
    g_previous = SetUnhandledExceptionFilter(onCrash);
    g_previousTerminate = std::set_terminate(onTerminate);  // 3.0.21-beta.14
}

void keepCrashHandlerFirst() {
    if (!g_dump[0]) return;  // not installed
    const LPTOP_LEVEL_EXCEPTION_FILTER was = SetUnhandledExceptionFilter(onCrash);
    const auto raw = [](LPTOP_LEVEL_EXCEPTION_FILTER f) { return reinterpret_cast<const void*>(uintptr_t(f)); };
    g_previous = reinterpret_cast<LPTOP_LEVEL_EXCEPTION_FILTER>(
        uintptr_t(processexit::handOnTo(raw(was), raw(onCrash), raw(g_previous))));
    if (was != onCrash)
        LOG_INFO("crash: the driver's crash handler first again - the one put before it (0x%08X, the game's) after it",
                 unsigned(uintptr_t(was)));
}

void crashHandlerProcessEnds() { g_processEnds = true; }

}  // namespace uagfx::win
