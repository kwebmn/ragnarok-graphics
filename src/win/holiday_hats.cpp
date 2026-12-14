#include "win/holiday_hats.hpp"

#include <windows.h>

#include <atomic>

#include "core/holiday.hpp"
#include "core/holiday_hats.hpp"
#include "win/log.hpp"

namespace uagfx::win::holidayhatswin {
namespace {

std::atomic<bool> g_wanted{false};
std::atomic<int> g_holiday{holiday::kAuto};
holiday::Outfits g_outfits;  // the game's thread alone (its packet loops)
bool g_told = false;

bool holidayToday() {
    SYSTEMTIME t{};
    GetLocalTime(&t);
    return holiday::on(g_holiday.load(), t.wMonth, t.wDay);
}

}  // namespace

void set(bool wanted, int holiday) {
    g_holiday.store(holiday);
    g_wanted.store(wanted);
}

void packet(uint16_t id, uint8_t* p, size_t readable) {
    if (id != 0x022a && id != 0x022b && id != 0x022c && id != 0x01d7 && id != 0x006b && id != 0x006d) return;
    if (!g_wanted.load() || !holidayToday()) return;
    const int put = holiday::withHats(id, p, readable, g_outfits);
    if (id == 0x006b) {  // 3.0.26-beta.27: the list's own line - it no longer silences the map's first one below
        LOG_INFO("holiday: Santa hats on %d of the own characters in the list (the ones with nothing on top)", put);
        return;
    }
    if (put && !g_told) {
        LOG_INFO("holiday: Santa hats on the characters with nothing on top of the head - the first by 0x%04x", id);
        g_told = true;
    }
}

}  // namespace uagfx::win::holidayhatswin
