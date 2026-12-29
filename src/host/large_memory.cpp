// 3.0.28-beta.50's profile (a town's picture standing 15-60 ms now and then, the processor free): the thread that reads
// the maps gave a read no one wanted any more back to Windows - blocks of tens of megabytes, each taken back whole with
// the program's address space locked, and the renderer's next page or allocation waited for the end of it. So a large
// block of this program's is its own piece of the address space, given back by a thread of its own two megabytes at a
// time with a rest after each: whoever waits comes in between (pieces with no rest between them let no one in - the
// lock is taken again before the one who waits has woken).
#include <windows.h>

#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <new>

namespace {

constexpr size_t kLarge = size_t(1) << 20, kPiece = size_t(2) << 20;
constexpr size_t kBehind = size_t(512) << 20;  // more than this waiting: no rests, the memory first
constexpr size_t kHead = 64;            // before the block; what comes after is a cache line's start
constexpr uintptr_t kRegion = 0x10000;  // VirtualAlloc's pieces start at its multiples

struct Head {
    uint64_t magic, self;
    size_t bytes;  // with the head
    Head* next;    // of those waiting to be given back
};
constexpr uint64_t kMagic = 0x7561474C61726765ull;

void* large(size_t bytes) {
    if (bytes > SIZE_MAX - kHead) return nullptr;
    void* base = VirtualAlloc(nullptr, bytes + kHead, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (!base) return nullptr;
    *static_cast<Head*>(base) = Head{kMagic, reinterpret_cast<uint64_t>(base), bytes + kHead, nullptr};
    return static_cast<char*>(base) + kHead;
}

// Where p's large block begins; null for one of malloc's: at that place of its page the head's room is in the same
// page, so it may be read whatever it holds
Head* headOf(void* p) {
    if ((reinterpret_cast<uintptr_t>(p) & (kRegion - 1)) != kHead) return nullptr;
    Head* h = reinterpret_cast<Head*>(static_cast<char*>(p) - kHead);
    return h->magic == kMagic && h->self == reinterpret_cast<uint64_t>(h) ? h : nullptr;
}

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

std::atomic<Head*> g_gone{nullptr};
std::atomic<size_t> g_waiting{0};  // bytes
HANDLE g_wake = nullptr;
HANDLE g_timer = nullptr;  // a rest of a millisecond, not of the system's fifteen
bool g_keeper = false;
INIT_ONCE g_once = INIT_ONCE_STATIC_INIT;

void rest() {
    LARGE_INTEGER due;
    due.QuadPart = -10000;  // 1 ms
    if (g_timer && SetWaitableTimer(g_timer, &due, 0, nullptr, nullptr, FALSE))
        WaitForSingleObject(g_timer, 100);
    else
        Sleep(1);
}

void giveBack(Head* h, bool rests) {
    char* const base = reinterpret_cast<char*>(h);
    const size_t bytes = h->bytes;
    for (size_t at = 0; rests && at < bytes; at += kPiece) {
        const size_t piece = bytes - at < kPiece ? bytes - at : kPiece;
        VirtualFree(base + at, piece, MEM_DECOMMIT);
        if (g_waiting.fetch_sub(piece) <= kBehind) rest();
    }
    VirtualFree(base, 0, MEM_RELEASE);
}

DWORD WINAPI keeper(void*) {
    g_timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    for (;;) {
        WaitForSingleObject(g_wake, INFINITE);
        for (Head* h = g_gone.exchange(nullptr); h;) {
            Head* const next = h->next;
            giveBack(h, true);
            h = next;
        }
    }
}

BOOL CALLBACK begin(INIT_ONCE*, void*, void**) {
    g_wake = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    if (HANDLE t = g_wake ? CreateThread(nullptr, 0, &keeper, nullptr, 0, nullptr) : nullptr) {
        g_keeper = true;
        CloseHandle(t);
    }
    return TRUE;
}

void letGo(Head* h) {
    h->magic = 0;
    InitOnceExecuteOnce(&g_once, &begin, nullptr, nullptr);
    if (!g_keeper) return giveBack(h, false);
    g_waiting.fetch_add(h->bytes);
    Head* first = g_gone.load();
    do h->next = first;
    while (!g_gone.compare_exchange_weak(first, h));
    SetEvent(g_wake);
}

}  // namespace

// The rest of them (arrays, sized, nothrow) come to these two; the aligned ones stay the library's own
void* operator new(size_t bytes) {
    for (;;) {
        void* p = bytes >= kLarge ? large(bytes) : std::malloc(bytes ? bytes : 1);
        if (p) return p;
        const std::new_handler more = std::get_new_handler();
        if (!more) throw std::bad_alloc();
        more();
    }
}

void operator delete(void* p) noexcept {
    if (!p) return;
    if (Head* h = headOf(p))
        letGo(h);
    else
        std::free(p);
}
void operator delete(void* p, size_t) noexcept { operator delete(p); }
