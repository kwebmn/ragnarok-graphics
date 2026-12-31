#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "core/parallel.hpp"
#include "core/rsm.hpp"
#include "core/rsw.hpp"
#include "core/terrain.hpp"

namespace uagfx::own_models {

// 3.0.4-beta.14 (the user chose «Дома и деревья вдали»): the map's models - its .rsw's instances of its .rsm files -
// placed as the game places them (rsw::placeInMap) for the renderer to draw past the game's far plane, where the game
// cuts them off. In the file's places, as the own ground (terrain.hpp): chunks by the ground's squares of kChunk cells
// (an instance's place), each a batch a texture; a corner the faces share one vertex (each projected once a picture),
// its normal their mean, its colour white (the renderer's).
// files[i]: instance i's model, null where none was read; textures: the names the batches index, filled in.
// 3.0.27-beta.58 (core/ground_steps): sides, when given, filled in - by the mesh's triangle, in its indices' order,
// from where the game shows it (gamemodels::shown): both sides, its front alone, or that of a mirrored model
enum Side : uint8_t { kBothSides, kFront, kFrontMirrored };
terrain::Mesh place(const std::vector<rsw::Model>& instances, const std::vector<const rsm::Model*>& files, int width,
                    int height, float zoom, std::vector<std::string>& textures,
                    std::vector<uint8_t>* sides = nullptr, const parallel::For& run = {});

// 3.0.4-beta.33 (R-5ZC9JX, a minute still in prontera: «noted 360600, 0 (0 %) where ours lie»): the game's model
// triangles noted a picture - at most kMostNoted, in turn: the next picture's from where this one's stopped, from the
// first again once this one reached the game's last (noted fewer). The same first ones every picture had the learning
// learn nothing while the camera stood, none of them ours
constexpr uint32_t kMostNoted = 600;
// 3.0.28-beta.17: once a whole turn learnt next to nothing (one colour of 64 noted at most) so many a picture; the full
// number again as soon as something new comes by. All 600 for ever were 3-4 % of the renderer's thread in the towns
constexpr uint32_t kQuietNoted = 75;
inline uint32_t nextNotedFrom(uint32_t from, uint32_t noted, uint32_t limit = kMostNoted) {
    return noted < limit ? 0u : from + noted;
}
// 3.0.4-beta.34 (R-37HNEB: beta.33's turn never moved): the turn over the pictures - the renderer starts a picture at
// the present and again at the game's clear right after it; one that saw none of the game's model triangles leaves
// the turn as it was. rounds and most for the log: how often all were noted, the most a picture held
struct NotingTurn {
    uint32_t from = 0, noted = 0, passed = 0;  // this picture's first to note; noted; gone by, noted or not
    uint32_t rounds = 0, most = 0;
    uint32_t limit = kMostNoted;  // 3.0.28-beta.17: this picture's; the turn's noted so far, the changes at its first
    size_t turnNoted = 0, turnChanges = 0, turnFresh = 0;
    double usual = -1.0;  // 3.0.28-beta.20: the last turn's changes a triangle noted; below 0: none yet
    // changes, fresh: the learning's so far (Learning::changes, fresh). 3.0.28-beta.20 (Prontera, 28.12: never quiet):
    // where several of the game's triangles share a vertex of ours each in its own colour, they change it for ever - a
    // turn with nothing new to it and no more changes than the turn before is learnt too
    void next(size_t changes, size_t fresh) {
        if (!passed) return;
        most = passed > most ? passed : most;
        from = nextNotedFrom(from, noted, limit);
        turnNoted += noted;
        const double learnt = double(changes - turnChanges), news = double(fresh - turnFresh);
        const double few = double(turnNoted) / 64.0;
        if (!from) {
            ++rounds;
            const double rate = turnNoted ? learnt / double(turnNoted) : 0.0;
            const bool same = usual >= 0.0 && news <= few && rate <= 1.25 * usual && rate >= 0.8 * usual;
            limit = learnt <= few || same ? kQuietNoted : kMostNoted;
            usual = rate;
            turnNoted = 0, turnChanges = changes, turnFresh = fresh;
        } else if (news > kQuietNoted || learnt > kQuietNoted + 2.0 * std::max(usual, 0.0) * double(turnNoted)) {
            limit = kMostNoted;
        }
        noted = passed = 0;
    }
};

// 3.0.24-beta.77 (the owner: «делать» - the far models kept on the card, their colours sent there): a leaf vertex's
// shade (trees::shadeAt's tint, 0-2) packed - 10 bits a channel by 512, the top bit set (0: no shade) -, and a colour
// shaded by it as drawOwnModels shades its leaves: each channel times the tint, kept to 255, rounded; the alpha kept
uint32_t packShade(const float tint[3]);
uint32_t shaded(uint32_t colour, uint32_t shade);

// 3.0.27-beta.73 (F176): a map's model triangles by their middles (quarter units), for Learning to find the game's
// among them - a power of two of places, half of them free at the least, the next one tried where another's middle is.
// Made by the maps' reader: a std::unordered_map of them, one for each new map, took the renderer's thread 24-41 ms
// (51 and 82 ms with the rest of the new world taken over, TestHD 26.12)
class Middles {
public:
    struct Triangle {
        uint32_t v[3];  // the mesh's vertices
    };
    Middles() = default;  // of no triangles
    explicit Middles(const terrain::Mesh& models);
    const Triangle* at(int x, int y, int z) const;  // the first of the mesh's with its middle there; null: none

private:
    static constexpr uint32_t kFree = 0xFFFFFFFFu;
    size_t placeOf(uint64_t key) const;  // its own, or the free one it would take
    std::vector<Triangle> triangles_;
    std::vector<uint64_t> keys_ = std::vector<uint64_t>(2);
    std::vector<uint32_t> taken_ = std::vector<uint32_t>(2, kFree);  // by a triangle of the above
    int shift_ = 63;  // 64 less the power
};

// The game's colours of its models, learnt from its own draws of them near (the own ground's way, own_ground::Shading):
// a triangle of the game's where one of ours lies (its middle, then each corner within 0.3) gives our corners its
// colours - and tells that ours stand where the game's do; the rest lit as the game lights those it drew, a line
// through their colours by how much they face the map's light (each channel a + b max(0, n.L), the faces' side by
// the better fit).
class Learning {
public:
    // a map's own models (place()), the way to its light (file places, up along -y) and its light by its file (red,
    // green, blue): what is round everything, what falls on a face turned to it - a model's colour until the game has
    // drawn one of its own there (3.0.27-beta.69: all white before); kept: the mesh and its middles outlive this
    void reset(const terrain::Mesh& models, const Middles& middles, const float toLight[3], const float ambient[3],
               const float diffuse[3]);
    // a triangle of the game's models: its corners in the file's places and their colours; true: one of ours
    bool note(const float corners[3][3], const uint32_t colours[3]);
    void fit();  // the line through the colours noted so far
    uint32_t colourOf(uint32_t vertex) const;  // a vertex of the models: learnt, else lit by the line
    size_t seen() const { return seen_; }       // the game's triangles noted
    size_t matched() const { return matched_; }  // those that are ours
    size_t fresh() const { return fresh_; }  // 3.0.28-beta.20: of them the vertices that had none before
    size_t changes() const { return changes_; }  // 3.0.4-beta.20: the vertices' colours learnt anew so far

private:
    const terrain::Mesh* mesh_ = nullptr;
    const Middles* middles_ = nullptr;
    float toLight_[3] = {0, -1, 0};
    std::vector<uint32_t> learnt_;  // each vertex's colour from the game, 0 none
    double sums_[2][4][5] = {};                       // by side, channel: n, sx, sxx, sc, sxc
    float a_[4] = {255, 255, 255, 255}, b_[4] = {0, 0, 0, 0};
    float side_ = 1.0f;
    size_t seen_ = 0, matched_ = 0, changes_ = 0, fresh_ = 0;
};

}  // namespace uagfx::own_models
