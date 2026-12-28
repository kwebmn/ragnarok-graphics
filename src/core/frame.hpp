#pragma once
#include <cstdint>
#include <vector>

#include "core/image.hpp"
#include "core/states.hpp"

namespace uagfx {

// Everything the client drew between two flushes, in order, as plain data: no pointers, so a record can be
// executed here, written to a capture file, or (later) sent to a 64-bit renderer process.
enum class Cmd : uint8_t { Clear, Viewport, Draw, Upload, WriteTarget };

struct ClearCmd {
    uint32_t flags = 0;  // d3d7::CLEAR_TARGET | CLEAR_ZBUFFER
    uint32_t argb = 0;
    float z = 1.0f;
    Rect rect;
};

struct ViewportCmd {
    Rect rect;
    float minZ = 0.0f;
    float maxZ = 1.0f;
};

struct DrawCmd {
    uint32_t state = 0;            // index into states()
    uint32_t texture[2] = {0, 0};  // renderer texture ids; 0 = nothing bound
    bool keyed[2] = {false, false};  // the texture has a colour key baked into alpha 0
    // 0.28: the game's effect the draw is of (effect_exe::Kind; 0 none) and a seed of its primitive's own.
    uint8_t effect = 0;
    uint8_t effectSeed = 0;
    uint16_t effectId = 0;  // 2.7.21: the game's own number of that effect (effect_exe::Tag::id; 0 none)
    uint32_t primitive = 0;        // d3d7::PT_*
    uint32_t fvf = 0;              // d3d7::FVF_TL1 or FVF_TL2
    uint32_t vertexOffset = 0;     // bytes into vertexBytes()
    uint32_t vertexCount = 0;
    uint32_t firstIndex = 0;       // into indices()
    uint32_t indexCount = 0;       // 0 = not indexed
    // Stage 6: a tile of a game window picture drawn from the picture's twin (win/crisp) - the twin texture, the
    // tile's place in the picture in game pixels and the scale K the twin was made at; twin 0 = none.
    uint32_t twin = 0;
    int32_t twinTile[2] = {0, 0};
    double twinScale = 0.0;
    // 3.0.18-beta.178: a number's frame drawn from its sharp copy (win/sharp_frames) - sampled as it is, not one tap
    // a game pixel as the interface's magnified pictures are
    bool sharpCopy = false;
    // 3.0.20-beta.68: a skill's painted picture has a copy four times larger (win/sharp_specks, core/sharp_art) - the
    // copy's texture; texture[0] stays the game's own, whose AI picture of the player's pack is drawn before it; 0 none
    uint32_t sharpArt = 0;
    // 3.0.20-beta.78: a sprite the game keeps over everything - a damage number, Miss, the target's cursor - drawn at
    // its near plane wherever it stands (core view3d::overAll): [view3d] near_fade leaves it whole
    bool overAll = false;
};

// AI textures (0.13): a cell of the game's sprite cache that got a new frame - the whole cell, the frame in its top
// left corner - and (0.16) what sprite the frame is of (sprite_exe::Source).
struct SpriteCell {
    Rect rect;
    uint8_t source = 0;
    // 2.5.23: a frame the game wrote in a dye (another palette) - the same frame in its sprite's own colours at
    // pixels()[own - 1], the cell's size: the AI textures find the pack's picture by it and colour it as the dye; 0
    // none
    uint32_t own = 0;
    // 3.0.25-beta.42: its frame's sprite's way of going - a monster's by its file (core/gait::Gait; 0 not known):
    // the footprints by gait
    uint8_t gait = 0;
    bool operator==(const SpriteCell& o) const { return rect == o.rect && source == o.source && gait == o.gait; }
};

// 0.32: a sprite cache's cells written again - what each holds now (at most 1024 kept); 2.2.2: a cell of another size
// over older ones (the texture taken back for frames of another size) puts them out.
void spriteCellsWritten(std::vector<SpriteCell>& cells, const SpriteCell* slots, uint32_t count);
// What the cell of a sprite cache (width x height texels) at the texture coordinates (u, v) holds - its source; 0
// (unknown) outside every cell.
uint8_t spriteSourceAt(const std::vector<SpriteCell>& cells, int width, int height, float u, float v);
// 3.0.25-beta.42: the cell itself (its gait too), nullptr outside every cell
const SpriteCell* spriteCellAt(const std::vector<SpriteCell>& cells, int width, int height, float u, float v);
// 2.2.2: what a draw of the cache shows - the cell at the middle of the first texture coordinates of its `count`
// vertices (u, v 24 bytes into a transformed vertex) from bytes[offset]; 0 when they are not all there.
uint8_t spriteSourceOf(const std::vector<SpriteCell>& cells, int width, int height, const std::vector<uint8_t>& bytes,
                       size_t offset, size_t stride, uint32_t count);

struct UploadCmd {  // texture pixels, ARGB8, rect.width() * rect.height() values at pixels()[pixels]
    uint32_t texture = 0;
    uint32_t level = 0;
    Rect rect;
    uint32_t pixels = 0;
    // AI textures (0.13): the cells of the game's sprite cache that got a new frame since the last upload, at
    // slots()[firstSlot, firstSlot + slotCount).
    uint32_t firstSlot = 0;
    uint32_t slotCount = 0;
    // 2.5.18: the game's 16-bit format (a PixelFormat) when the pixels hold its texture's own full colours
    // (core/full_colour.hpp) - the AI textures take the texture by its 16-bit texels; 0: as the texture has them.
    uint8_t fullFrom = 0;
    // 3.0.18-beta.178: a picture of the driver's own (a number's sharp copy), not the game's: never the AI textures'
    uint8_t own = 0;
};

struct WriteTargetCmd {  // CPU pixels written into the render target (Unlock after a write, Blt from memory)
    Rect rect;
    uint32_t pixels = 0;
};

struct Command {
    Cmd type;
    // 3.0.19-beta.29 (R-63EH75: firstInterface and interfaceDraw 1.6 % of the game's thread in the 3D view, thousands
    // of draws looked up to their states several times a frame): a draw of the interface's (its DrawSetup::ui), as it
    // was recorded - in the padding, the command's 8 bytes as before
    bool ui = false;
    uint32_t index;  // into the vector of that type
};

class FrameRecord;
namespace bridge {
class WireReader;
bool readRecord(WireReader& rd, FrameRecord& r);
}  // namespace bridge

class FrameRecord {
public:
    static uint32_t stride(uint32_t fvf);

