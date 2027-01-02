#include "win/net_trail.hpp"

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <cstring>
#include <vector>

#include "core/log_files.hpp"
#include "core/net_reconnect.hpp"
#include "core/version.hpp"
#include "win/game_camera.hpp"
#include "win/game_logins.hpp"
#include "win/iat.hpp"
#include "win/log.hpp"
#include "win/login_card.hpp"
#include "win/my_shop.hpp"
#include "win/net_watch.hpp"
#include "win/play_limit.hpp"
#include "win/profiler.hpp"
#include "win/real_ddraw.hpp"
#include "win/threads.hpp"

namespace uagfx::win::nettrailwin {
namespace {

// uaRO.exe's CConnection: its read (FUN_00418eb0) calls [0x6EE66C] at 0x418F0E, its write (FUN_00418db0)
// [0x6EE6E4] at 0x418E2B - recv and send as GetProcAddress gave them at the game's start (FUN_00418fa0)
constexpr uint32_t kRecvSlot = 0x6EE66C, kSendSlot = 0x6EE6E4, kRecvCallAt = 0x418F0E, kSendCallAt = 0x418E2B;
const uint8_t kRecvCall[] = {0xFF, 0x15, 0x6C, 0xE6, 0x6E, 0x00};
const uint8_t kSendCall[] = {0xFF, 0x15, 0xE4, 0xE6, 0x6E, 0x00};
// who calls closesocket: the connection's connect, its close, its write, its read
constexpr uint32_t kConnectFrom = 0x418AF0, kConnectTo = 0x418C60, kCloseFrom = 0x418C90, kCloseTo = 0x418CD0,
                   kWriteFrom = 0x418DB0, kWriteTo = 0x418EB0, kReadFrom = 0x418EB0, kReadTo = 0x418FA0;
constexpr unsigned kCloseSocketOrdinal = 3;  // ws2_32.dll's closesocket
constexpr uint64_t kReportEveryMs = 60000;   // a report a minute at most from here (the app keeps its own count)
// 3.0.20-beta.64: uaRO Pad (inside the driver, pad/win/hooks.cpp) takes the same functions - closesocket's import
// and the game's recv and send pointers, each found by ws2_32.dll's own function still being there. Ours go in over
// its, never before it: the pad mounts at the DLL's load and looks at the pointers every quarter second of the game's
// message pump - so closesocket's import at the first poll (beta.60-63 took it at the load, before the pad: the pad's
// own hook found no slot and never heard of a socket closed), and the pointers once the pad has them, or after this
// long with ws2_32's own still there (no pad)
constexpr DWORD kPadGraceMs = 3000;

// ws2_32.dll's own, not imported into ddraw.dll (the game has it): a socket is a pointer's width, an error is -1
// and its number the thread's last error (WSAGetLastError is GetLastError)
using Socket = UINT_PTR;
constexpr int kSocketError = -1;
using RecvFn = int(WINAPI*)(Socket, char*, int, int);
using SendFn = int(WINAPI*)(Socket, const char*, int, int);
using CloseFn = int(WINAPI*)(Socket);

struct State {
    CRITICAL_SECTION lock;
    nettrail::Drop last;           // 3.0.22-beta.3: the last drop told, for the game's «Disconnected» box
    unsigned long long lastAt = 0;  // its GetTickCount64 (0 none)
    bool lockMade = false, sameExe = false, swapped = false, told = false, closeTried = false;
    DWORD firstLook = 0;
    nettrail::Trail trail;
    RecvFn recv = nullptr;
    SendFn send = nullptr;
    CloseFn close = nullptr;
    bool on = true, foreground = true;
    std::string map;
    uint64_t startedMs = 0, lastReportMs = 0;
    unsigned reports = 0;
    int sites = 0, sitesAll = 0;
    bool watcherTried = false;  // 3.0.26-beta.26
};

State& state() {
    static State s;
    return s;
}

// 3.0.26-beta.26 (R-84HRND: the game's loop stood 1 min 30 s with its window behind, the map server dropped it - why
// it stood, the drop's report could not say): Windows' clock without sleep (QueryUnbiasedInterruptTime, Windows 7 on)
// in ms beside the game's - the part of a pause the computer slept; nettrail::kNoClock none
uint32_t awakeNow() {
    using Fn = BOOL(WINAPI*)(PULONGLONG);
    static const Fn fn = reinterpret_cast<Fn>(
        reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("kernel32.dll"), "QueryUnbiasedInterruptTime")));
    ULONGLONG t = 0;
    if (!fn || !fn(&t)) return nettrail::kNoClock;
    const uint32_t ms = uint32_t(t / 10000);
    return ms == nettrail::kNoClock ? ms - 1 : ms;
}

