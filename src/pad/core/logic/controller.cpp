#include "pad/core/logic/controller.hpp"

#include "core/heal_pick.hpp"
#include "core/skill_area.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "pad/core/logic/slots.hpp"
#include "pad/core/logic/targeting.hpp"
#include "pad/core/proto/c2s.hpp"

namespace uapad {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr float kTriggerOn = 0.5f;
constexpr float kTriggerOff = 0.3f;
constexpr double kAimOn = 0.6;
constexpr double kAimOff = 0.35;
constexpr double kAimPreview = 0.3;  // 3.0.11-beta.87: a lighter tilt than kAimOn shows the next target
constexpr double kAimSwitchMargin = 8.0;  // aim score points a new monster must win by
constexpr uint32_t kSlotIntervalMs = 150;
constexpr uint32_t kChooseMs = 8000;  // 3.0.11-beta.85: a support skill waits this long for whom
constexpr uint32_t kAimHoldMs = 250;  // 3.0.11-beta.145: a ground skill's button held this long aims it
constexpr uint32_t kHoldGoesOnMs = 400;  // 3.0.11-beta.219: A held this long goes on to the next monster
constexpr uint32_t kInfGround = 2;    // a skill placed on a cell (0x010f's inf)
// 3.0.11-beta.88: walking without the mouse - 6 cells along the stick in half-cell steps; another way asked for 150 ms
// on, the same again every 350 ms (the server walks to a cell and stops)
constexpr float kCameraDeadZone = 0.2f;
constexpr float kCameraTurnDegPerSec = 120.0f;   // the right stick fully pushed
constexpr float kCameraZoomStepsPerSec = 6.0f;   // wheel notches a second, fully pushed
constexpr uint32_t kCameraMaxDtMs = 100;         // a stalled frame does not turn the camera in one jump
constexpr uint32_t kApproachStepMs = 250;
constexpr uint32_t kApproachTimeoutMs = 5000;
constexpr uint32_t kRingSettleMs = 150;
constexpr double kRingTurn = 10.0 * kPi / 180.0;
constexpr uint32_t kMarkAgainMs = 1000;
constexpr uint32_t kReattackMs = 1000;  // standing still without a hit of ours this long: ask again
constexpr int kRepickSteps = 2;  // 3.0.24-beta.115: an auto-picked target before our first hit gives way this nearer
constexpr uint32_t kPickupGiveUpMs = 1000;  // still on the ground a second after we asked: not ours to take
constexpr int kStopAhead = 2;
constexpr int kPickupRadius = 10;
constexpr int kPickupReach = 1;
constexpr int kLootNear = 2;
// 3.0.18-beta.132: the right stick (x right, y up) at one of the wheel's eight sectors, the first at the top, then
// clockwise; -1 within the dead middle
int wheelSector(float x, float y) {
    if (std::hypot(double(x), double(y)) < 0.5) return -1;
    double deg = std::atan2(double(x), double(y)) * 180.0 / 3.14159265358979;  // 0 up, 90 right
    if (deg < 0) deg += 360.0;
    return int((deg + 22.5) / 45.0) % 8;
}  // 3.0.18-beta.131: the attack button takes loot this near first
constexpr uint32_t kDialogRepeatFirstMs = 400;  // a held D-pad in an NPC window: first repeat, then every
constexpr uint32_t kDialogRepeatMs = 120;
constexpr uint32_t kDialogForceCloseMs = 1000;  // B held this long closes a window the NPC left without a button
// 3.0.11-beta.259 (the NPC concept, stage 5): A held this long in the talk pages «Далі» on, one every kPageOnMs - up
// to a menu, a number or «Закрити» (none taken by a held A); a new page still waits its kGuardMs (win/npc_talk)
constexpr uint32_t kPageOnAfterMs = 500, kPageOnMs = 150;
constexpr int kNumberMax = 99999999;
constexpr int kNumberDigits = 8;  // 3.0.11-beta.258

bool due(const std::optional<uint32_t>& last, uint32_t now, uint32_t interval) {
    return !last || now - *last >= interval;
}

// Where to stop a walk in progress. Our estimate trails the server by a step or two by the time a stop
// arrives, and a stop behind the server walks us back: stop two cells on, never past where we were going.
Cell stopCell(Cell here, Cell heading) {
    if (cellDistance(here, heading) <= kStopAhead) return heading;
    return stepsToward(here, Cell{heading.x - here.x, heading.y - here.y}, kStopAhead);
}

size_t bitIndex(uint16_t button) {
    size_t i = 0;
    while (i < 15 && !(button & (1u << i))) ++i;
    return i;
}

}  // namespace

Controller::Controller(const Config& cfg) : cfg_(cfg), enabled_(cfg.enabled) {}

void Controller::setBindings(const Bindings& bindings) {
    bindings_ = bindings;
    armed_ = 0;  // a button held right now may mean something else: it acts again on its next press
}

bool Controller::attackHeld() const {
    for (size_t i = 0; i < kBindableButtons.size(); ++i)
        if (bindings_[i].kind == Action::Kind::Attack && (armed_ & kBindableButtons[i])) return true;
    return false;
}

void Controller::deny(TickOutput& out, const std::string& why) {
    if (out.rumble == Rumble::None) out.rumble = Rumble::Denied;
    out.notes.push_back("denied: " + why);
}

bool Controller::targetAlive(const WorldState& world) const {
    return target_ != 0 && world.actors().count(target_) != 0;
}

bool Controller::keepsTarget(const WorldState& world) const {
    const bool walkingUp = approach_ && !approach_->pickup && approach_->id == target_;
    return targetAlive(world) && (wantAttack_ || picked_ || fought_ || walkingUp);
}

namespace {

std::string cellsText(const Cell& a, const Cell& b) {
    char text[16];
    std::snprintf(text, sizeof text, "%.1f", std::hypot(double(a.x - b.x), double(a.y - b.y)));
    return text;
}

}  // namespace

std::vector<uint32_t> Controller::candidates(const WorldState& world, uint32_t now) const {
    const TargetFilter rules{rules_, &ranks_, &friends_};  // 3.0.27-beta.10 (#291)
    const TargetFilter* f = rules_.any() ? &rules : nullptr;
    return crosshair_ ? targetOrder(world, now, blacklist_, &hurt_, f) : targetCandidates(world, now, blacklist_, f);
}

uint32_t Controller::takeNearest(const WorldState& world, uint32_t now, const char* why, TickOutput& out) {
    const std::vector<uint32_t> c = candidates(world, now);
    if (c.empty()) return 0;
    const Cell me = world.selfPos(now);
    std::string note = std::string(why) + ": nearest of " + std::to_string(c.size()) + " within reach:";
    for (size_t i = 0; i < c.size() && i < 3; ++i) {
        const std::optional<Cell> pos = world.actorPos(c[i], now);
        if (!pos) continue;
        note += std::string(i == 0 ? " " : ", then ") + std::to_string(c[i]) + " at " + cellText(*pos) + " " +
                cellsText(*pos, me);
    }
    out.notes.push_back(note + "; we are at " + cellText(me));
    setTarget(c.front(), now, out);
    return c.front();
}

void Controller::keyStep(const WorldState& world, uint32_t now, TickOutput& out) {
    if (keyCycle_ != 0) {
        cycleTarget(keyCycle_ > 0 ? 1 : -1, world, now, out);
        keyCycle_ = 0;
    }
    // 3.0.27-beta.11 (idea 10): the friend chosen by G - gone from sight: none; G pressed: the next one
    if (friendTarget_ != 0 && friendTarget_ != world.selfId() && world.actors().count(friendTarget_) == 0) {
        out.notes.push_back("friend " + std::to_string(friendTarget_) + " is gone");
        friendTarget_ = 0;
    }
    if (keyFriend_ != 0) {
        cycleFriend(keyFriend_ > 0 ? 1 : -1, world, now, out);
        keyFriend_ = 0;
    }
    if (keyActions_.empty()) return;
    const std::vector<Action> actions = std::move(keyActions_);
    keyActions_.clear();
    keyFiring_ = true;
    for (const Action& a : actions) {
        approach_.reset();  // a new press overrides walking up to something
        out.notes.push_back("key: " + actionToken(a));
        fire(a, false, world, now, out);
    }
    keyFiring_ = false;
}

