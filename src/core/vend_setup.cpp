#include "core/vend_setup.hpp"

#include <algorithm>
#include <cctype>

namespace uagfx::vendsetup {
namespace {

constexpr long long kMostPrice = 99990000;  // the game's OK asks past it (msgstringtable 0x398)

}  // namespace

long long priceOf(const std::string& words) {
    long long v = 0;
    bool any = false;
    for (const char c : words) {
        if (!std::isdigit(static_cast<unsigned char>(c))) continue;
        any = true;
        v = std::min<long long>(v * 10 + (c - '0'), 10LL * kMostPrice);
    }
    return any ? v : 0;
}

Refuse refuseOpen(const std::string& sign, const std::vector<Row>& sale, int places) {
    if (sign.empty()) return Refuse::NoSign;
    if (sale.empty()) return Refuse::Empty;
    for (const Row& r : sale) {
        const long long price = priceOf(r.price);
        if (price < 1) return Refuse::NoPrice;
        if (price > kMostPrice) return Refuse::TooDear;
    }
    return int(sale.size()) > places ? Refuse::TooMany : Refuse::None;
}

std::vector<itempackets::VendRow> rowsOf(const std::vector<Row>& sale) {
    std::vector<itempackets::VendRow> out;
    for (const Row& r : sale)
        out.push_back(itempackets::VendRow{uint16_t(r.place), uint16_t(std::max(1, r.count)),
                                           uint32_t(std::min<long long>(priceOf(r.price), kMostPrice))});
    return out;
}

std::string stepPrice(const std::string& words, int dir) {
    const long long v = std::min<long long>(priceOf(words), kMostPrice);
    if (dir == 0) return std::to_string(v);
    if (dir > 0 && v == 0) return "10";
    const long long from = dir < 0 ? v - 1 : v;  // down from 10 000 steps by 100, not 1 000
    long long step = 1;
    while (step * 100 <= from) step *= 10;
    long long next = dir > 0 ? (v / step + 1) * step : ((v + step - 1) / step - 1) * step;
    next = std::clamp<long long>(next, 0, kMostPrice);
    return std::to_string(next);
}

}  // namespace uagfx::vendsetup