// ... and a thread of the trail's own, above the game's (uaRO.exe makes its process idle behind other windows), waking
// twice a second: its own pause beside the game's loop's - the whole game stood (frozen or suspended), not its thread.
// Its clock the one without sleep (else the tick count): the computer's sleep is told apart, not as the game's.
constexpr uint32_t kWatchStepMs = 500, kWatchGapMs = 3000;
std::atomic<uint32_t> g_watchBeat{0};                      // its last waking (watchNow)
std::atomic<uint32_t> g_watchGapEnd{0}, g_watchGapMs{0};  // its newest pause: when it ended, how long

uint32_t watchNow() {
    const uint32_t awake = awakeNow();
    return awake != nettrail::kNoClock ? awake : GetTickCount();
}

DWORD WINAPI watcher(void*) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    uint32_t last = watchNow();
    g_watchBeat.store(last);
    for (;;) {
        Sleep(kWatchStepMs);
        const uint32_t now = watchNow();
        if (now - last >= kWatchGapMs) {
            g_watchGapMs.store(now - last);
            g_watchGapEnd.store(now);
        }
        last = now;
        g_watchBeat.store(now);
    }
}

void startWatcher(State& st) {
    if (st.watcherTried) return;
    st.watcherTried = true;
    if (HANDLE h = win::startThread("pause watch", watcher, nullptr, win::Threw::Stops, 64 * 1024)) CloseHandle(h);
}

// the watcher's own pause in the half minute before (or the one it is still in, not woken yet) when it is at least
// half the game's loop's pause awake (`awakeMs`) - the whole game stood that long; 0: it ran
uint32_t wholeOf(uint32_t awakeMs) {
    const uint32_t now = watchNow();
    uint32_t whole = 0;
    const uint32_t end = g_watchGapEnd.load(), ms = g_watchGapMs.load();
    if (end && now - end <= nettrail::kGapWindowMs) whole = ms;
    const uint32_t beat = g_watchBeat.load();
    if (beat && now - beat >= kWatchGapMs && now - beat > whole) whole = now - beat;
    return uint64_t(whole) * 2 >= awakeMs ? whole : 0;
}

struct Locked {
    explicit Locked(State& s) : s_(s) {
        if (s_.lockMade) EnterCriticalSection(&s_.lock);
    }
    ~Locked() {
        if (s_.lockMade) LeaveCriticalSection(&s_.lock);
    }
    State& s_;
};

int WINAPI recvHook(Socket s, char* buffer, int size, int flags) {
    State& st = state();
    const int got = st.recv(s, buffer, size, flags);
    const int error = got == kSocketError ? int(GetLastError()) : 0;
    {
        Locked l(st);
        st.trail.received(GetTickCount(), uint32_t(s), got, error);
    }
    if (got == kSocketError) SetLastError(DWORD(error));  // the game reads it next
    return got;
}

int WINAPI sendHook(Socket s, const char* buffer, int size, int flags) {
    State& st = state();
    const int put = st.send(s, buffer, size, flags);
    const int error = put == kSocketError ? int(GetLastError()) : 0;
    {
        Locked l(st);
        st.trail.sent(GetTickCount(), uint32_t(s), put, error);
    }
    if (put == kSocketError) SetLastError(DWORD(error));
    return put;
}

int WINAPI closeHook(Socket s) {
    State& st = state();
    const auto from = uint32_t(reinterpret_cast<uintptr_t>(__builtin_return_address(0)));
    const nettrail::Closer by = from >= kCloseFrom && from < kCloseTo       ? nettrail::Closer::Game
                                : from >= kReadFrom && from < kReadTo       ? nettrail::Closer::AfterRecv
                                : from >= kWriteFrom && from < kWriteTo     ? nettrail::Closer::AfterSend
                                : from >= kConnectFrom && from < kConnectTo ? nettrail::Closer::AfterConnect
                                                                            : nettrail::Closer::Other;
    {
        Locked l(st);
        st.trail.closed(GetTickCount(), uint32_t(s), by);
    }
    return st.close(s);
}