// Tab: the monsters within reach nearest first - the one after the target (the nearest when none), round again
void Controller::cycleTarget(int dir, const WorldState& world, uint32_t now, TickOutput& out) {
    const std::vector<uint32_t> c = candidates(world, now);
    if (c.empty()) {
        deny(out, "no monsters around");
        return;
    }
    const auto at = std::find(c.begin(), c.end(), target_);
    size_t next = 0;
    if (at != c.end()) {
        const size_t i = size_t(at - c.begin());
        next = dir > 0 ? (i + 1) % c.size() : (i + c.size() - 1) % c.size();
    } else if (dir < 0) {
        next = c.size() - 1;
    }
    setTarget(c[next], now, out);
    picked_ = true;  // chosen: presses keep it, as the right stick's
    out.notes.push_back("key Tab: target " + std::to_string(c[next]) + " (" + std::to_string(next + 1) + " of " +
                        std::to_string(c.size()) + ")");
}

// 3.0.27-beta.11 (RO Classic+ idea 10): you, the party in sight (nearest first), the players near not hidden
// (within kTargetReach, nearest first), then none - round, `dir` -1 back
void Controller::cycleFriend(int dir, const WorldState& world, uint32_t now, TickOutput& out) {
    const Cell me = world.selfPos(now);
    std::vector<std::pair<int, uint32_t>> party, players;
    for (const auto& [id, a] : world.actors()) {
        const bool player = a.cls < 45 || (a.cls >= 4000 && a.cls < 6000);
        if (id == world.selfId() || !player || (a.option & 0x46) != 0) continue;  // hiding, cloaked, invisible
        const std::optional<Cell> at = world.actorPos(id, now);
        if (!at) continue;
        const int steps = cellDistance(me, *at);
        if (std::find(friends_.begin(), friends_.end(), id) != friends_.end())
            party.emplace_back(steps, id);
        else if (steps <= kTargetReach)
            players.emplace_back(steps, id);
    }
    std::sort(party.begin(), party.end());
    std::sort(players.begin(), players.end());
    std::vector<uint32_t> order{world.selfId()};
    for (const auto& p : party) order.push_back(p.second);
    for (const auto& p : players) order.push_back(p.second);
    const size_t none = order.size();  // the place past the last: no friend
    const auto at = std::find(order.begin(), order.end(), friendTarget_);
    const size_t cur = friendTarget_ != 0 && at != order.end() ? size_t(at - order.begin()) : none;
    const size_t next = dir > 0 ? (cur + 1) % (none + 1) : (cur + none) % (none + 1);
    friendTarget_ = next == none ? 0 : order[next];
    if (friendTarget_ == 0)
        out.notes.push_back("key G: no friend - the support skills as before");
    else
        out.notes.push_back("key G: friend " + std::to_string(friendTarget_) +
                            (friendTarget_ == world.selfId() ? std::string(" (the character)") : std::string()) + " (" +
                            std::to_string(next + 1) + " of " + std::to_string(none) + ")");
}

uint32_t Controller::mostHurt(const WorldState& world, const SkillInfo& sk, uint32_t now) const {
    const auto hp = [&](uint32_t id) {
        const auto it = partyHp_.find(id);
        return it != partyHp_.end() ? it->second : -1;
    };
    const Cell me = world.selfPos(now);
    std::vector<uagfx::healpick::Member> party{{world.selfId(), hp(world.selfId()), me.x, me.y}};
    for (uint32_t id : friends_)
        if (id != world.selfId())
            if (const std::optional<Cell> at = world.actorPos(id, now)) party.push_back({id, hp(id), at->x, at->y});
    return uagfx::healpick::whom(party, me.x, me.y, int(sk.range));
}

uint32_t Controller::nearestTarget(const WorldState& world, uint32_t now) const {
    auto c = candidates(world, now);
    return c.empty() ? 0 : c.front();
}

void Controller::stopAttacking() {
    wantAttack_ = false;
    attackSent_ = false;
    engagedSinceMs_.reset();
}

// Every skill but a combo ends the server's attack (uAthena unit_skilluse_id2 / _pos2): ask for it again.
void Controller::attackAgainSoon(uint32_t now) {
    if (!wantAttack_ || target_ == 0) return;
    attackSent_ = false;
    lastAttackMs_ = now;  // the request waits attack_interval_ms after the skill
}

void Controller::onClientSkill(uint32_t now) { attackAgainSoon(now); }

void Controller::setTarget(uint32_t id, uint32_t now, TickOutput& out) {
    if (id == target_) return;
    target_ = id;
    picked_ = false;
    fought_ = false;
    attackSent_ = false;
    engagedSinceMs_.reset();
    if (approach_ && !approach_->pickup && approach_->id != id) approach_.reset();  // a skill for the old one
    if (id == 0) return;
    if (out.rumble == Rumble::None) out.rumble = Rumble::TargetSwitch;
    out.notes.push_back("target " + std::to_string(id));
    for (auto it = markedMs_.begin(); it != markedMs_.end();) {
        if (now - it->second >= kMarkAgainMs)
            it = markedMs_.erase(it);
        else
            ++it;
    }
    if (markedMs_.count(id) == 0) {  // its "!" from a moment ago would still be showing
        markedMs_[id] = now;
        out.mark = id;
    }
}

uint16_t Controller::readButtons(const PadState& pad) {
    if (!pad.connected) {
        ltHeld_ = rtHeld_ = false;
        return 0;
    }
    ltHeld_ = pad.lt > (ltHeld_ ? kTriggerOff : kTriggerOn);
    rtHeld_ = pad.rt > (rtHeld_ ? kTriggerOff : kTriggerOn);
    uint16_t b = uint16_t(pad.buttons & ~(kPadLT | kPadRT));
    if (ltHeld_) b = uint16_t(b | kPadLT);
    if (rtHeld_) b = uint16_t(b | kPadRT);
    return b;
}

bool Controller::follow(uint32_t id, const WorldState& world, uint32_t nowMs) {
    const auto it = world.actors().find(id);
    if (it == world.actors().end() || id == world.selfId() || world.isMonster(it->second) || world.isNpc(it->second) ||
        !world.actorPos(id, nowMs))
        return false;
    followId_ = id;
    followSeenMs_ = nowMs;
    followAskedMs_.reset();
    return true;
}

void Controller::followStep(const WorldState& world, uint32_t now, TickOutput& out) {
    if (!followId_ || !world.inGame() || world.dead() || world.sitting()) return;
    const auto it = world.actors().find(*followId_);
    if (it == world.actors().end() || !world.actorPos(*followId_, now)) {
        if (now - followSeenMs_ > kFollowLostMs) {
            out.notes.push_back("follow: the leader " + std::to_string(*followId_) + " out of sight - stopped");
            followId_.reset();
        }
        return;
    }
    followSeenMs_ = now;
    const Cell goal = it->second.to;  // where the leader goes (its cell when standing)
    const Cell me = world.selfDest();
    if (std::max(std::abs(goal.x - me.x), std::abs(goal.y - me.y)) <= 1) return;
    if (followAskedMs_ && (now - *followAskedMs_ < kFollowAgainMs ||
                           (goal == followAsked_ && now - *followAskedMs_ < kFollowSameMs)))
        return;
    out.packets.push_back(buildWalk(goal));
    if (!followAskedMs_) out.notes.push_back("follow: after " + std::to_string(*followId_) + " to " + cellText(goal));
    followAsked_ = goal;
    followAskedMs_ = now;
}

