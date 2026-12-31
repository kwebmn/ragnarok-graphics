#include "core/vend_shop.hpp"

#include <algorithm>

namespace uagfx::vendshop {

int weightAfter(const std::vector<Row>& rows, int weightNow) {
    long long tenths = (long long)weightNow * 10;
    for (const Row& r : rows)
        if (r.weight > 0 && r.chosen > 0) tenths += (long long)r.weight * r.chosen;
    return int(tenths / 10);
}

bool tooHeavy(const std::vector<Row>& rows, int weightNow, int most) {
    if (most <= 0) return false;
    long long tenths = (long long)weightNow * 10;  // 3.0.24-beta.30: in tenths, as the server counts
    for (const Row& r : rows)
        if (r.weight > 0 && r.chosen > 0) tenths += (long long)r.weight * r.chosen;
    return tenths > (long long)most * 10;
}

long long total(const std::vector<Row>& rows) {
    long long t = 0;
    for (const Row& r : rows) t += r.price * r.chosen;
    return t;
}

void applyChosen(std::vector<Row>& rows, Chosen& chosen) {
    Chosen kept;
    for (Row& r : rows) {
        const auto c = chosen.find(r.index);
        r.chosen = c == chosen.end() ? 0 : std::clamp(c->second, 0, std::max(0, r.stock));
        if (r.chosen > 0) kept[r.index] = r.chosen;
    }
    chosen = std::move(kept);
}

itempackets::Pairs picks(const std::vector<Row>& rows) {
    itempackets::Pairs out;
    for (const Row& r : rows)
        if (r.chosen > 0) out.push_back({uint16_t(r.index), uint16_t(r.chosen)});
    return out;
}

bool canAdd(const Row& r, long long purchase, long long zeny) {
    return r.chosen < r.stock && purchase + r.price <= zeny;
}

Refusal refusal(const Row& r, long long purchase, long long zeny) {
    if (r.chosen >= r.stock) return Refusal::Stock;
    return purchase + r.price <= zeny ? Refusal::None : Refusal::Zeny;
}

std::string money(long long zeny) {
    std::string digits = std::to_string(zeny < 0 ? -zeny : zeny), out;
    for (size_t i = 0; i < digits.size(); ++i) {
        if (i && (digits.size() - i) % 3 == 0) out += ' ';
        out += digits[i];
    }
    return zeny < 0 ? "-" + out : out;
}

std::string withSlots(const std::string& name, int slots) {
    return slots > 0 ? name + " [" + std::to_string(slots) + "]" : name;
}

std::string inside(const int cards[4], int slots, const std::function<std::string(int)>& cardName,
                   const std::string& freeWord) {
    const bool made = cards[0] == 255 || cards[0] == 254 || cards[0] == 0xFF00 || cards[0] == -256;
    std::string out;
    int used = 0;
    if (!made)
        for (int i = 0; i < 4; ++i) {
            if (cards[i] <= 0) continue;
            ++used;
            std::string n = cardName(cards[i]);
            if (n.empty()) n = "#" + std::to_string(cards[i]);
            out += (out.empty() ? "" : " \xC2\xB7 ") + n;
        }
    const int free = made ? 0 : slots - used;
    if (free > 0) {
        std::string w = freeWord;
        if (const size_t p = w.find("{1}"); p != std::string::npos) w.replace(p, 3, std::to_string(free));
        out += (out.empty() ? "" : " \xC2\xB7 ") + w;
    }
    return out;
}

}  // namespace uagfx::vendshop