// "a.b.c.d" as its bytes, a the lowest; 0 for what is no such address
uint32_t ipOf(const char* text) {
    uint32_t ip = 0;
    int part = 0, value = 0, digits = 0;
    for (const char* p = text; p - text < 16; ++p) {
        if (*p >= '0' && *p <= '9') {
            value = value * 10 + (*p - '0');
            if (++digits > 3 || value > 255) return 0;
            continue;
        }
        if (!digits || part > 3) return 0;
        ip |= uint32_t(value) << (8 * part++);
        value = digits = 0;
        if (*p != '.') return part == 4 && !*p ? ip : 0;
    }
    return 0;
}

nettrail::Clock clockNow() {
    SYSTEMTIME t;
    GetLocalTime(&t);
    nettrail::Clock c;
    c.ms = GetTickCount();
    c.hour = t.wHour, c.minute = t.wMinute, c.second = t.wSecond, c.milli = t.wMilliseconds;
    return c;
}

std::string trailFile() {
    const std::string log = wlog::path();
    const size_t slash = log.find_last_of("\\/");
    if (log.empty() || slash == std::string::npos) return "";
    return logfiles::slotted(log.substr(0, slash + 1) + "uaro-disconnect.txt", wlog::slot());
}

// the last `most` bytes of a file, "" when it is not there
std::string endOf(const std::string& path, long most) {
    std::string out;
    FILE* f = path.empty() ? nullptr : std::fopen(path.c_str(), "rb");
    if (!f) return out;
    if (std::fseek(f, 0, SEEK_END) == 0) {
        const long size = std::ftell(f), from = size > most ? size - most : 0;
        if (size > 0 && std::fseek(f, from, SEEK_SET) == 0) {
            out.resize(size_t(size - from));
            out.resize(std::fread(&out[0], 1, out.size(), f));
        }
    }
    std::fclose(f);
    return out;
}

// What the trail does not know of a drop: the server's nightly restart's minutes by Kyiv's clock, from Windows' UTC
// (3.0.27-beta.7: the box's words then); 3.0.21-beta.5 (R-KQRYFF): «another one logged in with this account» when
// another game window of this computer entered with this window's login
void learn(nettrail::Drop& d) {
    SYSTEMTIME utc;
    GetSystemTime(&utc);
    d.nightly = reconnect::nightlyRestart(reconnect::Utc{utc.wYear, utc.wMonth, utc.wDay, utc.wHour, utc.wMinute});
    if (d.notice && d.noticeCode == nettrail::kNoticeOtherLogin)
        d.ownWindow = gamelogins::takenOver(GetTickCount64() - uint64_t(GetTickCount() - d.ms), nettrail::kOwnWindowMs);
}