TickOutput Controller::tick(const PadState& pad, const WorldState& world, const ViewInfo& view, uint32_t now) {
    TickOutput out;
    preview_ = 0;  // 3.0.11-beta.87: aim() tells it anew
    const uint16_t buttons = readButtons(pad);
    const uint16_t down = uint16_t(buttons & ~prevButtons_);
    prevButtons_ = buttons;

    if (choosing_ && (view.paused || view.dialog != NpcDialog::None || !enabled_ || !pad.connected || !view.focused)) {
        out.notes.push_back(hotkeyName(choosing_->slot) + ": the choice cancelled");  // 3.0.11-beta.85: a window came
        choosing_.reset();
    }
    if (view.paused || view.dialog != NpcDialog::None) {  // the final review: the keys' actions not fired later
        keyActions_.clear();
        keyCycle_ = 0;
        keyFriend_ = 0;
    }
    if (view.paused) {  // the settings menu has the pad: the character stands, buttons only get remembered
        if (!paused_) {
            paused_ = true;
            if (wantAttack_ || attackSent_) out.packets.push_back(buildStopAttack());
            stopAttacking();
            if (!walking_ && (approach_ || world.selfMoving(now)))  // a walk up to something: stop it too
                out.packets.push_back(buildWalk(stopCell(world.selfPos(now), world.selfDest())));
        }
        PadState still = pad;
        still.lx = still.ly = 0;
        walk(still, world, view, now, out);  // the stick walk stops as usual
        out.mouse = VirtualMouse{};
        armed_ = 0;
        aiming_ = false;
        aim_.stop();  // 3.0.11-beta.145
        groundPress_.reset();
        approach_.reset();
        return out;
    }
    paused_ = false;
    if (down & kPadBack) {
        enabled_ = !enabled_;
        out.rumble = enabled_ ? Rumble::PadOn : Rumble::PadOff;
        out.notes.push_back(enabled_ ? "pad on" : "pad off");
        if (!enabled_) stopAttacking();
    }
    followStep(world, now, out);  // 3.0.13-beta.11: with the window behind and no pad too
    // 3.0.18-beta.207: the arrows walk with the pad switched off too (pad.keyWalk)
    if ((!enabled_ && !pad.keyWalk && !pad.keyActs) || !pad.connected || !view.focused || !world.inGame() ||
        world.dead()) {
        keyActions_.clear();  // 3.0.18-beta.209: not kept for later
        keyCycle_ = 0;
        keyFriend_ = 0;
        walking_ = false;
        ringSteadyFromMs_.reset();
        aiming_ = false;
        armed_ = 0;  // buttons pressed meanwhile do nothing until pressed again
        approach_.reset();
        dialog_ = NpcDialog::None;  // the pad does not answer an NPC window now
        aim_.stop();  // 3.0.11-beta.145
        groundPress_.reset();
        return out;
    }
    if (view.dialog != NpcDialog::None) {  // 0.7: an NPC window: the character stands, the buttons answer it
        if (dialog_ == NpcDialog::None) {
            if (wantAttack_ || attackSent_) out.packets.push_back(buildStopAttack());
            stopAttacking();
            approach_.reset();
            aiming_ = false;
            aim_.stop();  // 3.0.11-beta.145
            groundPress_.reset();
            out.notes.push_back("NPC window: the buttons answer it");
            aHeldSinceMs_.reset();  // 3.0.11-beta.259: an A held into a new talk pages nothing
        }
        if (view.dialog == NpcDialog::Number && dialog_ != NpcDialog::Number) {  // the client's "0"
            number_ = 0;
            numberDigit_ = 0;
        }
        dialog_ = view.dialog;
        PadState still = pad;
        still.lx = still.ly = 0;
        walk(still, world, view, now, out);
        answerDialog(view.dialog, buttons, down, now, out);
        armed_ = 0;  // a button still held when the window closes does nothing until pressed again
        return out;
    }
    if (dialog_ != NpcDialog::None) out.notes.push_back("NPC window closed");
    dialog_ = NpcDialog::None;
    if (!enabled_) {  // 3.0.18-beta.207: the pad off - the arrows' walk; 3.0.18-beta.209: the keys' actions
        walk(pad, world, view, now, out);
        keyStep(world, now, out);
        stepApproach(world, now, out);
        maintainTarget(false, world, now, out);
        return out;
    }
    bHeldSinceMs_.reset();
    if (view.mouseClicked && (wantAttack_ || approach_)) {  // the player took over with the mouse
        stopAttacking();
        approach_.reset();
        out.notes.push_back("mouse click: the pad stops its attack");
    }
    dropFarTarget(world, now, out);
    if (camera_.calibrated() && !loggedCalibration_) {
        loggedCalibration_ = true;
        char text[96];
        std::snprintf(text, sizeof text, "camera: follows the client's turn (sign %d, offset %.0f degrees)",
                      camera_.calibratedSign(), camera_.calibratedOffset() * 180.0 / kPi);
        out.notes.push_back(text);
    }
    if (camera_.hasLook() != loggedLook_) {  // 3.0.11-beta.215: where the right stick's directions come from
        loggedLook_ = camera_.hasLook();
        char text[112];
        std::snprintf(text, sizeof text, "camera: the right stick turns %s (%.0f degrees)",
                      loggedLook_ ? "by the game's view" : "by what the walks taught", camera_.radians() * 180.0 / kPi);
        out.notes.push_back(text);
    }
    if (aim_.active()) {  // 3.0.11-beta.145: the aim - the character stands, the sticks and the D-pad move it
        PadState still = pad;
        still.lx = still.ly = 0;
        walk(still, world, view, now, out);
        aimStep(pad, buttons, down, world, now, out);
        armed_ = 0;
        return out;
    }
    walk(pad, world, view, now, out);
    for (size_t i = 0; i < kBindableButtons.size(); ++i)  // before the stick: this tick's push goes to the new mode
        if ((down & kBindableButtons[i]) && bindings_[i].kind == Action::Kind::CameraToggle) toggleCamera(out);
    wheelRx_ = pad.rx, wheelRy_ = pad.ry;  // 3.0.18-beta.132: a wheel open takes the right stick
    if (cameraMode_)
        steerCamera(pad, now, out);
    else if (!wheel_)
        aim(pad, world, now, out);
    talkDirX_ = talkDirY_ = 0;  // talk: the NPC the right stick points at, or the nearest
    if (!cameraMode_ && std::hypot(double(pad.rx), double(pad.ry)) > kAimOn)
        camera_.toWorld(pad.rx, -pad.ry, talkDirX_, talkDirY_);
    if (talkDirX_ != 0 || talkDirY_ != 0) {  // 3.0.11-beta.256: the tag goes to the NPC pointed at
        if (const uint32_t n = pickNpc(world, now, talkDirX_, talkDirY_); n != 0 && n != npcChoice_) {
            npcChoice_ = n;
            out.notes.push_back("right stick: the NPC " + std::to_string(n) + " to talk to");
        }
    }
    if (npcChoice_ != 0) {  // gone, or left out of reach
        const std::optional<Cell> at = world.actorPos(npcChoice_, now);
        if (!at || cellDistance(world.selfPos(now), *at) > kNpcReach) npcChoice_ = 0;
    }
    keyStep(world, now, out);  // 3.0.18-beta.209: the keys' actions, as pressed buttons
    if (choosing_) {  // 3.0.11-beta.85: the buttons choose whom the support skill goes on; the sticks go on
        choose(down, world, now, out);
        armed_ = 0;  // nothing held then repeats or attacks
    } else {
        handleButtons(buttons, down, world, now, out);
    }
    stepApproach(world, now, out);
    maintainTarget(attackHeld(), world, now, out);
    return out;
}

void Controller::onClientWalk(Cell dest, const WorldState& world, uint32_t now) {
    if (directWalk_) return;  // 3.0.11-beta.88: the pad walks without the client's cursor: nothing to learn
    if (walking_) stickDest_ = dest;
    if (!walking_ || !ringSteadyFromMs_ || int32_t(now - *ringSteadyFromMs_) < 0) return;
    const Cell me = world.selfPos(now);
    camera_.addSample(ringX_, ringY_, dest.x - me.x, dest.y - me.y);
}

void Controller::walk(const PadState& pad, const WorldState& world, const ViewInfo& view, uint32_t now,
                      TickOutput& out) {
    const float mag = std::sqrt(pad.lx * pad.lx + pad.ly * pad.ly);
    if (directWalk_ || pad.keyWalk) {  // 3.0.11-beta.88: no mouse; 3.0.18-beta.207: the arrows never hold it
        walkDirect(pad, mag, world, now, out);
        return;
    }
    if (mag > cfg_.deadzone && view.width > 0 && view.height > 0) {
        const bool starting = !walking_;
        if (starting) {
            walking_ = true;
            approach_.reset();
            stopAttacking();  // walking ends a fight; a held A starts it again afterwards
            ringSteadyFromMs_.reset();
            stickDest_.reset();
        }
        const float radius = cfg_.walkRadius * float(std::min(view.width, view.height));
        const int cx = view.width / 2;
        const int cy = view.height / 2;
        out.mouse.active = true;
        out.mouse.lmb = true;
        if (starting && cfg_.press == PressMode::Center) {
            out.mouse.x = cx;
            out.mouse.y = cy;
            return;
        }
        ringX_ = int(std::lround(pad.lx / mag * radius));
        ringY_ = -int(std::lround(pad.ly / mag * radius));
        out.mouse.x = cx + ringX_;
        out.mouse.y = cy + ringY_;
        // The client's walk requests show the camera's turn once it has acted on this point: right away
        // for the first press, a moment later after the stick turned.
        const double angle = std::atan2(double(pad.ly), double(pad.lx));
        if (!ringSteadyFromMs_ || std::fabs(std::remainder(angle - ringAngle_, 2.0 * kPi)) > kRingTurn) {
            ringSteadyFromMs_ = (starting ? now : now + kRingSettleMs);
            ringAngle_ = angle;
        }
        return;
    }
    if (walking_) {
        walking_ = false;
        ringSteadyFromMs_.reset();
        const Cell here = world.selfPos(now);
        const Cell heading = stickDest_ ? *stickDest_ : world.selfDest();
        const Cell stop = stopCell(here, heading);
        stickDest_.reset();
        out.packets.push_back(buildWalk(stop));
        out.notes.push_back("walk stop at " + cellText(stop) + ": we are at about " + cellText(here) +
                            ", heading for " + cellText(heading));
    }
}

