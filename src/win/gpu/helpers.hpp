#pragma once
#include <windows.h>

#include <cstddef>
#include <exception>
#include <functional>
#include <utility>
#include <vector>

#include "core/parallel.hpp"

namespace uagfx::gpu {

// The helpers of a thread that works in the background (3.0.24-beta.58, the horizon's; 3.0.27-beta.70: the maps'
// reader's too), below the normal priority - the renderer's own (parallelChunks) are left to its frames: a round runs
// body(0) to body(count - 1), the caller taking its share too (MinGW here has no std::thread). What a body throws the
// caller throws, once all of them are out of the round
class Helpers {
public:
    explicit Helpers(int n) {
        go_ = CreateSemaphoreA(nullptr, 0, 64, nullptr);
        done_ = CreateEventA(nullptr, TRUE, FALSE, nullptr);
        if (!go_ || !done_) return;
        for (int k = 0; k < n; ++k)
            if (HANDLE t = CreateThread(nullptr, 0, &main, this, 0, nullptr)) {
                SetThreadPriority(t, THREAD_PRIORITY_BELOW_NORMAL);
                threads_.push_back(t);
            }
    }
    ~Helpers() {
        quit_ = 1;
        if (!threads_.empty()) ReleaseSemaphore(go_, LONG(threads_.size()), nullptr);
        for (HANDLE t : threads_) {
            WaitForSingleObject(t, INFINITE);
            CloseHandle(t);
        }
        if (go_) CloseHandle(go_);
        if (done_) CloseHandle(done_);
    }
    Helpers(const Helpers&) = delete;
    Helpers& operator=(const Helpers&) = delete;
    int count() const { return int(threads_.size()); }
    // one round at a time: what a body of one asks for itself, or another thread meanwhile, who asks does alone
    void run(size_t count, const std::function<void(size_t)>& body) {
        if (InterlockedExchange(&round_, 1) != 0) {
            for (size_t k = 0; k < count; ++k) body(k);
            return;
        }
        body_ = &body;
        count_ = count;
        next_ = 0;
        failed_ = 0;
        const LONG helpers = count >= 2 ? LONG(threads_.size()) : 0;
        if (helpers > 0) {
            busy_ = helpers;
            ResetEvent(done_);
            ReleaseSemaphore(go_, helpers, nullptr);
        }
        jobs();
        if (helpers > 0) WaitForSingleObject(done_, INFINITE);
        const std::exception_ptr why = std::exchange(why_, nullptr);
        InterlockedExchange(&round_, 0);
        if (why) std::rethrow_exception(why);
    }
    // for core's steps; empty with no helpers. Of use while they are there
    parallel::For asked() {
        if (threads_.empty()) return nullptr;
        return [this](size_t count, const std::function<void(size_t)>& body) { run(count, body); };
    }

private:
    static DWORD WINAPI main(void* self) {
        Helpers& h = *static_cast<Helpers*>(self);
        for (;;) {
            WaitForSingleObject(h.go_, INFINITE);
            if (h.quit_) return 0;
            h.jobs();
            if (InterlockedDecrement(&h.busy_) == 0) SetEvent(h.done_);
        }
    }
    void jobs() {
        for (;;) {
            const LONG n = InterlockedIncrement(&next_) - 1;
            if (n < 0 || size_t(n) >= count_) return;
            try {
                (*body_)(size_t(n));
            } catch (...) {
                if (InterlockedExchange(&failed_, 1) == 0) why_ = std::current_exception();
                InterlockedExchange(&next_, LONG(count_));  // the rest of them left
            }
        }
    }
    std::vector<HANDLE> threads_;
    HANDLE go_ = nullptr, done_ = nullptr;
    const std::function<void(size_t)>* body_ = nullptr;
    size_t count_ = 0;
    std::exception_ptr why_;
    volatile LONG round_ = 0, next_ = 0, busy_ = 0, quit_ = 0, failed_ = 0;
};

// 3.0.27-beta.70 (F167): a step on a thread of its own while who began it goes on with another, done where it is
// joined - there and then with none (`apart` false, or no thread to be had). What it throws the joining throws; one
// left behind by a throw is waited for, so it is made after all the step reads and writes
class Branch {
public:
    explicit Branch(bool apart) : apart_(apart) {}
    ~Branch() { wait(); }
    Branch(const Branch&) = delete;
    Branch& operator=(const Branch&) = delete;
    void begin(std::function<void()> step) {
        step_ = std::move(step);
        if (!apart_) return;
        thread_ = CreateThread(nullptr, 0, &main, this, 0, nullptr);
        if (thread_) SetThreadPriority(thread_, THREAD_PRIORITY_BELOW_NORMAL);
    }
    void join() {
        const bool apart = wait();
        const std::function<void()> step = std::exchange(step_, nullptr);
        if (!apart && step) step();
        if (why_) std::rethrow_exception(std::exchange(why_, nullptr));
    }

private:
    static DWORD WINAPI main(void* self) {
        Branch& b = *static_cast<Branch*>(self);
        try {
            b.step_();
        } catch (...) {
            b.why_ = std::current_exception();
        }
        return 0;
    }
    bool wait() {  // whether it had a thread
        if (!thread_) return false;
        WaitForSingleObject(thread_, INFINITE);
        CloseHandle(std::exchange(thread_, nullptr));
        return true;
    }
    const bool apart_;
    HANDLE thread_ = nullptr;
    std::function<void()> step_;
    std::exception_ptr why_;
};

}  // namespace uagfx::gpu