// a drop: its file written (the summary first, then the trail) and the settings app asked to send it
void tell(State& st, const nettrail::Drop& dropped) {
    nettrail::Drop d = dropped;
    // 3.0.26-beta.26 (R-84HRND): what the game's loop's pause was - the computer's sleep in it the trail's own; the
    // part awake: the whole game standing (the watcher thread), else where the game's thread stood (the stall watch)
    const uint32_t awake = nettrail::awakeOf(d);
    if (awake >= nettrail::kCauseFromMs) {
        d.wholeMs = wholeOf(awake);
        uint32_t end = 0, still = 0;
        std::string where;
        if (!d.wholeMs && lastStall(end, still, where) && GetTickCount() - end <= nettrail::kGapWindowMs &&
            uint64_t(still) * 2 >= awake)
            d.stoodAt = where.substr(0, 240);
    }
    if (d.gapMs >= nettrail::kCauseFromMs) {
        const std::string slept = !d.sleepKnown        ? std::string("asleep or not: not known")
                                  : d.sleptMs >= 1000 ? "asleep " + std::to_string(d.sleptMs / 1000) + " s of it"
                                                      : std::string("awake all the while");
        const std::string whole = awake < nettrail::kCauseFromMs
                                      ? "not asked (" + std::to_string(awake / 1000) + " s of it awake)"
                                  : d.wholeMs ? "stood too, " + std::to_string(d.wholeMs / 1000) + " s"
                                              : std::string("ran");
        LOG_INFO("net trail: the game's loop stood %.1f s before the drop - the computer %s; our watcher thread %s; "
                 "the game's thread stood in %s",
                 double(d.gapMs) / 1000.0, slept.c_str(), whole.c_str(),
                 d.stoodAt.empty() ? "(not known)" : d.stoodAt.c_str());
    }
    learn(d);
    st.last = d;  // 3.0.22-beta.3 (ideas 1, 2)
    st.lastAt = GetTickCount64();
    std::vector<std::string> facts;
    char line[200];
    int x = 0, y = 0, width = 0, height = 0;
    const bool placed = !st.map.empty() && readPlayerCell(x, y, width, height);
    if (st.map.empty())
        facts.push_back("map: none (the game's login screens)");
    else if (placed)
        std::snprintf(line, sizeof line, "map: %s at %d, %d", st.map.c_str(), x, y), facts.push_back(line);
    else
        facts.push_back("map: " + st.map);
    facts.push_back(std::string("the game's window: ") + (st.foreground ? "in front" : "behind another or minimized"));
    const int rtt = netwatchwin::rttMs();
    const uint64_t loss = netwatchwin::lastLossMs(), now = GetTickCount64();
    if (rtt > 0) {
        std::snprintf(line, sizeof line, "the map server's connection by Windows before it: round trip %d ms", rtt);
        facts.push_back(line);
    }
    if (loss) {
        std::snprintf(line, sizeof line, "a packet was last lost on the way %.1f s before", double(now - loss) / 1000.0);
        facts.push_back(line);
    }
    std::snprintf(line, sizeof line, "this game runs for %.1f min; log slot %d; drops told before in it: %u",
                  double(now - st.startedMs) / 60000.0, wlog::slot(), st.reports);
    facts.push_back(line);
    // 3.0.20-beta.66 (R-BTF3ZP): the game before this one - the end of its log, kept beside this game's
    const nettrail::Clock clock = clockNow();
    const nettrail::Before before = nettrail::beforeOf(endOf(logfiles::previous(wlog::path()), 16384));
    if (const std::string fact = nettrail::beforeFact(before, clock, d.ms); !fact.empty()) facts.push_back(fact);
    const std::string said = st.trail.summary(d, st.map, nettrail::sinceBefore(before, clock, d.ms));
    const std::string text = st.trail.text(d, clock, kVersion, facts);
    LOG_INFO("net trail: a connection lost - %s server, %s%s; its connection %.1f s old, %llu B in, %llu B out; "
             "connection %d of its kind in this game, back to the characters %d time(s) before",
             nettrail::roleName(d.role),
             d.notice           ? "the server's notice"
             : d.closedByServer ? "the server closed it"
             : d.sending        ? "a write failed"
             : d.error          ? "a read failed"
                                : "how is not known",
             d.notice ? (std::string(", code ") + std::to_string(d.noticeCode)).c_str()
                      : d.error ? (std::string(", error ") + std::to_string(d.error)).c_str() : "",
             double(d.ageMs) / 1000.0, static_cast<unsigned long long>(d.in), static_cast<unsigned long long>(d.out),
             d.ofRole, d.restarts);
    // 3.0.21-beta.5 (R-KQRYFF): the player's own second window - nothing for the developers
    if (d.ownWindow) {
        LOG_INFO("net trail: not sent - game window %d of this computer entered with this window's login", d.ownWindow);
        return;
    }
    // 3.0.24-beta.31 (R-MWNRVM and four more of one laptop): the server's daily play-time limit kicked the character
    // - its words came before (win/play_limit): nothing for the developers
    playlimit::Notice limit;
    int pastMin = 0;
    if (playlimitwin::kick(d, limit, pastMin)) {
        LOG_INFO("net trail: not sent - the server's daily play-time limit (%d h) kicked the character", limit.hours);
        return;
    }
    // 3.0.25-beta.19 (R-TWJ76D, R-KQNW22: «від'єднав ігровий майстер» twice of one computer, one round trip after the
    // game's own packet): the server's @autotrade - the shop trades on without the game, its words under the box
    if (reconnect::causeOf(d) == reconnect::Cause::Autotrade) {
        LOG_INFO("net trail: not sent - the character's shop trades on without the game (@autotrade)");
        return;
    }
    // 3.0.27-beta.7 (R-NVPVTJ, R-MVAQD7, R-4J8WS6: one computer's OpenKore XKore at 127.0.0.1, more than 30 since
    // 17.11; the owner's «делай» 16.12): the game talked to a relay on this computer - the drop is the relay's
    if (nettrail::throughLocalRelay(d)) {
        LOG_INFO("net trail: not sent - the game's connection went to %s on this computer (a relay such as OpenKore's "
                 "XKore): the drop is the relay's",
                 nettrail::ipText(d.ip).c_str());
        return;
    }
    // 3.0.27-beta.7 (R-D5SUK7 and 13 more of 5 computers since 17.11; the owner's «делай» 16.12): the server's
    // nightly restart - its words under the box (core/net_reconnect)
    if (reconnect::causeOf(d) == reconnect::Cause::NightlyRestart) {
        LOG_INFO("net trail: not sent - the server's nightly restart (03:00-03:04 Kyiv time)");
        return;
    }
    // 3.0.29-beta.72: «Server Closed.» at the login screens - the servers were not up yet, nothing of the game's
    if (reconnect::causeOf(d) == reconnect::Cause::NotReady) {
        LOG_INFO("net trail: not sent - the servers behind the login were not up (a restart or maintenance)");
        return;
    }
    // 3.0.27-beta.40 (R-ZX92TD, the reports 20.12; the owner's «делай»): the server's notice «another one logged in
    // with this account» (code 2) by a login of another computer too (this one's own windows told above) - the box's
    // words say so, a report adds nothing
    if (reconnect::causeOf(d) == reconnect::Cause::OtherLogin) {
        LOG_INFO("net trail: not sent - the server's notice 2: another one logged in with this account");
        return;
    }
    // 3.0.27-beta.40 (R-UBKY32: the computer asleep 13 min 24 s before the drop): the sleep ended the connection
    if (nettrail::asleepBefore(d)) {
        LOG_INFO("net trail: not sent - the computer slept %.1f s in the pause before the drop",
                 double(d.sleptMs) / 1000.0);
        return;
    }
    ++st.reports;
    if (!st.on) {
        LOG_INFO("net trail: not sent - [report] disconnects is off");
        return;
    }
    if (st.lastReportMs && now - st.lastReportMs < kReportEveryMs) {
        LOG_INFO("net trail: not sent - one was told less than a minute ago");
        return;
    }
    const std::string file = trailFile();
    FILE* f = file.empty() ? nullptr : std::fopen(file.c_str(), "wb");
    if (!f) {
        LOG_INFO("net trail: its file could not be written - not sent");
        return;
    }
    const std::string whole = said + "\n\n" + text;
    std::fwrite(whole.data(), 1, whole.size(), f);
    std::fclose(f);
    st.lastReportMs = now;
    startNetReport(file);
}

