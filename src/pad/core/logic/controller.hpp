#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "pad/core/logic/targeting.hpp"
#include "pad/core/bytes.hpp"
#include "pad/core/config/bindings.hpp"
#include "pad/core/config/config.hpp"
#include "pad/core/logic/camera.hpp"
#include "pad/core/logic/ground_aim.hpp"
#include "pad/core/logic/pad.hpp"
#include "pad/core/logic/slots.hpp"
#include "pad/core/logic/stick_walk.hpp"
#include "pad/core/world/world.hpp"

namespace uapad {

// 0.7: the NPC window the client shows, read from its memory: the text window with its button (Next, Close or none
// while the NPC is still talking), the menu to choose from, the number field.
enum class NpcDialog : uint8_t { None, Next, Close, Waiting, Menu, Number };

// What the pad asks of an NPC window, done through the client's own buttons.
// 3.0.11-beta.255: MenuPageUp / MenuPageDown (LB / RB). 3.0.27-beta.86 (F209): TextUp / TextDown (the D-pad with no
// menu open: the page's words, when there are more than the window shows)
enum class DialogCommand : uint8_t {
    Next, Close, MenuUp, MenuDown, MenuOk, MenuCancel, NumberOk, TextUp, TextDown, MenuPageUp, MenuPageDown
};

struct ViewInfo {
    bool focused = false;
    int width = 0;  // client area, px
    int height = 0;
    bool mouseClicked = false;  // the player pressed the real left mouse button since the last tick
    bool paused = false;        // the settings menu is open: the pad belongs to it
    NpcDialog dialog = NpcDialog::None;  // 0.7: an NPC window is open: the buttons answer it
};

struct VirtualMouse {
    bool active = false;  // false: the real mouse passes through untouched
    int x = 0;            // client-area coordinates
    int y = 0;
    bool lmb = false;
};

// What the right stick asks of the camera this tick, in camera mode.
struct CameraMove {
    float turnDeg = 0;  // add to the camera's turn (the way the right mouse button drags it)
    int zoomSteps = 0;  // wheel notches: > 0 closer, < 0 further
};

struct TickOutput {
    VirtualMouse mouse;
    CameraMove camera;
    std::vector<Bytes> packets;  // requests for the map server, in order
    uint32_t mark = 0;           // a newly chosen monster to flag with "!" for the player; 0: none
    Rumble rumble = Rumble::None;
    std::vector<std::string> notes;  // decisions worth a log line
    std::vector<DialogCommand> dialog;  // 0.7: for the NPC window, in order
    std::optional<int> number;          // 0.7: the number to put into the NPC's number field
    bool reference = false;             // 3.0.11-beta.22: «Довідник» opened or closed (win/reference_window)
    // 3.0.11-beta.254 (the owner: «на консоле нажимаю кнопки, и на панельке с кнопками они не подсвечиваются»): the
    // hotkey slot (0-26) a button pressed - the hotbar shows its cell pressed as for its key; -1 none
    int slotUsed = -1;
};

// The left stick walks, the right stick picks a monster, Back switches the pad off; every other button does
// what its Bindings say (by default the 0.2 hunter layout).
class Controller {
public:
    explicit Controller(const Config& cfg);
    TickOutput tick(const PadState& pad, const WorldState& world, const ViewInfo& view, uint32_t nowMs);
    // The client asked to walk to `dest` (0x00a7). While the pad holds the walking point steady this
    // shows which way the camera is turned.
    void onClientWalk(Cell dest, const WorldState& world, uint32_t nowMs);
    // The client asked for a skill itself (0x0072 / 0x0113, e.g. from the keyboard): the server ends our
    // attack for it, so ask for the attack again.
    void onClientSkill(uint32_t nowMs);
    // A map was loaded. The client may have set its camera back, and one walk teaches the turn again.
    // The server's word of a map move, then the client's that it is there. 3.0.29-beta.67: a walk held through a portal
    // begins anew there - by the cell asked for on the map left, or asked for while the map loaded (the server hears
    // nobody then), it stood still up to a second, and let go in that time it took a step the old way
    void onMapLoaded() {
        camera_.reset();
        walking_ = false;
        ringSteadyFromMs_.reset();
        stickDest_.reset();
        asked_.reset();
        walkTo_.reset();
    }

