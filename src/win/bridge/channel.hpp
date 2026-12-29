#pragma once
#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

#include "core/bridge_protocol.hpp"
#include "core/bridge_ring.hpp"
#include "core/render_place.hpp"

namespace uagfx::win::bridge {

using uagfx::bridge::Msg;

// Part 3: the driver's and the renderer's ends of the shared block (core/bridge_protocol.hpp) and its named events.
// Built into ddraw.dll (32-bit) and uaro-render64.exe (64-bit) alike.
class Channel {
public:
    Channel() { InitializeCriticalSection(&sendLock_); }
    ~Channel();
    Channel(const Channel&) = delete;
    Channel& operator=(const Channel&) = delete;

    // The driver: makes the block, both rings and the events, named after `name` ("Local\..."). False with a reason.
    bool create(const std::string& name, uint32_t toHostBytes, uint32_t toClientBytes, std::string& error);
    // The renderer: opens what the driver made.
    bool open(const std::string& name, std::string& error);
    void close();
    // The other process: its exit ends every wait (send and receive return false).
    void setPeer(HANDLE process) { peer_ = process; }
    bool peerGone() const;

    // One message, in chunks when it is larger than a ring can take at once; waits while the ring is full, up to `ms`
    // milliseconds. False when the peer is gone or on a timeout. Any thread: one message at a time goes in (the
    // ring has one writer; Streamline logs from a thread of its own - 0.8 review C3).
    bool send(Msg type, const void* data, size_t size, DWORD ms = INFINITE);
    bool send(Msg type, const std::vector<uint8_t>& payload) { return send(type, payload.data(), payload.size()); }
    bool send(Msg type) { return send(type, nullptr, 0); }
    // 3.0.19-beta.29 (R-63EH75: in the 3D view the game's thread copied a frame's megabytes into a message, then the
    // message into the ring): a message of `size` bytes written by fill(room, context) straight into the ring - one
    // chunk, so up to maxChunk() bytes; waits for room as send() does. False when it is larger (send() it then), the
    // peer is gone or `ms` passed - fill not called then.
    bool sendIn(Msg type, uint32_t size, void (*fill)(uint8_t* room, void* context), void* context,
                DWORD ms = INFINITE);
    uint32_t maxChunk() const { return out_.maxChunk(); }
    // A small message only if it fits now: false, and nothing sent, when the ring is full (log lines never wait).
    bool trySend(Msg type, const std::vector<uint8_t>& payload);
    // 3.0.27-beta.72 (F176: the game's thread a quarter of a map's load in here): what this end has sent so far, and
    // how it waited for room - the messages that found the ring full, the times it woke meanwhile, how long in all
    struct Sent {
        uint64_t bytes = 0;
        uint32_t full = 0, woken = 0;
        LONGLONG waitedTicks = 0;
    };
    const Sent& sent() const { return sent_; }  // one thread's reading of another's counts: for the log
    // 3.0.27-beta.50 (core/bridge_outbox.hpp): a message's writing and sending one step for the other threads - their
    // sends wait from hold() to release(); the same thread may send meanwhile. heldUp(): how often one waited so
    void hold();
    void release() { LeaveCriticalSection(&sendLock_); }
    uint32_t heldUp() const { return heldUp_; }
    // Called while send() waits for room: the driver reads what the renderer sends meanwhile, so that neither waits
    // for the other forever (0.8 review C4).
    void setWhileWaiting(void (*fn)(void*), void* context) {
        whileWaiting_ = fn;
        waitingContext_ = context;
    }
    // The next whole message: in place in the ring when it came as one chunk, valid until the next receive(). Waits
    // up to `ms` milliseconds (INFINITE too); false on a timeout or when the peer is gone (gone() tells).
    bool receive(Msg& type, const uint8_t*& data, uint32_t& size, DWORD ms);

    // The renderer after each picture it shows; the driver waits until at least `count` have been shown.
    void notifyPresented();
    uint32_t presented() const;
    // 3.0.19-beta.42: the renderer, before it tells a picture shown - whether its own ground was drawn in place of the
    // game's in it; the driver - whether it was in one of the last kOwnGroundLately pictures
    static constexpr uint32_t kOwnGroundLately = 3;
    void noteOwnGround(bool drawn);
    bool ownGroundLately() const;
    // 3.0.20-beta.4: the same for the game's still models drawn by the renderer ([view3d] own_models)
    void noteGameModels(bool drawn);
    bool gameModelsLately() const;
    bool waitPresented(uint32_t count, double ms);  // to the part of a millisecond (3.0.28-beta.47)
    // 3.0.20-beta.83 (R-EGT98G, core/render_place.hpp): the renderer - a message taken (its type, GetTickCount) and
    // done, the step in it; the driver - where the renderer's thread stood (the block is the driver's: it stays
    // when the renderer's process is gone)
    void placeTaken(uint32_t message, uint32_t nowMs);
    void placeDone();
    void placeStep(uint32_t step);
    renderplace::Place place() const;

private:
    bool attach(bool host, const std::string& name, std::string& error);
    bool wait(HANDLE event, DWORD ms);  // false: timeout or the peer is gone
    bool awaitRoom(ULONGLONG start, DWORD ms);  // the ring full: a look later; false: the peer is gone or `ms` passed

    bool host_ = false;
    HANDLE mapping_ = nullptr;
    uint8_t* view_ = nullptr;
    HANDLE dataOut_ = nullptr;   // signalled after writing to the outgoing ring
    HANDLE spaceOut_ = nullptr;  // the peer signals it after reading the outgoing ring
    HANDLE dataIn_ = nullptr;
    HANDLE spaceIn_ = nullptr;
    HANDLE presentedEvent_ = nullptr;
    HANDLE peer_ = nullptr;
    uagfx::bridge::Ring out_;
    uagfx::bridge::Ring in_;
    uagfx::bridge::Assembler assembler_;
    bool consumePending_ = false;  // the message receive() returned in place is still in the ring
    CRITICAL_SECTION sendLock_;
    void (*whileWaiting_)(void*) = nullptr;
    void* waitingContext_ = nullptr;
    bool inWhileWaiting_ = false;
    uint32_t heldUp_ = 0;  // changed inside sendLock_
    Sent sent_;            // likewise
};

}  // namespace uagfx::win::bridge