void Controller::walkDirect(const PadState& pad, float mag, const WorldState& world, uint32_t now, TickOutput& out) {
    const Cell me = selfCell_ ? *selfCell_ : world.selfPos(now);
    if (mag > cfg_.deadzone) {
        if (!walking_) {
            walking_ = true;
            walkSinceMs_ = now;  // 3.0.20-beta.58
            approach_.reset();
            stopAttacking();  // walking ends a fight; a held A starts it again afterwards
            stickDest_.reset();
            asked_.reset();
        }
        if (look_) {  // 3.0.11-beta.102 (core/stick_walk): the cell along the way, asked again before it is reached
            way_ = stickwalk::wayOf(pad.lx, pad.ly, look_);
        } else {
            double east = 0, north = 0;
            camera_.toWorld(pad.lx / mag, -pad.ly / mag, east, north);
            way_ = stickwalk::wayOf(east, north, std::make_pair(0.0, 1.0));
        }
        // 3.0.20-beta.58: a tap a step, a hold the full lead; the stick's push its share of it (stickwalk::leadNow)
        const double push = cfg_.deadzone < 0.99f ? (double(mag) - cfg_.deadzone) / (1.0 - cfg_.deadzone) : 1.0;
        const int lead = stickwalk::leadNow(stickwalk::lead(world.selfSpeed()), now - walkSinceMs_, push,
                                            world.selfSpeed());
        const Cell dest = stickwalk::destination(me, way_, lead, ground_, &walkCut_, &walkAlong_);
        walkLead_ = lead;
        walkTo_ = dest;
        if (dest == me || !stickwalk::askAgain(asked_, me, dest, way_, lead, now)) return;
        out.packets.push_back(buildWalk(dest));
        if (!asked_) out.notes.push_back("walk without the mouse: to " + cellText(dest) + ", " + std::to_string(lead) +
                                         " cells ahead");
        asked_ = stickwalk::Asked{dest, way_, now};
        stickDest_ = dest;
        return;
    }
    walkTo_.reset();
    walkCut_ = false;
    if (!walking_) return;
    walking_ = false;  // let go: the cell it steps into along its way, no further and no step back
    Cell stop = stickwalk::stopCell(me, way_, ground_);
    // 3.0.20-beta.58: a tap - the cell asked for is the one it stands on or the next one: it stops there, not a
    // cell past it (the character's cell is the nearer one: past a step's middle it is the cell asked for already)
    if (asked_ && cellDistance(me, asked_->to) <= 1) stop = asked_->to;
    stickDest_.reset();
    asked_.reset();
    out.packets.push_back(buildWalk(stop));
    out.notes.push_back("walk stop at " + cellText(stop) + ": the character at " + cellText(me));
}

void Controller::aim(const PadState& pad, const WorldState& world, uint32_t now, TickOutput& out) {
    const double mag = std::hypot(double(pad.rx), double(pad.ry));
    if (aimLatched_) {
        if (mag < kAimOff) aimLatched_ = false;
        return;
    }
    if (!aiming_ && mag >= kAimPreview && mag < kAimOn) {  // 3.0.11-beta.87: where a push would take the aim
        double dirX = 0;
        double dirY = 0;
        camera_.toWorld(pad.rx, -pad.ry, dirX, dirY);
        const uint32_t best = pickInDirection(world, now, dirX, dirY, blacklist_);
        if (best != target_) preview_ = best;
    }
    if (mag < (aiming_ ? kAimOff : kAimOn)) {
        aiming_ = false;
        return;
    }
    aiming_ = true;
    double dirX = 0;
    double dirY = 0;
    camera_.toWorld(pad.rx, -pad.ry, dirX, dirY);  // the stick's +y is up, the screen's is down
    const uint32_t best = pickInDirection(world, now, dirX, dirY, blacklist_);
    if (best == 0) return;
    if (best == target_) {  // pointing at the target makes it a choice
        picked_ = true;
        return;
    }
    if (targetAlive(world)) {
        const auto current = aimScore(world, now, target_, dirX, dirY);
        const auto challenger = aimScore(world, now, best, dirX, dirY);
        if (current && challenger && *challenger + kAimSwitchMargin > *current) return;
    }
    setTarget(best, now, out);  // a running attack follows: setTarget asks for a new attack request
    picked_ = true;
    char text[96];
    std::snprintf(text, sizeof text, "right stick: picked %u pointing east %.2f north %.2f on the map", unsigned(best),
                  dirX, dirY);
    out.notes.push_back(text);
}

void Controller::handleButtons(uint16_t held, uint16_t down, const WorldState& world, uint32_t now,
                               TickOutput& out) {
    armed_ = uint16_t((armed_ & held) | down);
    for (size_t i = 0; i < kBindableButtons.size(); ++i) {
        const Action::Kind k = bindings_[i].kind;
        if ((down & kBindableButtons[i]) && k != Action::Kind::None && k != Action::Kind::CameraToggle) {
            approach_.reset();  // a new press overrides walking up to something (turning the camera does not)
            break;
        }
    }
    for (size_t i = 0; i < kBindableButtons.size(); ++i) {
        const uint16_t button = kBindableButtons[i];
        const Action& a = bindings_[i];
        if (a.kind == Action::Kind::None) continue;
        const size_t bit = bitIndex(button);
        const bool ground = a.kind == Action::Kind::Slot && groundSlot(int(a.slot), world);  // 3.0.11-beta.145
        if (a.kind == Action::Kind::Wheel) {  // 3.0.18-beta.132: held - the wheel; its use at the release (below)
            if ((down & button) && !wheel_) wheel_ = WheelView{int(a.slot), -1, button};
            continue;
        }
        if (down & button) {
            if (ground) {  // a tap at the release, an aim if held
                groundPress_ = GroundPress{button, int(a.slot), now};
                continue;
            }
            fire(a, false, world, now, out);
            repeatAtMs_[bit] = now + uint32_t(cfg_.repeatMs);
            continue;
        }
        // a ground skill's press waiting to be a tap or an aim: nothing else repeats (no walk up meanwhile)
        const bool repeats =
            !groundPress_ && ((a.kind == Action::Kind::Slot && !ground) || a.kind == Action::Kind::Pickup);
        if (repeats && cfg_.repeatMs > 0 && (armed_ & button) && !ownsApproach(a) &&
            int32_t(now - repeatAtMs_[bit]) >= 0) {
            fire(a, true, world, now, out);
            repeatAtMs_[bit] = now + uint32_t(cfg_.repeatMs);
        }
    }
    if (wheel_) {  // 3.0.18-beta.132: the right stick points at a sector; let go - the one pointed at used
        if (held & wheel_->button) {
            wheel_->sector = wheelSector(wheelRx_, wheelRy_);
        } else {
            const WheelView w = *wheel_;
            wheel_.reset();
            if (w.sector >= 0) {
                const int slot = wheelSlot(w.index, w.sector);
                out.notes.push_back("wheel " + std::to_string(w.index + 1) + ": " + hotkeyName(slot));
                useSlot(slot, false, world, now, out);
            }
        }
    }
    if (groundPress_) {  // 3.0.11-beta.145: a ground skill's press - a tap at the release, an aim once held
        if (!(held & groundPress_->button)) {
            const int slot = groundPress_->slot;
            groundPress_.reset();
            useSlot(slot, false, world, now, out);
        } else if (int32_t(now - groundPress_->downMs) >= int32_t(kAimHoldMs)) {
            startAim(world, now, out);
        }
    }
}

// 3.0.11-beta.145: a learned skill on the slot placed on a cell
bool Controller::groundSlot(int slot, const WorldState& world) const {
    if (slot < 0 || slot >= kHotkeySlots) return false;
    const Hotkey& key = world.hotkey(slot);
    if (key.type == 0 || key.id == 0) return false;
    const auto sk = world.skill(uint16_t(key.id));
    return sk && sk->lv > 0 && (sk->inf & kInfGround) != 0;
}

