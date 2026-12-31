#pragma once
#include <windows.h>

// 3.0.29-beta.49: a lock held as long as its holder lives - what is thrown meanwhile lets it go (MinGW here has no
// std::mutex: Windows' own locks)
namespace uagfx::win {

class Locked {
public:
    explicit Locked(CRITICAL_SECTION& of) : lock_(of) { EnterCriticalSection(&lock_); }
    ~Locked() { LeaveCriticalSection(&lock_); }
    Locked(const Locked&) = delete;
    Locked& operator=(const Locked&) = delete;

private:
    CRITICAL_SECTION& lock_;
};

class Held {
public:
    explicit Held(SRWLOCK& of) : lock_(of) { AcquireSRWLockExclusive(&lock_); }
    ~Held() { ReleaseSRWLockExclusive(&lock_); }
    Held(const Held&) = delete;
    Held& operator=(const Held&) = delete;

private:
    SRWLOCK& lock_;
};

// a critical section made and gone with its owner
struct Lock {
    Lock() { InitializeCriticalSection(&its); }
    ~Lock() { DeleteCriticalSection(&its); }
    Lock(const Lock&) = delete;
    Lock& operator=(const Lock&) = delete;
    CRITICAL_SECTION its;
};

}  // namespace uagfx::win
