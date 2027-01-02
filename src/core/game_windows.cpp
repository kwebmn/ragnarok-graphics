#include "core/game_windows.hpp"

#include <algorithm>
#include <cstring>

namespace uagfx::gamewindows {

void putName(Entry& e, const std::string& utf8) {
    size_t n = std::min(utf8.size(), kName - 1);
    while (n > 0 && n < utf8.size() && (static_cast<unsigned char>(utf8[n]) & 0xC0) == 0x80) --n;  // a letter's tail
    std::memset(e.name, 0, kName);
    std::memcpy(e.name, utf8.data(), n);
}

namespace {

constexpr int kMostLevel = 999;

int8_t percent(int part, int most) {
    if (most <= 0 || part < 0) return -1;
    const int64_t p = int64_t(part) * 100 / most;
    return int8_t(p > 100 ? 100 : p == 0 && part > 0 ? 1 : p);
}

int16_t level(int l) { return int16_t(l > 0 && l <= kMostLevel ? l : 0); }

}  // namespace

void putStatus(Entry& e, const charstatus::Status* s) {
    e.baseLevel = s ? level(s->baseLevel) : 0;
    e.jobLevel = s ? level(s->jobLevel) : 0;
    e.hp = s ? percent(s->hp, s->hpMost) : -1;
    e.sp = s ? percent(s->sp, s->spMost) : -1;
}

std::vector<Window> windows(const Table& t, const Alive& alive) {
    std::vector<Window> out;
    for (int i = 0; i < kMost; ++i) {
        const Entry& e = t.entries[i];
        if (e.pid == 0 || e.number != uint32_t(i + 1) || !alive(e)) continue;
        Window w;
        w.pid = e.pid;
        w.window = e.window;
        w.number = int(e.number);
        w.frontAt = e.frontAt;
        w.name.assign(e.name, strnlen(e.name, kName - 1));
        w.baseLevel = e.baseLevel;
        w.jobLevel = e.jobLevel;
        w.hp = e.hp;
        w.sp = e.sp;
        w.ready = e.ready;
        w.drawsBehind = (e.flags & kDrawsBehind) != 0;
        w.noServer = (e.flags & kNoServer) != 0;
        w.diedAt = e.diedAt;
        w.hitAt = e.hitAt;
        w.whisperAt = e.whisperAt;
        out.push_back(w);
    }
    return out;  // by number: the places' order
}

Marks marks(const Window& w, uint32_t now) {
    const auto since = [now](uint32_t at) { return now - at; };  // the 32-bit clock's end crossed
    // the player looked at the window after it: its frontAt, cut the same way, later than the mark
    const auto seen = [&w](uint32_t at) { return w.frontAt != 0 && int32_t(stamp(w.frontAt) - at) > 0; };
    Marks m;
    m.died = w.diedAt != 0 && w.hp <= 0 && !seen(w.diedAt);
    m.whisper = w.whisperAt != 0 && since(w.whisperAt) < kWhisperMs && !seen(w.whisperAt);
    m.hit = w.hitAt != 0 && since(w.hitAt) < kHitMs;
    return m;
}

const Window* previous(const std::vector<Window>& all, uint32_t selfPid) {
    const Window* best = nullptr;
    for (const Window& w : all)
        if (w.pid != selfPid && w.frontAt > 0 && (!best || w.frontAt > best->frontAt)) best = &w;
    if (best) return best;
    int self = 0;
    for (const Window& w : all)
        if (w.pid == selfPid) self = w.number;
    for (const Window& w : all)  // never in front: the next number, after the last the first
        if (w.pid != selfPid && w.number > self) return &w;
    for (const Window& w : all)
        if (w.pid != selfPid) return &w;
    return nullptr;
}

const Window* byNumber(const std::vector<Window>& all, int number) {
    for (const Window& w : all)
        if (w.number == number) return &w;
    return nullptr;
}

std::string wakeName(uint32_t pid) { return "Local\\uaro-graphics-wake-" + std::to_string(pid); }

bool summoned(int32_t pid, int32_t serial, uint32_t self, int32_t& seen) {
    if (serial == seen || uint32_t(pid) != self) return false;
    seen = serial;
    return true;
}

bool switchNow(uint32_t ready, uint32_t serial, uint64_t since, uint64_t now) {
    return ready == serial || now - since >= kSummonWaitMs;
}

Leave leaving(uint32_t foregroundPid, const std::string& foregroundClass, const std::vector<Window>& games,
              uint32_t selfPid) {
    // Windows' Alt+Tab (10, 11) and the moment between two windows: not settled yet
    static const char* const kSwitchers[] = {"MultitaskingViewFrame", "TaskSwitcherWnd", "TaskSwitcherOverlayWnd",
                                             "XamlExplorerHostIslandWindow", "ForegroundStaging"};
    if (foregroundPid == 0) return Leave::Wait;
    for (const char* s : kSwitchers)
        if (foregroundClass == s) return Leave::Wait;
    if (foregroundPid == selfPid) return Leave::Stay;
    for (const Window& w : games)
        if (w.pid == foregroundPid) return Leave::Stay;
    return Leave::Minimise;
}

bool covers(const Box& outer, const Box& inner) {
    return outer.right > outer.left && outer.bottom > outer.top && outer.left <= inner.left &&
           outer.top <= inner.top && outer.right >= inner.right && outer.bottom >= inner.bottom;
}

KeyAction keyAction(unsigned vk, bool ctrl, bool alt, bool shift, WindowKeys keys, bool typesAChar) {
    KeyAction a;
    if (keys == WindowKeys::Off || !ctrl) return a;
    if (vk == kTab && !alt) {
        a.action = Action::Back;
        return a;
    }
    if (keys != WindowKeys::All || !alt || shift || typesAChar) return a;
    const int digit = vk >= '0' && vk <= '9' ? int(vk - '0') : vk >= kPad0 && vk <= kPad0 + 9 ? int(vk - kPad0) : -1;
    if (digit == 0) a.action = Action::Panel;
    if (digit >= 1 && digit <= kMost) {
        a.action = Action::Window;
        a.number = digit;
    }
    return a;
}

}  // namespace uagfx::gamewindows
