#pragma once
#include <array>
#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "pad/core/bytes.hpp"
#include "pad/core/config/bindings.hpp"
#include "pad/core/config/config.hpp"
#include "pad/core/logic/controller.hpp"
#include "pad/core/logic/skill_watch.hpp"
#include "pad/core/proto/framer.hpp"
#include "pad/core/world/world.hpp"

namespace uapad {

// Protocol state of the client's sockets plus the controller. Called from the game thread only.
class Session {
public:
    using SocketId = uintptr_t;

    explicit Session(const Config& cfg);

    void onClientSent(SocketId s, const uint8_t* data, size_t n, uint32_t nowMs);  // bytes really sent
    // 3.0.11-beta.130 (the own walk at once): the cell of the client's last walk request (0x00a7) seen since asked
    // 3.0.11-beta.142: the ground skills the game asked for itself (the mouse's) since the last call - for their cells'
    // flash on the ground (win/ground_marks)
    std::vector<GroundSkill> takeGroundAsked() {
        std::vector<GroundSkill> g;
        g.swap(groundAsked_);
        return g;
    }
    // 3.0.29-beta.70: the NPCs whose talks the game answered since the last call (win/npc_turns)
    std::vector<uint32_t> takeNpcAnswers() {
        std::vector<uint32_t> npcs;
        npcs.swap(npcAnswers_);
        return npcs;
    }
    std::optional<Cell> takeWalkAsked() {
        std::optional<Cell> w = walkAsked_;
        walkAsked_.reset();
        return w;
    }
    void onServerData(SocketId s, const uint8_t* data, size_t n, uint32_t nowMs);  // bytes really received
    void onClosed(SocketId s);
    // Traffic on `s` that the hooks could not see (overlapped WSASend, a call from another thread). On the map socket
    // nothing of ours goes out after the client's own until the next connection; the server's is looked for anew.
    void onUnobserved(SocketId s, Direction dir);

    // Runs the controller. Its requests are queued for injection (and still listed in the output).
    TickOutput tick(const PadState& pad, const ViewInfo& view, uint32_t nowMs);
    // Queued requests that may go out now; requests that waited longer than 500 ms are dropped.
    std::vector<Bytes> takeInjectable(uint32_t nowMs);
    bool canInject() const;
    // 3.0.22-beta.32 (the client's MCP: «чтобы ты мог ходить»): a request of the driver's own (a walk, every packet of
    // its windows), queued as the controller's are; false with no map server connection we can add to. It stands on the
    // client's stream alone (3.0.29-beta.65): the server's one lost for a moment stops none of them
    bool request(Bytes p, uint32_t nowMs);
    void markInjectBroken();
    void setMark(MarkStyle style);  // [aim] mark, changed from the menu
    // 3.0.11-beta.95 (the owner on the ring: «устраивает»): the interface draws the target's ring - no fake mark then;
    // the name request on a new target stays (its reply brings the target's HP % for its bar)
    void setRing(bool drawn);
    void setClientTurn(std::optional<double> radians) { controller_.setClientTurn(radians); }
    void setWalkRadius(float fraction) { controller_.setWalkRadius(fraction); }
    // Appends the queued client-only packets (the "!" over a new target) to the `n` bytes the client is
    // about to receive on `s` in a buffer of `cap` bytes: only on the map socket, only while the server
    // stream is understood and stands at a packet boundary, only whole packets. Returns the bytes added.
    size_t appendForClient(SocketId s, uint8_t* buf, size_t n, size_t cap, uint32_t nowMs);
    // F1-F9 as read from the client's memory (it never sends its bar). Logs the bar when it changes.
    void setClientBar(const std::array<ClientBarSlot, kClientBarSlots>& bar);

    // Every character's layout (uaro-pad-binds.ini); the one of the character on the map applies at once.
    void setProfiles(const Profiles& profiles);
    const Profiles& profiles() const { return profiles_; }
    // The settings menu saved `bindings` for the character on the map (before anyone logs in: the default).
    void saveBindings(const Bindings& bindings);
    // Asks the server for our character's name (once per map server connection): the menu shows it.
    void askOwnName(uint32_t nowMs);
    uint32_t charId() const { return charId_; }            // from 0x009b; 0 before the first map login
    const std::string& charName() const { return charName_; }  // as the server spells it; may be empty

    SocketId mapSocket() const { return mapSocket_; }
    const WorldState& world() const { return world_; }
    const Controller& controller() const { return controller_; }
    void setFriends(std::vector<uint32_t> ids) { controller_.setFriends(std::move(ids)); }  // 3.0.11-beta.85
    Controller& control() { return controller_; }  // 3.0.11-beta.88: the walk without the mouse's look and ground
    std::vector<std::string> takeLog();

private:
    std::optional<Cell> walkAsked_;  // 3.0.11-beta.130
    std::vector<GroundSkill> groundAsked_;  // 3.0.11-beta.142
    std::vector<uint32_t> npcAnswers_;      // 3.0.29-beta.70
    struct Conn {
        enum class Kind { Unknown, Map, Other };
        Kind kind = Kind::Unknown;
        Bytes head;  // first client bytes, until the connection can be classified
        std::unique_ptr<StreamFramer> up;    // client -> server
        std::unique_ptr<StreamFramer> down;  // server -> client
    };

    void feedUp(Conn& c, const uint8_t* data, size_t n, uint32_t nowMs);
    // Sight / Ruwach / Poison: the client draws the effect on the target; the one before gets its state back.
    void updatePersistentMark(uint32_t nowMs);
    bool justStoppedWalking(uint32_t nowMs) const;
    void noteServerStream(const StreamFramer& down, bool lostNow, bool was);  // 3.0.29-beta.65: lost, found again
    void noteSkillAsked(const Bytes& p, uint32_t nowMs);   // 3.0.19-beta.19 (SkillWatch)
    void noteSkillAnswer(const Bytes& p, uint32_t nowMs);

    WorldState world_;
    Controller controller_;
    MarkStyle mark_ = MarkStyle::Gasp;  // [aim] mark
    bool ring_ = false;                 // 3.0.11-beta.95: the ring drawn in its place
    uint32_t marked_ = 0;   // the monster the client draws our persistent mark on
    bool remark_ = false;   // the server redrew it (or the style changed): send the mark again
    int hpTold_ = 0;        // 3.0.11-beta.86: monsters' HP lines told the log (the live check)
    SkillWatch skills_;     // 3.0.19-beta.19: a skill asked on a target and the server's answer, in the log
    int speedTold_ = 0;     // 3.0.19-beta.19: the server's walking speed changes told the log
    uint16_t speedSeen_ = 0;
    bool padWalking_ = false;
    std::optional<uint32_t> walkStopMs_;  // the stick walk ended: what follows is logged for a moment
    std::optional<std::array<ClientBarSlot, kClientBarSlots>> loggedBar_;
    Profiles profiles_;
    uint32_t charId_ = 0;
    std::string charName_;
    bool nameAsked_ = false;  // our own name was requested on this map server connection
    std::unordered_map<SocketId, Conn> conns_;
    SocketId mapSocket_ = 0;
    bool downOk_ = false;    // the server's stream understood now: what we make up for the client goes in between
    bool injectOk_ = false;  // the client's: what we send goes between its own
    int streamTold_ = 0;     // 3.0.29-beta.65: the server's stream lost and found, lines told the log
    std::deque<std::pair<uint32_t, Bytes>> queue_;
    std::deque<std::pair<uint32_t, Bytes>> toClient_;  // packets made up for the client, with their deadline
    std::vector<std::string> log_;
};

}  // namespace uapad