void check(State& st) {
    nettrail::Drop d;
    {
        Locked l(st);
        if (!st.trail.dropPending(GetTickCount())) return;
        d = st.trail.takeDrop();
    }
    tell(st, d);
    // 3.0.29-beta.71: this window plays its login no more - the other windows' shelves offer it again without «вже в
    // грі», though the box stands and the login's window is not back yet (win/login_card takes it away then).
    // 3.0.29-beta.72: a notice's at the notice itself (packet below) - told three seconds later, it took away the login
    // the player had entered with meanwhile
    if (d.mode == nettrail::Mode::Game && !d.notice) gamelogins::left();
}

}  // namespace

void install() {
    State& st = state();
    if (st.lockMade) return;
    InitializeCriticalSection(&st.lock);
    st.lockMade = true;
    st.startedMs = GetTickCount64();
    // this uaRO.exe's connection code where it is known to be: its read's and write's calls
    st.sameExe = std::memcmp(reinterpret_cast<const void*>(uintptr_t(kRecvCallAt)), kRecvCall, sizeof kRecvCall) == 0 &&
                 std::memcmp(reinterpret_cast<const void*>(uintptr_t(kSendCallAt)), kSendCall, sizeof kSendCall) == 0;
}

void sitesTaken(int taken, int all) {
    state().sites = taken;
    state().sitesAll = all;
}

