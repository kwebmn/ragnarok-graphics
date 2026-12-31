#include "core/uaui_pictures.hpp"

#include <algorithm>
#include <utility>

namespace uagfx::uaui {

bool Batch::operator==(const Batch& o) const {
    if (geometry != o.geometry || dx != o.dx || dy != o.dy || texture != o.texture || clipped != o.clipped ||
        transformed != o.transformed)
        return false;
    if (clipped && (clip.x0 != o.clip.x0 || clip.y0 != o.clip.y0 || clip.x1 != o.clip.x1 || clip.y1 != o.clip.y1 ||
                    clip.hull != o.clip.hull))
        return false;
    return !transformed || std::equal(m, m + 16, o.m);
}

void Pictures::begin() {
    ++frame_;
    shown_.clear();
    now_ = nullptr;
    kept_ = 0;
    if (frame_ % kKeepFrames) return;
    for (auto it = pictures_.begin(); it != pictures_.end();)
        it = it->second->shown + kKeepFrames < frame_ ? pictures_.erase(it) : std::next(it);
}

bool Pictures::document(const void* document, bool still) {
    std::unique_ptr<Picture>& slot = pictures_[document];
    if (!slot) slot = std::make_unique<Picture>();
    Picture& p = *slot;
    p.shown = frame_;
    shown_.push_back(&p);
    if (still && p.there && !p.gone) {
        now_ = nullptr;
        ++kept_;
        return true;
    }
    compare_ = p.there && !p.gone;
    before_.swap(p.batches);
    p.batches.clear();
    p.there = p.gone = false;
    now_ = &p;
    return false;
}

void Pictures::add(Batch&& batch) {
    if (!now_ && std::find(shown_.begin(), shown_.end(), &loose_) == shown_.end()) {
        loose_.batches.clear();
        loose_.meshed = false;
        shown_.push_back(&loose_);
    }
    (now_ ? *now_ : loose_).batches.push_back(std::move(batch));
}

bool Pictures::end(bool claimed) {
    if (!now_) return false;
    Picture& p = *now_;
    now_ = nullptr;
    p.there = true;
    // drawn again, the same as it was: its triangles stand
    const bool same = compare_ && before_ == p.batches;
    if (!same) p.meshed = false;
    return claimed && compare_ && !same;
}

void Pictures::geometryGone(uintptr_t geometry) {
    for (auto& [document, p] : pictures_)
        if (!p->gone && std::any_of(p->batches.begin(), p->batches.end(),
                                    [&](const Batch& b) { return b.geometry == geometry; }))
            p->gone = true, p->meshed = false;
}

void Pictures::textureGone(uintptr_t texture) {
    for (auto& [document, p] : pictures_)
        if (!p->gone && std::any_of(p->batches.begin(), p->batches.end(),
                                    [&](const Batch& b) { return b.texture == texture; }))
            p->gone = true, p->meshed = false;
}

size_t Pictures::batches() const {
    size_t n = 0;
    for (const Picture* p : shown_) n += p->batches.size();
    return n;
}

}  // namespace uagfx::uaui
