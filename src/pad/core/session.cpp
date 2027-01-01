#include "pad/core/session.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstdio>

#include "pad/core/proto/c2s.hpp"
#include "pad/core/proto/s2c_build.hpp"
#include "pad/core/proto/s2c_parser.hpp"

namespace uapad {
namespace {

constexpr uint32_t kStaleMs = 500;
constexpr uint32_t kMarkStaleMs = 1000;  // a late "!" could land on the wrong moment
constexpr uint32_t kStateStaleMs = 10000;  // a unit's state is right whenever it arrives
// The states a persistent mark borrows (uAthena status.h): drawn by the client, with its own sound for some.
constexpr uint16_t kOpt1Stun = 3;
constexpr uint16_t kOpt1Sleep = 4;
constexpr uint16_t kOpt2Poison = 0x0001;
constexpr uint16_t kOpt2Curse = 0x0002;
constexpr uint16_t kOpt2Silence = 0x0004;
constexpr uint16_t kOpt2DeadlyPoison = 0x0080;
constexpr uint32_t kOptionSight = 0x0001;
constexpr uint32_t kOptionRuwach = 0x2000;
constexpr uint32_t kAfterStopLogMs = 1500;
constexpr int kStreamLines = 40;  // of a game: the server's stream lost and found again

std::string hotkeyText(const Hotkey& k) {
    if (k.id == 0) return "empty";
    if (k.type == 0) return "item " + std::to_string(k.id);
    return "skill " + std::to_string(k.id) + " lv " + std::to_string(k.lv);
}

std::string hex16(uint16_t v) {
    char b[8];
    std::snprintf(b, sizeof b, "0x%04x", unsigned(v));
    return b;
}

}  // namespace

Session::Session(const Config& cfg) : controller_(cfg), mark_(cfg.mark) {}

void Session::onClientSent(SocketId s, const uint8_t* data, size_t n, uint32_t nowMs) {
    if (n == 0) return;
    Conn& c = conns_[s];
    if (c.kind == Conn::Kind::Other) return;
    if (c.kind == Conn::Kind::Map) {
        feedUp(c, data, n, nowMs);
        return;
    }
    c.head.insert(c.head.end(), data, data + n);
    if (c.head.size() < 2) return;
    if (rd16(c.head.data(), 0) != 0x009b) {
        c.kind = Conn::Kind::Other;  // login or char server: never parsed, never logged
        Bytes().swap(c.head);
        return;
    }
    if (mapSocket_ != 0 && mapSocket_ != s) conns_.erase(mapSocket_);
    c.kind = Conn::Kind::Map;
    c.up = std::make_unique<StreamFramer>(Direction::ClientToServer);
    c.down = std::make_unique<StreamFramer>(Direction::ServerToClient, 4);  // raw account id first
    mapSocket_ = s;
    downOk_ = true;
    injectOk_ = true;
    queue_.clear();
    toClient_.clear();
    marked_ = 0;  // a new map server: the client starts from what that server shows
    Bytes first;
    first.swap(c.head);
    feedUp(c, first.data(), first.size(), nowMs);
}

void Session::feedUp(Conn& c, const uint8_t* data, size_t n, uint32_t nowMs) {
    std::vector<Bytes> packets;
    if (!c.up->feed(data, n, packets) && injectOk_) {
        injectOk_ = false;
        log_.push_back("client stream out of sync at " + hex16(c.up->badId()) + "; pad requests are off");
    }
    for (const Bytes& p : packets) {
        if (auto account = parseWantToConnection(p)) {
            world_.reset(*account);
            skills_.setSelf(*account);  // 3.0.19-beta.19
            charId_ = parseWantToConnectionCharId(p).value_or(0);
            auto known = profiles_.characters.find(charId_);
            charName_ = known == profiles_.characters.end() ? std::string() : known->second.name;
            nameAsked_ = false;
            controller_.setBindings(profiles_.forCharacter(charId_));
            log_.push_back("map server connection, account " + std::to_string(*account) + ", character " +
                           std::to_string(charId_) +
                           (known == profiles_.characters.end() ? " (default layout)" : " (its own layout)"));
        } else if (auto change = parseHotkeyChange(p)) {
            world_.setHotkey(change->index, change->key);
            const int row = change->index / 9 + 1;
            const std::string slot = "F" + std::to_string(change->index % 9 + 1);
            log_.push_back("hotkey bar: " + (row == 1 ? slot : "row " + std::to_string(row) + " " + slot) + " = " +
                           hotkeyText(change->key));
        } else if (auto dest = parseWalkRequest(p)) {
            walkAsked_ = *dest;  // 3.0.11-beta.130: for the driver's guess of the walk
            if (justStoppedWalking(nowMs))
                log_.push_back("after the stick: the client asks to walk to " + cellText(*dest) + "; we are at " +
                               cellText(world_.selfPos(nowMs)));
            controller_.onClientWalk(*dest, world_, nowMs);
        } else if (p.size() >= 2 && (rd16(p.data(), 0) == 0x0072 || rd16(p.data(), 0) == 0x0113)) {
            controller_.onClientSkill(nowMs);  // useskilltoid / useskilltopos
            if (rd16(p.data(), 0) == 0x0072 && p.size() >= 25) noteSkillAsked(p, nowMs);  // 3.0.19-beta.19
            if (auto g = parseGroundSkill(p); g && groundAsked_.size() < 8) groundAsked_.push_back(*g);
        } else if (p.size() >= 2 && rd16(p.data(), 0) == 0x007d) {
            controller_.onMapLoaded();  // 3.0.29-beta.67: it is there; the server passed over what was asked before
        } else if (const auto npc = parseNpcAnswer(p); npc && npcAnswers_.size() < 8) {
            npcAnswers_.push_back(*npc);
        }
    }
}

// 3.0.19-beta.19 (the testers: Asura from afar walked up but was never used): the client's 0x0072 - <lv>.W at 6,
// <skill>.W at 10, <target>.L at 21 - how far apart we are by the server's walks, the skill's range from its list
void Session::noteSkillAsked(const Bytes& p, uint32_t nowMs) {
    const uint16_t lv = rd16(p.data(), 6), skill = rd16(p.data(), 10);
    const uint32_t target = rd32(p.data(), 21);
    int cells = -1;
    if (const auto at = world_.actorPos(target, nowMs)) {
        const Cell me = world_.selfPos(nowMs);
        cells = std::max(std::abs(at->x - me.x), std::abs(at->y - me.y));
    }
    const auto info = world_.skill(skill);
    const auto line = skills_.asked(skill, info ? info->name : std::string(), lv, target, cells, info ? info->range : 0,
                                    nowMs);
    if (line) log_.push_back(*line);
}

// The server's other answers to it: a cast begun (0x013e <src>.L at 2, <skill>.W at 14), a skill without damage
// (0x011a <skill>.W at 2, <src>.L at 10), a refusal (0x0110 <skill>.W at 2, <cause>.B at 9)
void Session::noteSkillAnswer(const Bytes& p, uint32_t nowMs) {
    if (p.size() < 10) return;
    std::optional<std::string> line;
    const uint16_t id = rd16(p.data(), 0);
    if (id == 0x013e && p.size() >= 24) line = skills_.castBegun(rd16(p.data(), 14), rd32(p.data(), 2), nowMs);
    if (id == 0x011a && p.size() >= 15) line = skills_.used(rd16(p.data(), 2), rd32(p.data(), 10), nowMs);
    if (id == 0x0110) line = skills_.refused(rd16(p.data(), 2), p[9], nowMs);
    if (line) log_.push_back(*line);
}

// 3.0.29-beta.65 (17 of 758 players' reports: a mercenary's 0x029b, a quest's 0x02b3, ids in the middle of something -
// then nothing of ours went out till the next login): where the server's stream was lost and how far on it was found
void Session::noteServerStream(const StreamFramer& down, bool lostNow, bool was) {
    if ((!lostNow && was == downOk_) || ++streamTold_ > kStreamLines) return;
    const std::string passed = std::to_string(down.passedOver()) + " bytes";
    std::string line = "server stream ";
    if (lostNow) line += "out of sync at " + hex16(down.badId()) + " (no packet of our table, or no length of it)";
    if (lostNow && downOk_) line += ", found again " + passed + " on";
    if (lostNow && !downOk_) line += "; looked for in what comes next";
    if (!lostNow) line += "found again, " + passed + " passed over";
    log_.push_back(line);
}

void Session::onServerData(SocketId s, const uint8_t* data, size_t n, uint32_t nowMs) {
    if (n == 0 || s != mapSocket_) return;
    auto it = conns_.find(s);
    if (it == conns_.end() || !it->second.down) return;
    std::vector<Bytes> packets;
    StreamFramer& down = *it->second.down;
    const unsigned losses = down.losses();
    const bool was = downOk_;
    downOk_ = down.feed(data, n, packets);
    noteServerStream(down, down.losses() != losses, was);
    for (const Bytes& p : packets) {
        noteSkillAnswer(p, nowMs);  // 3.0.19-beta.19
        auto ev = parseS2C(p);
        if (!ev) continue;
        if (const auto* walk = std::get_if<EvSelfWalk>(&*ev); walk && justStoppedWalking(nowMs))
            log_.push_back("after the stick: the server walks us " + cellText(walk->from) + " -> " +
                           cellText(walk->to));
        const auto* named = std::get_if<EvActorName>(&*ev);
        if (named && named->hp >= 0 && hpTold_ < 60) {  // 3.0.11-beta.86: the live check of the monsters' HP bars
            ++hpTold_;
            log_.push_back("monster " + std::to_string(named->id) + ": HP " + std::to_string(named->hp) +
                           "% (its name line, 0x0195)");
        }
        if (named && named->id == world_.selfId() && !named->name.empty()) {
            charName_ = named->name;
            auto it = profiles_.characters.find(charId_);
            if (it != profiles_.characters.end()) it->second.name = charName_;
        }
        if (const auto* sp = std::get_if<EvSelfSpeed>(&*ev); sp && sp->speed != speedSeen_ && speedTold_ < 40) {
            ++speedTold_;  // 3.0.19-beta.19 (Bloody Axe «не усоряеться»): the server's walking speed for us
            log_.push_back("walking speed " + std::to_string(sp->speed) + " ms a cell" +
                           (speedSeen_ ? " (was " + std::to_string(speedSeen_) + ")" : std::string()) +
                           ", the server's");
            speedSeen_ = sp->speed;
        }
        world_.apply(*ev, nowMs);
        if (const auto* hit = std::get_if<EvSkillHit>(&*ev))  // 3.0.19-beta.19: the asked skill used
            if (auto l = skills_.used(hit->skill, hit->src, nowMs)) log_.push_back(*l);
        if (std::holds_alternative<EvAuthOk>(*ev) || std::holds_alternative<EvMapChange>(*ev)) {
            controller_.onMapLoaded();
            marked_ = 0;  // a new map: the client knows nobody yet
        }
        if (marked_ != 0) {  // the server drew our marked monster anew, or it is gone from the client
            if (const auto* a = std::get_if<EvActor>(&*ev); a && a->id == marked_) remark_ = true;
            if (const auto* o = std::get_if<EvActorOption>(&*ev); o && o->id == marked_) remark_ = true;
            if (const auto* v = std::get_if<EvVanish>(&*ev); v && v->id == marked_) marked_ = 0;
        }
        if (const auto* bar = std::get_if<EvHotkeys>(&*ev)) {
            int filled = 0;
            for (const Hotkey& k : bar->keys) filled += k.id != 0;
            log_.push_back("hotkey bar from the server: " + std::to_string(filled) + " filled slot(s)");
        }
    }
}

void Session::onClosed(SocketId s) {
    conns_.erase(s);
    if (s != mapSocket_) return;
    mapSocket_ = 0;
    downOk_ = false;
    injectOk_ = false;
    queue_.clear();
    toClient_.clear();
    marked_ = 0;
    log_.push_back("map server connection closed");
}

void Session::onUnobserved(SocketId s, Direction dir) {
    if (s == 0 || s != mapSocket_) return;
    if (dir == Direction::ClientToServer) {
        if (injectOk_)
            log_.push_back("the client sent data the pad could not see; pad requests are off until reconnect");
        injectOk_ = false;
        queue_.clear();
    } else {
        if (downOk_)
            log_.push_back("the client received data the pad could not see; the server stream is looked for anew");
        downOk_ = false;
        const auto it = conns_.find(s);
        if (it != conns_.end() && it->second.down) it->second.down->lose();
    }
}

bool Session::justStoppedWalking(uint32_t nowMs) const {
    return walkStopMs_ && nowMs - *walkStopMs_ <= kAfterStopLogMs;
}

TickOutput Session::tick(const PadState& pad, const ViewInfo& view, uint32_t nowMs) {
    if (auto l = skills_.tick(nowMs)) log_.push_back(*l);  // 3.0.19-beta.19: no answer to a skill asked
    TickOutput out = controller_.tick(pad, world_, view, nowMs);
    if (padWalking_ && !controller_.walking()) walkStopMs_ = nowMs;
    padWalking_ = controller_.walking();
    std::vector<Bytes> requests = out.packets;
    const MarkStyle mark = ring_ ? MarkStyle::Off : mark_;  // 3.0.11-beta.95: the ring in its place
    if (out.mark != 0 && (mark != MarkStyle::Off || ring_) && mapSocket_ != 0 && downOk_) {
        if (mark == MarkStyle::Gasp)
            toClient_.emplace_back(nowMs + kMarkStaleMs, buildEmotion(out.mark, kEmotionGasp));
        requests.push_back(buildNameRequest(out.mark));  // the server answers at once and the mark rides along
    }
    updatePersistentMark(nowMs);

    if (requests.empty()) return out;
    if (mapSocket_ != 0 && injectOk_) {
        for (Bytes& p : requests) queue_.emplace_back(nowMs, std::move(p));
    } else {
        log_.push_back("dropped " + std::to_string(requests.size()) + " request(s): no healthy map server connection");
    }
    return out;
}

bool Session::request(Bytes p, uint32_t nowMs) {
    if (mapSocket_ == 0 || !injectOk_) return false;
    queue_.emplace_back(nowMs, std::move(p));
    return true;
}

bool Session::canInject() const {
    if (mapSocket_ == 0 || !injectOk_) return false;
    auto it = conns_.find(mapSocket_);
    return it != conns_.end() && it->second.up && it->second.up->atBoundary();
}

std::vector<Bytes> Session::takeInjectable(uint32_t nowMs) {
    std::vector<Bytes> ready;
    while (!queue_.empty() && nowMs - queue_.front().first > kStaleMs) {
        log_.push_back("dropped a request that waited too long");
        queue_.pop_front();
    }
    if (!canInject()) return ready;
    while (!queue_.empty()) {
        ready.push_back(std::move(queue_.front().second));
        queue_.pop_front();
    }
    return ready;
}

void Session::setMark(MarkStyle style) {
    if (style == mark_) return;
    mark_ = style;
    remark_ = marked_ != 0;  // the new style replaces the old effect, or puts the state back
}

void Session::setRing(bool drawn) {
    if (drawn == ring_) return;
    ring_ = drawn;
    remark_ = marked_ != 0;  // the marked target gets its own state back (or its mark)
}

void Session::updatePersistentMark(uint32_t nowMs) {
    const MarkStyle mark = ring_ ? MarkStyle::Off : mark_;
    const bool persistent = mark != MarkStyle::Gasp && mark != MarkStyle::Off;
    uint32_t want = persistent && mapSocket_ != 0 && downOk_ ? controller_.target() : 0;
    const auto& actors = world_.actors();
    if (want != 0 && actors.count(want) == 0) want = 0;
    if (want == marked_ && !remark_) return;
    if (marked_ != 0 && marked_ != want) {
        auto it = actors.find(marked_);
        if (it != actors.end())
            toClient_.emplace_back(nowMs + kStateStaleMs,
                                   buildUnitState(marked_, it->second.opt1, it->second.opt2, it->second.option));
    }
    if (want != 0) {
        const Actor& a = actors.at(want);
        uint16_t opt1 = a.opt1;
        uint16_t opt2 = a.opt2;
        uint32_t option = a.option;
        switch (mark) {
            case MarkStyle::Poison: opt2 |= kOpt2Poison; break;
            case MarkStyle::DeadlyPoison: opt2 |= kOpt2DeadlyPoison; break;
            case MarkStyle::Curse: opt2 |= kOpt2Curse; break;
            case MarkStyle::Silence: opt2 |= kOpt2Silence; break;
            case MarkStyle::Stun: opt1 = kOpt1Stun; break;
            case MarkStyle::Sleep: opt1 = kOpt1Sleep; break;
            case MarkStyle::Sight: option |= kOptionSight; break;
            case MarkStyle::Ruwach: option |= kOptionRuwach; break;
            case MarkStyle::Gasp:
            case MarkStyle::Off: break;
        }
        toClient_.emplace_back(nowMs + kStateStaleMs, buildUnitState(want, opt1, opt2, option));
    }
    marked_ = want;
    remark_ = false;
}

size_t Session::appendForClient(SocketId s, uint8_t* buf, size_t n, size_t cap, uint32_t nowMs) {
    for (auto it = toClient_.begin(); it != toClient_.end();)  // late is wrong for a "!", fine for a state
        it = int32_t(nowMs - it->first) > 0 ? toClient_.erase(it) : it + 1;
    if (toClient_.empty() || s == 0 || s != mapSocket_ || !downOk_ || n > cap) return 0;
    auto it = conns_.find(s);
    if (it == conns_.end() || !it->second.down || !it->second.down->atBoundary()) return 0;
    size_t added = 0;
    while (!toClient_.empty() && toClient_.front().second.size() <= cap - n - added) {
        const Bytes& p = toClient_.front().second;
        std::copy(p.begin(), p.end(), buf + n + added);
        added += p.size();
        toClient_.pop_front();
    }
    return added;
}

void Session::setClientBar(const std::array<ClientBarSlot, kClientBarSlots>& bar) {
    world_.setClientBar(bar);
    if (loggedBar_ && *loggedBar_ == bar) return;
    loggedBar_ = bar;
    std::string line;
    for (size_t i = 0; i < bar.size(); ++i) {
        const ClientBarSlot& s = bar[i];
        if (s.kind == ClientBarSlot::Kind::Empty) continue;
        line += line.empty() ? " " : ", ";
        line += hotkeyName(int(i));
        if (s.kind == ClientBarSlot::Kind::Skill)
            line += " skill " + s.name + " lv " + std::to_string(s.level);
        else
            line += " item " + s.name +
                    (s.itemIndex ? " (index " + std::to_string(s.itemIndex) + ")" : std::string(" (none left)"));
    }
    log_.push_back("hotkey bar from the client:" + (line.empty() ? std::string(" empty") : line));
}

void Session::askOwnName(uint32_t nowMs) {
    if (nameAsked_ || !world_.inGame() || mapSocket_ == 0 || !injectOk_) return;
    nameAsked_ = true;
    queue_.emplace_back(nowMs, buildNameRequest(world_.selfId()));
}

void Session::setProfiles(const Profiles& profiles) {
    profiles_ = profiles;
    controller_.setBindings(profiles_.forCharacter(charId_));
}

void Session::saveBindings(const Bindings& bindings) {
    if (charId_ != 0) {
        Profiles::Character& c = profiles_.characters[charId_];
        c.name = charName_;
        c.bindings = bindings;
        log_.push_back("layout saved for character " + std::to_string(charId_) +
                       (charName_.empty() ? std::string() : " (" + charName_ + ")"));
    } else {
        profiles_.fallback = bindings;
        log_.push_back("default layout saved");
    }
    controller_.setBindings(bindings);
}

void Session::markInjectBroken() {
    injectOk_ = false;
    queue_.clear();
    log_.push_back("could not send a request; pad requests are off until the next map server connection");
}

std::vector<std::string> Session::takeLog() {
    std::vector<std::string> out;
    out.swap(log_);
    return out;
}

}  // namespace uapad
