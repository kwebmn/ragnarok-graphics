#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "core/gnd.hpp"
#include "core/parallel.hpp"
#include "core/rsm.hpp"
#include "core/rsw.hpp"
#include "core/terrain.hpp"

namespace uagfx::own_models {

// 3.0.29-beta.68: a map's light on its models, by its own files: the way to it (file places, up along -y), what is
// round everything and what falls on a face turned to it (red, green, blue), what its cells add (gnd::modelLight of
// the ground as its file has it). None of it: they are white
struct Light {
    float to[3] = {0.0f, -1.0f, 0.0f}, ambient[3] = {1.0f, 1.0f, 1.0f}, diffuse[3] = {0.0f, 0.0f, 0.0f};
    std::vector<uint32_t> cells;
};
Light lightOf(const rsw::World& world, std::vector<uint32_t> cells);

// 3.0.4-beta.14 (the user chose «Дома и деревья вдали»): the map's models - its .rsw's instances of its .rsm files -
// placed as the game places them (rsw::placeInMap) for the renderer to draw past the game's far plane, where the game
// cuts them off. In the file's places, as the own ground (terrain.hpp): chunks by the ground's squares of kChunk cells
// (an instance's place), each a batch a texture; a corner the faces share one vertex (each projected once a picture).
// 3.0.29-beta.67 (Direct3D 11, 1.01: Prontera's south gate and every second piece of its wall nearly black from the
// field): its normal is the game's (rsm::Face::out, turned with the model), and faces that look different ways there
// have a vertex each. Before, it was the mean of the faces' by the order of their corners: those of a mirrored model
// (57 thousand of the maps' 469, 370 of Prontera's 1647) go round the other way - its lit side taken for its dark one.
// 3.0.29-beta.68 (Direct3D 11, 1.01: Prontera's east gate from prt_fild06 a third as bright as the game's own): a
// vertex's colour is the game's, made by its rule in the light of the map the model stands on - before the factors of
// the moment (Learning)
// files[i]: instance i's model, null where none was read; textures: the names the batches index, filled in.
// 3.0.27-beta.58 (core/ground_steps): sides, when given, filled in - by the mesh's triangle, in its indices' order,
// from where the game shows it (gamemodels::shown): both sides, its front alone, or that of a mirrored model
enum Side : uint8_t { kBothSides, kFront, kFrontMirrored };
terrain::Mesh place(const std::vector<rsw::Model>& instances, const std::vector<const rsm::Model*>& files, int width,
                    int height, float zoom, std::vector<std::string>& textures,
                    std::vector<uint8_t>* sides = nullptr, const parallel::For& run = {}, const Light& light = {});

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
// colours - and tells that ours stand where the game's do. The rest in the colours they were placed in, the game's own
// by its rule (3.0.29-beta.68; before, a line through the colours noted: by how much each corner faces the map's light,
// though the game draws whatever stands in a map's outer half white), by the factors of the moment.
class Learning {
public:
    // a map's models and its neighbours' (place()); kept: the mesh and its middles outlive this
    void reset(const terrain::Mesh& models, const Middles& middles);
    // the factors the game draws its world in this moment (camera::groundFactors - the night, a map's own darkness:
    // 0.72 in Comodo), red, green, blue; where they moved nothing learnt before stands
    void setFactors(const float rgb[3]);
    // a triangle of the game's models: its corners in the file's places, their colours and the factors these were made
    // in (3.0.29-beta.69: the game draws its models before its ground, where setFactors gets a picture's - a map's
    // first ones were held against ours in the darkness of the map before); true: one of ours
    bool note(const float corners[3][3], const uint32_t colours[3], const float factors[3]);
    uint32_t colourOf(uint32_t vertex) const;  // a vertex of the models: learnt, else by the rule
    size_t seen() const { return seen_; }       // the game's triangles noted
    size_t matched() const { return matched_; }  // those that are ours
    size_t fresh() const { return fresh_; }  // 3.0.28-beta.20: of them the vertices that had none before
    size_t changes() const { return changes_; }  // 3.0.4-beta.20: the vertices' colours learnt anew so far
    // the rule against the game's own colours, each vertex as it is learnt: how many, their mean difference (of 255,
    // the channels' mean), how many a channel of which is more than kApart off
    struct Ruled {
        size_t corners = 0, apart = 0;
        double sum = 0.0;
        double mean() const { return corners ? sum / double(corners) : 0.0; }
    };
    static constexpr int kApart = 8;
    const Ruled& ruled() const { return ruled_; }

private:
    // the one of ours where a triangle of the game's lies, mine[k]: which of its corners is the game's k; null: none
    const Middles::Triangle* oursAt(const float corners[3][3], int mine[3]) const;
    uint32_t byRule(uint32_t vertex) const;
    void against(uint32_t vertex, uint32_t colour);  // into ruled_
    const terrain::Mesh* mesh_ = nullptr;
    const Middles* middles_ = nullptr;
    float factors_[3] = {1, 1, 1};
    std::vector<uint32_t> learnt_;  // each vertex's colour from the game, 0 none
    size_t seen_ = 0, matched_ = 0, changes_ = 0, fresh_ = 0;
    Ruled ruled_;
};

}  // namespace uagfx::own_models