// The aim begun from the press's own cell (the rule a tap would use), the skill's reach about the character
void Controller::startAim(const WorldState& world, uint32_t now, TickOutput& out) {
    const GroundPress press = *groundPress_;
    const Hotkey& key = world.hotkey(press.slot);
    const auto sk = world.skill(uint16_t(key.id));
    if (!sk || sk->lv == 0) {
        groundPress_.reset();
        return;
    }
    const uint16_t lv = key.lv == 0 ? sk->lv : std::min(key.lv, sk->lv);
    const Cell me = world.selfPos(now);
    const uint32_t target = keepsTarget(world) ? target_ : 0;
    const uint32_t nearest = target != 0 ? 0 : nearestTarget(world, now);
    const SlotDecision d = decideSlot(key, world, target, nearest, cfg_, now);
    Cell from = me;
    if (d.kind == SlotDecision::Kind::Send && d.packet.size() == 22 && rd16(d.packet.data(), 0) == 0x0113)
        from = Cell{int(rd16(d.packet.data(), 12)), int(rd16(d.packet.data(), 20))};
    else if (d.kind == SlotDecision::Kind::Approach)
        if (const auto at = world.actorPos(d.actor, now)) from = *at;
    aim_.start(sk->id, lv, press.slot, press.button, me, from, std::max(1, int(sk->range)));
    aimMs_ = now;
    out.notes.push_back(hotkeyName(press.slot) + ": aiming skill " + std::to_string(sk->id) + " from " +
                        cellText(aim_.cell()) + " - the sticks move it, let go to cast");
}

// One tick of the aim: a stick pressed (or B, not the held button) cancels; the held button let go casts; else the
// stick that leans the most (either: the thumb that is free) and the D-pad move it, the cursor sticking to a monster
// (a friend for the zones put on them) as it lets go
void Controller::aimStep(const PadState& pad, uint16_t held, uint16_t down, const WorldState& world, uint32_t now,
                         TickOutput& out) {
    const std::string name = hotkeyName(aim_.slot());
    if ((down & (kPadL3 | kPadR3)) || ((down & kPadB) && aim_.button() != kPadB)) {
        out.notes.push_back(name + ": the aim cancelled");
        aim_.stop();
        groundPress_.reset();
        return;
    }
    if (!(held & aim_.button())) {
        castAim(world, now, out);
        aim_.stop();
        groundPress_.reset();
        return;
    }
    const double l = std::hypot(double(pad.lx), double(pad.ly)), r = std::hypot(double(pad.rx), double(pad.ry));
    double east = 0, north = 0;
    if (std::max(l, r) > 0.05) {
        const bool left = l >= r;
        double ux = 0, uy = 0;
        camera_.toWorld(left ? pad.lx : pad.rx, -(left ? pad.ly : pad.ry), ux, uy);
        const double lean = std::min(1.0, left ? l : r);
        east = ux * lean;
        north = uy * lean;
    }
    Cell nudge{0, 0};
    const struct {
        uint16_t bit;
        double sx, sy;  // the screen's, +y down
    } arrows[] = {{kPadUp, 0, -1}, {kPadDown, 0, 1}, {kPadLeft, -1, 0}, {kPadRight, 1, 0}};
    for (const auto& a : arrows)
        if (down & a.bit) {  // a cell along the map's axis nearest that way
            double ux = 0, uy = 0;
            camera_.toWorld(a.sx, a.sy, ux, uy);
            if (std::fabs(ux) >= std::fabs(uy))
                nudge.x += ux > 0 ? 1 : -1;
            else
                nudge.y += uy > 0 ? 1 : -1;
        }
    std::vector<Cell> snaps;
    if (GroundAim::styleOf(aim_.skill()) == GroundAim::Style::Cursor) {
        if (uagfx::skillarea::kindOf(aim_.skill()) == uagfx::skillarea::Kind::Friend) {
            snaps.push_back(world.selfPos(now));
            for (uint32_t id : friends_)
                if (const auto at = world.actorPos(id, now)) snaps.push_back(*at);
        } else {
            for (const auto& [id, a] : world.actors())
                if (world.isMonster(a))
                    if (const auto at = world.actorPos(id, now)) snaps.push_back(*at);
        }
    }
    aim_.step(east, north, nudge, world.selfPos(now), snaps, now - aimMs_);
    aimMs_ = now;
}

void Controller::castAim(const WorldState& world, uint32_t now, TickOutput& out) {
    const std::string name = hotkeyName(aim_.slot());
    if (!aim_.inReach(world.selfPos(now))) {
        deny(out, name + ": the aimed cell " + cellText(aim_.cell()) + " is out of reach");
        return;
    }
    out.packets.push_back(buildSkillToPos(aim_.skill(), aim_.level(), aim_.cell()));
    lastSlotMs_[size_t(aim_.slot())] = now;
    out.slotUsed = aim_.slot();  // 3.0.11-beta.254
    out.notes.push_back(name + ": skill " + std::to_string(aim_.skill()) + " lv " + std::to_string(aim_.level()) +
                        " aimed at " + cellText(aim_.cell()));
}

std::optional<Controller::AimView> Controller::aimView() const {
    if (!aim_.active()) return std::nullopt;
    return AimView{aim_.skill(), aim_.level(), aim_.cell(), aim_.button()};
}

// The button whose press is walking us up to something waits for that walk; the others keep repeating.
bool Controller::ownsApproach(const Action& a) const {
    if (!approach_) return false;
    if (a.kind == Action::Kind::Slot) return !approach_->pickup && approach_->slot == int(a.slot);
    return a.kind == Action::Kind::Pickup && approach_->pickup;
}

void Controller::fire(const Action& a, bool repeat, const WorldState& world, uint32_t now, TickOutput& out) {
    // 3.0.19-beta.34 (the keys), .35 (the pad's buttons too): the 3D view's target first - its crosshair's or its
    // lock, a monster still in the world
    if ((a.kind == Action::Kind::Attack || a.kind == Action::Kind::Slot) && preferred_ != 0) {
        const auto preferred = world.actors().find(preferred_);
        if (preferred != world.actors().end() && world.isMonster(preferred->second)) {
            setTarget(preferred_, now, out);
            picked_ = true;  // chosen: kept, as Tab's
        }
    }
    switch (a.kind) {
        case Action::Kind::None:
            break;
        case Action::Kind::Attack:
            attack(world, now, out);
            break;
        case Action::Kind::Slot:
            useSlot(a.slot, repeat, world, now, out);
            break;
        case Action::Kind::Pickup:
            pickup(repeat, world, now, out);
            break;
        case Action::Kind::SitStand:
            out.packets.push_back(buildAction(0, world.sitting() ? kActionStand : kActionSit));
            stopAttacking();
            break;
        case Action::Kind::ClearTarget:
            clearTarget(world, now, out);
            break;
        case Action::Kind::CameraToggle:  // switched before the stick was read this tick
            break;
        case Action::Kind::Talk:
            if (!repeat) talk(world, now, out);
            break;
        case Action::Kind::Reference:
            if (!repeat) out.reference = true;
            break;
        case Action::Kind::Wheel:  // held and let go in handleButtons
            break;
    }
}

// 0.7: a click on the NPC, as the client sends it; the server opens the dialog the way it does for a mouse click.
int Controller::numberPlace() const {
    int p = 1;
    for (int i = 0; i < numberDigit_; ++i) p *= 10;
    return p;
}

uint32_t Controller::npcTag(const WorldState& world, uint32_t now) const {
    if (target_ != 0 && targetAlive(world) && (wantAttack_ || attackSent_ || fought_)) return 0;
    return npcChoice_ != 0 ? npcChoice_ : pickNpc(world, now);
}

void Controller::talk(const WorldState& world, uint32_t now, TickOutput& out) {
    // 3.0.11-beta.256: the stick's way now, else the NPC tagged (pointed at before), else the nearest
    const bool pointing = talkDirX_ != 0 || talkDirY_ != 0;
    // 3.0.24-beta.117: the 3D view's NPC in its catch zone first (an NPC in the world within kNpcReach)
    uint32_t aimedNpc = 0;
    if (!pointing && preferredNpc_ != 0)
        if (const auto a = world.actors().find(preferredNpc_); a != world.actors().end() && world.isNpc(a->second))
            if (const auto at = world.actorPos(preferredNpc_, now);
                at && cellDistance(world.selfPos(now), *at) <= kNpcReach)
                aimedNpc = preferredNpc_;
    const uint32_t npc = pointing ? pickNpc(world, now, talkDirX_, talkDirY_)
                         : aimedNpc != 0 ? aimedNpc
                         : npcChoice_ != 0 ? npcChoice_
                                           : pickNpc(world, now);
    if (npc == 0) {
        deny(out, talkDirX_ != 0 || talkDirY_ != 0 ? "no NPC that way" : "no NPC within reach");
        return;
    }
    if (wantAttack_ || attackSent_) out.packets.push_back(buildStopAttack());
    stopAttacking();
    approach_.reset();
    out.packets.push_back(buildNpcClick(npc));
    const std::optional<Cell> pos = world.actorPos(npc, now);
    out.notes.push_back("talk to NPC " + std::to_string(npc) + (pos ? " at " + cellText(*pos) : std::string()));
}