    uint32_t addState(const DrawSetup& s);
    void clear(const ClearCmd& c);
    void viewport(const ViewportCmd& v);
    void draw(DrawCmd cmd, const void* vertices, uint32_t vertexCount, const uint16_t* indices, uint32_t indexCount);
    // 3.0.20-beta.20: a draw's room - `vertexCount` vertices and `indexCount` indices written after (threads each into
    // its own part: vertexData() + its vertexOffset, indexData() + its firstIndex, once every room is made - a later
    // room may move them); the draw's number
    uint32_t drawRoom(DrawCmd cmd, uint32_t vertexCount, uint32_t indexCount);
    uint8_t* vertexData() { return vertices_.data(); }
    uint16_t* indexData() { return indices_.data(); }
    // 3.0.27-beta.74: every draw's first picture `texture` from now on (a record kept and drawn again)
    void retexture(uint32_t texture) {
        for (DrawCmd& d : draws_) d.texture[0] = texture;
    }
    // own (2.5.23): for slots[i] the frame in its own colours (the cell's size), or none (empty)
    void upload(uint32_t texture, uint32_t level, const Rect& rect, const uint32_t* argb,
                const std::vector<SpriteCell>& slots = {}, PixelFormat fullFrom = PixelFormat::Unknown,
                const std::vector<std::vector<uint32_t>>& own = {});
    // 3.0.18-beta.178: the driver's own picture (UploadCmd::own), slots as the game's sprite cells have them
    void uploadOwn(uint32_t texture, uint32_t level, const Rect& rect, const uint32_t* argb,
                   const std::vector<SpriteCell>& slots = {});
    void writeTarget(const Rect& rect, const uint32_t* argb);
    bool empty() const { return commands_.empty(); }
    // 3.0.3-beta.9: the last `count` commands moved before the one at `position` (the windows' panel under the game's
    // cursor); nothing when there are not that many
    void moveLastBefore(size_t count, size_t position);
    // 3.0.22-beta.45 (R-BWBAPV): the commands at `positions` (any order) moved to the end in their order; one past the
    // end: left out
    void moveToEnd(std::vector<size_t> positions);
    // 3.0.11-beta.102: a command out of the frame (the game's cursor while the controller's stick walks); none there:
    // nothing
    void dropCommand(size_t index);
    // 3.0.28-beta.23: a command's corners (screen ones, FVF_TL*) moved by so many of the game's pixels
    void moveDraw(size_t index, float dx, float dy);
    // 3.0.4-beta.5: the photo mode - the interface's draws (DrawSetup::ui) out of the commands; how many went.
    // 3.0.27-beta.44 (TestHD 22.12, gef_fild01: no ground, no models - the sky below the horizon): the first one's
    // place stays, a draw of no corners - the renderer does at it what waits for the interface (the own ground and its
    // water where the picture has no blended draw, the world's passes) and draws nothing of its own
    size_t dropInterface();
    // 3.0.11-beta.49: the first interface draw's place among the commands (the world's end), commands().size() none
    size_t firstInterface() const;
    // 3.0.11-beta.185: the place of the interface draw after the first `skip` of them (the game's own windows' first,
    // past the faces it filed before them: win/windows_draw); commands().size() when there are not that many
    size_t interfaceDraw(size_t skip) const;
    // 3.0.11-beta.190: the commands [from, to) taken out (to past the end: the end), the rest kept in order
    std::vector<Command> takeRange(size_t from, size_t to);
    // 3.0.11-beta.294 (R-WTXHXN: monsters and their bars over the driver's chat): the same for the game's windows, but
    // the world's draws among them (not interface draws) and the uploads stay at `from`, under what is drawn later;
    // `world` - how many draws stayed
    std::vector<Command> takeInterface(size_t from, size_t to, size_t& world);
    // 3.0.27-beta.43: the same in two parts - the draws of [from, mid) (the NPC's picture, the first of the game's
    // windows: it goes back under the driver's windows) and of [mid, to) (the rest: over them)
    struct TakenInterface {
        std::vector<Command> under, over;
    };
    TakenInterface takeInterface(size_t from, size_t mid, size_t to, size_t& world);
    void putBack(std::vector<Command>& tail);
    uint64_t generation() const { return generation_; }
    // 3.0.11-beta.193 (R-9RSSAW): the game's cursor out of the record with its windows while the driver draws its
    // interface (Context::endScene) - panel::cursorDraw finds none then (the bar under the mouse was taken for it);
    // a reset clears it
    void setCursorAside(bool aside) { cursorAside_ = aside; }
    bool cursorAside() const { return cursorAside_; }
    // 3.0.3-beta.8: the draws, clears and writes since the last call, through flushes (reset keeps it): whether the
    // game drew a picture anew - the windows' panel goes over such a one alone (the target keeps its pixels)
    uint32_t takeWork() {
        const uint32_t n = work_;
        work_ = 0;
        return n;
    }
    // Bytes waiting to go to the GPU: vertices, indices and pixels. Past kFlushBytes the driver plays the record at
    // once rather than letting the GPU upload buffers grow: a 32-bit game has 2 GB of address space.
    static constexpr size_t kFlushBytes = size_t(16) << 20;
    size_t pendingBytes() const {
        return vertices_.size() + indices_.size() * sizeof(uint16_t) + pixels_.size() * sizeof(uint32_t);
    }
    bool full() const { return pendingBytes() >= kFlushBytes; }
    void reset();