void beforePoll() {
    State& st = state();
    if (!st.sameExe) return;
    if (!st.closeTried) {  // 3.0.20-beta.64: now, over the pad's (it took the slot at the DLL's load)
        st.closeTried = true;
        void* was = nullptr;
        if (patchSlot(importSlotByOrdinal("ws2_32.dll", kCloseSocketOrdinal), reinterpret_cast<void*>(&closeHook),
                      &was))
            st.close = reinterpret_cast<CloseFn>(was);
    }
    auto** recvAt = reinterpret_cast<void**>(uintptr_t(kRecvSlot));
    auto** sendAt = reinterpret_cast<void**>(uintptr_t(kSendSlot));
    void* const ourRecv = reinterpret_cast<void*>(&recvHook);
    void* const ourSend = reinterpret_cast<void*>(&sendHook);
    if (!*recvAt || !*sendAt) return;  // the game has not asked ws2_32.dll for them yet
    if (*recvAt == ourRecv && *sendAt == ourSend) return;
    // ws2_32's own still there: the pad's turn first (the game may also fill them anew - the pad then takes them again)
    const HMODULE ws = GetModuleHandleA("ws2_32.dll");
    void* const realRecv = ws ? reinterpret_cast<void*>(GetProcAddress(ws, "recv")) : nullptr;
    void* const realSend = ws ? reinterpret_cast<void*>(GetProcAddress(ws, "send")) : nullptr;
    const DWORD now = GetTickCount();
    if (!st.firstLook) st.firstLook = now ? now : 1;
    const bool bare = *recvAt == realRecv || *sendAt == realSend;
    if (bare && now - st.firstLook < kPadGraceMs) return;
    if (*recvAt != ourRecv) {
        st.recv = reinterpret_cast<RecvFn>(*recvAt);
        *recvAt = ourRecv;
    }
    if (*sendAt != ourSend) {
        st.send = reinterpret_cast<SendFn>(*sendAt);
        *sendAt = ourSend;
    }
    st.firstLook = 0;  // filled anew later: the pad's turn first again
    if (st.swapped) return;
    st.swapped = true;
    LOG_INFO("net trail: the game's connections watched - its reads and writes%s%s, %d of its %d call sites (the "
             "login screens' loop, the connects); a connection lost is told the developers by itself ([report] "
             "disconnects)",
             bare ? "" : " (over uaRO Pad's own)",
             st.close ? ", every closesocket" : " (closesocket's import not found: who closes is not known)",
             st.sites, st.sitesAll);
}

void connected(void* connection, const char* address, nettrail::Role role, bool ok) {
    State& st = state();
    if (!st.sameExe || !connection || !address) return;
    uint32_t socket = 0;
    uint16_t port = 0;
    std::memcpy(&socket, static_cast<const uint8_t*>(connection) + 4, sizeof socket);
    std::memcpy(&port, address + 0x10, sizeof port);
    const int error = ok ? 0 : int(GetLastError());
    const uint32_t ip = ipOf(address);
    int number = 0;
    {
        Locked l(st);
        st.trail.connected(GetTickCount(), socket, ip, port, role, ok, error);
        number = st.trail.links().back().number;
    }
    LOG_INFO("net trail: connection %d - the %s server %s:%u%s", number, nettrail::roleName(role),
             nettrail::ipText(ip).c_str(), unsigned(port), ok ? "" : ", the connect did not start");
    if (role == nettrail::Role::Account && ok) gamelogins::asking(loginwin::sending());  // 3.0.29-beta.72
}

void packet(nettrail::Mode mode, uint16_t id, const uint8_t* data, size_t readable) {
    State& st = state();
    if (!st.sameExe) return;
    const bool notice = id == nettrail::kNoticeId;
    {
        Locked l(st);
        if (notice) st.trail.ownShop(myshopwin::open());  // 3.0.25-beta.19: @autotrade's notice
        st.trail.packet(GetTickCount(), mode, id, data, readable);
    }
    if (notice && mode == nettrail::Mode::Game) gamelogins::left();  // 3.0.29-beta.72 (check above)
}

void polled(nettrail::Mode mode, bool fine) {
    State& st = state();
    if (!st.sameExe) return;
    startWatcher(st);  // 3.0.26-beta.26
    {
        Locked l(st);
        st.trail.polled(GetTickCount(), mode, fine, awakeNow());
    }
    if (!fine) check(st);
}

void frame(bool on, const std::string& map, bool foreground) {
    State& st = state();
    st.on = on;
    st.map = map;
    st.foreground = foreground;
    if (st.sameExe) check(st);  // a notice's drop waits for its connection's end
}

bool mapLost() {
    State& st = state();
    if (!st.sameExe) return false;
    Locked l(st);
    return st.trail.mapLost();
}

bool lastDrop(unsigned long long withinMs, nettrail::Drop& out) {
    State& st = state();
    bool waits = false;
    {
        Locked l(st);
        const nettrail::Drop* d = st.trail.untold();
        waits = d && GetTickCount() - d->ms <= withinMs;
        if (waits) out = *d;
    }
    if (waits) {
        learn(out);
        return true;
    }
    if (!st.lastAt || GetTickCount64() - st.lastAt > withinMs) return false;
    out = st.last;
    return true;
}

}  // namespace uagfx::win::nettrailwin