// A press, or a held D-pad's repeat, in an NPC window.
bool Controller::dialogRepeat(uint16_t button, uint16_t held, uint16_t down, uint32_t now) {
    const size_t bit = bitIndex(button);
    if (down & button) {
        repeatAtMs_[bit] = now + kDialogRepeatFirstMs;
        return true;
    }
    if (!(held & button) || int32_t(now - repeatAtMs_[bit]) < 0) return false;
    repeatAtMs_[bit] = now + kDialogRepeatMs;
    return true;
}

// A: the window's button (Next, Close, OK); B: Close, the menu's Cancel; the D-pad: the menu's choice, a long page's
// words; the number: up / down by 1, RB / LB by 10, right / left by 100.
void Controller::answerDialog(NpcDialog d, uint16_t held, uint16_t down, uint32_t now, TickOutput& out) {
    const bool a = down & kPadA;
    const bool b = down & kPadB;
    if (!(held & kPadB)) bHeldSinceMs_.reset();
    else if (b) bHeldSinceMs_ = now;
    if (!(held & kPadA)) aHeldSinceMs_.reset();  // 3.0.11-beta.259: pressed here, not held from before the window
    else if (a) aHeldSinceMs_ = now;
    if (d == NpcDialog::Next || d == NpcDialog::Close || d == NpcDialog::Waiting) {
        if (dialogRepeat(kPadUp, held, down, now)) out.dialog.push_back(DialogCommand::TextUp);
        if (dialogRepeat(kPadDown, held, down, now)) out.dialog.push_back(DialogCommand::TextDown);
    }
    switch (d) {
        case NpcDialog::None:
            break;
        case NpcDialog::Next:
            if (b) {  // 3.0.18-beta.79 (the owner): B closes the talk, as Esc does
                out.dialog.push_back(DialogCommand::Close);
            } else if (a) {
                out.dialog.push_back(DialogCommand::Next);
            } else if (aHeldSinceMs_ && now - *aHeldSinceMs_ >= kPageOnAfterMs && now - aPagedMs_ >= kPageOnMs) {
                aPagedMs_ = now;  // 3.0.11-beta.259: held - the next page
                out.dialog.push_back(DialogCommand::Next);
            }
            break;
        case NpcDialog::Close:
            if (a || b) out.dialog.push_back(DialogCommand::Close);
            break;
        case NpcDialog::Waiting:  // the NPC is still talking, or left the window without a button
            if (b) {  // 3.0.18-beta.79 (the owner): B at once, as Esc
                bHeldSinceMs_.reset();
                out.dialog.push_back(DialogCommand::Close);
            } else if (bHeldSinceMs_ && now - *bHeldSinceMs_ >= kDialogForceCloseMs) {
                bHeldSinceMs_.reset();
                out.dialog.push_back(DialogCommand::Close);
                out.notes.push_back("NPC window without a button: closed with B held");
            }
            break;
        case NpcDialog::Menu:
            if (dialogRepeat(kPadUp, held, down, now)) out.dialog.push_back(DialogCommand::MenuUp);
            if (dialogRepeat(kPadDown, held, down, now)) out.dialog.push_back(DialogCommand::MenuDown);
            // 3.0.11-beta.255 (the concept, stage 1): a page of options
            if (dialogRepeat(kPadLB, held, down, now)) out.dialog.push_back(DialogCommand::MenuPageUp);
            if (dialogRepeat(kPadRB, held, down, now)) out.dialog.push_back(DialogCommand::MenuPageDown);
            if (a) out.dialog.push_back(DialogCommand::MenuOk);
            if (b) out.dialog.push_back(DialogCommand::MenuCancel);
            break;
        case NpcDialog::Number: {  // 3.0.11-beta.258 (the NPC concept, stage 4): by its digits
            int n = number_;
            if (dialogRepeat(kPadLeft, held, down, now)) numberDigit_ = std::min(numberDigit_ + 1, kNumberDigits - 1);
            if (dialogRepeat(kPadRight, held, down, now)) numberDigit_ = std::max(numberDigit_ - 1, 0);
            const int step = numberPlace();
            if (dialogRepeat(kPadUp, held, down, now)) n = std::clamp(n + step, 0, kNumberMax);
            if (dialogRepeat(kPadDown, held, down, now)) n = std::clamp(n - step, 0, kNumberMax);
            if (down & kPadLB) n = 0;
            if (down & kPadRB) n = lastNumber_;
            if (n != number_) {
                number_ = n;
                out.number = n;
            }
            if (a) {
                lastNumber_ = number_;
                out.dialog.push_back(DialogCommand::NumberOk);
            }
            if (b) out.dialog.push_back(DialogCommand::Close);  // 3.0.18-beta.79: B lets it go, as Esc
            break;
        }
    }
}

void Controller::toggleCamera(TickOutput& out) {
    cameraMode_ = !cameraMode_;
    cameraMs_.reset();
    zoomCarry_ = 0;
    aiming_ = false;
    aimLatched_ = true;  // the stick may still be pushed: back in target mode, no pick until it comes back
    out.rumble = cameraMode_ ? Rumble::CameraOn : Rumble::CameraOff;
    out.notes.push_back(cameraMode_ ? "right stick: camera" : "right stick: targets");
}

// Camera mode: left / right turns the camera like a right-button drag, up / down zooms like the wheel
// (up: closer). Past a small dead zone the response grows with the square of the push.
void Controller::steerCamera(const PadState& pad, uint32_t now, TickOutput& out) {
    const uint32_t dt = cameraMs_ ? std::min<uint32_t>(now - *cameraMs_, kCameraMaxDtMs) : 0;
    cameraMs_ = now;
    auto curve = [](float v) {
        const float m = std::fabs(v);
        if (m <= kCameraDeadZone) return 0.0f;
        const float t = std::min(1.0f, (m - kCameraDeadZone) / (1.0f - kCameraDeadZone));
        return (v < 0 ? -1.0f : 1.0f) * t * t;
    };
    const float seconds = float(dt) / 1000.0f;
    out.camera.turnDeg = curve(pad.rx) * kCameraTurnDegPerSec * seconds;
    const float zy = curve(pad.ry);
    if (zy == 0) {
        zoomCarry_ = 0;
        return;
    }
    zoomCarry_ += zy * kCameraZoomStepsPerSec * seconds;
    const int steps = int(zoomCarry_);  // whole notches; the rest waits for the next tick
    zoomCarry_ -= float(steps);
    out.camera.zoomSteps = steps;
}

void Controller::attack(const WorldState& world, uint32_t now, TickOutput& out) {
    if (keepsTarget(world)) {
        const std::optional<Cell> pos = world.actorPos(target_, now);
        // 3.0.11-beta.252 (R-3T958C «с геймпада перестал атаковать стрелами»): a monster beyond the bow's reach -
        // the server answers 0x0139 and the game walks the character up; each press asking again stopped that walk
        // (an attack request stops it first) and the character stood: a press on the same target while walking
        // up to it leaves the walk alone
        if (wantAttack_ && attackSent_ && !walking_ && world.selfMoving(now)) {
            out.notes.push_back("attack: walking up to " + std::to_string(target_) +
                                (pos ? " at " + cellText(*pos) : std::string()) + " - not asked again");
            return;
        }
        out.notes.push_back("attack: keeps " + std::to_string(target_) +
                            (picked_ ? " (picked with the right stick)"
                                     : wantAttack_ ? " (being fought)" : " (fought before the walk)") +
                            (pos ? " at " + cellText(*pos) : std::string()));
    } else {
        // 3.0.18-beta.131 (the pad analysis, variant C): no target kept - loot within 2 cells taken first, else the
        // nearest monster, else the NPC within reach talked to (one button, as Diablo's)
        const Cell me = world.selfPos(now);
        for (const auto& entry : world.groundItems())
            if (cellDistance(me, entry.second.pos) <= kLootNear) {
                out.notes.push_back("attack button: loot beside - picked up");
                pickup(false, world, now, out);
                return;
            }
        if (takeNearest(world, now, "attack", out) == 0) {
            if (pickNpc(world, now) != 0) {
                out.notes.push_back("attack button: no monster - the NPC near talked to");
                talk(world, now, out);
                return;
            }
            deny(out, "no monsters around");
            return;
        }
    }
    wantAttack_ = true;
    attackSent_ = false;
}