    // 3.0.18-beta.209 (the keyboard concept, stage 3): a key's action, fired at the next tick once as a pressed
    // button's (Attack: the target, else loot beside, else the nearest monster, else the NPC near); keyCycle: the next
    // monster (dir > 0) or the one before, nearest first, round again
    void keyAction(const Action& a) { keyActions_.push_back(a); }
    void keyCycle(int dir) { keyCycle_ += dir; }
    // 3.0.19-beta.34 (the 3D view's concept: «1–9 ... по цели под прицелом или по захваченной»): the 3D view's target
    // (its crosshair's, the one its Tab locked; 0 none) - a key's attack or slot takes it for the target first, while
    // it is in the world
    void preferTarget(uint32_t id) { preferred_ = id; }
    // 3.0.24-beta.115 (the 3D combat concept): the 3D view on - the targets in targetOrder's (hitting the character
    // first, then nearest; `hurt` the HP per cents of the monsters on the screen, most hurt first in a tie), and an
    // auto-picked target picked again until our first hit lands when the order's first is 2 steps nearer
    void setCrosshairMode(bool on) { crosshair_ = on; }
    void setHurt(std::unordered_map<uint32_t, int> hurt) { hurt_ = std::move(hurt); }
    // 3.0.24-beta.117 (the 3D combat concept: «прицел на союзнике — умение ему ... иначе — себе»): the 3D view's
    // player, homunculus or mercenary in its catch zone (0 none) - a support skill from a key goes to it
    void preferFriend(uint32_t id) { preferredFriend_ = id; }
    // 3.0.27-beta.11 (RO Classic+ idea 10): the walk mode's friends key (G, Shift+G back; [keys] friend) - you, the
    // party in sight, the players near (kTargetReach), then none again; a support skill from a key goes on the one
    // chosen with no click (after the 3D view's crosshair ally), a fighting one stays the monsters'
    void keyFriend(int dir) { keyFriend_ += dir; }
    uint32_t friendTarget() const { return friendTarget_; }
    // 3.0.27-beta.11 (idea 10): [interface] target_skip_passive's table - the monster classes that do not attack
    // first (the reference's mob_db mode without 0x04)
    void setPassive(std::unordered_set<uint16_t> classes) { passive_ = std::move(classes); }
    // 3.0.27-beta.10 (#291): Tab's and the auto-target's rules (targeting's TargetRules: [interface]
    // target_skip_taken, target_skip_plants, target_bosses_first) with the monsters' ranks (a class -> 1 a boss,
    // 2 an MVP) and the party (setFriends) for them
    void setTargetRules(TargetRules rules) { rules_ = rules; }
    void setRanks(std::unordered_map<uint16_t, int> ranks) { ranks_ = std::move(ranks); }
    TargetFilter targetFilter() const { return TargetFilter{rules_, &ranks_, &friends_, &passive_}; }  // while it lives
    // 3.0.27-beta.10 (#291): [interface] heal_lowest - Heal or Aid Potion with no ally picked (the 3D view's
    // crosshair) goes on the party's most hurt in its reach, the character too (core/heal_pick), no «whom?»; none
    // hurt - as before. `hp`: the HP per cents by account (the party panel's, the character's own)
    void setHealLowest(bool on) { healLowest_ = on; }
    void setPartyHp(std::unordered_map<uint32_t, int> hp) { partyHp_ = std::move(hp); }
    // 3.0.24-beta.117 (the 3D combat concept: R «сначала то, что под прицелом»): the 3D view's NPC in its catch zone
    // (0 none) - talked to first while it is an NPC in the world within kNpcReach
    void preferNpc(uint32_t id) { preferredNpc_ = id; }

