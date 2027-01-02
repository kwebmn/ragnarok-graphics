#include "core/res_lock.hpp"

#include <algorithm>

namespace uagfx::reslock {
namespace {

// push ebp; mov ebp, esp; then sub esp, N (3 or 6 bytes)
const uint8_t kUnload[] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x08};
const uint8_t kHas[] = {0x55, 0x8B, 0xEC, 0x81, 0xEC, 0x90, 0x02, 0x00, 0x00};
const uint8_t kKind[] = {0x55, 0x8B, 0xEC, 0x81, 0xEC, 0x08, 0x01, 0x00, 0x00};
const uint8_t kUnused[] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x0C};
const uint8_t kOld[] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x10};

const Fn kFns[] = {
    {0x513770, kUnload, sizeof kUnload, 1, "a file's unload"},       // 14 callers: the textures' cache by time ...
    {0x513570, kHas, sizeof kHas, 1, "a file's check"},              // 21 callers: the windows ask for a picture
    {0x513B10, kKind, sizeof kKind, 1, "a kind's clean-up"},         // a setting changed (0x43C140), the game's end
    {0x513A30, kUnused, sizeof kUnused, 0, "the unused' clean-up"},  // a mode's start (0x5A0350)
    {0x513940, kOld, sizeof kOld, 0, "the old files' clean-up"},     // the world's clean-up, the game's end
};

const uint8_t kGet[] = {0x55, 0x8B, 0xEC, 0x81, 0xEC, 0xA4, 0x02, 0x00, 0x00};
const Fn kGetter = {0x5131F0, kGet, sizeof kGet, 1, "a file's taking"};

}  // namespace

const Fn& getter() { return kGetter; }

Take take(bool loader, bool made, bool inCall) {
    if (!loader || !made) return Take::No;
    return inCall ? Take::GiveUp : Take::Wait;
}

bool tell(uint32_t n) { return n >= 1 && (n <= 5 || n % 100 == 0); }

const Fn* functions(size_t& count) {
    count = sizeof kFns / sizeof kFns[0];
    return kFns;
}

bool seen(Tally& t, uint32_t loader) {
    if (loader == t.loader) return false;
    t = Tally{};
    t.loader = loader;
    return true;
}

uint32_t count(Tally& t, uint32_t loader, size_t fn) {
    seen(t, loader);
    return fn < kFunctions ? ++t.n[fn] : 0;
}

void Gate::end(double nowMs) {
    if (!closed_) return;
    closed_ = false;
    heldMs_ += std::max(0.0, std::min(nowMs, until_) - since_);
}

bool Gate::asked(uint32_t loader, double nowMs) {
    if (!loader) return false;
    if (closed_ && nowMs >= until_) end(nowMs);
    if (loader != loader_) {
        end(nowMs);
        loader_ = loader;
        heldMs_ = 0;
    }
    if (closed_ || heldMs_ >= kMostLoadMs) return closed_;
    closed_ = true;
    since_ = nowMs;
    until_ = nowMs + std::min(kMostHeldMs, kMostLoadMs - heldMs_);
    return true;
}

bool Gate::frameEnd(double nowMs) {
    const bool was = closed_;
    end(nowMs);
    return was;
}

void Gate::gone() { *this = Gate{}; }

double Gate::left(double nowMs) const { return closed_ ? std::max(0.0, until_ - nowMs) : 0.0; }

}  // namespace uagfx::reslock
