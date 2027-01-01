#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace uagfx::rsm {

// 2.0, the new trees: a map model's .rsm file - what the forest needs of it: its textures and, for each, the box its
// faces fill once the model stands on the ground as the game places it (its middle over the map object's place, its
// bottom at the place's height; up along -y). Nodes, their matrices, offsets, turns and scales applied; the
// animation's keys left out (trees have none).
struct Part {
    std::string texture;  // "나무잡초꽃\newtree_01.bmp" (as the file names it, cp949 bytes)
    float lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0};
    int faces = 0;
};

// 3.0.4-beta.14 (the user chose «Дома и деревья вдали»): a face whole as the model stands (the parts' frame): its
// corners' places and texture coordinates, its texture (Model::textures), drawn from both sides or its front alone
// 3.0.29-beta.67: and each corner's way out of the model, by which the game lights it - worked out as uaRO.exe does
// (FUN_00408700): a face's own, or (the file's shading 2) the mean of those of its smoothing group at that vertex of
// its node, then turned with the node as its vertices are (of no length to count on)
struct Face {
    float pos[3][3] = {};
    float uv[3][2] = {};
    float out[3][3] = {};
    int texture = -1;
    bool twoSided = false;
};

struct Model {
    int version = 0;
    std::vector<Part> parts;  // one a texture that has faces
    float lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0};  // the whole
    std::vector<std::string> textures;  // 3.0.4-beta.14: the file's, as it names them
    std::vector<Face> faces;
    bool lit = true;  // 3.0.29-beta.67: by the map's light; not (the file's shading 0): white for the game, every side
};

// false (and why) when it is not a model file or is cut short.
bool parse(const uint8_t* data, size_t size, Model& out, std::string& error);

}  // namespace uagfx::rsm