    void setBindings(const Bindings& bindings);
    const Bindings& bindings() const { return bindings_; }
    // 3.0.11-beta.85 (the concept's «Выбор цели навыка»): the party's members on this map, in the party panel's order
    // (partywin::hereIds). A support skill pressed with any of them in sight asks whom: the D-pad goes round them and
    // the character, A casts on the one chosen, the skill's own button again on the character, B or Start cancels
    void setFriends(std::vector<uint32_t> ids) { friends_ = std::move(ids); }
    uint32_t choosing() const { return choosing_ ? choosing_->who[choosing_->at] : 0; }  // the one it would go on
    uint16_t choosingButton() const;  // the skill's own button (again: on the character); 0 while none asks

    // 3.0.11-beta.145 (the concept «маг, прист и хант на геймпаде», answers 1 and 2): a ground skill's button held
    // 0.25 s aims it (pad/core/logic/ground_aim) - the skill, its level and the cell it would go on now, for its cells
    // on the ground (win/ground_marks); none while not aiming. A tap places it at the release by the press's rule.
    struct AimView {
        uint16_t skill = 0, lv = 0;
        Cell cell;
        uint16_t button = 0;  // its own button (let go: cast)
    };
    std::optional<AimView> aimView() const;
    // 3.0.18-beta.132 (the pad analysis, variant A): a skill wheel open - which (0, 1) and the sector the right stick
    // points at (-1 none); its slot: (index + 1) * 9 + sector (the second or third hotbar row's F1-F8)
    struct WheelView {
        int index = 0, sector = -1;
        uint16_t button = 0;
    };
    std::optional<WheelView> wheelView() const { return wheel_; }
    static int wheelSlot(int index, int sector) { return (index + 1) * 9 + sector; }

    bool enabled() const { return enabled_; }
    bool walking() const { return walking_; }  // the left stick holds the virtual mouse
    uint32_t target() const { return target_; }
    // 3.0.11-beta.87 (the concept's stage 3): the monster a light tilt of the right stick points at - where a push
    // would take the aim (a dashed ring under it); 0 none
    uint32_t preview() const { return preview_; }
    int numberPlace() const;  // 3.0.11-beta.258: the number field's place value the D-pad changes (1, 10, 100 ...)
    // 3.0.11-beta.256 (the NPC concept, stage 2): the NPC the Talk button would take now - the one the right stick
    // pointed at last while it is within reach, else the nearest; 0 in a fight (a monster target fought) or none
    uint32_t npcTag(const WorldState& world, uint32_t nowMs) const;
    bool attacking() const { return wantAttack_; }
    bool approaching() const { return approach_.has_value(); }
    bool cameraMode() const { return cameraMode_; }  // the right stick turns the camera instead of picking
    NpcDialog dialog() const { return dialog_; }      // 0.7: the NPC window the pad answered last tick
    void setWalkRadius(float fraction) { cfg_.walkRadius = fraction; }  // [stick] walk_radius, from the menu
    // 3.0.11-beta.88 (the concept's stage 4): walking without the mouse - the pad asks the server for a cell along the
    // stick itself (the camera's look along the ground gives the way, the map's walkable cells where it ends) instead
    // of holding the client's cursor out; walkTarget() - where the stick walks now (the arrow's end on the ground)
    void setDirectWalk(bool on) { directWalk_ = on; }
    void setLook(double east, double north) {  // 3.0.11-beta.215: the right stick and the aim turn by it too
        look_ = std::make_pair(east, north);
        camera_.setLook(east, north);
    }
    void clearLook() {
        look_.reset();
        camera_.clearLook();
    }
    void setGround(const GroundGrid* g) { ground_ = g; }
    // 3.0.11-beta.102: the character's cell as the game shows it now (none: the walk packets' guess) - the stick's
    // cells are counted from it (core/stick_walk)
    void setSelfCell(std::optional<Cell> c) { selfCell_ = c; }
    std::optional<Cell> walkTarget() const { return walkTo_; }
    // 3.0.11-beta.103: the stick's way on the ground while it walks (the arrow drawn along it), and whether a wall cuts
    // the cell asked for short of the lead (a red bar across the arrow's end); false after letting go.
    // 3.0.11-beta.104: the way of the march that gave the cell (a slide's along a wall, not into it) and the lead
    stickwalk::Way walkWay() const { return walkAlong_; }
    bool walkCut() const { return walkCut_; }
    int walkLead() const { return walkLead_; }
    // The client's own camera turn (radians, its own count) when it can be read from its memory; nothing
    // otherwise. Once the walk samples show how it maps to the screen, the directions follow it at once.
    void setClientTurn(std::optional<double> radians) {
        if (radians)
            camera_.setClientTurn(*radians);
        else
            camera_.clearClientTurn();
    }
    const CameraYaw& camera() const { return camera_; }

