#include "pad/win/hooks.hpp"

#include <algorithm>
#include <atomic>
#include <vector>

#include "core/login_mark.hpp"
#include "core/version.hpp"
#include "pad/core/call_targets.hpp"
#include "pad/win/iat.hpp"
#include "win/iat.hpp"
#include "pad/win/log.hpp"
#include "pad/win/remote.hpp"
#include "pad/win/runtime.hpp"
#include "win/real_ddraw.hpp"

namespace uapad::hooks {
namespace {

using recv_t = int(WSAAPI*)(SOCKET, char*, int, int);
using send_t = int(WSAAPI*)(SOCKET, const char*, int, int);
using closesocket_t = int(WSAAPI*)(SOCKET);
using getcursorpos_t = BOOL(WINAPI*)(LPPOINT);
using getasynckeystate_t = SHORT(WINAPI*)(int);
using peekmessage_t = BOOL(WINAPI*)(LPMSG, HWND, UINT, UINT, UINT);
using wsagetlasterror_t = int(WSAAPI*)();

recv_t o_recv = nullptr;
send_t o_send = nullptr;
std::vector<uint32_t> g_pointerSlots;  // client variables called as `call [X]`
closesocket_t o_closesocket = nullptr;
getcursorpos_t o_getcursorpos = nullptr;
getasynckeystate_t o_getasynckeystate = nullptr;
peekmessage_t o_peekmessage = nullptr;
wsagetlasterror_t o_wsagetlasterror = nullptr;

int WSAAPI h_recv(SOCKET s, char* buf, int len, int flags) {
    int n = o_recv(s, buf, len, flags);
    if (n > 0 && !(flags & MSG_PEEK)) {
        runtime::onRecv(s, buf, n);
        n += runtime::extendRecv(s, buf, n, len);
    }
    return n;
}

// 3.0.24-beta.139 (the owner 5.12 «делай» on «своя метка клиента для сервера»): [debug] login_mark - the map login
// carries uaRO Graphics' mark (core/login_mark). Only a connection's first send can be it: the sockets that have sent
std::atomic<bool> g_loginMark{true};
SRWLOCK g_sentLock = SRWLOCK_INIT;  // MinGW here has no std::mutex
std::vector<SOCKET> g_sent;

bool firstSend(SOCKET s) {
    AcquireSRWLockExclusive(&g_sentLock);
    const bool first = std::find(g_sent.begin(), g_sent.end(), s) == g_sent.end();
    if (first) g_sent.push_back(s);
    ReleaseSRWLockExclusive(&g_sentLock);
    return first;
}

void forgetSocket(SOCKET s) {
    AcquireSRWLockExclusive(&g_sentLock);
    g_sent.erase(std::remove(g_sent.begin(), g_sent.end(), s), g_sent.end());
    ReleaseSRWLockExclusive(&g_sentLock);
}

int WSAAPI h_send(SOCKET s, const char* buf, int len, int flags) {
    namespace lm = uagfx::loginmark;
    if (firstSend(s) && buf && len >= int(lm::kLoginSize) && g_loginMark.load(std::memory_order_relaxed)) {
        std::vector<uint8_t> out(reinterpret_cast<const uint8_t*>(buf), reinterpret_cast<const uint8_t*>(buf) + len);
        const int lang = lm::langIndex(uagfx::win::language());
        const uint16_t version = lm::versionWord(uagfx::kVersion);
        if (lm::mark(out.data(), out.size(), lang, version)) {
            LOG_INFO("map login marked: UAG %u, language %d", unsigned(version), lang);
            const char* marked = reinterpret_cast<const char*>(out.data());
            const int n = o_send(s, marked, len, flags);
            if (n > 0) runtime::onSent(s, marked, n);
            return n;
        }
    }
    const int n = o_send(s, buf, len, flags);
    if (n > 0) runtime::onSent(s, buf, n);
    return n;
}

int WSAAPI h_closesocket(SOCKET s) {
    forgetSocket(s);
    runtime::onClose(s);
    return o_closesocket(s);
}

// 3.0.22-beta.37: the game asks Ctrl, Shift and Alt this way (its hotkeys: Alt+E...) - the MCP's held ones down too,
// with the game's window behind others
SHORT WINAPI h_getasynckeystate(int vk) {
    const SHORT real = o_getasynckeystate ? o_getasynckeystate(vk) : SHORT(0);
    return remote::down(vk) ? SHORT(real | SHORT(0x8000)) : real;
}

BOOL WINAPI h_getcursorpos(LPPOINT p) {
    const BOOL ok = o_getcursorpos(p);
    if (ok) runtime::onGetCursorPos(p);
    return ok;
}

// 3.0.22-beta.37: the MCP's Ctrl, Shift, Alt in the game thread's own key state (GetKeyState, TranslateMessage) while
// its key is taken - posted keys change it not - and out of it after, unless really held
uint8_t g_modsApplied = 0;
int g_keyApplied = 0;  // 3.0.27-beta.86: its key itself too

void applyKeys() {
    const uint8_t want = uint8_t((remote::down(VK_CONTROL) ? 1 : 0) | (remote::down(VK_SHIFT) ? 2 : 0) |
                                 (remote::down(VK_MENU) ? 4 : 0));
    const int key = remote::key();
    if (want == g_modsApplied && key == g_keyApplied) return;
    BYTE ks[256];
    if (!GetKeyboardState(ks)) return;
    const int vks[3][3] = {{VK_CONTROL, VK_LCONTROL, VK_RCONTROL}, {VK_SHIFT, VK_LSHIFT, VK_RSHIFT},
                           {VK_MENU, VK_LMENU, VK_RMENU}};
    for (int i = 0; i < 3; ++i) {
        const bool on = (want >> i) & 1;
        const bool real = o_getasynckeystate && (o_getasynckeystate(vks[i][0]) & 0x8000) != 0;
        for (int vk : vks[i]) ks[vk] = BYTE(on || real ? ks[vk] | 0x80 : ks[vk] & 0x7F);
    }
    for (int vk : {g_keyApplied, key}) {
        if (vk <= 0 || vk > 255) continue;
        const bool real = o_getasynckeystate && (o_getasynckeystate(vk) & 0x8000) != 0;
        ks[vk] = BYTE(vk == key || real ? ks[vk] | 0x80 : ks[vk] & 0x7F);
    }
    if (SetKeyboardState(ks)) g_modsApplied = want, g_keyApplied = key;
}

BOOL WINAPI h_peekmessage(LPMSG msg, HWND hwnd, UINT first, UINT last, UINT remove) {
    runtime::onMessagePump();
    // 3.0.26-beta.11 (the MCP check 13.12: its Shift+click on a thing in «Речі» came there without Shift): before the
    // peek too - a message sent to the window is handled inside it, its GetKeyState asked there with no key message
    // come to put them in; nothing done while they are what is in already (no MCP: none wanted, none in)
    applyKeys();
    const BOOL got = o_peekmessage(msg, hwnd, first, last, remove);
    if (!got) runtime::onQueueEmpty();
    if ((got && msg && msg->message >= WM_KEYFIRST && msg->message <= WM_KEYLAST) || g_modsApplied || g_keyApplied)
        applyKeys();
    return got;
}

template <class T>
T proc(HMODULE dll, const char* name) {
    return reinterpret_cast<T>(reinterpret_cast<void*>(GetProcAddress(dll, name)));
}

template <class T>
void hook(HMODULE dll, const char* name, T replacement, T& original) {
    T target = proc<T>(dll, name);
    original = target;
    if (!target) {
        LOG_ERROR("hook %s: export not found", name);
        return;
    }
    if (iat::patch(GetModuleHandleA(nullptr), reinterpret_cast<void*>(target), reinterpret_cast<void*>(replacement)))
        LOG_INFO("hooked %s", name);
    else if (uagfx::win::hookImport(nullptr, name, replacement, original))  // 3.0.1-beta.8: after the driver's ROExt
        LOG_INFO("hooked %s after another hook", name);
    else
        LOG_ERROR("hook %s: not in the client's import table", name);
}

}  // namespace

void install() {
    HMODULE ws2 = GetModuleHandleA("ws2_32.dll");
    if (!ws2) ws2 = LoadLibraryA("ws2_32.dll");
    HMODULE user32 = GetModuleHandleA("user32.dll");
    o_wsagetlasterror = proc<wsagetlasterror_t>(ws2, "WSAGetLastError");
    hook(ws2, "recv", &h_recv, o_recv);
    // send stays untouched in the import table: the client's protection thread compares that slot (and
    // WSASend's) with what it saw at start-up. Game traffic goes through the client's own pointers anyway.
    o_send = proc<send_t>(ws2, "send");
    hook(ws2, "closesocket", &h_closesocket, o_closesocket);
    hook(user32, "GetCursorPos", &h_getcursorpos, o_getcursorpos);
    hook(user32, "PeekMessageA", &h_peekmessage, o_peekmessage);
    hook(user32, "GetAsyncKeyState", &h_getasynckeystate, o_getasynckeystate);  // 3.0.22-beta.37
    findClientPointers();
}

void findClientPointers() {
    auto* base = reinterpret_cast<BYTE*>(GetModuleHandleA(nullptr));
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const IMAGE_SECTION_HEADER* first = IMAGE_FIRST_SECTION(nt);
    const WORD count = nt->FileHeader.NumberOfSections;
    g_pointerSlots.clear();
    for (WORD c = 0; c < count; ++c) {
        if (!(first[c].Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        const uint8_t* code = base + first[c].VirtualAddress;
        const size_t codeLen = first[c].Misc.VirtualSize;
        for (WORD d = 0; d < count; ++d) {
            if (!(first[d].Characteristics & IMAGE_SCN_MEM_WRITE) || (first[d].Characteristics & IMAGE_SCN_MEM_EXECUTE))
                continue;
            const uint32_t lo = uint32_t(reinterpret_cast<uintptr_t>(base) + first[d].VirtualAddress);
            const uint32_t hi = lo + std::max<uint32_t>(first[d].Misc.VirtualSize, first[d].SizeOfRawData);
            for (uint32_t x : indirectCallTargets(code, codeLen, lo, hi)) g_pointerSlots.push_back(x);
        }
    }
    LOG_INFO("client call-through pointers: %u", unsigned(g_pointerSlots.size()));
}

int patchClientPointers() {
    void* const realSend = reinterpret_cast<void*>(o_send);
    void* const realRecv = reinterpret_cast<void*>(o_recv);
    void* const ourSend = reinterpret_cast<void*>(&h_send);
    void* const ourRecv = reinterpret_cast<void*>(&h_recv);
    int ours = 0;
    for (uint32_t slot : g_pointerSlots) {
        auto* p = reinterpret_cast<void* volatile*>(uintptr_t(slot));
        void* const v = *p;
        if (v == ourSend || v == ourRecv) {
            ++ours;
            continue;
        }
        void* const with = v == realSend && realSend ? ourSend : v == realRecv && realRecv ? ourRecv : nullptr;
        if (!with) continue;
        *p = with;  // a plain .data variable of the client; the game thread is the only caller
        ++ours;
        LOG_INFO("client %s pointer at 0x%08lx now goes through the pad", with == ourSend ? "send" : "recv",
                 (unsigned long)slot);
    }
    return ours;
}

int lastError() { return o_wsagetlasterror ? o_wsagetlasterror() : 0; }

void setLoginMark(bool on) { g_loginMark.store(on, std::memory_order_relaxed); }

bool sendAll(SOCKET s, const uint8_t* data, int len) {
    if (!o_send) return false;
    int done = 0;
    int retries = 0;
    while (done < len) {
        const int n = o_send(s, reinterpret_cast<const char*>(data) + done, len - done, 0);
        if (n > 0) {
            done += n;
            continue;
        }
        if (n == SOCKET_ERROR && lastError() == WSAEWOULDBLOCK && ++retries <= 50) {
            Sleep(1);
            continue;
        }
        return false;
    }
    return true;
}

}  // namespace uapad::hooks
