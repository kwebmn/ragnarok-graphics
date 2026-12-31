#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstring>

#include "core/ai_copy_blend.hpp"
#include "core/ai/kinds.hpp"
#include "core/d3d7.hpp"
#include "core/daylight.hpp"
#include "core/effect_exe.hpp"
#include "core/effect_light.hpp"
#include "core/portal.hpp"
#include "core/foliage.hpp"
#include "core/game_camera.hpp"
#include "core/light_mode.hpp"
#include "core/ground_way.hpp"
#include "core/scale.hpp"
#include "core/twin_grid.hpp"
#include "core/quad_batch.hpp"
#include "core/water.hpp"
#include "win/gpu/ai_textures.hpp"
#include "core/cast_look.hpp"
#include "core/mage_looks.hpp"
#include "core/view3d.hpp"
#include "win/gpu/draw_constants.hpp"
#include "win/gpu/impl.hpp"
#include "win/log.hpp"

namespace uagfx::gpu {

void Renderer::Impl::prepareGeometry(const FrameRecord& rec) {
    geometryList = listSerial;
    vertexBase = 0;
    indexBase = 0;
    indexBytes = 0;
    vertexCpu = nullptr;
    vertexCpuBytes = 0;
    const std::vector<uint8_t>& v = rec.vertexBytes();
    if (!v.empty()) {
        const Upload u = allocUpload(v.size(), 16);
        if (!u.cpu) return;  // no memory for this record's vertices: its draws are skipped (vertexBase 0)
        std::memcpy(u.cpu, v.data(), v.size());
        vertexBase = u.gpu;
        vertexCpu = static_cast<uint8_t*>(u.cpu);  // 3.0.24-beta.86: dropBand's
        vertexCpuBytes = v.size();
    }
    const std::vector<uint16_t>& i = rec.indices();
    if (!i.empty()) {
        const Upload u = allocUpload(i.size() * sizeof(uint16_t), 4);
        if (!u.cpu) {
            vertexBase = 0;
            return;
        }
        indexBytes = UINT(i.size() * sizeof(uint16_t));
        std::memcpy(u.cpu, i.data(), indexBytes);
        indexBase = u.gpu;
    }
}

void Renderer::Impl::keepGeometry(const FrameRecord& rec) {
    gameGeometry = {};
    if (!vertexBase || geometryList != listSerial) return;
    gameGeometry.list = listSerial;
    gameGeometry.record = &rec;
    gameGeometry.vertices = vertexBase;
    gameGeometry.indices = indexBase;
    gameGeometry.indexBytes = indexBytes;
    gameGeometry.mapped = vertexCpu;
    gameGeometry.vertexBytes = vertexCpuBytes;
}

bool Renderer::Impl::takeGeometry(const FrameRecord& rec) {
    const geometry::Kept& k = gameGeometry;
    if (!k.holds(listSerial, &rec, rec.vertexBytes().size(), rec.indices().size() * sizeof(uint16_t))) return false;
    geometryList = listSerial;
    vertexBase = k.vertices;
    indexBase = k.indices;
    indexBytes = k.indexBytes;
    vertexCpu = k.mapped;
    vertexCpuBytes = k.vertexBytes;
    geometrySpared += k.vertexBytes + k.indexBytes;
    if (!geometryTold && ++geometryAgain == 5000) {
        geometryTold = true;
        LOG_INFO("speed: the game's vertices taken where they went up after our own passes - 5000 whole copies "
                 "spared, %.1f KB each", double(geometrySpared) / 5000.0 / 1024.0);
    }
    return true;
}

namespace {
// 3.0.27-beta.71: the game's world by its kinds - its ground, its models, the sorted list after them: the parts of a
// frame in the log, and the last passes told of a card that hung
const char* worldSpan(uint32_t fvf, const DrawSetup& s) {
    if (s.blend || !s.zWrite) return "the game's water, sprites and effects";
    return fvf == d3d7::FVF_TL2 ? "the game's ground" : "the game's models";
}
}  // namespace

void Renderer::Impl::draw(const FrameRecord& rec, const DrawCmd& d) {
    // 3.0.27-beta.44: a draw of no corners of the interface's - its place in the photo mode's picture
    // (FrameRecord::dropInterface): all that waits for the interface's first draw goes at it, then nothing of its own
    const bool place = d.vertexCount == 0 && rec.states()[d.state].ui;
    if ((d.vertexCount == 0 && !place) || !vertexBase) return;
    if (d.primitive != d3d7::PT_TRIANGLELIST && d.primitive != d3d7::PT_TRIANGLESTRIP) {
        static bool logged = false;  // the client only draws lists and strips (states.md §4)
        if (!logged) LOG_INFO("primitive type %u not drawn", static_cast<unsigned>(d.primitive));
        logged = true;
        return;
    }
    if (!windowsAsked.empty()) makeWindowPictures();  // 3.0.29-beta.36
    const DrawSetup& s = rec.states()[d.state];
    const char* const span = seamPass  ? "ground seams' strips"
                             : ownPass ? "the own ground"
                             : s.ui    ? "the game's interface"
                                       : worldSpan(d.fvf, s);
    crumb(span);
    // 1.9: the driver's own draws (no hooks, nothing noted); 3.0.4-beta.10 the own ground's
    const bool inner = seamPass || darknessPass || ownPass || silhouettePass || stampPass;
    if (!inner) ++frameDraws, frameUiDraws += s.ui ? 1u : 0u;  // 3.0.24-beta.65: for tellWorldAlone
    // 3.0.20-beta.59 (R-4Q8PHP «просматриваются порталы через стены»): in a house the game's blended draws that
    // stand in another room than the player's - not drawn
    if (!inner && !s.ui && s.blend && inAnotherRoom(rec, d)) return;
    // 3.0.16-beta.25: [effects] body_stamp - a character's sprite gathered for the depth; the gathered ones put down
    // before anything else is drawn
    // 3.0.20-beta.24 (R-UAEQ32, R-59XPGD «текстура підрізається»): in the 3D view without it the characters' sprites
    // and wings gathered all the world long, put down at its end (finishWorld, the interface's first draw) - the 3D
    // sky goes where nothing has a depth and went over their parts against it; what is drawn after them stays over
    const bool skyStamps = !effects.bodyStamp && sky3dPs && camera::wideView();
    if (!inner && effects.bodyStamp && !s.ui) {
        if (stampable(rec, d, s)) noteStamp(rec, d, s);
        else if (!stampRec.draws().empty() && !applyStamps()) return;
    } else if (!inner && skyStamps && !s.ui) {
        if (stampable(rec, d, s)) noteStamp(rec, d, s);
    } else if (!inner && !stampRec.draws().empty() && !applyStamps()) {
        return;
    }
    // 2.6.18: blindness's darkness waits for the world's effects (applyDarkness)
    if (!inner && !s.ui && d.effect == uint8_t(effect_exe::Kind::Darkness) && !darknessLaid) {
        noteDarkness(rec, d, s);
        return;
    }
    if (s.zEnable && s.zWrite) sceneDepthFresh = false;  // 0.39.2: the depth's copy is out of date
    // Stage 4: with several samples an alpha test that keeps the brighter alpha (the client's 0xCF on leaves and
    // fences, no blending) becomes coverage - a soft edge instead of a step. World textures get anisotropy.
    const bool coverage = alphaToCoverage && samples > 1 && s.alphaTest && !s.blend &&
                          (s.alphaFunc == d3d7::CMP_GREATER || s.alphaFunc == d3d7::CMP_GREATEREQUAL);
    const int aniso = s.ui ? 0 : anisotropy;
    // Part 3 (DLSS): the world into its own target with the frame's jitter, the interface into the layer.
    const bool toWorld = upscale && !s.ui;
    const bool toLayer = upscale && s.ui;
    if (upscale) startFrame();
    // 0.23: the game's torch layers - its glow not drawn, its flame noted - are drawn anew once the world is.
    if (!s.ui && torchWanted() && !torchDone && d.vertexCount == 4 && !objectTextures.empty() && takeTorch(rec, d))
        return;
    // 2.6.12: the torches' pass off, the game's flames (drawn as it has them) still show the embers where the fires
    // are
    if (!s.ui && !torchWanted() && crittersNeedFire() && d.vertexCount == 4 && !objectTextures.empty())
        noteCritterFlame(rec, d);
    // 0.28: a firefly the game draws (effect 45, known by the driver) - drawn anew with the torches.
    if (!s.ui && d.effect == uint8_t(effect_exe::Kind::Firefly) && fireflyWanted() && !torchDone &&
        takeFirefly(rec, d))
        return;
    // 0.18, the glow: from the first draw of the world that adds light on, the world's draws write into the glow
    // target too - what adds light adds it there, what covers it takes it away. Once the world is drawn, its glow
    // goes onto the picture before the interface (under DLSS onto the upscaled world, composite()).
    // 0.20, soft shadows: once the frame's ground (two UV sets) is drawn, at the world's first blended draw - the
    // characters' list comes first of those - or at the interface, the shadows go onto what is drawn so far: the
    // map and its models, before the characters and the effects.
    if (!s.ui && d.fvf == d3d7::FVF_TL2) groundSeen();
    // 3.0.19-beta.22 (R-8HBYXU): not in the 3D view over the own ground - its seams, hills and grass's cells are for
    // the game's ground, left out then, and the grass is off there; from the eyes the game draws its ground to 1500
    if (!seamPass && !ownPass && !s.ui && d.fvf == d3d7::FVF_TL2 && s.zWrite &&
        (seamsWanted() || hillsWanted() || grassCellsWanted()) &&
        !(ownState.decided && ownState.frame && !ownState.wallsOnly && !ownState.nearOnly &&
          camera::wideView())) {  // .23-beta.6 walls; .24-beta.62 the near ring alone
        CpuTime t(cpuPartTicks[kCpuGroundNotes]);
        noteGround(rec, d);  // 1.9; 1.15 the smooth hills of the next frame; 2.2.1 the grass's ground
    }
    // 1.16: an opaque draw of the world into the next frame's mirror (2.2: the sun's map is gone)
    // 3.0.20-beta.37: noted, worked out with the frame's others on its threads (flushCasters - its time there)
    if (!inner && !s.ui && !s.blend && s.zEnable && s.zWrite && (mirrorCollecting() || shadowCollecting()))
        noteCaster(rec, d, s);  // 3.0.16-beta.16: the torches' shadows too
    // 3.0.16-beta.18: a character's sprite - the torches' shadows of it
    if (!inner && !s.ui && s.blend && d.vertexCount == 4 && d.texture[0] && shadowCollecting()) noteStanding(rec, d);
    // 3.0.4-beta.10: the own ground in place of the game's (own_ground.cpp) - the game's ground draws noted, not drawn,
    // once its pictures are up; drawn itself at the world's first blended draw after them, or at the interface
    if (!inner && !s.ui && d.fvf == d3d7::FVF_TL2 && s.zWrite && ownAnyWanted()) {
        if (!ownState.decided) {
            ownState.decided = true;
            ownState.frame = prepareOwnGround();
        }
        if (ownState.frame) {  // 3.0.20-beta.38: noted, worked out on the frame's threads (flushOwnNotes: its time)
            noteOwnGround(rec, d);
            // 3.0.23-beta.6: the room walls alone - the game's ground noted (the walls' colours) and drawn as ever
            if (!ownState.wallsOnly && !ownState.nearOnly) return;  // 3.0.24-beta.62: the ring alone likewise
        }
    }
    // 3.0.4-beta.16 (R-35N5QN «когда отматываю до этого места становится темное»): the camera far out, all of the
    // game's world past its far plane - no ground of the game's to note, the own ground drawn all the same
    if (!inner && !ownState.decided && (s.ui || s.blend) && ownAnyWanted()) {
        ownState.decided = true;
        ownState.frame = prepareOwnGround();
    }
    if (!inner && ownState.frame && !ownState.drawn && (s.ui || s.blend)) {
        CpuTime t(cpuPartTicks[kCpuOwnGround]);
        if (!drawOwnGround()) return;
    }
    // 3.0.20-beta.9 (the owner's «делай все сразу»): the game's still models by us where no own ground is drawn this
    // picture - the view from above with «Своя земля» off, or its pictures not up yet
    if (!inner && (!ownState.frame || ownState.wallsOnly || ownState.nearOnly) && !gameAloneDrawn &&
        (s.ui || s.blend)) {  // .23-b6; .24-b62
        CpuTime t(cpuPartTicks[kCpuGameModels]);
        if (!drawGameModelsAlone()) return;
    }
    // 3.0.27-beta.72 (core/small_world): the ground and the houses drawn smaller go into the picture here - the passes
    // over them, the characters, the effects and the interface at its own pixels
    if (!inner && (s.ui || s.blend) && !liftSmallWorld()) return;
    // 3.0.24-beta.66 (the full check 29.11, the laptop at gef_fild07 341,181: the 3D view high over the map's east edge
    // looking out - black; .65's line: 438 draws, none of the game's ground, the own ground's ring drawn, no sky):
    // none of the game's map in sight, and its ground was the one sign of a world - the sky and the haze never came,
    // the ring stood in the map's fog (black there). A 3D picture with the camera known and the own ground or its
    // ring drawn is a world: its passes go as on a picture with the game's ground. 3.0.27-beta.43: known at its first
    // blended draw already - the passes go before the water
    if (!inner && (s.ui || s.blend) && !groundDrawn && ownState.drawn && camera::wideView() && viewToWorldValid) {
        groundSeen();
        if (worldAloneSkyMap != mapName) {
            worldAloneSkyMap = mapName;
            LOG_INFO("3D view: %s - none of the game's ground in sight; the sky and the world's passes over ours",
                     mapName.c_str());
        }
    }
    // 3.0.27-beta.43 (TestHD 22.12, gef_fild13's lake with the character hidden: dark slivers on the water): the
    // passes over the world's opaque draws at its first blended one, before the own water - with no character drawn
    // that one is the sorted list's first, the water went first and the bed's sun shadows and corner shading lay over
    // it. At the interface with the own water still to come (no blended draw of the world's at all) likewise
    const bool waterToCome = ownState.frame && !ownState.wallsOnly && !ownState.waterDrawn;
    if (!inner && (s.ui ? waterToCome : s.blend) && !applyUnderBlended()) return;
    // 3.0.4-beta.20: the own water past the far plane, after the characters (the modern water's copy of the world taken
    // there, as before). 3.0.4-beta.24 (R-PTAMG4 «на корабле видна полоса»): at the start of the game's sorted list -
    // its water and its models' keyed faces back to front, depth not written (uaRO.exe 0x40e4d0) -, not at its first
    // water quad: the faces before that one lay under the far water (a band of water over the ship's deck). The list's
    // first water quad read ahead in the record for its picture, state, colour and waves; or at the interface
    if (!inner && ownState.frame && !ownState.wallsOnly && !ownState.waterDrawn && !s.ui && s.blend && !s.zWrite) {
        CpuTime t(cpuPartTicks[kCpuOwnWater]);
        noteOwnWaterAhead(rec, size_t(&d - rec.draws().data()));
        if (vesselsDue() && !drawVessels()) return;  // 3.0.24-beta.131: before the water, which lies over their hulls
        if (!drawOwnWater()) return;
    }
    if (!inner && ownState.frame && !ownState.wallsOnly && !ownState.waterDrawn && s.ui) {
        CpuTime t(cpuPartTicks[kCpuOwnWater]);
        if (vesselsDue() && !drawVessels()) return;  // 3.0.24-beta.131
        if (!drawOwnWater()) return;
    }
    // 3.0.20-beta.9: the game's model state of the picture from its first model draw (ours drawn in it, own ground or
    // not), and the fog of its world draws (for ours without the own ground)
    if (!inner && !s.ui && s.zWrite && !s.blend && d.effect == 0) {
        if (d.fvf == d3d7::FVF_TL1 && !gameLikeTaken) {
            if (!ownState.modelLikeKnown && ownState.likeKnown) tellModelState(rec.states()[d.state]);  // .27-beta.69
            ownState.modelLike = rec.states()[d.state];
            ownState.modelLikeKnown = gameLikeTaken = true;
        }
        if (d.fvf == d3d7::FVF_TL1 || d.fvf == d3d7::FVF_TL2) noteGameFog(rec, d);
    }
    // 3.0.4-beta.14: a draw of the game's own models near - the far models' colours and state learnt from it. Not by
    // this picture's choice (ownState.frame): the game draws its models before its ground
    if (!inner && ownState.serial && ownGroundWanted() && effects.ownFarModels && !s.ui && d.fvf == d3d7::FVF_TL1 &&
        s.zWrite && !s.blend && d.effect == 0) {
        CpuTime t(cpuPartTicks[kCpuOwnModelNotes]);
        noteOwnModels(rec, d);
    }
    // 0.32: the characters' shadows likewise - from this draw on the frame's characters stand on the ground - and
    // the game's round ones are in them.
    if (!inner && !s.ui && s.blend && actorShadowsDue()) {
        CpuTime t(cpuPartTicks[kCpuActorShadows]);
        if (!applyActorShadows(rec, size_t(&d - rec.draws().data()))) return;
    }
    // 3.0.25-beta.13 ([effects] season_breath): the players' mouths from the same draw on, once a frame
    if (!inner && !s.ui && s.blend && breathDue()) noteBreath(rec, size_t(&d - rec.draws().data()));
    // 3.0.25-beta.42 ([effects] footprints_by_gait): the round shadows' gaits likewise, before the first one's foot
    if (!inner && !s.ui && s.blend && gaitsDue()) noteGaits(rec, size_t(&d - rec.draws().data()));
    if (!s.ui && d.effect == uint8_t(effect_exe::Kind::Shadow) && feetWanted()) noteFoot(rec, d);  // 0.94
    if (!s.ui && actorShadowsDrawn && d.effect == uint8_t(effect_exe::Kind::Shadow)) return;
    // 2.7.40: the game's own snow where ours falls - one snow, not two (weather::hidesGameEffect)
    if (!s.ui && weather::hidesGameEffect(mapWeather, mapWeatherWanted(), d.effectId)) {
        static bool told = false;
        if (!told) LOG_INFO("weather: the game's own snow not drawn - ours falls over %s", mapName.c_str());
        told = true;
        return;
    }
    // 2.7.54: a draw of a map warp - its rings, floor or sparks (portal::partOf) - shaded anew where the game draws it:
    // the new portal (2.7.48-2.7.52 drew one of the driver's own over its place, the game's left out: two portals, or
    // one off its place); the light round it by its floor's middle (notePortal). 2.7.55: its rings and floor only
    const portal::Part warp = !s.ui && d.effect == uint8_t(effect_exe::Kind::Portal)
                                  ? portal::partOf(int(d.effectId), s.blend, s.srcBlend, s.dstBlend, d.vertexCount)
                                  : portal::Part::None;
    const bool warpDrawn = portal::reshaded(warp) && newPortalWanted();
    if (warpDrawn && warpsToldMap != mapName) {  // once a map, for the reports
        warpsToldMap = mapName;
        LOG_INFO("portals: the warps shaded anew on %s - their rings' light spikes and floor at full resolution",
                 mapName.c_str());
    }
    // 0.21: the world done - at the interface - its colours, then its glow.
    if (s.ui && !upscale && !finishWorld()) return;
    if (s.ui && !upscale && glowDrawn && !addGlowToTarget()) return;
    if (place) return;
    const bool adds = !s.ui && s.blend && s.dstBlend == d3d7::BLEND_ONE;
    if (adds && !glowActive && glowWanted()) startGlow();
    // 2.7.38 (the tester, Magnus by day in Comodo: «все умения, и даже когда кастуется что-то, какие-то очень
    // яркие»): a skill's added light laid over softly, the target's colour its factor (effect_exe::softAdd) - half a
    // Magnus added to Comodo's sand (0.75) burnt it white, as the game's whole one does with Pause
    const bool softAdd = effect_exe::softAdd(effects.skillsSoft, adds, d.effect, s.srcBlend);
    DrawSetup laid = s;
    if (softAdd) laid.srcBlend = d3d7::BLEND_INVDESTCOLOR;
    // 3.0.26-beta.19 (the owner 14.12: «у снайпера под асумтио на картах со снегом не видно асумтио»; [effects]
    // season_halo, core aicopy::tintOnSnow): an actor's frame added as light - Assumptio's glow - where the winter's
    // snow lies is laid over in gold (alphaTest bit 30 below; 3.0.26-beta.22 alone light blue): white light added to
    // the white snow is not seen
    bool tintHalo = false;
    if (adds && effects.seasonHalo && d.texture[0]) {
        const auto ht = textures.find(d.texture[0]);
        if (ht != textures.end() && !ht->second.spriteCells.empty()) {
            const uint8_t source = spriteSourceOf(ht->second.spriteCells, ht->second.width, ht->second.height,
                                                  rec.vertexBytes(), d.vertexOffset, FrameRecord::stride(d.fvf),
                                                  d.vertexCount);
            tintHalo = aicopy::tintOnSnow(true, snowGroundShown(), source, s.ui, s.blend, s.dstBlend);
        }
    }
    if (tintHalo) {
        laid.srcBlend = d3d7::BLEND_SRCALPHA;
        laid.dstBlend = d3d7::BLEND_INVSRCALPHA;
        if (haloToldMap != mapName) {
            haloToldMap = mapName;
            LOG_INFO("Assumptio: an actor's frame added as light over the winter's snow - laid over in gold (%s, "
                     "Direct3D 12)", mapName.c_str());
        }
    }
    if (!inner && (holeFlags & 2) && d.texture[0]) {  // 3.0.13-beta.30: [effects] silhouette
        const auto st = textures.find(d.texture[0]);
        const bool spriteTexture = st != textures.end() && !st->second.spriteCells.empty();
        const bool mine = ownSprite(rec, d, s, hole, spriteTexture);
        if (mine) noteSilhouette(rec, d, s);
        // the first sprites near the character told, to see in a report why one was taken or not
        if (spriteTexture && !s.ui && d.vertexCount == 4 && silhouetteTold < 6) {
            float b[4], z = 0.0f;
            if (spriteBox(rec, d, b, z) && b[0] < hole[0] + hole[2] && b[2] > hole[0] - hole[2]) {
                ++silhouetteTold;
                const std::vector<uint8_t>& vb = rec.vertexBytes();
                const int alpha = d.vertexOffset + 20 <= vb.size() ? int(vb[d.vertexOffset + 19]) : -1;
                LOG_INFO("silhouette: a sprite %.0f,%.0f-%.0f,%.0f depth %.1f (blend %d, %d/%d, alpha %d, effect %d "
                         "#%d) by the character at %.0f,%.0f h %.0f depth %.1f - %s", b[0], b[1], b[2], b[3], z,
                         int(s.blend), int(s.srcBlend), int(s.dstBlend), alpha, int(d.effect), int(d.effectId), hole[0],
                         hole[1], hole[2], hole[3], mine ? "taken" : "not taken");
            }
        }
    }
    // 0.26: the fire of skills (a fire-coloured picture added on) lights around it once the world is drawn.
    // 0.38: a portal's draw, for its light round it once the world is drawn - 2.7.54: a map warp's floor
    if (warp == portal::Part::Floor && portalsWanted() && !torchDone) notePortal(rec, d);
    // 0.36: the other skills light too, in their pictures' colours - not the aura, the maps' objects (their own).
    // 2.7.21: an orb of light (Ruwach's, Sight's: effect_light::orbOf by the effect's number) whatever its blend - the
    // game lays it over the world as a sprite, its picture the sprite cache's (the tester: «рувотч не светит»)
    float orb[3];
    const bool orbDraw = !s.ui && s.blend && effect_light::orbOf(d.effectId, orb);
    if (orbDraw && fireWanted() && !torchDone) noteFire(rec, d, 1.0f, orb, true);
    if (adds && !orbDraw && fireWanted() && !torchDone && d.texture[0]) {
        const auto ft = textures.find(d.texture[0]);
        // 2.7.39: a casting lights nothing round it - not the caster, not the ground, not the air
        const bool mine = (d.effect == uint8_t(effect_exe::Kind::None) ||
                           d.effect == uint8_t(effect_exe::Kind::Skill)) &&
                          !effect_exe::isCasting(d.effectId);
        if (ft != textures.end() && ft->second.fire > 0.15f && mine) {
            noteFire(rec, d, ft->second.fire, ft->second.fireColour);
        } else if (ft != textures.end() && effects.skillColours && ft->second.light > skillLightFloor() && mine &&
                   (objectTextures.empty() || objectTextures.of(d.texture[0]) == objects::Kind::None)) {
            noteFire(rec, d, ft->second.light, ft->second.lightColour);
        }
    }
    // 1.25: not the level 99 aura - blurred into the glow it lay as white pools under the players (Prontera)
    // 2.7.39: nor a casting (the light round the caster's feet) - its halo lay as a white haze round the caster
    // 3.0.17-beta.22 (the owner: «белый купол вокруг него» when hitting monsters): nor a hit's or a death's flash - the
    // white shape blurred into a dome round the monster
    const bool toGlow = !s.ui && glowActive && d.effect != uint8_t(effect_exe::Kind::Aura) &&
                        d.effect != uint8_t(effect_exe::Kind::HitFlash) && !effect_exe::isCasting(d.effectId);
    // 3.0.18-beta.6 (R-TH7Q4C: a blue frame over the Taekwon's head in Roundhouse Stance): the stances' effects 429
    // and 434 - thin added triangles on a white picture - how they come and how they are laid, 8 draws a map
    if (!s.ui && (d.effectId == 429 || d.effectId == 434)) {
        if (stanceToldMap != mapName) stanceToldMap = mapName, stanceTold = 0;
        const std::vector<uint8_t>& vb = rec.vertexBytes();
        const size_t stride = FrameRecord::stride(d.fvf);
        if (stanceTold < 8 && d.vertexCount && d.vertexOffset + size_t(d.vertexCount) * stride <= vb.size()) {
            ++stanceTold;
            float b[4] = {FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX};
            unsigned aLo = 255, aHi = 0;
            uint32_t colour = 0;
            for (uint32_t i = 0; i < d.vertexCount; ++i) {
                const uint8_t* p = vb.data() + d.vertexOffset + size_t(i) * stride;
                float xy[2];
                std::memcpy(xy, p, sizeof xy);
                std::memcpy(&colour, p + 16, sizeof colour);
                b[0] = std::min(b[0], xy[0]), b[1] = std::min(b[1], xy[1]);
                b[2] = std::max(b[2], xy[0]), b[3] = std::max(b[3], xy[1]);
                aLo = std::min(aLo, unsigned(colour >> 24)), aHi = std::max(aHi, unsigned(colour >> 24));
            }
            const auto t = textures.find(d.texture[0]);
            LOG_INFO("taekwon stance: effect %d - %u vertices, %u indices (primitive %u), box %.1f,%.1f-%.1f,%.1f (%.1f x "
                     "%.1f game pixels), alpha %u-%u, colour %06X, picture %dx%d%s; blend %d/%d, laid %s, glow %s",
                     int(d.effectId), d.vertexCount, d.indexCount, d.primitive, b[0], b[1], b[2], b[3], b[2] - b[0],
                     b[3] - b[1], aLo, aHi, colour & 0xFFFFFFu, t != textures.end() ? t->second.width : 0,
                     t != textures.end() ? t->second.height : 0,
                     t != textures.end() && t->second.ai ? " (an AI picture for it)" : "", int(s.srcBlend),
                     int(s.dstBlend), softAdd ? "softly" : "as the game", toGlow ? "on" : "off");
        }
    }
    // 0.19, modern water: a cell of a map's water (core/water.hpp) is drawn by its own shader, from the picture and
    // the depth the frame had before its first water (copyScene); without them, as the game draws it.
    // 3.0.4-beta.20: and the own water past the far plane (ownWater 1, drawOwnWater)
    bool water = false;
    // 3.0.24-beta.78: a run of cells gathered by the driver (core/quad_batch) alike
    const bool cells = water::cellsShaped(d.vertexCount, d.indexCount);
    if (!s.ui && (waterWanted() || ownState.oneSea) && d.fvf == d3d7::FVF_TL1 && (cells || ownWater == 1) && s.blend &&
        s.srcBlend == d3d7::BLEND_SRCALPHA && s.dstBlend == d3d7::BLEND_INVSRCALPHA) {
        const std::vector<uint8_t>& v = rec.vertexBytes();
        const size_t stride = FrameRecord::stride(d.fvf);
        water = ownWater == 1 || (d.vertexOffset + 4 * stride <= v.size() &&
                                  water::isWaterCells(v.data() + d.vertexOffset, stride, d.vertexCount, d.indexCount,
                                                      d.primitive == d3d7::PT_TRIANGLESTRIP));
        // 3.0.24-beta.129 ([view3d] one_sea): the game's own quads of the map's water left out - drawOwnWater drew it
        // whole this frame (before the game's sorted list), flat with the sea round it. 3.0.27-beta.45: with the
        // modern water off too ([effects] water), or its copies not made - until now both were drawn, one over the
        // other
        if (water && ownWater != 1 && ownState.oneSea) return;
        water = water && waterWanted() && copyScene();
        if (water) waterSeen.drawn(waterAskData != nullptr);  // 3.0.28-beta.25
        if (water && mirrorDue() && !applyMirror()) return;  // 1.16: the world mirrored, before the first water
        if (water) {  // 3.0.24-beta.44: how many and how much of the picture (the log's water line)
            ++waterDrawTally;
            if (ownWater == 1) ++waterOwnTally;
            const std::vector<uint8_t>& v = rec.vertexBytes();
            if (ownWater != 1 &&
                d.vertexOffset + size_t(d.vertexCount) * FrameRecord::stride(d.fvf) <= v.size())
                waterAreaTally += water::cellsArea(v.data() + d.vertexOffset, FrameRecord::stride(d.fvf), d.vertexCount,
                                                   d.indexCount, d.primitive == d3d7::PT_TRIANGLESTRIP);
        }
    }
    if (water && !waterTiming) {  // 3.0.24-beta.53: a later run of the water's - timed with the water's
        if (!waterMore) effectBegin(kTimeWaterMore), waterMore = true;
        waterTiming = true;
    }
    if (waterTiming && !water) endWaterTiming();  // 3.0.24-beta.42: the water's own draws timed with its copies
    // One quad facing the screen: a sprite (a character, a monster, an item). 0.22.3: under DLSS such a draw, and an
    // effect, writes its coverage into the world's alpha - DLSS's mask of pixels whose history it is not to take.
    bool quad = false;
    if (!s.ui && (ai || toWorld) && d.vertexCount == 4) {
        const std::vector<uint8_t>& v = rec.vertexBytes();
        const size_t stride = FrameRecord::stride(d.fvf);
        quad = d.vertexOffset + 4 * stride <= v.size() &&
               ai::flatQuad(v.data() + d.vertexOffset, stride, d.vertexCount, d.indexCount);
    }
    const bool mask = toWorld && biasMask && (quad || adds);
    // 0.24: a puff of the chimneys' smoke (core/map_objects.hpp) - drawn billowing by the smoke's shaders.
    bool smoke = false;
    if (!s.ui && !water && smokeWanted() && d.vertexCount == 4 && !objectTextures.empty() &&
        objectTextures.of(d.texture[0]) == objects::Kind::Smoke)
        smoke = d.vertexOffset + 4 * FrameRecord::stride(d.fvf) <= rec.vertexBytes().size();
    // 0.31: a cell of lava (core/water.hpp) on a map that has it - by the lava's shaders; its middle lights around.
    bool lava = false;
    if (!s.ui && !water && !smoke && lavaWanted() && d.fvf == d3d7::FVF_TL1 && (d.vertexCount == 4 || ownWater == 2) &&
        s.blend && s.srcBlend == d3d7::BLEND_SRCALPHA && s.dstBlend == d3d7::BLEND_INVSRCALPHA && lavaMap()) {
        const std::vector<uint8_t>& v = rec.vertexBytes();
        const size_t stride = FrameRecord::stride(d.fvf);
        lava = ownWater == 2 || (d.vertexOffset + 4 * stride <= v.size() &&
                                 water::isLavaQuad(v.data() + d.vertexOffset, stride, d.vertexCount, d.indexCount,
                                                   d.primitive == d3d7::PT_TRIANGLESTRIP));
        if (lava && !torchDone && !ownWater) noteLava(rec, d);  // the lava's light: the game's own near
        if (lava && !lavaLogged) LOG_INFO("lava: %s's drawn as living lava", mapName.c_str());
        lavaLogged = lavaLogged || lava;
    }
    // 0.30: a face of one of the forest's beams of light (known by the driver) - by the beams' shaders; its middle and
    // foot noted for the dust and the light where it falls.
    const bool ray = !s.ui && !water && !smoke && d.effect == uint8_t(effect_exe::Kind::Ray) && raysWanted() &&
                     !torchDone && d.vertexOffset + size_t(d.vertexCount) * FrameRecord::stride(d.fvf) <=
                                       rec.vertexBytes().size();
    if (ray) noteRay(rec, d);
    // 0.67, soft particles: an effect facing the screen - added light, a skill's or a portal's picture - fades
    // where it goes into what is behind it (the frame's depth so far, copied once while nothing writes it). Not the
    // characters (their feet stand in the ground), not what writes depth itself. Copied once a picture: what is
    // drawn later (the characters) only hides the effect by the depth test - the ground and the walls are there.
    const bool effectDraw = effect_exe::softEffect(adds, d.effect);  // 2.7.13: not a hit flash
    bool soft = !s.ui && !water && !smoke && !ray && !lava && !warpDrawn && quad && effects.softParticles && s.blend &&
                s.zEnable && !s.zWrite && effectDraw && s.srcBlend != d3d7::BLEND_ZERO &&
                s.srcBlend != d3d7::BLEND_DESTCOLOR && softCopied >= 0;
    if (soft && !softCopied) softCopied = ensureScene("soft particles") && copySceneDepth() ? 1 : -1;
    soft = soft && softCopied > 0;
    // 1.17, living characters: a sprite of the game's sprite cache (a character, a monster) facing the screen, blended
    // over - lit from its silhouette's sides; in the real sun's shadows (their map made) darker
    bool sprite = false;
    if (spriteLightWanted() && !s.ui && !water && !smoke && !ray && !lava && !warpDrawn && !adds && !d.twin &&
        s.blend && d.vertexCount == 4 && d.texture[0]) {
        const auto it = textures.find(d.texture[0]);
        if (it != textures.end() && !it->second.spriteCells.empty() && !it->second.leafy) {
            const std::vector<uint8_t>& v = rec.vertexBytes();
            const size_t stride = FrameRecord::stride(d.fvf);
            sprite = quad || (d.vertexOffset + 4 * stride <= v.size() &&
                              ai::flatQuad(v.data() + d.vertexOffset, stride, d.vertexCount, d.indexCount));
        }
    }
    const DrawShader shader = smoke       ? DrawShader::Smoke
                              : ray       ? DrawShader::Ray
                              : lava      ? DrawShader::Lava
                              : warpDrawn ? DrawShader::Portal
                                          : DrawShader::Game;
    uint64_t psoKey = 0;  // 3.0.5-beta.3: the state's own draw shader is chosen by it (variantPipeline)
    ID3D12PipelineState* pso = pipelineFor(laid, d.fvf, coverage, toLayer, toGlow, water, mask, shader, false, &psoKey);
    if (d.effectId == groundway::kDrawId && wlog::enabled(LogLevel::Debug) &&
        GetTickCount64() - wayTold > 5000) {  // F221
        wayTold = GetTickCount64();
        LOG_DEBUG("ground way: drawn by the renderer - pipeline %s, %u vertices, blend %d %d/%d, depth %d, to the %s, "
                  "glow %d, water %d, mask %d, soft %d, quad %d, inner %d, place %d",
                  pso ? "made" : "NONE", d.vertexCount, int(laid.blend), int(laid.srcBlend), int(laid.dstBlend),
                  int(laid.zEnable), toWorld ? "world" : toLayer ? "layer" : "target", int(toGlow), int(water),
                  int(mask), int(soft), int(quad), inner ? 1 : 0, int(place));
    }
    if (!pso) return;
    // AI textures have mip levels of their own, sampled also where the game uses none (its sprite cache, mipmaps
    // off in its options): four times the texels, shrunk on the screen, would shimmer.
    StageSetup sampled[2] = {s.stage[0], s.stage[1]};
    bool aiDrawn[2] = {false, false};  // the stage's texture is the AI's
    bool addedSprite = false;          // 3.0.19-beta.5: a sprite frame added as light - the game's own picture
    if (ai && ai->shown && !(d.twin && s.ui))
        for (int i = 0; i < 2; ++i) {
            const auto it = d.texture[i] ? textures.find(d.texture[i]) : textures.end();
            const bool copy = it != textures.end() && it->second.ai && !it->second.aiHidden;  // 2.4.3: A/B keeps it
            aiDrawn[i] = copy && (s.ui ? it->second.aiUi : it->second.aiWorld) &&
                         (!s.ui || aiInterfaceAt(scale));  // 0.89: not the interface at the game's own size
            // 2.2.1: its kind on in the file now; 2.2.2: a sprite cache's by the kind of the cell drawn (monsters
            // off alone are the game's own at once)
            if (aiDrawn[i] && it->second.aiKind == uint8_t(ai::Kind::Sprites)) {
                const uint8_t source = spriteSourceOf(it->second.spriteCells, it->second.width, it->second.height,
                                                      rec.vertexBytes(), d.vertexOffset, FrameRecord::stride(d.fvf),
                                                      d.vertexCount);
                aiDrawn[i] = ai->cellShown(source);
                // 3.0.19-beta.5 (R-P75FMG, core/ai_copy_blend.hpp): an actor's frame added as light - Assumptio's
                // glow of the body and the head - takes the game's own picture
                if (aiDrawn[i] && aicopy::gameOwnWhenAdded(source, s.ui, s.blend, s.dstBlend)) {
                    aiDrawn[i] = false;
                    addedSprite = true;
                }
            } else if (aiDrawn[i]) {
                aiDrawn[i] = ai->kindShown(it->second.aiKind);
            }
            const bool mips = sampled[i].mipFilter == d3d7::TFP_POINT || sampled[i].mipFilter == d3d7::TFP_LINEAR;
            if (aiDrawn[i] && !mips) sampled[i].mipFilter = d3d7::TFP_LINEAR;
        }
    if (modelProbe.flags & 1) aiDrawn[0] = aiDrawn[1] = false;  // 3.0.20-beta.61: the dump's look - the game's own
    // 3.0.20-beta.68 (core/sharp_art, the owner's item 7): a skill's painted picture - from the driver's copy four
    // times larger, where the pack's AI picture of it is not drawn; smooth through the copy's levels
    const auto art = d.sharpArt && !aiDrawn[0] && !(d.twin && s.ui) ? textures.find(d.sharpArt) : textures.end();
    const bool artDrawn = art != textures.end() && art->second.resource != nullptr;
    if (artDrawn) {
        sampled[0].magFilter = d3d7::TFG_LINEAR;
        sampled[0].minFilter = d3d7::TFN_LINEAR;
        sampled[0].mipFilter = d3d7::TFP_LINEAR;
    }
    if (d.sharpArt) sharpArt.note(artDrawn, aiDrawn[0], "Direct3D 12");
    // A new list, if this draw needs one, starts before the draw records anything; the record's geometry then goes
    // into the new list's slot (1B review M4: the old slot is reused while the new list may still read it).
    // 1.8, the materials: a draw of the ground or a model (it writes depth, not a sprite, not leaves) - its texture's
    // material made first, in a pass of its own, then read with it (t2).
    Texture* matTex = nullptr;
    if (materialsWanted() && !handWanted() &&
        !(modelProbe.flags & 2) && !s.ui && !water && !smoke && !lava && !ray && !soft &&
        !quad && !adds && !d.twin &&
        (s.zWrite || seamPass || softLand) && d.texture[0] && d.texture[0] != white) {  // .27-beta.46: soft land
        const auto it = textures.find(d.texture[0]);
        if (it != textures.end() && !it->second.leafy && ensureMaterial(it->first, it->second, aiDrawn[0]))
            matTex = &it->second;
    }
    // 3.0.29-beta.8: the anime world - the ground's, a model's, a tree's picture as drawn anew by the card
    Texture *drawnTex = nullptr, *handTex = nullptr;
    if (drawnWanted() && !(modelProbe.flags & 1) && !s.ui && !water && !smoke && !lava && !ray && !soft && !quad &&
        !adds && !d.twin && !artDrawn && (s.zWrite || seamPass || softLand) && d.texture[0] && d.texture[0] != white) {
        const auto it = textures.find(d.texture[0]);
        if (it != textures.end() && it->second.spriteCells.empty() && handWanted() && !leavesOf(it->second)) {
            if (ensureHand(it->first, it->second, d.fvf == d3d7::FVF_TL2)) {  // 3.0.29-beta.13
                drawnTex = &it->second;
                if (!cardLeavesDraw) handTex = drawnTex;  // theirs: r6-r11 a crown's copy's turn
                sampled[0].mipFilter = d3d7::TFP_LINEAR;
            }
        } else if (it != textures.end() && it->second.spriteCells.empty() &&
                   ensureDrawn(it->first, it->second, aiDrawn[0], d.fvf == d3d7::FVF_TL2)) {
            drawnTex = &it->second;
            sampled[0].mipFilter = d3d7::TFP_LINEAR;
        }
    }
    // 1.15: smooth hills - a draw of the ground (its own or a seam's strip) reads the corners' normals (t3).
    // 3.0.4-beta.26: not the own ground's - its light is baked into its colours (drawOwnGround)
    bool hilly = hillsWanted() && !s.ui && d.fvf == d3d7::FVF_TL2 && !water && !d.twin && (s.zWrite || seamPass) &&
                 !ownPass;
    // 2.2.4: DLSS's (upscaleMipBias) - not for what its mask keeps from the history (sprites, effects): their finer
    // texels it cannot gather, they would only shimmer
    const float mipBias = toWorld && !mask ? worldMipBias() : 0.0f;
    // 3.0.28-beta.32: super-light (as Direct3D 11 since 2.5.20) - one mip level a texel, not two blended; the ground's
    // and the models' textures as their colour alone, the sprites, the effects and the interface as they are
    if ((lightFlags & light::kPointMips) && !s.ui)
        for (StageSetup& st : sampled)
            if (st.mipFilter == d3d7::TFP_LINEAR) st.mipFilter = d3d7::TFP_POINT;
    int flat = 0;
    if ((lightFlags & light::kFlatWorld) && !drawnTex && !s.ui && !d.twin && d.texture[0] && d.texture[0] != white &&
        !aiDrawn[0] && !artDrawn) {
        ai::DrawFacts world;
        world.uvSets = d.fvf == d3d7::FVF_TL2 ? 2 : 1;
        world.additive = s.blend && s.dstBlend == d3d7::BLEND_ONE;
        const std::vector<uint8_t>& v = rec.vertexBytes();
        const size_t stride = FrameRecord::stride(d.fvf);
        world.flatQuad = d.vertexCount == 4 && d.vertexOffset + 4 * stride <= v.size() &&
                         ai::flatQuad(v.data() + d.vertexOffset, stride, d.vertexCount, d.indexCount);
        const ai::Kind kind = ai::drawKind(world);
        const auto it = textures.find(d.texture[0]);
        if ((kind == ai::Kind::Ground || kind == ai::Kind::Objects) && it != textures.end())
            flat = light::flatLevel(it->second.width, it->second.height, it->second.levels, it->second.transparent);
    }
    if (!makeRoom(sampled[0], sampled[1], aniso,
                  water || soft || matTex || handTex || hilly ||
                          cardModelsDraw || cardGroundDraw ? 5 : 2, mipBias, true, flat))
        return;
    if (geometryList != listSerial) {  // also after a list that failed to close: its slot is used again (0.4.1 review)
        flushDraws();  // 2.5: the draws gathered so far are of the vertices uploaded before these
        if (inner || !takeGeometry(rec)) {  // 3.0.28-beta.22
            prepareGeometry(rec);
            if (!vertexBase) return;
            if (!inner) keepGeometry(rec);
        }
        if (!inner) dropBand(rec);  // 3.0.24-beta.86: the game's faces over our edge band, the ring drawing it
    }
    hilly = hilly && ensureHills();
    // Stage 6: a window tile whose twin was made at this scale is drawn from the twin, a texel per target pixel;
    // otherwise (Pause, another scale, no twin) exactly as before.
    const bool twin = d.twin && s.ui && twinMatches(d.twinScale, scale) && textures.count(d.twin);
    // AI textures: what the draw shows - the ground, its lightmap, a sprite, an effect, the rest of the world.
    ai::DrawFacts facts;
    if (ai && !s.ui) {
        facts.uvSets = d.fvf == d3d7::FVF_TL2 ? 2 : 1;
        facts.additive = s.blend && s.dstBlend == d3d7::BLEND_ONE;
        facts.flatQuad = quad;
    }
    Texture* t[2] = {nullptr, nullptr};
    UINT srv[2] = {0, 0};
    for (int i = 0; i < 2; ++i) {
        const uint32_t id = i == 0 && twin ? d.twin : d.texture[i];
        auto it = textures.find(id ? id : white);
        if (it == textures.end()) {
            if (id && id != white) noteDrawnWhite(id, i);  // 3.0.18-beta.204
            it = textures.find(white);
        }
        if (it == textures.end()) return;
        t[i] = &it->second;
        // A world texture the network has done is drawn in its place; one it has not, waits its turn. In the
        // interface (0.14.1): its big pictures - the loading screen, the login's background.
        if (ai && !s.ui && id && id != white) {
            facts.stage = i;
            ai->noteWorldUse(id, ai::drawKind(facts));
        } else if (ai && s.ui && !twin && i == 0 && id && id != white && aiInterfaceAt(scale)) {
            ai->noteUiUse(id);
        }
        if (i == 0 && drawnTex) {
            srv[i] = drawnTex->drawnSrv;
        } else if (aiDrawn[i]) {
            transition(t[i]->ai, t[i]->aiState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            srv[i] = t[i]->aiSrv;
        } else if (i == 0 && artDrawn) {  // 3.0.20-beta.68: the painted picture's copy
            transition(art->second.resource, art->second.state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            srv[i] = art->second.srv;
        } else {
            transition(t[i]->resource, t[i]->state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            srv[i] = t[i]->srv;
        }
    }
    // 3.0.24-beta.129: the water's second picture the frame's sky map (water_sky_ps; stage0.y bit 30 below)
    if (water && waterSkyReady && waterSkySrv != kNoSrv) srv[1] = waterSkySrv;
    const D3D12_GPU_DESCRIPTOR_HANDLE samplers = samplerTable(sampled[0], sampled[1], aniso, mipBias, flat);
    // 3.0.5-beta.3: back to this draw's own span after the passes it set off (finishWorld at the interface's first
    // draw, the soft shadows and the grass at the world's first blended one, its material) - R-8Q9FJP's login screen
    // showed its background under «lights and torches»
    crumb(span);
    const bool toSmall = !s.ui && !toWorld && !toLayer && drawnSmall();  // 3.0.27-beta.72
    bindPass(toWorld ? (toGlow ? kPassWorldGlow : kPassWorld)
                     : toLayer ? kPassLayer : toSmall ? kPassSmall : toGlow ? kPassTargetGlow : kPassTarget);
    worldDrawn = worldDrawn || toWorld;
    layerDrawn = layerDrawn || toLayer;
    glowDrawn = glowDrawn || (toGlow && adds);
    // Stage 4 review: the interface's edges fall on pixel centres (whole D3D7 positions, x * k + 0.5); with every
    // sample there it is drawn exactly as with one sample, while the world keeps its smoothed edges.
    if (samples > 1) placeSamples(s.ui);
    // 2.5: the tables' descriptors are copied now (makeRoom made room in the ring) and set when the draw is issued -
    // by itself or gathered with the draws before it (flushDraws)
    const uint64_t textureKey = uint64_t(srv[0]) << 32 | srv[1];
    if (textureKey != lastTextureKey) {
        lastTextures = textureTable(srv[0], srv[1]);
        lastTextureKey = textureKey;
    }
    PendingDraw next;
    next.water = water;
    next.textureKey = textureKey;
    next.textures = lastTextures;
    next.samplers = samplers;
    // 3.0.20-beta.11: t6 the game's still models' faces while they are drawn from the card; 3.0.20-beta.23 the own
    // ground's vertices
    const UINT t6 = cardModelsDraw   ? gameFacesSrv
                    : cardGroundDraw ? ((cardGroundBits & 128u) != 0u ? modelsCardSrv : groundCardSrv)  // .24-b77
                                     : kNoSrv;
    // 3.0.29-beta.36: a town's house - its marked windows (t5)
    const Texture* walls = matTex ? matTex : handTex;
    const UINT panes = walls ? windowsOf(*walls) : kNoSrv;
    const auto sceneOf = [&](UINT t2, UINT t3, UINT t5) {
        next.scene = sceneTable(t2, t3, t2, t5, t6);
        next.hasScene = true;
        next.sceneKey = (uint64_t(t2) << 40 | uint64_t(t3) << 20 | uint64_t(t5 == kNoSrv ? t2 : t5)) ^
                        (t6 == kNoSrv ? 0 : (uint64_t(t6) + 1) * 0x9E3779B97F4A7C15ull);
    };
    if (water) {  // the picture and the depth under the water (t2, t3)
        transition(sceneColor, sceneColorState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        transition(sceneDepth, sceneDepthState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        if (mirrorMade) transition(mirror, mirrorState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);  // 1.16 (t5)
        sceneOf(sceneColorSrv, sceneDepthSrv, mirrorMade ? mirrorSrv : kNoSrv);
        if (!waterCells++) LOG_INFO("water: the map's water found, drawn anew");
    } else if (matTex) {  // 1.8: its material (t2); 1.15 the hills' normals (t3)
        transition(matTex->mat, matTex->matState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        sceneOf(matTex->matSrv, hilly ? hillsDataSrv : matTex->matSrv, panes);
    } else if (handTex) {  // 3.0.29-beta.13: how far from its lines (t2)
        sceneOf(handTex->linesSrv, hilly ? hillsDataSrv : handTex->linesSrv, panes);
    } else if (hilly) {  // 1.15: the hills' normals (t3)
        sceneOf(hillsDataSrv, hillsDataSrv, kNoSrv);
    } else if (soft) {  // the depth behind the effect (t3)
        transition(sceneColor, sceneColorState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        transition(sceneDepth, sceneDepthState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        sceneOf(sceneColorSrv, sceneDepthSrv, kNoSrv);
    }
    if ((cardModelsDraw || cardGroundDraw) && !next.hasScene) sceneOf(srv[0], srv[0], kNoSrv);  // t6 alone wanted
    Constants c{};
    c.targetSize[0] = float(toWorld ? renderWidth : toSmall ? smallWidth : width);
    c.targetSize[1] = float(toWorld ? renderHeight : toSmall ? smallHeight : height);
    if (toWorld) {
        c.jitter[0] = jitter[0];
        c.jitter[1] = jitter[1];
    }
    packStage(s.stage[0], d.keyed[0], c.stage0);
    packStage(s.stage[1], d.keyed[1], c.stage1);
    if (silhouettePass) {  // 3.0.13-beta.30: the character's shape where it is hidden
        std::copy(hole, hole + 8, c.hole);
    }
    // 0.22.6: the ground's lightmap (its 256x256 atlas of 8x8 cells) sampled smoothly. 3.0.4-beta.26: and the own
    // ground's (its atlas 2048 wide, the cells laid as the game lays them: terrain::lightmapAtlas)
    if (effects.smoothLight && !s.ui && d.fvf == d3d7::FVF_TL2 && t[1] &&
        ((t[1]->width == 256 && t[1]->height == 256) ||
         (ownPass && d.texture[1] && (d.texture[1] == ownState.atlas || d.texture[1] == ownState.atlasSunless))))
        c.stage1[1] |= 1u << 25;
    c.alphaTest = s.alphaTest ? uint32_t(s.alphaFunc) | uint32_t(s.alphaRef) << 8 | 1u << 16 : 0u;
    // 3.0.15-beta.4 (beta.2-.3 set these before the line above wrote alphaTest anew: the game's look stayed)
    // 3.0.15-beta.2: [effects] new_casting - the casting's walls and its circle (core/cast_look.hpp, shaders.cpp)
    if (d.effectId == castlook::kRingId || d.effectId == castlook::kCircleId) {
        c.alphaTest |= d.effectId == castlook::kRingId ? 1u << 24 : 1u << 25;
        c.twin[0] = 0.0f;  // no leaves' sway
        c.twin[3] = waterTime();
    }
    // 3.0.15-beta.8, .11: [effects] mage_effects' parts (core/mage_looks.hpp, shaders.cpp mageLayer/mageSolid) - the
    // element's colours in reproject 3-11 (core, edge, deep; motion only otherwise, not a material's or leaves')
    if (magelook::isOurs(d.effectId)) {
        const magelook::Part part = magelook::partOfId(d.effectId);
        c.alphaTest |= part == magelook::Part::Layer   ? 1u << 26
                       : part == magelook::Part::Solid ? 1u << 27
                       : part == magelook::Part::Orb   ? (1u << 26 | 1u << 28)  // 3.0.16-beta.10: both - the spheres
                       : part == magelook::Part::Flame ? (1u << 27 | 1u << 28)  // 3.0.16-beta.24: Fire Wall
                       : part == magelook::Part::Soft  ? (1u << 26 | 1u << 27)  // 3.0.16-beta.27: mage_soft
                                                       : 1u << 28;
        const magelook::Palette pal = magelook::paletteOf(magelook::elementOfId(d.effectId));
        for (int k = 0; k < 3; ++k) {
            c.reproject[3 + k] = pal.core[k];
            c.reproject[6 + k] = pal.edge[k];
            c.reproject[9 + k] = pal.deep[k];
        }
    }
    if (coverage) c.alphaTest |= 1u << 17;
    if (toLayer && !s.blend) c.alphaTest |= 1u << 18;  // part 3: opaque in the layer (0.8 review I2)
    // 0.18: its colour into the glow target - light it adds, or a factor it multiplies the light under it by.
    if (toGlow && (adds || (s.blend && (s.srcBlend == d3d7::BLEND_ZERO || s.srcBlend == d3d7::BLEND_DESTCOLOR))))
        c.alphaTest |= 1u << 19;
    if (toGlow && adds && d.effect == uint8_t(effect_exe::Kind::Skill)) c.alphaTest |= 1u << 22;  // 2.7.36: 40 %
    if (softAdd && s.srcBlend == d3d7::BLEND_SRCALPHA) c.alphaTest |= 1u << 23;  // 2.7.38: its light times its alpha
    if (tintHalo) c.alphaTest |= 1u << 30;  // 3.0.26-beta.19: the gold over the winter's snow (aicopy::haloOnSnow)
    // 3.0.11-beta.197 (the tester: «візуальний баг ассумптіо + енжел вінгс на топ голові» - a white square round the
    // head): an HD copy keeps its edge's colour under its see-through texels (for its filtering), the game's own
    // picture black there - a draw adding it with the source's factor one, its alpha unused, showed that colour as a
    // square; the copy's colour times its alpha, as the game's own would add
    // 3.0.20-beta.68: a painted picture's copy likewise - its edge's colour goes on under its half-clear texels
    if (aicopy::colourTimesAlpha(aiDrawn[0] || artDrawn, s.blend, s.srcBlend)) {
        c.alphaTest |= 1u << 23;
        static int told = 0;
        if (aiDrawn[0] && told < 5) {
            ++told;
            const auto it = textures.find(d.texture[0]);
            LOG_INFO("AI textures: an HD copy added with the source's factor one (its alpha unused) - its colour times "
                     "its alpha (%ux%u, kind %d, destination factor %u)",
                     it != textures.end() ? it->second.width : 0u, it != textures.end() ? it->second.height : 0u,
                     it != textures.end() ? int(it->second.aiKind) : -1, unsigned(s.dstBlend));
        }
    }
    if (addedSprite) {  // 3.0.19-beta.5 (R-P75FMG): what else the frame added as light takes - for the next report
        static int told = 0;
        if (told < 3) {
            ++told;
            const auto it = textures.find(d.texture[0]);
            LOG_INFO("AI textures: a sprite frame added as light (Assumptio's glow of the body and the head) drawn "
                     "from the game's own picture, not its HD copy - %ux%u, blend %u/%u, effect %u, the shaders' "
                     "bits 0x%08x, into the glow %d; stage 0 colour %u (%u, %u), alpha %u (%u, %u)",
                     it != textures.end() ? it->second.width : 0u, it != textures.end() ? it->second.height : 0u,
                     unsigned(s.srcBlend), unsigned(s.dstBlend), unsigned(d.effectId), unsigned(c.alphaTest),
                     toGlow ? 1 : 0, unsigned(s.stage[0].colorOp), unsigned(s.stage[0].colorArg1),  // .146
                     unsigned(s.stage[0].colorArg2), unsigned(s.stage[0].alphaOp), unsigned(s.stage[0].alphaArg1),
                     unsigned(s.stage[0].alphaArg2));
        }
        // 3.0.22-beta.8 (R-QVKRKE: the square on Direct3D 12 too): the frame's texels as the card holds them
        probeAddedTexels(rec, d, *t[0], FrameRecord::stride(d.fvf), unsigned(s.srcBlend), unsigned(s.dstBlend),
                         c.alphaTest, toGlow);
    }
    if (soft) {  // 0.67: its fade (shaders.cpp shade())
        c.alphaTest |= 1u << 20;
        if (s.srcBlend == d3d7::BLEND_ONE) c.alphaTest |= 1u << 21;  // added or premultiplied: the colour too
        const camera::Projection p = camera::projectionFor(gameWidth, gameHeight);
        const float proj[6] = {p.f0, p.f1, p.cx, p.cy, p.nearZ, p.farZ};
        std::memcpy(c.projection, proj, sizeof proj);
    }
    c.fogEnable = gameFogDrawn(s.fog, effects.noGameFog, mapOutdoors, camera::wideView()) ? 1u : 0u;  // .24-b67
    c.fogColor[0] = float((s.fogColor >> 16) & 255) / 255.0f;
    c.fogColor[1] = float((s.fogColor >> 8) & 255) / 255.0f;
    c.fogColor[2] = float(s.fogColor & 255) / 255.0f;
    c.fogColor[3] = gameFogShare(effects.thinDungeonFog, mapOutdoors, camera::wideView());  // 3.0.29-beta.18
    if (c.fogEnable == 1 && !s.ui) {  // 3.0.22-beta.19: the world's fog, for the 3D sky's horizon
        frameFogSeen = true;
        std::copy(c.fogColor, c.fogColor + 3, frameFog);
    }
    uint8_t how = 0;  // 2.3, uaRO Studio's X-ray (L1): the texture's state as a colour over it, through the fog's slot
    if (xray && ai && d.texture[0] && ai->howOf(d.texture[0], how)) {
        static const float kColours[3][3] = {{0.25f, 0.85f, 0.35f}, {0.25f, 0.55f, 1.0f}, {1.0f, 0.25f, 0.25f}};
        const int k = how == uint8_t(studio::How::Pack) ? 0 : how == uint8_t(studio::How::Made) ? 1
                      : how == uint8_t(studio::How::Missing) ? 2 : -1;
        for (int i = 0; i < 3; ++i) c.fogColor[i] = k < 0 ? 0.6f : kColours[k][i];  // grey: the game's by a rule
        c.fogColor[3] = 0.35f;
        c.fogEnable = 2;
    }
    c.colorKey = s.colorKey ? 1u : 0u;
    c.uiMode = uint32_t(uiFilterMode(s.ui, scale, uiSharp ? UiFilter::Sharp : UiFilter::Smooth));
    // The AI's picture has the detail the game pixels lack: sampled as it is, not one tap per game pixel.
    if (aiDrawn[0] || d.sharpCopy || artDrawn) c.uiMode = 0;  // 3.0.18-beta.178: a number's sharp copy likewise
    if (d.effect == uint8_t(effect_exe::Kind::Panel)) c.uiMode = 0;  // 3.0.3-beta.8: at the target's pixels
    // 3.0.20-beta.70 (the owner's pick 2 of the camera's options; shade()'s nearFade): in the 3D view the world's
    // draws dissolve nearer the eye than view3d::kNearWhole
    if (view3d::nearFades(effects.nearFade3d, camera::wideView(), s.ui, d.overAll)) c.alphaTest |= 1u << 29;
    if (twin) {  // the tile's first game pixel is the window's place plus the tile's (spec §6)
        float quad[4];
        uiPixels(rec, d, quad);
        c.uiMode = 3;
        c.twin[0] = float(tileOrigin(int(quad[0]) - d.twinTile[0], d.twinTile[0], scale, d.twinScale));
        c.twin[1] = float(tileOrigin(int(quad[1]) - d.twinTile[1], d.twinTile[1], scale, d.twinScale));
        c.twin[2] = float(t[0]->width);
        c.twin[3] = float(t[0]->height);
    } else if (c.uiMode != 0) {
        uiPixels(rec, d, c.uiPixels);
    }
    c.scale = float(toWorld ? worldScale : toSmall ? scale * smallShare : scale);
    if (!s.ui && d.fvf == d3d7::FVF_TL2 && c.uiMode == 0 && effects.relief && effects.reliefStrength > 0) {
        c.stage1[1] |= 1u << 26;  // 0.71: the ground's relief (shaders.cpp relief())
        c.uiPixels[0] = float(std::clamp(effects.reliefStrength, 0, 200)) / 100.0f;
        c.uiPixels[1] = t[0] ? float(t[0]->width) : 0.0f;  // 1.5.10: the game's texels, also under an AI picture
        // 2.6.7: shade()'s measure of how well a pixel sees the relief (seen) takes the pixel's place in the view -
        // by the projection, which only the materials, the hills and the seams set: without them it was 0, seen 0
        // and no relief at all (the tester's check of it alone)
        const camera::Projection p = camera::projectionFor(gameWidth, gameHeight);
        const float proj[6] = {p.f0, p.f1, p.cx, p.cy, p.nearZ, p.farZ};
        std::memcpy(c.projection, proj, sizeof proj);
    }
    // 2.6.19: leaves as the game draws a tree's - cut by its alpha test, not blended over: never a sprite or an effect,
    // whatever its picture looks like (the Pyramids' Poporings shed leaves)
    // 3.0.4-beta.18: not the own far models' - a draw of theirs holds many trees (their shade baked in, drawOwnModels)
    const bool leaves = !s.ui && !twin && c.uiMode == 0 && t[0] && t[0]->leafy && d.fvf != d3d7::FVF_TL2 && !s.blend &&
                        !ownPass;
    float swayTop = 0.0f, swayBottom = 0.0f;  // 0.64: leaves in the wind
    if (leaves && effects.foliage && effects.foliageStrength > 0 && yExtent(rec, d, swayTop, swayBottom)) {
        c.twin[0] = foliage::kSwing * float(effects.foliageStrength) / 100.0f;  // 2.7.30
        // 3.0.20-beta.48: in the 3D view as far in the world wherever the tree stands - by its first corner's depth
        if (camera::wideView())
            c.twin[0] = foliage::swingAt(c.twin[0], firstDepth(rec, d), camera::fovNow());
        c.twin[1] = swayBottom;
        c.twin[2] = swayBottom - swayTop;
        c.twin[3] = waterTime();
    }
    if (leaves) {  // 1.7
        LeafLook look = leafLook();
        leafShading(rec, d, look, c);
        if (effects.leafFall) noteCrown(rec, d);
    }
    if (cardLeavesDraw) {  // 3.0.20-beta.33: the card's leaves - their sway and crown's look worked out from their box
        const Constants& l = cardLeafLook;
        std::copy(l.twin, l.twin + 4, c.twin);
        std::copy(l.sourceRect, l.sourceRect + 4, c.sourceRect);
        std::copy(l.uiPixels, l.uiPixels + 3, c.uiPixels);
        std::copy(l.sourceClamp, l.sourceClamp + 4, c.sourceClamp);
        std::copy(l.reproject, l.reproject + 12, c.reproject);  // 3.0.20-beta.51: r6-r11 a crown's copy's turn
        c.stage1[1] |= l.stage1[1] & (1u << 27);
    }
    if (matTex) materialConstants(d.fvf == d3d7::FVF_TL2, c);  // 1.8
    if (handTex) handConstants(d.fvf == d3d7::FVF_TL2, c);  // 3.0.29-beta.13
    if (walls && walls->windows >= 0) {  // 3.0.29-beta.36: 1 its windows in t5, 2 known to have none lit
        c.uiPixels[2] = windowsLit();
        c.uiPixels[3] = panes != kNoSrv ? 1.0f : 2.0f;
    }
    if (hilly) hillsConstants(c);  // 1.15
    if (sprite && !matTex && c.uiMode == 0) spriteConstants(c, t[0] ? t[0]->width : 0);  // 1.17
    // 3.0.16-beta.29: [effects] sharp_sprites - a character's sprite sampled as squares of its pixels (sharpTexel)
    if (effects.sharpSprites && !matTex && c.uiMode == 0 && characterSource(rec, d, s)) c.stage0[1] |= 1u << 29;
    if (seamPass) {  // 1.9: a strip across a seam of the ground - its alpha from the noise over the world (shade())
        c.stage1[1] |= 1u << 31;
        const camera::Projection p = camera::projectionFor(gameWidth, gameHeight);
        const float proj[6] = {p.f0, p.f1, p.cx, p.cy, p.nearZ, p.farZ};
        std::memcpy(c.projection, proj, sizeof proj);
        std::memcpy(c.reproject, viewToWorld, sizeof c.reproject);
        if (seamsView) {  // 2.7.8: [debug] seams_view - own bands cyan, the neighbours' strips magenta (as the X-ray)
            static const float kOwn[3] = {0.1f, 0.9f, 1.0f}, kTheirs[3] = {1.0f, 0.15f, 0.85f};
            for (int k = 0; k < 3; ++k) c.fogColor[k] = seamOwnBand ? kOwn[k] : kTheirs[k];
            c.fogColor[3] = 0.85f;
            c.fogEnable = 2;
        }
    }
    if (water) {  // the game's camera, the waves' time and the page's settings (water_ps)
        std::memcpy(c.reproject, viewToWorld, sizeof c.reproject);
        const camera::Projection p = camera::projectionFor(gameWidth, gameHeight);
        const float proj[6] = {p.f0, p.f1, p.cx, p.cy, p.nearZ, p.farZ};
        std::memcpy(c.projection, proj, sizeof proj);
        c.sharpen = waterTime();
        c.footprint = float(effects.waterWaves) / 100.0f;
        c.twin[0] = float(effects.waterReflections) / 100.0f;
        c.twin[1] = float(effects.waterClarity) / 100.0f;
        c.twin[3] = waterLife();  // 1.7
        if (mirrorMade) c.stage0[1] |= 1u << 27;  // 1.16: the world mirrored (t5)
        if (waterSkyReady && waterSkySrv != kNoSrv) c.stage0[1] |= 1u << 30;  // 3.0.24-beta.129: its sky map (t1)
        if (camera::wideView() && c.fogEnable == 0) {  // 3.0.19-beta.41: the 3D view's horizon its sky (water_ps)
            const float night = float(std::clamp(effects.nightNow, 0, 100)) / 100.0f;
            const view3d::Sky sky = view3d::skyOf(night, !mapOutdoors, overcastNow(), weather::gloomy(mapName));
            std::copy(sky.horizon, sky.horizon + 3, c.fogColor);
            c.fogColor[3] = 2.0f;
            // 3.0.20-beta.32: the sky it reflects (skyAlong) - the night, open, the way to the sun (holeZ 0: no hole)
            c.hole[0] = night;
            // 3.0.20-beta.49: 1 under the open sky, and the sky's parts (stars, the moon, the dawn's glow)
            c.hole[1] = mapOutdoors ? 1.0f + float(waterSkyParts()) : 0.0f;  // 3.0.20-beta.72: the far ranges too
            float toSun[3] = {0.0f, 0.0f, 0.0f};
            if (mapOutdoors && skySun(toSun)) std::copy(toSun, toSun + 3, c.hole + 4);  // 3.0.22-beta.15
        }
        if (!ownWater) noteWaterLevel(rec, d);  // 3.0.4-beta.20: the game's own water's, not the far water's
        if (const SeaRidge& ridge = seaRidgeNow(); ridge.wide > 0.0f) {  // 3.0.29-beta.34: in the ripples' free places
            c.uiPixels[3] = ridge.half[0];
            c.sourceRect[3] = ridge.half[1];
            c.sourceClamp[3] = ridge.wide;
        }
        if (ripplesWanted()) {  // 0.94: the three newest steps (x, z, age), one in each free vector
            float* slot[3] = {c.uiPixels, c.sourceRect, c.sourceClamp};
            int n = 0;
            const float now = float(effectSeconds());  // 3.0.6-beta.2: the steps' clock, never round
            const std::deque<footsteps::Step>& steps = footTracker.steps();
            for (auto it = steps.rbegin(); it != steps.rend() && n < 3; ++it) {
                const float age = now - it->born;
                if (age < 0.0f || age > kRippleLife) continue;
                slot[n][0] = it->x;
                slot[n][1] = it->z;
                slot[n][2] = age;
                ++n;
            }
            c.twin[2] = float(n);
        }
    }
    if (smoke) {  // its depth, the camera backwards, the time and the density (smoke_ps)
        const uint8_t* v = rec.vertexBytes().data() + d.vertexOffset;
        const size_t stride = FrameRecord::stride(d.fvf);
        float rhw = 0.0f;
        for (size_t k = 0; k < 4; ++k) {
            float w = 0.0f;
            std::memcpy(&w, v + k * stride + 12, sizeof w);
            rhw += w * 0.25f;
        }
        c.twin[0] = rhw > 0.0f ? 1.0f / rhw : 1.0f;
        static const float kSame[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};  // the camera unknown: the view itself
        std::memcpy(c.reproject, viewToWorldValid ? viewToWorld : kSame, sizeof c.reproject);
        const camera::Projection p = camera::projectionFor(gameWidth, gameHeight);
        const float proj[6] = {p.f0, p.f1, p.cx, p.cy, p.nearZ, p.farZ};
        std::memcpy(c.projection, proj, sizeof proj);
        c.twin[3] = waterTime();
        c.footprint = float(std::clamp(effects.smokeDensity, 0, 200)) / 100.0f;
    }
    if (ray || lava) {  // 0.30, 0.31: the camera backwards, the time, the brightness (their depth: their pixels')
        static const float kSame[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
        std::memcpy(c.reproject, viewToWorldValid ? viewToWorld : kSame, sizeof c.reproject);
        const camera::Projection p = camera::projectionFor(gameWidth, gameHeight);
        const float proj[6] = {p.f0, p.f1, p.cx, p.cy, p.nearZ, p.farZ};
        std::memcpy(c.projection, proj, sizeof proj);
        c.twin[3] = waterTime();
        c.footprint = float(std::clamp(ray ? effects.raysBrightness : effects.lavaBrightness, 0, 200)) / 100.0f;
    }
    if (warpDrawn) {  // 2.7.54: the part, the time (2.7.56: the spikes breathe) and the strength (portal_draw_ps)
        c.sourceRect[3] = float(int(warp));
        c.twin[3] = waterTime();
        c.footprint = float(std::clamp(effects.portalsStrength, 0, 200)) / 100.0f;
    }
    // 2.5: a draw whose constants carry none of the world's extras (shade()'s bits: relief, leaves, material,
    // patches, seams; hills, the sprites' light; soft particles) takes the lean shader - the
    // pipeline is chosen here, once the constants are known, and set before the draw
    const bool lean = shader == DrawShader::Game && !water &&
                      (c.stage1[1] & (1u << 26 | 1u << 27 | 1u << 28 | 1u << 30 | 1u << 31)) == 0 &&
                      (c.stage0[1] & (1u << 26 | 1u << 28 | 1u << 31)) == 0 && (c.alphaTest & 1u << 20) == 0;
    if (lean) {
        uint64_t leanKey = 0;
        ID3D12PipelineState* leanPso =
            pipelineFor(laid, d.fvf, coverage, toLayer, toGlow, water, mask, shader, true, &leanKey);
        if (leanPso) {
            pso = leanPso;
            psoKey = leanKey;
        }
    }
    // 3.0.5-beta.3: the draw shader made for this state, once its pipeline is made (variants12.cpp); the one for every
    // state meanwhile
    if (shader == DrawShader::Game && !water)
        if (ID3D12PipelineState* own = variantPipeline(psoKey, c)) pso = own;
    // 3.0.20-beta.11: the game's still models from the card - the camera (viewToWorld, as seam_vs reads it), the
    // projection, the fog's line and colour (hole[0..2]; holeZ 0: no silhouette); so many faces, an instance each
    if (cardModelsDraw) {
        const camera::Projection p = camera::projectionFor(gameWidth, gameHeight);
        const float proj[6] = {p.f0, p.f1, p.cx, p.cy, p.nearZ, p.farZ};
        std::memcpy(c.projection, proj, sizeof proj);
        // 3.0.20-beta.33: the leaves' camera from the faces' buffer (holeF) - their r0-r5 the crown's look
        if (!cardLeavesDraw) std::memcpy(c.reproject, viewToWorld, sizeof c.reproject);
        const uint32_t tint = cardFog ? cardFog->specularRgb() : 0u;
        const uint32_t matricesAt = cardLeavesDraw ? gameMatricesAt : cardMatrices;
        float bits, matrices, camera;
        std::memcpy(&bits, &tint, sizeof bits);
        std::memcpy(&matrices, &matricesAt, sizeof matrices);  // 3.0.20-beta.14: holeG, the moving nodes' matrices
        std::memcpy(&camera, &gameCameraAt, sizeof camera);
        const float fog[8] = {cardFog ? cardFog->fogA() : 255.0f, cardFog ? cardFog->fogB() : 0.0f, bits, 0.0f,
                              matrices, 0.0f, 0.0f, cardLeavesDraw ? camera : 0.0f};
        std::memcpy(c.hole, fog, sizeof fog);
        next.card = cardCount;
    }
    // 3.0.20-beta.23: the own ground from the card - the camera (viewToWorld) and the projection; the fog's line and
    // its colour (holeX, holeY, holeH; holeZ 0: no silhouette), the vertices on the card and the smooth mesh's (holeG,
    // holeUy), its easing (holeUz, holeF); the draw's bits in sharpen; so many indices (ground_vs)
    if (cardGroundDraw) {
        const camera::Projection p = camera::projectionFor(gameWidth, gameHeight);
        const float proj[6] = {p.f0, p.f1, p.cx, p.cy, p.nearZ, p.farZ};
        std::memcpy(c.projection, proj, sizeof proj);
        std::memcpy(c.reproject, viewToWorld, sizeof c.reproject);
        const uint32_t tint = cardFog ? cardFog->specularRgb() : 0u;
        float words[4];
        std::memcpy(&words[0], &tint, 4);
        // 3.0.24-beta.77: the models' buffer (128) - its vertices all, none of them eased (holeUy 0)
        const bool ofModels = (cardGroundBits & 128u) != 0u;
        const uint32_t none = 0;
        std::memcpy(&words[1], ofModels ? &modelsLayout.all : &groundLayout.all, 4);
        std::memcpy(&words[2], ofModels ? &none : &groundLayout.fine, 4);
        // 3.0.24-beta.62 (the near ring alone): 64 - ours (before the third mesh) cut nearer than the sight
        const uint32_t groundBits = cardGroundBits | (ownState.nearOnly ? 64u : 0u);
        std::memcpy(&words[3], &groundBits, 4);
        const float hole8[8] = {cardFog ? cardFog->fogA() : 255.0f, cardFog ? cardFog->fogB() : 0.0f, words[0], 0.0f,
                                words[1], words[2], cardGroundMorph[0], cardGroundMorph[1]};
        std::memcpy(c.hole, hole8, sizeof hole8);
        c.sharpen = words[3];
        // 3.0.24-beta.78: the far land bent under the horizon (own_ground::bendDrop; sourceClamp.xy free here)
        c.sourceClamp[0] = farBend.from;
        c.sourceClamp[1] = farBend.k;
        if (ofModels) {  // 3.0.24-beta.77: ours (before the neighbours') cut nearer than where the game's own end
            std::memcpy(&c.sourceClamp[2], &cardModelsOurs, 4);
            c.sourceClamp[3] = cardModelsFrom;
        } else if (ownState.nearOnly) {  // the third mesh's first vertex, the sight (sourceClamp: a blit's alone else)
            const uint32_t third = groundLayout.baseOf(2);
            std::memcpy(&c.sourceClamp[2], &third, 4);
            c.sourceClamp[3] = camera::sightNow();
        }
        next.ground = cardGroundCount;
    }
    // 2.5: the draw goes on the gathered call when its state is the same and its vertices follow (draw_batch.hpp);
    // by itself as before: merging off, the game's own indices, a quad without the pattern
    next.pso = pso;
    next.c = c;
    next.topology = d.primitive == d3d7::PT_TRIANGLESTRIP ? D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP
                                                          : D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
    next.indexCount = d.indexCount;
    next.firstIndex = d.firstIndex;
    const UINT stride = FrameRecord::stride(d.fvf);
    batch::Draw shape{batch::kindOf(d.primitive, d.vertexCount, d.indexCount != 0), d.vertexOffset, d.vertexCount,
                      stride};
    if (!mergeDraws || (shape.kind == batch::Kind::Quads && !ensureQuadIndices()) || next.card || next.ground)
        shape.kind = batch::Kind::Single;
    ++drawsGathered;
    if (pendingBatch.joins(shape) && next.sameState(pendingDraw)) {
        pendingBatch.add(shape);
        return;
    }
    flushDraws();
    pendingDraw = next;
    pendingBatch.start(shape);
    if (shape.kind == batch::Kind::Single) flushDraws();
}

// 1.7: the trees' settings for a draw of leaves (draw_constants.hpp leafShading).
LeafLook Renderer::Impl::leafLook() const {
    LeafLook l;
    l.volume = effects.treeVolume;
    l.through = effects.leafLight;
    l.tints = effects.treeTints;
    l.patches = effects.anime && effects.animeLeaves && mapOutdoors;
    sunOnScreen(l.sun);
    const float night = float(std::clamp(effects.nightNow, 0, 100)) / 100.0f;
    l.throughLight = trees::throughLight(daylight::at(effects.dayCycle ? effects.dayNow : -1).length, night);
    l.season = treeSeasonShown();  // 2.4: autumn's and Lutie's a box of their own; 3.0.25-beta.4: the winter's rime
    l.snowCaps = treeSnowCaps();
    l.viewToWorld = viewToWorldValid ? viewToWorld : nullptr;
    l.projection = camera::projectionFor(gameWidth, gameHeight);
    return l;
}


// 1.7: the water's life (water_ps waterLife's bits): 2 a swamp's bubbles (1 the fish and 4 the surf's swash gone in
// 2.7.2).
float Renderer::Impl::waterLife() const {
    // 2.4: and the water's own parts, each a box of its own: 8 the foam along the shore, 16 the sun's glints, 32 the
    // light on the bed
    // 3.0.24-beta.43: 64 a weak card's - the reflections in fewer, longer steps (EffectSettings::lean)
    // 3.0.25-beta.5 (the seasons page's 12, 14): bits 7-10 the lakes' and rivers' ice, 11-14 the sea's winter (15
    // steps each). 3.0.29-beta.10: 15 the anime world's drawn water, 16 outdoors
    const int ice = int(std::lround(iceNow() * 15.0f)), sea = int(std::lround(winterSeaNow() * 15.0f));
    return float((effects.swamp && mapPlace.swamp ? 2 : 0) + (effects.waterFoam ? 8 : 0) +
                 (effects.waterGlints ? 16 : 0) + (effects.caustics ? 32 : 0) + (effects.lean ? 64 : 0) + (ice << 7) +
                 (sea << 11) + (effects.anime && effects.animeWater ? 1 << 15 : 0) + (mapOutdoors ? 1 << 16 : 0));
}

// 1.7: the water's level in the world (its first corner) - the mirror's plane, the creatures' water. 2.7.3: and the
// highest any corner has come on this map (waterTop) - the grass's line: the game's waves lift the water and let it
// fall, and a shallow bed between their low and high grew blades and lost them over and over (cmd_fild01's pond).
// 3.0.25-beta.43 (the players' reports: 129 of 324 maps' first water noted before the map's file was read; the desktop
// check 11.12: splashes on prt_fild00's dry road, where the game draws no water to note it again): a level noted, or
// the highest corner, not the map's water once its file is read - dropped (core water::staleNote)
void Renderer::Impl::dropStaleWaterNote() {
    const rsw::World* rw = mapWorld.world();
    const bool fileKnown = rw && rw->waterKnown;
    if (!water::staleNote(waterLevelKnown, waterLevel, waterTop, fileKnown, fileKnown ? rw->waterLevel : 0.0f,
                          fileKnown ? rw->waveHeight : 0.0f))
        return;
    if (farWaterMap != mapName) farWaterMap = mapName, farWaterTold = 0;
    if (farWaterTold < 3) {
        ++farWaterTold;
        LOG_INFO("water: the level noted %.2f (the highest %.2f) on %s not its water at %.2f (the file's, waves %.2f) "
                 "- dropped", waterLevel, waterTop, mapName.c_str(), rw->waterLevel, rw->waveHeight);
    }
    waterLevelKnown = false;
}

void Renderer::Impl::noteWaterLevel(const FrameRecord& rec, const DrawCmd& d) {
    if (!viewToWorldValid || waterLevelNoted) return;
    const std::vector<uint8_t>& v = rec.vertexBytes();
    const size_t stride = FrameRecord::stride(d.fvf);
    const camera::Projection p = camera::projectionFor(gameWidth, gameHeight);
    const float* m = viewToWorld;
    float top = 0.0f, ys[4] = {}, first[4] = {};
    bool firstSeen = false;
    int seen = 0;
    for (uint32_t k = 0; k < 4 && k < d.vertexCount; ++k) {
        if (d.vertexOffset + k * stride + 16 > v.size()) break;
        float xyzw[4];
        std::memcpy(xyzw, v.data() + d.vertexOffset + k * stride, sizeof xyzw);
        if (xyzw[3] <= 0.0f) continue;
        const float vz = 1.0f / xyzw[3], vx = (xyzw[0] - p.cx) * vz / p.f0, vy = (xyzw[1] - p.cy) * vz / p.f1;
        const float y = vx * m[1] + vy * m[4] + vz * m[7] + m[10];
        if (k == 0) std::memcpy(first, xyzw, sizeof first), firstSeen = true;
        top = seen ? std::min(top, y) : y;  // up is -y
        ys[seen++] = y;
    }
    if (!seen) return;
    // 3.0.25-beta.43 (the desktop check 11.12: drops flying up from steps on prt_fild00's dry road, 9 over its water at
    // 12 - drawn at the level they were given, the ground's, else hidden under it): a corner far from the map's file's
    // level is not its water - nothing noted from this draw (the level kept from one that is, the grass's line); told
    // three times a map
    const rsw::World* rw = mapWorld.world();
    const bool fileKnown = rw && rw->waterKnown;
    for (int k = 0; k < seen; ++k) {
        if (water::ofMapsWater(ys[k], fileKnown, fileKnown ? rw->waterLevel : 0.0f, fileKnown ? rw->waveHeight : 0.0f))
            continue;
        if (farWaterMap != mapName) farWaterMap = mapName, farWaterTold = 0;
        if (farWaterTold < 3) {
            ++farWaterTold;
            LOG_INFO("water: a draw's corners far from %s's water at %.2f (the file's, waves %.2f) - %.1f %.1f "
                     "%.1f %.1f (%d seen): not its water, nothing noted from it (%u vertices, %u indices, primitive "
                     "%u; its first on the screen %.0f,%.0f w %.5f; the eye %.0f,%.0f,%.0f; the 3D view %s)",
                     mapName.c_str(), rw->waterLevel, rw->waveHeight, ys[0], ys[1], ys[2], ys[3], seen, d.vertexCount,
                     d.indexCount, unsigned(d.primitive), first[0], first[1], first[3], m[9], m[10], m[11],
                     camera::wideView() ? "on" : "off");
        }
        return;
    }
    if (firstSeen) waterLevel = ys[0];
    waterTop = waterLevelKnown ? std::min(waterTop, top) : top;
    waterLevelNoted = true;
    waterLevelKnown = true;
    // 3.0.24-beta.107 (the owner 30.11, payon's south bridge: the world in the water dropping and coming back from
    // frame to frame as the camera moved): the mirror's plane the map's still water (core water::mirrorPlane), not the
    // corner of whichever cell the game drew first - the waves lift each its own way
    const float corner = waterLevel;
    waterLevel = water::mirrorPlane(corner, rw && rw->waterKnown, rw ? rw->waterLevel : 0.0f,
                                    rw ? rw->waveHeight : 0.0f);
    if (planeToldFor != mapName) {
        planeToldFor = mapName;
        LOG_INFO("water: the mirror's plane %.2f on %s (the file's level %s%.2f, waves %.2f; the corner seen %.2f)",
                 waterLevel, mapName.c_str(), rw && rw->waterKnown ? "" : "unknown ", rw ? rw->waterLevel : 0.0f,
                 rw ? rw->waveHeight : 0.0f, corner);
    }
}

// 3.0.18-beta.204 (R-7XY449, a tester's «зайшов і відразу побіліло»): a draw's texture that is not there (let go, or
// never made) is drawn with the white one - a ground white on the game's corner colours; told once each, 12 at most
void Renderer::Impl::noteDrawnWhite(uint32_t id, int stage) {
    if (whiteTold.size() >= 12 || std::find(whiteTold.begin(), whiteTold.end(), id) != whiteTold.end()) return;
    whiteTold.push_back(id);
    const bool own = id >= 0xF0000000u;
    LOG_INFO("draw: texture %u (%s) is not there - drawn white (stage %d)%s", own ? id - 0xF0000000u : id,
             own ? "the own ground's" : "the game's", stage, whiteTold.size() == 12 ? "; no more of these told" : "");
}

}  // namespace uagfx::gpu