    // 3.0.13-beta.11 (the owner on pick 42 of «50 идей»: «с шифтом цепляешься за игроком, но оно прекращается когда ты
    // останавливаешься ... чтобы второе окно бегало за тобой»): a player followed for good - the game's own Shift+click
    // ends when the leader stops; this one walks to where the leader goes whenever it is more than a cell away, with
    // the window behind others, without the pad, until stopped or the leader is gone for kFollowLostMs
    static constexpr uint32_t kFollowLostMs = 15000, kFollowAgainMs = 300, kFollowSameMs = 1500;
    bool follow(uint32_t id, const WorldState& world, uint32_t nowMs);  // false: not a player in sight
    void stopFollow() { followId_.reset(); }
    std::optional<uint32_t> following() const { return followId_; }

private:
    std::optional<WheelView> wheel_;  // 3.0.18-beta.132
    float wheelRx_ = 0, wheelRy_ = 0;
    void followStep(const WorldState& world, uint32_t now, TickOutput& out);
    std::optional<uint32_t> followId_;  // 3.0.13-beta.11
    uint32_t followSeenMs_ = 0;
    std::optional<uint32_t> followAskedMs_;  // none: nothing asked since it began
    Cell followAsked_{};

    struct Choosing {  // 3.0.11-beta.85
        int slot = -1;
        std::vector<uint32_t> who;  // the members in sight, the character last
        size_t at = 0;
        uint32_t sinceMs = 0;
    };
    struct Approach {
        bool pickup = false;  // floor item pickup, otherwise a skill
        uint32_t id = 0;      // floor item id or actor id
        bool ground = false;
        uint16_t skill = 0;
        uint16_t lv = 0;
        int range = 1;
        int slot = -1;  // the hotkey slot that asked for the skill
        uint32_t startMs = 0;
        std::optional<uint32_t> lastStepMs;
    };

    uint16_t readButtons(const PadState& pad);
    void walk(const PadState& pad, const WorldState& world, const ViewInfo& view, uint32_t now, TickOutput& out);
    void walkDirect(const PadState& pad, float mag, const WorldState& world, uint32_t now, TickOutput& out);
    void aim(const PadState& pad, const WorldState& world, uint32_t now, TickOutput& out);
    void handleButtons(uint16_t held, uint16_t down, const WorldState& world, uint32_t now, TickOutput& out);
    void fire(const Action& a, bool repeat, const WorldState& world, uint32_t now, TickOutput& out);
    bool ownsApproach(const Action& a) const;
    bool attackHeld() const;
    void attack(const WorldState& world, uint32_t now, TickOutput& out);
    void useSlot(int slot, bool repeat, const WorldState& world, uint32_t now, TickOutput& out);
    // What a slot's decision does: sent, a walk up, or denied (`nearest`: the monster decideSlot was offered)
    void act(SlotDecision d, int slot, bool repeat, const Hotkey& key, const WorldState& world, uint32_t nearest,
             uint32_t now, TickOutput& out);
    void choose(uint16_t down, const WorldState& world, uint32_t now, TickOutput& out);
    void pickup(bool repeat, const WorldState& world, uint32_t now, TickOutput& out);
    void sendTake(uint32_t item, uint32_t now, TickOutput& out);
    void clearTarget(const WorldState& world, uint32_t now, TickOutput& out);
    void stopAttacking();
    void attackAgainSoon(uint32_t now);
    void stepApproach(const WorldState& world, uint32_t now, TickOutput& out);
    void maintainTarget(bool attackHeld, const WorldState& world, uint32_t now, TickOutput& out);
    uint32_t nearestTarget(const WorldState& world, uint32_t now) const;
    std::vector<uint32_t> candidates(const WorldState& world, uint32_t now) const;  // beta.115: the mode's order
    // The target a press goes for as it is: alive, and being fought or picked with the right stick. Any
    // other remembered target gives way to the nearest monster.
    bool keepsTarget(const WorldState& world) const;
    // Takes the nearest monster as the target, telling the log what the pad saw; 0 when there is none.
    uint32_t takeNearest(const WorldState& world, uint32_t now, const char* why, TickOutput& out);
    // 3.0.18-beta.209: the keys' actions and Tab's target this tick
    void keyStep(const WorldState& world, uint32_t now, TickOutput& out);
    void cycleTarget(int dir, const WorldState& world, uint32_t now, TickOutput& out);
    void cycleFriend(int dir, const WorldState& world, uint32_t now, TickOutput& out);  // .27-beta.11
    void dropFarTarget(const WorldState& world, uint32_t now, TickOutput& out);
    void toggleCamera(TickOutput& out);
    void talk(const WorldState& world, uint32_t now, TickOutput& out);
    void answerDialog(NpcDialog d, uint16_t held, uint16_t down, uint32_t now, TickOutput& out);
    bool dialogRepeat(uint16_t button, uint16_t held, uint16_t down, uint32_t now);
    void steerCamera(const PadState& pad, uint32_t now, TickOutput& out);
    void setTarget(uint32_t id, uint32_t now, TickOutput& out);
    bool targetAlive(const WorldState& world) const;
    void deny(TickOutput& out, const std::string& why);
    // 3.0.11-beta.145: a ground skill on the slot (a learned one placed on a cell); the aim begun, stepped, cast
    bool groundSlot(int slot, const WorldState& world) const;
    void startAim(const WorldState& world, uint32_t now, TickOutput& out);
    void aimStep(const PadState& pad, uint16_t held, uint16_t down, const WorldState& world, uint32_t now,
                 TickOutput& out);
    void castAim(const WorldState& world, uint32_t now, TickOutput& out);