    const std::vector<Command>& commands() const { return commands_; }
    const std::vector<ClearCmd>& clears() const { return clears_; }
    const std::vector<ViewportCmd>& viewports() const { return viewports_; }
    const std::vector<DrawCmd>& draws() const { return draws_; }
    const std::vector<UploadCmd>& uploads() const { return uploads_; }
    const std::vector<WriteTargetCmd>& writes() const { return writes_; }
    const std::vector<DrawSetup>& states() const { return states_; }
    const std::vector<uint8_t>& vertexBytes() const { return vertices_; }
    const std::vector<uint16_t>& indices() const { return indices_; }
    const std::vector<uint32_t>& pixels() const { return pixels_; }
    const std::vector<SpriteCell>& slots() const { return slots_; }

private:
    friend bool bridge::readRecord(bridge::WireReader& rd, FrameRecord& r);  // part 3: a record from its bytes
    uint32_t addPixels(const uint32_t* argb, size_t count);

    std::vector<Command> commands_;
    std::vector<ClearCmd> clears_;
    std::vector<ViewportCmd> viewports_;
    std::vector<DrawCmd> draws_;
    std::vector<UploadCmd> uploads_;
    std::vector<WriteTargetCmd> writes_;
    std::vector<DrawSetup> states_;
    std::vector<uint8_t> vertices_;
    std::vector<uint16_t> indices_;
    std::vector<uint32_t> pixels_;
    uint32_t work_ = 0;
    uint64_t generation_ = 0;  // 3.0.11-beta.109
    bool cursorAside_ = false;
    std::vector<SpriteCell> slots_;
};

}  // namespace uagfx
