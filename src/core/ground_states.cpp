#include "core/ground_states.hpp"

#include "core/terrain.hpp"

namespace uagfx::own_ground {

DrawSetup stateOf(const DrawSetup& like, uint8_t layer, bool keyed, Edges edges, int seamsView, uint8_t behind) {
    DrawSetup s = like;
    s.cull = d3d7::CULL_NONE;                 // the axes may turn the cells over
    s.stage[0].mipFilter = d3d7::TFP_LINEAR;  // its pictures have their mipmaps: no shimmer far off
    s.stage[1].mipFilter = d3d7::TFP_NONE;    // the lightmaps' one level
    if (edges != Edges::Game)
        s.stage[0].addressU = s.stage[0].addressV =
            uint8_t(edges == Edges::Repeat ? d3d7::TADDRESS_WRAP : d3d7::TADDRESS_CLAMP);
    if (layer == terrain::kShell) s.cull = behind;
    if (layer == terrain::kGround || layer == terrain::kShell) {
        // 3.0.9-beta.3 (R-6JBVTG: magenta strips along Izlude's bridge and wall): a texture with the game's see-through
        // magenta (keyed away when read, OwnGround::Picture::keyed) - its clear texels cut, as the game's colour key
        // drops them
        if (keyed) {
            s.colorKey = true;
            s.alphaTest = true;
            s.alphaFunc = d3d7::CMP_GREATEREQUAL;
            s.alphaRef = 0x80;
        }
        return s;
    }
    // over the ground: the strips (as the seams', applySeams), the land's soft pictures (at its very depth)
    s.blend = true;
    s.srcBlend = d3d7::BLEND_SRCALPHA;
    s.dstBlend = d3d7::BLEND_INVSRCALPHA;
    s.zWrite = false;
    s.zFunc = d3d7::CMP_LESSEQUAL;
    s.alphaTest = false;
    if (!terrain::soft(layer)) {
        if (seamsView == 2) s.zFunc = d3d7::CMP_ALWAYS;
        return s;  // their alpha the noise's (shade() bit 31)
    }
    s.stage[0].alphaOp = d3d7::TOP_MODULATE;
    s.stage[0].alphaArg1 = d3d7::TA_TEXTURE;
    s.stage[0].alphaArg2 = d3d7::TA_DIFFUSE;
    s.stage[1].alphaOp = d3d7::TOP_DISABLE;  // the lightmaps' alpha is their light: the alpha so far as it is
    return s;
}

uint8_t behindOf(const View& view, const map::Axes& axes) {
    const float* r = view.r;
    const float turned = r[0] * (r[4] * r[8] - r[5] * r[7]) - r[1] * (r[3] * r[8] - r[5] * r[6]) +
                         r[2] * (r[3] * r[7] - r[4] * r[6]);
    return uint8_t(turned * float(axes.x) * float(axes.y) * float(axes.z) < 0.0f ? d3d7::CULL_CCW : d3d7::CULL_CW);
}

DrawSetup modelStateOf(const DrawSetup& ground) {
    DrawSetup s = ground;
    s.zEnable = s.zWrite = true;
    s.zFunc = d3d7::CMP_LESSEQUAL;
    s.cull = d3d7::CULL_NONE;
    s.blend = false;
    s.srcBlend = d3d7::BLEND_ONE;
    s.dstBlend = d3d7::BLEND_ZERO;
    s.colorKey = true;
    s.alphaTest = true;
    s.alphaFunc = d3d7::CMP_GREATEREQUAL;
    s.alphaRef = 0xCF;
    StageSetup& a = s.stage[0];
    a.colorOp = a.alphaOp = d3d7::TOP_MODULATE;
    a.colorArg1 = a.alphaArg1 = d3d7::TA_TEXTURE;
    a.colorArg2 = a.alphaArg2 = d3d7::TA_DIFFUSE;
    a.texCoord = 0;
    s.stage[1] = StageSetup{};
    return s;
}

}  // namespace uagfx::own_ground