    Config cfg_;
    Bindings bindings_ = defaultBindings();
    bool enabled_ = true;
    uint16_t prevButtons_ = 0;
    uint16_t armed_ = 0;  // held buttons whose press we saw while active: only these repeat
    bool ltHeld_ = false;
    bool rtHeld_ = false;
    std::array<uint32_t, 16> repeatAtMs_{};  // by button bit: when a held button fires again
    bool walking_ = false;
    uint32_t walkSinceMs_ = 0;  // 3.0.20-beta.58: when the stick's (or the keys') walk began - a tap is a step
    int ringX_ = 0;  // the walking point's offset from the centre, px
    int ringY_ = 0;
    double ringAngle_ = 0;
    std::optional<uint32_t> ringSteadyFromMs_;  // walk requests from then on tell the camera's turn
    std::optional<Cell> stickDest_;  // the client's latest walk request while the stick walks
    bool paused_ = false;  // the settings menu had the pad last tick
    bool aiming_ = false;
    bool aimLatched_ = false;  // R3 dropped the target: no aiming until the stick comes back
    uint32_t target_ = 0;
    uint32_t preview_ = 0;  // 3.0.11-beta.87
    bool picked_ = false;      // target_ was chosen with the right stick: presses keep it
    std::optional<uint32_t> attackDownMs_;  // 3.0.11-beta.219: since when the attack button is held
    bool fought_ = false;      // 3.0.11-beta.215: an attack of ours went at target_: presses go on with it after a walk
    bool cameraMode_ = false;
    bool loggedCalibration_ = false;
    bool loggedLook_ = false;  // 3.0.11-beta.215
    std::optional<uint32_t> cameraMs_;  // the last camera tick, for the turn and zoom rates
    float zoomCarry_ = 0;               // notches building up between ticks
    bool wantAttack_ = false;  // we want the server to be attacking target_
    bool attackSent_ = false;  // an attack request for target_ is in effect
    std::optional<uint32_t> engagedSinceMs_;  // our first attack request on target_: the give-up clock
    std::optional<uint32_t> lastAttackMs_;
    std::array<std::optional<uint32_t>, kHotkeySlots> lastSlotMs_{};
    std::optional<uint32_t> lastPickupMs_;
    std::unordered_map<uint32_t, uint32_t> pickupTriedMs_;  // floor item id -> our first takeitem for it
    std::unordered_map<uint32_t, uint32_t> blacklist_;  // actor id -> blacklisted until (ms)
    std::vector<Action> keyActions_;  // 3.0.18-beta.209: the keys' actions waiting for the tick
    int keyCycle_ = 0;                // Tab (+) and Shift+Tab (-) pressed since the last tick
    int keyFriend_ = 0;               // 3.0.27-beta.11: G (+) and Shift+G (-) pressed since the last tick
    uint32_t friendTarget_ = 0;       // 3.0.27-beta.11: keyFriend's choice, 0 none
    std::unordered_set<uint16_t> passive_;  // 3.0.27-beta.11: setPassive
    uint32_t preferred_ = 0;  // 3.0.19-beta.34: preferTarget
    bool crosshair_ = false;                  // 3.0.24-beta.115: setCrosshairMode
    std::unordered_map<uint32_t, int> hurt_;  // 3.0.24-beta.115: setHurt
    uint32_t preferredFriend_ = 0;            // 3.0.24-beta.117: preferFriend
    TargetRules rules_;                          // 3.0.27-beta.10: setTargetRules
    std::unordered_map<uint16_t, int> ranks_;    // 3.0.27-beta.10: setRanks
    bool healLowest_ = false;                    // 3.0.27-beta.10: setHealLowest
    std::unordered_map<uint32_t, int> partyHp_;  // 3.0.27-beta.10: setPartyHp
    uint32_t mostHurt(const WorldState& world, const SkillInfo& sk, uint32_t now) const;  // heal_lowest's choice
    uint32_t preferredNpc_ = 0;               // 3.0.24-beta.117: preferNpc
    bool keyFiring_ = false;          // a key's slot: no «whom?» choice (the D-pad's, not the keys')
    std::unordered_map<uint32_t, uint32_t> markedMs_;   // actor id -> when we last showed its "!"
    std::optional<Approach> approach_;
    std::vector<uint32_t> friends_;     // 3.0.11-beta.85
    bool directWalk_ = false;           // 3.0.11-beta.88
    std::optional<std::pair<double, double>> look_;  // the camera's look along the ground: east, north
    const GroundGrid* ground_ = nullptr;
    std::optional<Cell> walkTo_;  // where the stick walks now
    std::optional<Cell> selfCell_;              // 3.0.11-beta.102: the game's own cell of the character
    std::optional<stickwalk::Asked> asked_;     // the last cell the stick asked for
    stickwalk::Way way_;                        // the stick's way on the ground (letting go stops along it)
    bool walkCut_ = false;                      // 3.0.11-beta.103: a wall short of the lead
    stickwalk::Way walkAlong_;                  // 3.0.11-beta.104: the march's way
    int walkLead_ = 0;
    std::optional<Choosing> choosing_;  // a support skill waits for whom
    struct GroundPress {  // 3.0.11-beta.145: a ground skill's button down - a tap or an aim
        uint16_t button = 0;
        int slot = -1;
        uint32_t downMs = 0;
    };
    std::optional<GroundPress> groundPress_;
    GroundAim aim_;
    uint32_t aimMs_ = 0;  // the aim's last tick
    NpcDialog dialog_ = NpcDialog::None;
    int number_ = 0;                       // what the pad put into the number field
    int numberDigit_ = 0;                  // 3.0.11-beta.258: the place the D-pad changes (0 the units)
    int lastNumber_ = 0;                   // 3.0.11-beta.258: the number given last (RB puts it)
    std::optional<uint32_t> bHeldSinceMs_;  // B held in a window without a button: closes it after a second
    std::optional<uint32_t> aHeldSinceMs_;  // 3.0.11-beta.259: A pressed in the talk and held - pages on
    uint32_t aPagedMs_ = 0;
    double talkDirX_ = 0;                  // the right stick's direction on the map when it points (talk)
    double talkDirY_ = 0;
    uint32_t npcChoice_ = 0;  // 3.0.11-beta.256: the NPC the right stick pointed at last
    CameraYaw camera_;
};

}  // namespace uapad
