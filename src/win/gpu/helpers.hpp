#pragma once
#include <windows.h>

#include <algorithm>
#include <cstddef>
#include <exception>
#include <functional>
#include <utility>
#include <vector>

#include "core/parallel.hpp"
#include "win/threads.hpp"

namespace uagfx::gpu {

// The helpers of a thread that works in the background (3.0.24-beta.58, the horizon's; 3.0.27-beta.70: the maps'
// reader's too), below the normal priority - the renderer's own (parallelChunks) are left to its frames: a round runs
// body(0) to body(count - 1), the caller taking its share too (MinGW here has no std::thread). What a body throws the
// caller throws, once all of them are out of the round. 3.0.29-beta.46: several rounds at a time - a step's on a branch
// (Branch below) beside the reading thread's, one that a body asks for itself; whoever asks works at its own round
// alone and waits only for those of it others are at
class Helpers {
public:
    explicit Helpers(int n) {
        threads_.reserve(size_t(std::max(n, 0)));  // (nothing throws with a thread of them running)
        for (int k = 0; k < n; ++k)
            if (HANDLE t = win::startThread("helper", &main, this)) {
                SetThreadPriority(t, THREAD_PRIORITY_BELOW_NORMAL);
                threads_.push_back(t);
            }
    }
    ~Helpers() {
        {
            Held held(lock_);
            quit_ = true;
        }
        WakeAllConditionVariable(&more_);
        for (HANDLE t : threads_) {
            WaitForSingleObject(t, INFINITE);
            CloseHandle(t);
        }
    }
    Helpers(const Helpers&) = delete;
    Helpers& operator=(const Helpers&) = delete;
    int count() const { return int(threads_.size()); }
    void run(size_t count, const std::function<void(size_t)>& body) {
        if (count < 2 || threads_.empty()) {
            for (size_t k = 0; k < count; ++k) body(k);
            return;
        }
        Round round;
        round.body = &body, round.count = count;
        Held held(lock_);
        rounds_.push_back(&round);  // (a throw here: none of them begun)
        WakeAllConditionVariable(&more_);
        while (round.next < round.count) one(round);
        while (round.busy) SleepConditionVariableSRW(&ended_, &lock_, INFINITE, 0);
        rounds_.erase(std::find(rounds_.begin(), rounds_.end(), &round));
        if (round.why) std::rethrow_exception(round.why);
    }
    // for core's steps; empty with no helpers. Of use while they are there
    parallel::For asked() {
        if (threads_.empty()) return nullptr;
        return [this](size_t count, const std::function<void(size_t)>& body) { run(count, body); };
    }

private:
    struct Round {
        const std::function<void(size_t)>* body = nullptr;
        size_t count = 0;
        size_t next = 0, busy = 0;  // the first not begun; how many are being done
        std::exception_ptr why;
    };
    struct Held {
        explicit Held(SRWLOCK& of) : lock(of) { AcquireSRWLockExclusive(&lock); }
        ~Held() { ReleaseSRWLockExclusive(&lock); }
        Held(const Held&) = delete;
        Held& operator=(const Held&) = delete;
        SRWLOCK& lock;
    };
    static DWORD WINAPI main(void* self) {
        Helpers& h = *static_cast<Helpers*>(self);
        Held held(h.lock_);
        while (!h.quit_) {
            const auto open = std::find_if(h.rounds_.begin(), h.rounds_.end(),
                                           [](const Round* r) { return r->next < r->count; });
            if (open != h.rounds_.end()) h.one(**open);
            else SleepConditionVariableSRW(&h.more_, &h.lock_, INFINITE, 0);
        }
        return 0;
    }
    // the round's next one, the lock let go meanwhile; the round stays there while it is being done
    void one(Round& round) {
        const size_t k = round.next++;
        ++round.busy;
        ReleaseSRWLockExclusive(&lock_);
        std::exception_ptr why;
        try {
            (*round.body)(k);
        } catch (...) {
            why = std::current_exception();
        }
        AcquireSRWLockExclusive(&lock_);
        if (why) {
            if (!round.why) round.why = why;
            round.next = round.count;  // the rest of them left
        }
        if (--round.busy == 0 && round.next >= round.count) WakeAllConditionVariable(&ended_);
    }
    std::vector<HANDLE> threads_;
    std::vector<Round*> rounds_;  // on their askers' stacks
    SRWLOCK lock_ = SRWLOCK_INIT;
    CONDITION_VARIABLE more_ = CONDITION_VARIABLE_INIT, ended_ = CONDITION_VARIABLE_INIT;
    bool quit_ = false;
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
        thread_ = win::startThread("branch", &main, this);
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