void Controller::useSlot(int slot, bool repeat, const WorldState& world, uint32_t now, TickOutput& out) {
    const Hotkey& key = world.hotkey(slot);
    if (key.id == 0) {
        if (repeat) return;
        const std::string& why = world.hotkeyNote(slot);
        if (!why.empty())
            deny(out, hotkeyName(slot) + ": " + why);
        else
            deny(out, "slot " + hotkeyName(slot) + " is empty" +
                          (world.hotkeysKnown() ? std::string()
                                                : std::string(" (the pad could not read the hotkey bar)")));
        return;
    }
    std::optional<uint32_t>& last = lastSlotMs_[size_t(slot)];
    if (!due(last, now, kSlotIntervalMs)) return;
    last = now;
    if (!repeat) out.slotUsed = slot;  // 3.0.11-beta.254: its cell shown pressed
    // 3.0.27-beta.10 (#291): [interface] heal_lowest - Heal or Aid Potion, no ally under the 3D view's crosshair: on
    // the party's most hurt in its reach, no «whom?»; none hurt - as before
    // 3.0.27-beta.11 (idea 10): the friend G chose, while in sight (the character always)
    const bool friendHere = friendTarget_ != 0 &&
                            (friendTarget_ == world.selfId() || world.actors().count(friendTarget_) != 0);
    if (healLowest_ && key.type != 0 && uagfx::healpick::healing(int(key.id)) &&
        !(keyFiring_ && preferredFriend_ != 0 && world.actors().count(preferredFriend_) != 0) &&
        !(keyFiring_ && friendHere)) {
        const auto sk = world.skill(uint16_t(key.id));
        const uint32_t whom = sk && sk->lv > 0 ? mostHurt(world, *sk, now) : 0;
        if (whom != 0) {
            out.notes.push_back(hotkeyName(slot) + ": skill " + std::to_string(sk->id) + " on the most hurt, " +
                                (whom == world.selfId() ? std::string("the character")
                                                        : "member " + std::to_string(whom)));
            act(decideSupport(key, world, whom, now), slot, repeat, key, world, 0, now, out);
            return;
        }
    }
    // 3.0.11-beta.85: a support skill with party members in sight asks whom (3.0.18-beta.209: not from a key)
    if (!repeat && key.type != 0 && !keyFiring_) {
        auto sk = world.skill(uint16_t(key.id));
        if (sk && sk->lv > 0 && choosesWhom(*sk)) {
            std::vector<uint32_t> who;
            for (uint32_t id : friends_)
                if (id != world.selfId() && world.actorPos(id, now)) who.push_back(id);
            if (!who.empty()) {
                who.push_back(world.selfId());
                choosing_ = Choosing{slot, std::move(who), 0, now};
                out.notes.push_back(hotkeyName(slot) + ": skill " + std::to_string(sk->id) + " - whom? " +
                                    std::to_string(choosing_->who.size()) + " to choose");
                return;
            }
        }
    }
    // 3.0.24-beta.117: a support skill from a key on the 3D view's ally in its catch zone, while it is in the world
    if (keyFiring_ && key.type != 0 && preferredFriend_ != 0 && world.actors().count(preferredFriend_) != 0) {
        const auto sk = world.skill(uint16_t(key.id));
        if (sk && sk->lv > 0 && choosesWhom(*sk)) {
            out.notes.push_back(hotkeyName(slot) + ": skill " + std::to_string(sk->id) + " on " +
                                std::to_string(preferredFriend_) + " (the 3D view's crosshair)");
            act(decideSupport(key, world, preferredFriend_, now), slot, repeat, key, world, 0, now, out);
            return;
        }
    }
    // 3.0.27-beta.11 (RO Classic+ idea 10): a support skill from a key on the friend G chose, no click
    if (keyFiring_ && key.type != 0 && friendHere) {
        const auto sk = world.skill(uint16_t(key.id));
        if (sk && sk->lv > 0 && choosesWhom(*sk)) {
            out.notes.push_back(hotkeyName(slot) + ": skill " + std::to_string(sk->id) + " on " +
                                std::to_string(friendTarget_) + " (the friend G chose)");
            act(decideSupport(key, world, friendTarget_, now), slot, repeat, key, world, 0, now, out);
            return;
        }
    }
    const uint32_t target = keepsTarget(world) ? target_ : 0;
    const uint32_t nearest = target != 0 ? 0 : nearestTarget(world, now);
    act(decideSlot(key, world, target, nearest, cfg_, now), slot, repeat, key, world, nearest, now, out);
}

uint16_t Controller::choosingButton() const {
    if (!choosing_) return 0;
    for (size_t i = 0; i < kBindableButtons.size(); ++i)
        if (bindings_[i].kind == Action::Kind::Slot && int(bindings_[i].slot) == choosing_->slot)
            return kBindableButtons[i];
    return 0;
}

void Controller::choose(uint16_t down, const WorldState& world, uint32_t now, TickOutput& out) {
    Choosing& ch = *choosing_;
    const std::string name = hotkeyName(ch.slot);
    if (down & (kPadB | kPadStart)) {
        out.notes.push_back(name + ": the choice cancelled");
        choosing_.reset();
        return;
    }
    if (int32_t(now - ch.sinceMs) >= int32_t(kChooseMs)) {
        out.notes.push_back(name + ": the choice timed out");
        choosing_.reset();
        return;
    }
    const size_t n = ch.who.size();
    if (down & kPadDown) ch.at = (ch.at + 1) % n;
    if (down & kPadUp) ch.at = (ch.at + n - 1) % n;
    uint16_t again = 0;  // the skill's own buttons: on the character
    for (size_t i = 0; i < kBindableButtons.size(); ++i)
        if (bindings_[i].kind == Action::Kind::Slot && int(bindings_[i].slot) == ch.slot) again |= kBindableButtons[i];
    if (!(down & (again | kPadA))) return;
    const uint32_t whom = (down & again) ? world.selfId() : ch.who[ch.at];
    out.notes.push_back(name + ": chosen " + (whom == world.selfId() ? std::string("the character")
                                                                      : "member " + std::to_string(whom)));
    const int slot = ch.slot;
    choosing_.reset();
    const Hotkey& key = world.hotkey(slot);
    act(decideSupport(key, world, whom, now), slot, false, key, world, 0, now, out);
}

void Controller::act(SlotDecision d, int slot, bool repeat, const Hotkey& key, const WorldState& world,
                     uint32_t nearest, uint32_t now, TickOutput& out) {
    if (d.kind == SlotDecision::Kind::Approach && walking_) {
        // The stick has the legs: no walking up against it. A held button casts once it is in range.
        if (!repeat) deny(out, "skill " + std::to_string(d.skill) + ": out of range while walking");
        return;
    }
    if (d.kind == SlotDecision::Kind::Approach && repeat && approach_) return;  // a press started that walk
    if (d.newTarget != 0 && d.newTarget == nearest)
        takeNearest(world, now, hotkeyName(slot).c_str(), out);  // the same monster, with what the pad saw
    else if (d.newTarget != 0)
        setTarget(d.newTarget, now, out);
    switch (d.kind) {
        case SlotDecision::Kind::Deny:
            if (!repeat) deny(out, d.reason);
            break;
        case SlotDecision::Kind::Send:
            if (d.packet.size() == 25 && rd16(d.packet.data(), 0) == 0x0072 && target_ != 0 &&
                rd32(d.packet.data(), 21) == target_)
                fought_ = true;  // a skill at the monster: A goes on with it after a walk
            out.packets.push_back(std::move(d.packet));
            if (!repeat)
                out.notes.push_back(hotkeyName(slot) + ": " +
                                    (key.type == 0 ? "item " + std::to_string(key.id)
                                                   : "skill " + std::to_string(d.skill) + " lv " +
                                                         std::to_string(d.lv)));
            attackAgainSoon(now);
            break;
        case SlotDecision::Kind::Approach: {
            Approach ap;
            ap.id = d.actor;
            ap.ground = d.ground;
            ap.skill = d.skill;
            ap.lv = d.lv;
            ap.range = d.range;
            ap.slot = slot;
            ap.startMs = now;
            approach_ = ap;
            out.notes.push_back("approaching for skill " + std::to_string(d.skill));
            break;
        }
    }
}

void Controller::sendTake(uint32_t item, uint32_t now, TickOutput& out) {
    out.packets.push_back(buildTakeItem(item));
    lastPickupMs_ = now;
    pickupTriedMs_.emplace(item, now);
}

