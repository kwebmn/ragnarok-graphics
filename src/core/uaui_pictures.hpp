#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

#include "core/glint.hpp"
#include "core/uaui_mesh.hpp"

// 3.0.29-beta.45 (the code audit's task 6): the interface used to be drawn anew each frame - every element of every
// window visited twice (its update, its drawing), 80-290 draws with 9-39 thousand vertices put together again - while
// 0.2-7 of its pieces changed. A window's document in which nothing changed (RmlUi's side: Context::SetKeepStill) keeps
// its picture here: the draws RmlUi asked for in their order, and their triangles as they went into the game's frame.
namespace uagfx::uaui {

// One draw as RmlUi asked for it: a geometry at a place, its cut and its transform
struct Batch {
    uintptr_t geometry = 0;
    float dx = 0, dy = 0;
    uintptr_t texture = 0;
    bool clipped = false;
    ClipBox clip{};
    bool transformed = false;
    float m[16] = {};
    bool operator==(const Batch& o) const;
};

struct Picture {
    std::vector<Batch> batches;
    // its triangles in the game's pixels, runs of one texture (RmlUi's handle; 0 none) together
    struct Run {
        uintptr_t texture = 0;
        bool smooth = false;
        uint32_t first = 0, count = 0;
    };
    std::vector<Run> runs;
    std::vector<glint::Vertex> vertices;
    float k = 0, half = 0;
    bool meshed = false;  // `runs` and `vertices` are the batches' at this k and half

private:
    friend class Pictures;
    bool there = false;  // drawn whole once
    bool gone = false;   // something it draws was released since
    uint64_t shown = 0;  // the frame it was shown in last
};

class Pictures {
public:
    // RmlUi's frame begins: no document shown yet
    void begin();
    // A document's turn, in the order they lie on the screen. `still`: RmlUi saw no change in it. True: its picture
    // stands as it is, nothing is to be drawn; false: its draws come by add() until end()
    bool document(const void* document, bool still);
    void add(Batch&& batch);  // a draw outside any document: a picture of its own, never kept
    // `claimed`: RmlUi had seen no change in it and it was drawn all the same (its turn to be checked). True: its
    // picture came out another one - a change went unmarked
    bool end(bool claimed);
    // A geometry's or a texture's end: the pictures drawing it are not kept any more
    void geometryGone(uintptr_t geometry);
    void textureGone(uintptr_t texture);
    // The frame's pictures from the lowest up
    const std::vector<Picture*>& shown() const { return shown_; }
    size_t batches() const;  // of the frame's pictures together
    int kept() const { return kept_; }  // of the frame's pictures, the ones that stood

private:
    static constexpr uint64_t kKeepFrames = 600;  // one not shown for so many frames lets its memory go
    std::unordered_map<const void*, std::unique_ptr<Picture>> pictures_;
    std::vector<Picture*> shown_;
    Picture loose_;
    Picture* now_ = nullptr;
    std::vector<Batch> before_;  // the picture under way as it was
    bool compare_ = false;
    int kept_ = 0;
    uint64_t frame_ = 0;
};

}  // namespace uagfx::uaui
