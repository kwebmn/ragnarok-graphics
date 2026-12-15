#include "core/guild_tabs.hpp"

#include <algorithm>

#include "core/client_libs.hpp"

namespace uagfx::guildtabs {
namespace {

int u16(const uint8_t* p, size_t at) { return int(p[at] | p[at + 1] << 8); }
uint32_t u32(const uint8_t* p, size_t at) {
    return uint32_t(p[at]) | uint32_t(p[at + 1]) << 8 | uint32_t(p[at + 2]) << 16 | uint32_t(p[at + 3]) << 24;
}
std::string cstr(const uint8_t* p, size_t at, size_t most) {
    size_t n = 0;
    while (n < most && p[at + n]) ++n;
    return std::string(reinterpret_cast<const char*>(p + at), n);
}
void put16(std::vector<uint8_t>& p, int v) {
    p.push_back(uint8_t(v));
    p.push_back(uint8_t(v >> 8));
}
void put32(std::vector<uint8_t>& p, uint32_t v) {
    for (int i = 0; i < 4; ++i) p.push_back(uint8_t(v >> (8 * i)));
}
// `most` bytes: the words cut to most - 1, the rest zeros (the server ends them at the last)
void putText(std::vector<uint8_t>& p, const std::string& s, size_t most) {
    const size_t n = std::min(s.size(), most - 1);
    p.insert(p.end(), s.begin(), s.begin() + std::ptrdiff_t(n));
    p.insert(p.end(), most - n, uint8_t(0));
}
std::vector<uint8_t> withReason(int id, uint32_t guild, uint32_t account, uint32_t character,
                                const std::string& reason) {
    std::vector<uint8_t> p;
    put16(p, id);
    put32(p, guild);
    put32(p, account);
    put32(p, character);
    putText(p, reason, kReasonMost + 1);
    return p;
}

Position& position(Data& d, int id) {
    for (Position& q : d.positions)
        if (q.id == id) return q;
    d.positions.push_back(Position{id, "", false, false, 0});
    return d.positions.back();
}

}  // namespace

bool watched(uint16_t id) {
    switch (id) {
        case 0x014C: case 0x0154: case 0x0156: case 0x015A: case 0x015C: case 0x0160: case 0x0162: case 0x0163:
        case 0x0166: case 0x016F: case 0x0174: case 0x0184: return true;
        default: return false;
    }
}

size_t lengthOf(const uint8_t* p) {
    switch (u16(p, 0)) {
        case 0x15A: return 66;
        case 0x15C: return 90;
        case 0x16F: return 182;
        case 0x184: return 10;
        default: return size_t(u16(p, 2));
    }
}

bool read(Data& d, const uint8_t* p, size_t size) {
    if (!p || size < 4) return false;
    const int id = u16(p, 0);
    const size_t len = std::min(size, lengthOf(p));
    switch (id) {
        case 0x156:  // 3.0.27-beta.4: members' positions changed - the account, the character, the position
            for (size_t at = 4; at + 12 <= len; at += 12)
                for (Member& m : d.members)
                    if (m.account == u32(p, at) && m.character == u32(p, at + 4)) m.position = int(u32(p, at + 8));
            break;
        case 0x15A:  // one left, one expelled - by name (the server sends no account)
        case 0x15C: {
            if (len < 26) return false;
            const std::string name = cstr(p, 2, 24);
            d.members.erase(std::remove_if(d.members.begin(), d.members.end(),
                                           [&](const Member& m) { return m.name == name; }),
                            d.members.end());
            break;
        }
        case 0x174:  // a position's name, rights and tax (40 bytes each, as the window's own 0x0161)
            for (size_t at = 4; at + 40 <= len; at += 40) {
                Position& q = position(d, int(u32(p, at)));
                const uint32_t mode = u32(p, at + 4);
                q.invite = (mode & 0x01) != 0;
                q.expel = (mode & 0x10) != 0;
                q.tax = int(u32(p, at + 12));
                q.name = cstr(p, at + 16, 24);
            }
            break;
        case 0x184: {  // an alliance or an enmity gone: the other guild, 0 ally / 1 enemy
            if (len < 10) return false;
            const int guild = int(u32(p, 2));
            const bool enemy = u32(p, 6) != 0;
            d.alliances.erase(std::remove_if(d.alliances.begin(), d.alliances.end(),
                                             [&](const Alliance& a) { return a.guild == guild && a.enemy == enemy; }),
                              d.alliances.end());
            break;
        }
        case 0x166:
            for (size_t at = 4; at + 28 <= len; at += 28) position(d, int(u32(p, at))).name = cstr(p, at + 4, 24);
            break;
        case 0x160:
            for (size_t at = 4; at + 16 <= len; at += 16) {
                Position& q = position(d, int(u32(p, at)));
                const uint32_t mode = u32(p, at + 4);
                q.invite = (mode & 0x01) != 0;
                q.expel = (mode & 0x10) != 0;
                q.tax = int(u32(p, at + 12));
            }
            d.rightsSeen = true;
            break;
        case 0x162:
            if (len < 6) return false;
            d.points = u16(p, 4);
            d.skills.clear();
            for (size_t at = 6; at + 37 <= len; at += 37)
                d.skills.push_back(Skill{u16(p, at), u16(p, at + 6), p[at + 36] != 0, u16(p, at + 2),
                                         u16(p, at + 8), u16(p, at + 10)});
            break;
        case 0x14c:  // 3.0.22-beta.26: the alliances, 32 bytes each
            d.alliances.clear();
            for (size_t at = 4; at + 32 <= len; at += 32)
                d.alliances.push_back(Alliance{u32(p, at) != 0, int(u32(p, at + 4)), cstr(p, at + 8, 24)});
            d.alliancesSeen = true;
            break;
        case 0x154:  // 3.0.22-beta.26: the members, 104 bytes each
            d.members.clear();
            for (size_t at = 4; at + 104 <= len; at += 104) {
                Member m;
                m.account = u32(p, at);
                m.character = u32(p, at + 4);
                m.job = u16(p, at + 14);
                m.level = u16(p, at + 16);
                m.exp = u32(p, at + 18);
                m.online = u32(p, at + 22) != 0;
                m.position = int(u32(p, at + 26));
                m.name = cstr(p, at + 80, 24);
                d.members.push_back(std::move(m));
            }
            d.membersSeen = true;
            break;
        case 0x163:
            d.expelled.clear();
            for (size_t at = 4; at + 88 <= len; at += 88)
                d.expelled.push_back(Expelled{cstr(p, at, 24), cstr(p, at + 24, 24), cstr(p, at + 48, 40)});
            break;
        case 0x16f:
            if (len < 182) return false;
            d.subject = cstr(p, 2, 60);
            d.body = cstr(p, 62, 120);
            break;
        default:
            return false;
    }
    std::sort(d.positions.begin(), d.positions.end(), [](const Position& a, const Position& b) { return a.id < b.id; });
    return true;
}

std::string skillName(int id) {
    static const char* const kNames[] = {"Official Guild Approval", "Kafra Contract",   "Guardian Research",
                                         "Strengthen Guardians",    "Guild Extension",  "Guild's Glory",
                                         "Great Leadership",        "Glorious Wounds",  "Cold Heart",
                                         "Sharp Gaze",              "Battle Orders",    "Regeneration",
                                         "Restoration",             "Urgent Call",      "Permanent Development"};
    const int i = id - 10000;
    return i >= 0 && i < int(sizeof kNames / sizeof kNames[0]) ? kNames[i] : "";
}

std::vector<uint8_t> rightsAsk() { return {0x4F, 0x01, 0x02, 0x00, 0x00, 0x00}; }

std::vector<uint8_t> positionSet(uint32_t account, uint32_t character, int position) {
    std::vector<uint8_t> p;
    put16(p, 0x0155);
    put16(p, 16);
    put32(p, account);
    put32(p, character);
    put32(p, uint32_t(position));
    return p;
}

std::vector<uint8_t> positionInfo(int position, bool invite, bool expel, int tax, const std::string& name) {
    if (position < 0 || position >= kPositionsMost) return {};
    std::vector<uint8_t> p;
    put16(p, 0x0161);
    put16(p, 44);
    put32(p, uint32_t(position));
    put32(p, (invite ? 0x01u : 0u) | (expel ? 0x10u : 0u));
    put32(p, uint32_t(position));  // the ranking: the position again, as the game sends it (the server reads none)
    put32(p, uint32_t(std::max(tax, 0)));
    putText(p, name, kNameMost + 1);
    return p;
}

std::vector<uint8_t> allianceAnswer(uint32_t asker, bool yes) {
    std::vector<uint8_t> p;
    put16(p, 0x0172);
    put32(p, asker);
    put32(p, yes ? 1u : 0u);
    return p;
}

std::vector<uint8_t> emblemSet(const std::string& bmp) {
    if (bmp.empty() || bmp.size() > 64 * 1024) return {};
    std::vector<unsigned char> packed(bmp.size() + bmp.size() / 1000 + 64);
    unsigned long len = static_cast<unsigned long>(packed.size());
    if (client_libs::zlibCompress(packed.data(), &len, reinterpret_cast<const unsigned char*>(bmp.data()),
                                  static_cast<unsigned long>(bmp.size())) != 0 ||
        len == 0 || len > kEmblemMost)
        return {};
    std::vector<uint8_t> p;
    put16(p, 0x0153);
    put16(p, uint16_t(4 + len));
    p.insert(p.end(), packed.begin(), packed.begin() + long(len));
    return p;
}

std::vector<uint8_t> relationEnd(int guild, bool enemy) {
    std::vector<uint8_t> p;
    put16(p, 0x0183);
    put32(p, uint32_t(guild));
    put32(p, enemy ? 1u : 0u);
    return p;
}

std::vector<uint8_t> expel(uint32_t guild, uint32_t account, uint32_t character, const std::string& reason) {
    return withReason(0x015B, guild, account, character, reason);
}

std::vector<uint8_t> leave(uint32_t guild, uint32_t account, uint32_t character, const std::string& reason) {
    return withReason(0x0159, guild, account, character, reason);
}

}  // namespace uagfx::guildtabs
