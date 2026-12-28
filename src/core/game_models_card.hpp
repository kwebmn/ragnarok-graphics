#pragma once
#include <cstdint>
#include <unordered_map>
#include <vector>

#include "core/game_camera.hpp"
#include "core/game_models.hpp"
#include "core/model_census.hpp"

// 3.0.20-beta.11 (the owner's «делай все сразу»: the card's way in Direct3D 11 and 12): the game's still models in the
// card's form - five uint4 a face (model_vs: each corner's x y z in the world with its colour, the three corners'
// texture coordinates, the flags 1 two-sided / 2 its node mirrored), a node's faces by texture (the game's order kept
// within one, the faces of a texture the renderer does not know left out); the colours as the game makes them
// (modelcensus::expected) with the frame's factors; the frame's faces by texture for its draws
namespace uagfx::gamemodels {

constexpr uint32_t kCardFaceWords = 20;
// 3.0.20-beta.14 (stage 4): a face's number in the frame's batches - the card's face below 1 << 20, its moving node's
// place in the frame's moving list (from 1; 0 a still face, in the world) above: so many faces a map, moving nodes a
// frame at most (the card's way past them: the processor's)
constexpr uint32_t kCardSlotShift = 20, kCardMostFaces = 1u << kCardSlotShift,
                   kCardMostMoving = (1u << (32 - kCardSlotShift)) - 5;
// 3.0.28-beta.27 (a tree of the 3D view was four draws: its leaves, [view3d] dense_crowns' two turned copies and
// crown_volume's stood one): a still tree's copies in its own draw - a leaf face's place past the moving nodes' tells
// which copy it is (leaf_vs reads the turns there; core foliage::crownTurn, crownStood)
constexpr uint32_t kCardLeafTurned = (1u << (32 - kCardSlotShift)) - 3,  // + the copy, 0 or 1
                   kCardLeafStood = (1u << (32 - kCardSlotShift)) - 1;
// A run's leaf faces into `out` in the order the draws had: as they are (`bits` a moving node's place), then a still
// tree's copies. How many
uint32_t leafFaces(uint32_t first, uint32_t count, uint32_t bits, bool dense, bool volume, std::vector<uint32_t>& out);

// the frame's colouring: the game's way (lit or plain), its factors, alpha 0xFF; as a key (never 0)
modelcensus::Colouring colouringOf(const Frame& f);
uint64_t colouringKey(const Frame& f);

// 3.0.20-beta.12: a node's faces of one texture - the card's faces first.. first + count, their box in the world
struct CardRun {
    uint32_t texture = 0, first = 0, count = 0;
    float lo[3] = {0.0f, 0.0f, 0.0f}, hi[3] = {0.0f, 0.0f, 0.0f};
};

// the frame's faces by texture: the textures in the order first met, each one's face numbers; nodes found
// (3.0.20-beta.14: the moving ones of them), ids not
struct CardFrame {
    std::vector<uint32_t> textures;
    std::vector<std::vector<uint32_t>> faces;
    uint32_t nodes = 0, unknown = 0, moving = 0;
};

// 3.0.20-beta.40 (the audit of the leaves on the card): a box's place on the game's screen - its eight corners in the
// view (x, y, depth; corner k's bits its sides: 1 x, 2 y, 4 z), the part of it in front of the near plane, its twelve
// edges cut there: out x0, y0, x1, y1 in the game's pixels. False: all of it behind the eye. (Beta.33-39 gave a tree
// with a corner behind the eye neither its sway nor its crown's look - in the 3D view every tree one stands by.)
bool screenBoxOf(const float corners[8][3], const camera::Projection& p, float out[4]);

// 3.0.20-beta.37 (the owner's «6,7,8,9», 9 - the frame's work on more threads): a part of the frame's faces
// (CardStore::framePart: a run of its nodes, on any thread) with its own textures' places; the parts put together in
// their order are the frame's faces gathered at once (frameOf)
struct FramePart {
    CardFrame frame;
    std::unordered_map<uint32_t, uint32_t> at;
};
void joinParts(const std::vector<FramePart>& parts, size_t count, CardFrame& out);

class CardStore {
public:
    bool add(const Node& n);  // false: known already
    void clear();
    // every corner's colour with `how` (key: the frame's colouring, never 0); a node added later coloured at once
    void colour(const modelcensus::Colouring& how, uint64_t key);
    uint64_t colouredWith() const { return key_; }
    const std::vector<uint32_t>& words() const { return words_; }
    uint32_t faces() const { return uint32_t(words_.size() / kCardFaceWords); }
    size_t nodes() const { return nodes_.size(); }
    const Node* node(uint32_t id) const;  // 3.0.20-beta.13: a node kept (its leaves placed by the processor)
    // 3.0.20-beta.55: every node kept (the models' dump: what stands at a place from before)
    template <typename Each>
    void each(Each&& each) const {
        for (const auto& kept : nodes_) each(kept.second.node);
    }
    void frameOf(const std::vector<uint32_t>& ids, CardFrame& out) const;
    // 3.0.20-beta.14: the frame's moving nodes too - their faces with their places (kCardSlotShift), after the still
    void frameOf(const std::vector<uint32_t>& ids, const std::vector<uint32_t>& moving, CardFrame& out) const;
    // 3.0.20-beta.37: part k of `parts` of them - the still ones, then the moving, cut into runs in that order
    void framePart(const std::vector<uint32_t>& ids, const std::vector<uint32_t>& moving, size_t k, size_t parts,
                   FramePart& out) const;
    // 3.0.25-beta.29 (R-3GTWBA): the frame's nodes it has none of, as frameOf counts them (a still one not kept, a
    // moving one not kept or kept as still) - `most` at most
    void unknownOf(const std::vector<uint32_t>& ids, const std::vector<uint32_t>& moving, std::vector<uint32_t>& out,
                   size_t most) const;
    // 3.0.20-beta.12 (stage 3: our models in the torches' shadows and the water's reflections): the frame's nodes'
    // runs, and a run's corners appended as the casters' vertices - x y z, u v, the colour's bits as a float
    void runsOf(const std::vector<uint32_t>& ids, std::vector<CardRun>& out) const;
    // 3.0.20-beta.14: `toWorld` - a moving node's (its corners are its own space): into the world by it
    void cornersOf(const CardRun& r, std::vector<float>& out, const float* toWorld = nullptr) const;
    // 3.0.20-beta.14 (stage 4): a moving node's runs (frameOf leaves them out of the batches), whether a node moves
    const std::vector<CardRun>* runsOfNode(uint32_t id) const;
    bool moving(uint32_t id) const;

private:
    struct Kept {
        Node node;
        uint32_t first = 0;           // its first face
        std::vector<uint16_t> order;  // the node's faces in the card's order
        std::vector<CardRun> runs;
    };
    void colourOf(Kept& k);
    void into(const Kept& k, uint32_t slot, CardFrame& out, std::unordered_map<uint32_t, uint32_t>& at) const;
    std::unordered_map<uint32_t, Kept> nodes_;
    std::vector<uint32_t> words_;
    modelcensus::Colouring how_;
    uint64_t key_ = 0;
    mutable std::unordered_map<uint32_t, uint32_t> at_;  // frameOf's: a texture's place in the frame
};

}  // namespace uagfx::gamemodels