void Controller::pickup(bool repeat, const WorldState& world, uint32_t now, TickOutput& out) {
    if (repeat && !due(lastPickupMs_, now, kSlotIntervalMs)) return;  // e.g. right behind a walk-up's take
    if (!repeat) pickupTriedMs_.clear();  // a new press gives every item another try
    for (auto it = pickupTriedMs_.begin(); it != pickupTriedMs_.end();) {
        if (world.groundItems().count(it->first) == 0)
            it = pickupTriedMs_.erase(it);
        else
            ++it;
    }
    const Cell me = world.selfPos(now);
    const GroundItem* best = nullptr;
    int bestDist = 0;
    for (const auto& entry : world.groundItems()) {
        const GroundItem& item = entry.second;
        const int d = cellDistance(me, item.pos);
        if (d > kPickupRadius) continue;
        auto tried = pickupTriedMs_.find(item.id);  // someone else's loot or too heavy: move on
        if (tried != pickupTriedMs_.end() && now - tried->second >= kPickupGiveUpMs) continue;
        if (!best || d < bestDist || (d == bestDist && item.id < best->id)) {
            best = &item;
            bestDist = d;
        }
    }
    if (!best) {
        if (!repeat) deny(out, "nothing to pick up");
        return;
    }
    if (bestDist <= kPickupReach) {
        sendTake(best->id, now, out);
        return;
    }
    if (walking_) {  // no walking up against the stick; a held LT picks things up as we pass them
        if (!repeat) deny(out, "item " + std::to_string(best->id) + " is out of reach while walking");
        return;
    }
    if (repeat && approach_) return;  // a press started that walk
    Approach ap;
    ap.pickup = true;
    ap.id = best->id;
    ap.range = kPickupReach;
    ap.startMs = now;
    approach_ = ap;
    out.notes.push_back("walking to item " + std::to_string(best->id));
}

void Controller::clearTarget(const WorldState& world, uint32_t now, TickOutput& out) {
    aiming_ = false;
    aimLatched_ = true;  // clicking the stick may push it too: no new pick until it comes back
    if (target_ == 0 && !wantAttack_) return;
    out.packets.push_back(buildStopAttack());
    // 0x0118 does not stop a walk up to the target (ours, or the client's after "too far"): stop it too.
    if (!walking_ && world.selfMoving(now))
        out.packets.push_back(buildWalk(stopCell(world.selfPos(now), world.selfDest())));
    target_ = 0;
    stopAttacking();
    approach_.reset();
    out.rumble = Rumble::TargetCleared;
    out.notes.push_back("target cleared");
}

// A target left far behind is not what A or a slot should go for: drop it as if it were gone. A held A then
// takes the nearest one (maintainTarget). The server may still be chasing it for our attack: stop that.
void Controller::dropFarTarget(const WorldState& world, uint32_t now, TickOutput& out) {
    if (target_ == 0) return;
    const std::optional<Cell> pos = world.actorPos(target_, now);
    const int reach = fought_ || picked_ || wantAttack_ ? kKeepReach : kTargetReach;  // 3.0.11-beta.253
    if (!pos || cellDistance(world.selfPos(now), *pos) <= reach) return;
    out.notes.push_back("target " + std::to_string(target_) + " is too far, dropped");
    if (wantAttack_ || attackSent_) out.packets.push_back(buildStopAttack());
    target_ = 0;
    attackSent_ = false;
    engagedSinceMs_.reset();
    if (approach_ && !approach_->pickup) approach_.reset();
}

void Controller::stepApproach(const WorldState& world, uint32_t now, TickOutput& out) {
    if (!approach_) return;
    Approach& ap = *approach_;
    if (now - ap.startMs >= kApproachTimeoutMs) {
        out.notes.push_back("approach timed out");
        approach_.reset();
        return;
    }
    std::optional<Cell> goal;
    if (ap.pickup) {
        auto it = world.groundItems().find(ap.id);
        if (it != world.groundItems().end()) goal = it->second.pos;
    } else {
        goal = world.actorPos(ap.id, now);
    }
    if (!goal) {
        out.notes.push_back("approach target is gone");
        approach_.reset();
        return;
    }
    if (cellDistance(world.selfPos(now), *goal) <= ap.range) {
        if (ap.pickup)
            sendTake(ap.id, now, out);
        else if (ap.ground)
            out.packets.push_back(buildSkillToPos(ap.skill, ap.lv, *goal));
        else
            out.packets.push_back(buildSkillToId(ap.skill, ap.lv, ap.id));
        if (!ap.pickup && !ap.ground && ap.id == target_) fought_ = true;
        if (ap.slot >= 0) lastSlotMs_[size_t(ap.slot)] = now;  // a held button waits its turn again
        const bool skill = !ap.pickup;
        approach_.reset();
        if (skill) attackAgainSoon(now);
        return;
    }
    if (due(ap.lastStepMs, now, kApproachStepMs)) {
        out.packets.push_back(buildWalk(*goal));
        ap.lastStepMs = now;
    }
}

void Controller::maintainTarget(bool attackHeld, const WorldState& world, uint32_t now, TickOutput& out) {
    for (auto it = blacklist_.begin(); it != blacklist_.end();) {
        if (int32_t(now - it->second) >= 0)
            it = blacklist_.erase(it);
        else
            ++it;
    }
    if (target_ != 0 && !targetAlive(world)) {
        const uint32_t gone = target_;
        out.notes.push_back("target " + std::to_string(target_) + " is gone");
        target_ = 0;
        attackSent_ = false;
        engagedSinceMs_.reset();
        // 3.0.27-beta.11 (RO Classic+ idea 10): [interface] target_after_kill - killed: the nearest monster no other
        // player fights chosen, not attacked (a held attack goes on as before)
        if (rules_.afterKill && world.diedLately(gone, now)) {
            TargetFilter f = targetFilter();
            f.rules.skipTaken = true;
            const std::vector<uint32_t> c = targetCandidates(world, now, blacklist_, &f);
            if (!c.empty()) {
                setTarget(c.front(), now, out);
                picked_ = true;  // chosen: a press keeps it, as Tab's
                if (!attackHeld) stopAttacking();
                out.notes.push_back("target " + std::to_string(gone) + " killed - " + std::to_string(c.front()) +
                                    " chosen (the nearest no one else fights)");
            }
        }
    }
    if (target_ != 0 && engagedSinceMs_ &&
        shouldGiveUp(world, target_, *engagedSinceMs_, now, uint32_t(cfg_.giveUpSeconds * 1000.0f))) {
        blacklist_[target_] = now + uint32_t(cfg_.blacklistSeconds * 1000.0f);
        out.notes.push_back("giving up on " + std::to_string(target_));
        target_ = 0;
        attackSent_ = false;
        engagedSinceMs_.reset();
    }
    // 3.0.24-beta.115 (the 3D combat concept, «если я иду и монстр отошел то считать ближайших в реальном времени»):
    // an auto-picked target with none of our hits on it yet gives way to the order's first 2 steps nearer
    if (crosshair_ && target_ != 0 && !picked_ && !approach_ && !world.lastHitMs(target_)) {
        const std::vector<uint32_t> c = candidates(world, now);
        if (!c.empty() && c.front() != target_) {
            const Cell me = world.selfPos(now);
            const std::optional<Cell> at = world.actorPos(target_, now), best = world.actorPos(c.front(), now);
            if (at && best && cellDistance(me, *at) - cellDistance(me, *best) >= kRepickSteps) {
                out.notes.push_back("target " + std::to_string(target_) + " not hit yet - " +
                                    std::to_string(c.front()) + " is nearer");
                setTarget(c.front(), now, out);
            }
        }
    }
    // A press fights the target until it is gone; holding A goes on to the next one.
    if (attackHeld)
        wantAttack_ = true;
    else if (target_ == 0)
        stopAttacking();
    const bool idle = !walking_ && !approach_ && !world.sitting();
    // 3.0.11-beta.219 (R-4DDZ4R): the next one for a hold only - a monster killed under a tap leaves no target
    if (!attackHeld)
        attackDownMs_.reset();
    else if (!attackDownMs_)
        attackDownMs_ = now;
    const bool holding = attackHeld && now - *attackDownMs_ >= kHoldGoesOnMs;
    if (wantAttack_ && target_ == 0 && idle && holding) {
        if (nearestTarget(world, now) != 0) takeNearest(world, now, "held attack", out);
    }
    // The server drops our attack for many reasons (a skill, a cast, a click elsewhere). Standing still with
    // no hit of ours for a while means it is not attacking: ask again. Not while moving: every attack
    // request stops the walk first (clif_parse_ActionRequest_sub).
    if (target_ != 0 && wantAttack_ && attackSent_ && idle && !world.selfMoving(now)) {
        uint32_t ref = lastAttackMs_ ? *lastAttackMs_ : now;
        if (auto hit = world.lastHitMs(target_); hit && int32_t(*hit - ref) > 0) ref = *hit;
        if (now - ref >= kReattackMs) attackSent_ = false;
    }
    if (target_ != 0 && wantAttack_ && !attackSent_ && idle &&
        due(lastAttackMs_, now, uint32_t(cfg_.attackIntervalMs))) {
        out.packets.push_back(buildAction(target_, kActionAttack));
        lastAttackMs_ = now;
        attackSent_ = true;
        fought_ = true;
        if (!engagedSinceMs_) engagedSinceMs_ = now;
    }
}

}  // namespace uapad
