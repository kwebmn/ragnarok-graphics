#pragma once
#include <windows.h>

#include <algorithm>
#include <cstddef>
#include <vector>
#include "win/threads.hpp"

namespace uagfx::gpu {

// 3.0.27-beta.74: so many things let go at a time and how long it took; how many of them took kSlowMs and more, and the
// longest - a piece of memory given back to the system takes that, a texture in a shared one next to nothing
struct Gone {
    size_t count = 0, slow = 0;
    double ms = 0.0, longest = 0.0;
};
constexpr double kSlowMs = 0.05;

// 3.0.27-beta.73 (F176; .72 on TestHD 26.12): what the card is done with let go by a thread of its own, one after
// another as given (a piece of memory after the textures in it). A map left is 560-1800 such things - the game's
// pictures, their AI ones, the ring's -, and the system takes 0.1-0.3 ms for each: 137-541 ms of the renderer's thread
// in the middle of the next map's load. (MinGW here has no std::thread.)
template <class T>
class LetGo {
public:
    using Told = void (*)(const Gone& of);  // from its own thread
    static constexpr size_t kMany = 100;             // from so many on

    explicit LetGo(Told told = nullptr) : told_(told) { InitializeCriticalSection(&lock_); }
    ~LetGo() {
        finish();
        DeleteCriticalSection(&lock_);
    }
    LetGo(const LetGo&) = delete;
    LetGo& operator=(const LetGo&) = delete;

    void give(std::vector<T*>& things) {  // all of them its own from now on, `things` left empty
        if (!thread_ && !begin()) {
            for (T* t : things) t->Release();
            things.clear();
            return;
        }
        EnterCriticalSection(&lock_);
        waiting_.insert(waiting_.end(), things.begin(), things.end());
        LeaveCriticalSection(&lock_);
        things.clear();
        SetEvent(wake_);
    }

    // all of them gone and its thread ended (before the device goes); given more, it begins anew
    void finish() {
        if (!thread_) return;
        EnterCriticalSection(&lock_);
        quit_ = true;
        LeaveCriticalSection(&lock_);
        SetEvent(wake_);
        WaitForSingleObject(thread_, INFINITE);
        CloseHandle(thread_);
        CloseHandle(wake_);
        thread_ = wake_ = nullptr;
        quit_ = false;
    }

private:
    bool begin() {
        wake_ = CreateEventA(nullptr, FALSE, FALSE, nullptr);
        if (wake_) thread_ = win::startThread("memory let go", &main, this, win::Threw::Again);
        if (wake_ && !thread_) CloseHandle(wake_), wake_ = nullptr;
        return thread_ != nullptr;
    }
    static DWORD WINAPI main(void* self) {
        static_cast<LetGo*>(self)->loop();
        return 0;
    }
    void loop() {
        std::vector<T*> now;
        for (;;) {
            EnterCriticalSection(&lock_);
            now.swap(waiting_);
            const bool quit = quit_;
            LeaveCriticalSection(&lock_);
            if (now.empty()) {
                if (quit) return;
                WaitForSingleObject(wake_, INFINITE);
                continue;
            }
            Gone of;
            of.count = now.size();
            LARGE_INTEGER from, to, second;
            QueryPerformanceFrequency(&second);
            QueryPerformanceCounter(&from);
            for (T* t : now) {
                t->Release();
                QueryPerformanceCounter(&to);
                const double ms = double(to.QuadPart - from.QuadPart) * 1000.0 / double(second.QuadPart);
                from = to;
                of.ms += ms;
                of.longest = std::max(of.longest, ms);
                of.slow += ms >= kSlowMs ? 1 : 0;
            }
            if (told_ && of.count >= kMany) told_(of);
            now.clear();
        }
    }

    const Told told_;
    CRITICAL_SECTION lock_;
    HANDLE thread_ = nullptr, wake_ = nullptr;
    std::vector<T*> waiting_;  // under the lock, as `quit_` is
    bool quit_ = false;
};

}  // namespace uagfx::gpu
