#include "core/frame.hpp"

#include <algorithm>

#include <cstring>

#include "core/d3d7.hpp"

namespace uagfx {

uint32_t FrameRecord::stride(uint32_t fvf) { return fvf == d3d7::FVF_TL2 ? 40u : 32u; }

uint32_t FrameRecord::addState(const DrawSetup& s) {
    if (!states_.empty() && states_.back() == s) return uint32_t(states_.size() - 1);
    states_.push_back(s);
    return uint32_t(states_.size() - 1);
}

// Every call adds its data, then its command: memory running out between the two leaves data no command uses, never
// a command without its data (0.5.2 review 2a).
void FrameRecord::clear(const ClearCmd& c) {
    ++work_;
    clears_.push_back(c);
    commands_.push_back({Cmd::Clear, false, uint32_t(clears_.size() - 1)});
}

void FrameRecord::viewport(const ViewportCmd& v) {
    viewports_.push_back(v);
    commands_.push_back({Cmd::Viewport, false, uint32_t(viewports_.size() - 1)});
}

void FrameRecord::draw(DrawCmd cmd, const void* vertices, uint32_t vertexCount, const uint16_t* indices,
                       uint32_t indexCount) {
    ++work_;
    const uint32_t bytes = vertexCount * stride(cmd.fvf);
    cmd.vertexOffset = uint32_t(vertices_.size());
    cmd.vertexCount = vertexCount;
    const auto* from = static_cast<const uint8_t*>(vertices);
    vertices_.insert(vertices_.end(), from, from + bytes);
    cmd.firstIndex = uint32_t(indices_.size());
    cmd.indexCount = indices ? indexCount : 0;
    if (indices) indices_.insert(indices_.end(), indices, indices + indexCount);
    draws_.push_back(cmd);
    commands_.push_back({Cmd::Draw, cmd.state < states_.size() && states_[cmd.state].ui, uint32_t(draws_.size() - 1)});
}

uint32_t FrameRecord::drawRoom(DrawCmd cmd, uint32_t vertexCount, uint32_t indexCount) {
    ++work_;
    cmd.vertexOffset = uint32_t(vertices_.size());
    cmd.vertexCount = vertexCount;
    vertices_.resize(vertices_.size() + size_t(vertexCount) * stride(cmd.fvf));
    cmd.firstIndex = uint32_t(indices_.size());
    cmd.indexCount = indexCount;
    indices_.resize(indices_.size() + indexCount);
    draws_.push_back(cmd);
    commands_.push_back({Cmd::Draw, cmd.state < states_.size() && states_[cmd.state].ui, uint32_t(draws_.size() - 1)});
    return uint32_t(draws_.size() - 1);
}

uint32_t FrameRecord::addPixels(const uint32_t* argb, size_t count) {
    const uint32_t at = uint32_t(pixels_.size());
    pixels_.insert(pixels_.end(), argb, argb + count);
    return at;
}

void FrameRecord::upload(uint32_t texture, uint32_t level, const Rect& rect, const uint32_t* argb,
                         const std::vector<SpriteCell>& slots, PixelFormat fullFrom,
                         const std::vector<std::vector<uint32_t>>& own) {
    UploadCmd u;
    u.fullFrom = uint8_t(fullFrom);
    u.texture = texture;
    u.level = level;
    u.rect = rect;
    u.pixels = addPixels(argb, size_t(rect.width()) * size_t(rect.height()));
    u.firstSlot = uint32_t(slots_.size());
    u.slotCount = uint32_t(slots.size());
    slots_.insert(slots_.end(), slots.begin(), slots.end());
    for (size_t i = 0; i < slots.size(); ++i) {  // 2.5.23: a dyed frame's own colours, the cell's size
        SpriteCell& s = slots_[u.firstSlot + i];
        const size_t area = size_t(s.rect.width()) * size_t(s.rect.height());
        s.own = i < own.size() && !own[i].empty() && own[i].size() == area ? addPixels(own[i].data(), area) + 1 : 0;
    }
    uploads_.push_back(u);
    commands_.push_back({Cmd::Upload, false, uint32_t(uploads_.size() - 1)});
}

void FrameRecord::uploadOwn(uint32_t texture, uint32_t level, const Rect& rect, const uint32_t* argb,
                            const std::vector<SpriteCell>& slots) {
    upload(texture, level, rect, argb, slots);
    uploads_.back().own = 1;
}

void FrameRecord::writeTarget(const Rect& rect, const uint32_t* argb) {
    ++work_;
    WriteTargetCmd w;
    w.rect = rect;
    w.pixels = addPixels(argb, size_t(rect.width()) * size_t(rect.height()));
    writes_.push_back(w);
    commands_.push_back({Cmd::WriteTarget, false, uint32_t(writes_.size() - 1)});
}

void FrameRecord::moveLastBefore(size_t count, size_t position) {
    if (count == 0 || count > commands_.size() || position > commands_.size() - count) return;
    std::rotate(commands_.begin() + std::ptrdiff_t(position), commands_.end() - std::ptrdiff_t(count),
                commands_.end());
}

void FrameRecord::moveToEnd(std::vector<size_t> positions) {
    std::sort(positions.begin(), positions.end());
    positions.erase(std::unique(positions.begin(), positions.end()), positions.end());
    std::vector<Command> moved;
    for (auto at = positions.rbegin(); at != positions.rend(); ++at) {
        if (*at >= commands_.size()) continue;
        moved.insert(moved.begin(), commands_[*at]);
        commands_.erase(commands_.begin() + std::ptrdiff_t(*at));
    }
    commands_.insert(commands_.end(), moved.begin(), moved.end());
}

void FrameRecord::dropCommand(size_t index) {
    if (index < commands_.size()) commands_.erase(commands_.begin() + std::ptrdiff_t(index));
}

void FrameRecord::moveDraw(size_t index, float dx, float dy) {
    if (index >= commands_.size() || commands_[index].type != Cmd::Draw) return;
    const DrawCmd& d = draws_[commands_[index].index];
    const uint32_t step = stride(d.fvf);
    if (!step || d.vertexOffset + size_t(d.vertexCount) * step > vertices_.size()) return;
    for (uint32_t v = 0; v < d.vertexCount; ++v) {
        uint8_t* at = vertices_.data() + d.vertexOffset + size_t(v) * step;
        float p[2];
        std::memcpy(p, at, sizeof p);
        p[0] += dx, p[1] += dy;
        std::memcpy(at, p, sizeof p);
    }
}

size_t FrameRecord::dropInterface() {
    size_t out = 0, kept = 0;
    bool placed = false;
    for (const Command& c : commands_) {
        const bool ofIt = c.type == Cmd::Draw && states_[draws_[c.index].state].ui;
        if (ofIt) {
            DrawCmd& d = draws_[c.index];
            out += d.vertexCount > 0 ? 1 : 0;
            if (placed) continue;
            placed = true;  // 3.0.27-beta.44: the first one's place, a draw of no corners
            d.vertexCount = d.indexCount = 0;
        }
        commands_[kept++] = c;
    }
    commands_.resize(kept);
    return out;
}

size_t FrameRecord::firstInterface() const {
    for (size_t i = 0; i < commands_.size(); ++i)
        if (commands_[i].ui) return i;
    return commands_.size();
}

size_t FrameRecord::interfaceDraw(size_t skip) const {
    for (size_t i = 0; i < commands_.size(); ++i)
        if (commands_[i].ui && skip-- == 0) return i;
    return commands_.size();
}

std::vector<Command> FrameRecord::takeRange(size_t from, size_t to) {
    to = std::min(to, commands_.size());
    if (from >= to) return {};
    std::vector<Command> taken(commands_.begin() + std::ptrdiff_t(from), commands_.begin() + std::ptrdiff_t(to));
    commands_.erase(commands_.begin() + std::ptrdiff_t(from), commands_.begin() + std::ptrdiff_t(to));
    return taken;
}

std::vector<Command> FrameRecord::takeInterface(size_t from, size_t to, size_t& world) {
    world = 0;
    std::vector<Command> range = takeRange(from, to);
    std::vector<Command> taken, kept;
    for (const Command& c : range) {
        const bool worldDraw = c.type == Cmd::Draw && !states_[draws_[c.index].state].ui;
        if (worldDraw) ++world;
        (worldDraw || c.type == Cmd::Upload ? kept : taken).push_back(c);
    }
    commands_.insert(commands_.begin() + std::ptrdiff_t(std::min(from, commands_.size())), kept.begin(), kept.end());
    return taken;
}

FrameRecord::TakenInterface FrameRecord::takeInterface(size_t from, size_t mid, size_t to, size_t& world) {
    to = std::max(from, std::min(to, commands_.size()));
    mid = std::clamp(mid, from, to);
    TakenInterface t;
    t.under = takeInterface(from, mid, world);
    // what stayed of the first part lies at `from`: the second one's places down by the draws taken alone
    size_t later = 0;
    t.over = takeInterface(mid - t.under.size(), to - t.under.size(), later);
    world += later;
    return t;
}

void FrameRecord::putBack(std::vector<Command>& tail) {
    commands_.insert(commands_.end(), tail.begin(), tail.end());
    tail.clear();
}

void FrameRecord::reset() {
    ++generation_;
    cursorAside_ = false;
    commands_.clear();
    clears_.clear();
    viewports_.clear();
    draws_.clear();
    uploads_.clear();
    writes_.clear();
    states_.clear();
    vertices_.clear();
    indices_.clear();
    pixels_.clear();
    slots_.clear();
}

void spriteCellsWritten(std::vector<SpriteCell>& cells, const SpriteCell* slots, uint32_t count) {
    for (uint32_t i = 0; i < count; ++i) {
        const Rect& r = slots[i].rect;
        bool found = false;
        size_t kept = 0;
        for (size_t k = 0; k < cells.size(); ++k) {
            SpriteCell& c = cells[k];
            if (c.rect == r) {
                c.source = slots[i].source;
                c.gait = slots[i].gait;  // 3.0.25-beta.42
                found = true;
            } else if (c.rect.left < r.right && r.left < c.rect.right && c.rect.top < r.bottom &&
                       r.top < c.rect.bottom) {
                continue;  // covered by the new cell
            }
            cells[kept++] = c;
        }
        cells.resize(kept);
        if (!found && cells.size() < 1024) cells.push_back(slots[i]);
    }
}

const SpriteCell* spriteCellAt(const std::vector<SpriteCell>& cells, int width, int height, float u, float v) {
    const int x = int(u * float(width)), y = int(v * float(height));
    for (const SpriteCell& c : cells)
        if (x >= c.rect.left && x < c.rect.right && y >= c.rect.top && y < c.rect.bottom) return &c;
    return nullptr;
}

uint8_t spriteSourceAt(const std::vector<SpriteCell>& cells, int width, int height, float u, float v) {
    const SpriteCell* c = spriteCellAt(cells, width, height, u, v);
    return c ? c->source : 0;
}

uint8_t spriteSourceOf(const std::vector<SpriteCell>& cells, int width, int height, const std::vector<uint8_t>& bytes,
                       size_t offset, size_t stride, uint32_t count) {
    if (cells.empty() || !count || stride < 32 || offset + size_t(count) * stride > bytes.size()) return 0;
    float u = 0.0f, v = 0.0f;
    for (uint32_t i = 0; i < count; ++i) {
        float uv[2];
        std::memcpy(uv, bytes.data() + offset + size_t(i) * stride + 24, sizeof uv);
        u += uv[0];
        v += uv[1];
    }
    return spriteSourceAt(cells, width, height, u / float(count), v / float(count));
}

}  // namespace uagfx
