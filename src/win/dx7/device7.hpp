#pragma once
#include <windows.h>

#include <d3d.h>

#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "core/afterimage.hpp"
#include "core/aura_portal.hpp"
#include "core/cast_look.hpp"
#include "core/effect_capture.hpp"
#include "core/effect_exe.hpp"
#include "core/model_fade.hpp"
#include "core/d3d7.hpp"
#include "core/scene.hpp"
#include "core/states.hpp"
#include "win/dx7/com_bases.hpp"

namespace uagfx::dx7 {

class Surface7;

// IDirect3DDevice7: keeps the D3D7 states and bound textures, and turns Clear, SetViewport and the draws into the
// frame record (Task 2) that the renderer plays on the GPU. XYZRHW vertices come transformed and lit, so
// transforms, lights and materials are accepted and ignored (states.md §4, §6). It holds references to its target
// and to the bound textures; nothing holds it, so the client's last Release returns 0 (surfaces-present-caps.md §7).
class Device7 final : public Device7Base {
public:
    explicit Device7(Surface7* target);
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** out) override;
    ULONG STDMETHODCALLTYPE AddRef() override;
    ULONG STDMETHODCALLTYPE Release() override;
    HRESULT STDMETHODCALLTYPE GetCaps(D3DDEVICEDESC7* desc) override;
    HRESULT STDMETHODCALLTYPE EnumTextureFormats(LPD3DENUMPIXELFORMATSCALLBACK cb, void* ctx) override;
    HRESULT STDMETHODCALLTYPE BeginScene() override;
    HRESULT STDMETHODCALLTYPE EndScene() override;
    HRESULT STDMETHODCALLTYPE SetRenderTarget(IDirectDrawSurface7* surface, DWORD flags) override;
    HRESULT STDMETHODCALLTYPE GetRenderTarget(IDirectDrawSurface7** surface) override;
    HRESULT STDMETHODCALLTYPE Clear(DWORD count, D3DRECT* rects, DWORD flags, D3DCOLOR color, D3DVALUE z,
                                    DWORD stencil) override;
    HRESULT STDMETHODCALLTYPE SetTransform(D3DTRANSFORMSTATETYPE state, D3DMATRIX* matrix) override;
    HRESULT STDMETHODCALLTYPE SetViewport(D3DVIEWPORT7* data) override;
    HRESULT STDMETHODCALLTYPE GetViewport(D3DVIEWPORT7* data) override;
    HRESULT STDMETHODCALLTYPE SetMaterial(D3DMATERIAL7* data) override;
    HRESULT STDMETHODCALLTYPE SetLight(DWORD idx, D3DLIGHT7* data) override;
    HRESULT STDMETHODCALLTYPE SetRenderState(D3DRENDERSTATETYPE state, DWORD value) override;
    HRESULT STDMETHODCALLTYPE GetRenderState(D3DRENDERSTATETYPE state, LPDWORD value) override;
    HRESULT STDMETHODCALLTYPE PreLoad(IDirectDrawSurface7* surface) override;
    HRESULT STDMETHODCALLTYPE DrawPrimitive(D3DPRIMITIVETYPE type, DWORD fvf, void* vertices, DWORD vertexCount,
                                            DWORD flags) override;
    HRESULT STDMETHODCALLTYPE DrawIndexedPrimitive(D3DPRIMITIVETYPE type, DWORD fvf, void* vertices,
                                                   DWORD vertexCount, WORD* indices, DWORD indexCount,
                                                   DWORD flags) override;
    HRESULT STDMETHODCALLTYPE GetTexture(DWORD stage, IDirectDrawSurface7** surface) override;
    HRESULT STDMETHODCALLTYPE SetTexture(DWORD stage, IDirectDrawSurface7* surface) override;
    HRESULT STDMETHODCALLTYPE GetTextureStageState(DWORD stage, D3DTEXTURESTAGESTATETYPE type, LPDWORD value) override;
    HRESULT STDMETHODCALLTYPE SetTextureStageState(DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD value) override;
    HRESULT STDMETHODCALLTYPE ValidateDevice(LPDWORD passes) override;
    HRESULT STDMETHODCALLTYPE LightEnable(DWORD idx, WINBOOL enable) override;
    // 3.0.19-beta.50 (the owner: «3 можем сделать?»; core/quad_batch): [quality] batch_ground - the ground's cells
    // gathered into one draw; flushLive - the live device's gathered cells recorded now (a texture's picture about to
    // change: Surface7::changed)
    static void setBatchGround(bool on);
    static void flushLive();

private:
    ~Device7() override;
    // 3.0.19-beta.50: the ground's cells (4-vertex TL2 strips, uaRO.exe FUN_0040BF60) in a row with the same textures
    // and states gathered - recorded as one triangle list when anything else comes: a state, a texture, the viewport,
    // a clear, another draw, a texture's picture changed, the scene's end
    struct QuadBatch {
        std::vector<uint8_t> vertices;
        std::vector<uint16_t> indices;
        uint32_t quads = 0;
        Surface7* textures[2] = {nullptr, nullptr};
        uint32_t states = 0;  // DeviceStates' version as they came
        DWORD fvf = 0;        // 3.0.24-beta.78: the ground's cells (TL2) or the water's (TL1)
    };
    QuadBatch batch_;
    uint64_t batchedQuads_ = 0, batchDraws_ = 0, waterQuads_ = 0;  // for the log
    bool batchTold_ = false;
    void flushBatch();
    bool batched(D3DPRIMITIVETYPE type, DWORD fvf, const void* vertices, DWORD vertexCount);
    HRESULT record(D3DPRIMITIVETYPE type, DWORD fvf, const void* vertices, DWORD vertexCount, const WORD* indices,
                   DWORD indexCount);

    LONG refs_ = 1;
    int negativeTold_ = 0;  // 3.0.18-beta.229: [effects] fix_negative's lines
    Surface7* target_;
    Surface7* textures_[d3d7::kStages] = {};
    DeviceStates states_;
    SetupCache setupCache_;  // 3.0.19-beta.30: its resolved setup while states_ stay the same
    SceneTracker scene_;  // which draws are interface (stage 3)
    D3DVIEWPORT7 viewport_{};
    std::vector<uint8_t> soft_;  // 0.27: a draw of the level 99 aura's vertices, softer
    std::vector<uint8_t> sharp_;  // 3.0.18-beta.178: a number's draw moved into its sharp copy (win/sharp_frames)
    std::vector<uint32_t> specks_;  // 3.0.18-beta.181: a Storm Gust texture's texels (win/sharp_specks)
    auraportal::Portals portals_;
    // 3.0.13-beta.17: [effects] fade_models - the character's body on the screen this frame, the camera, each model's
    // see-through
    bool fadeTold_ = false;
    // 3.0.16-beta.13 (the owner's pick 15 of «20 идей»): [effects] body_tints - the character's place on the screen
    // this frame and its tint (.14: the afterimages gone)
    modelfade::Focus hero_;
    afterimage::Tint tint_;
    bool tintTold_ = false;
    // 3.0.15-beta.1: the skills' effects' draws written to uaro-effects.txt in betas (core/effect_capture.hpp)
    effect_capture::Recorder capture_;
    std::set<int> captureFirst_;  // 3.0.15-beta.10: the effects whose first line is written
    // 3.0.15-beta.2: [effects] new_casting (core/cast_look.hpp) - the casting's walls in a copy; the circle being drawn
    castlook::Looks castLooks_;
    std::vector<uint8_t> cast_;
    bool castCircleNext_ = false, castTold_ = false, stormTold_ = false;
    uint32_t captureFrame_ = 0;
    int captureState_ = 0;  // 0 not asked, 1 writing, -1 not (a release, or the file would not open)
    void captureEffect(const effect_exe::Tag& tag, const DrawSetup& setup, DWORD fvf, const void* vertices,
                       DWORD vertexCount, const WORD* indices, DWORD indexCount);
    bool overPortalTold_ = false;  // 3.0.13-beta.15: [effects] aura_portals - where the portals were drawn
    bool ownAuraTold_ = false;     // 3.0.19-beta.13: the character's own aura left out from the eyes (the 3D view)
    bool numberOpacityTold_ = false;  // 3.0.27-beta.12 (idea 15): a number's frame drawn at [interface] number_opacity
    bool eyeEffectTold_[2] = {};   // 3.0.19-beta.39: an effect left out at the eyes (anyone's, the character's own)
    // 3.0.25-beta.14 ([effects] season_sakura; core/game_weather): the game's own sakura left out outside its land's
    // spring - looked at again each half second while it is drawn; the map and the verdict last told
    bool sakuraHidden();
    unsigned long long sakuraAt_ = 0;
    bool sakuraHidden_ = false;
    std::string sakuraMap_;
    // 3.0.19-beta.18 (R-57KBSF): the 3D view's actors' sprites with their depth nearer (core view3d::spriteDepth)
    std::vector<uint8_t> upright_;
    bool uprightTold_ = false;
    // 3.0.20-beta.78: the sprites the game keeps over everything, told to the renderer in the 3D view
    bool overAllTold_ = false;
    uint32_t overAllDraws_ = 0;
    // 2.7.37, diagnostics (the tester: «все умения, и даже когда кастуется что-то, какие-то очень яркие»): the skills'
    // draws made softer and the draws that add light of no effect known, told every 10 s
    uint32_t skillDraws_ = 0, plainAdds_ = 0;
    ULONGLONG skillsTold_ = 0;
    // 3.0.9-beta.1 (the user on Berserk's yellow wash: «засветку оставить но сделать ее мягкой»): the widest of
    // those draws in the 10 s - where it lies, its vertices, its colours, how it blends, its texture - and how many
    // covered half the game's picture or more: the facts before the wash is made softer
    struct PlainAdd {
        float x0 = 0, y0 = 0, x1 = 0, y1 = 0, z0 = 0, z1 = 0;
        uint32_t vertices = 0, primitive = 0, srcBlend = 0, dstBlend = 0, colourMin = 0, colourMax = 0;
        int texWidth = 0, texHeight = 0;
        float area = -1.0f;
    };
    PlainAdd widestAdd_;
    uint32_t wideAdds_ = 0;
    // 3.0.9-beta.2: the white that stayed over the world after Berserk (R-5FB7PU: the night under it untouched, the
    // game's own picture white too) lay over everything - a blended draw with the interface covering half the picture
    // or more: the widest of those in the 10 s and how many
    PlainAdd widestOver_;
    uint32_t wideOvers_ = 0;
    static PlainAdd measure(const uint8_t* vertices, uint32_t count, uint32_t stride);
    void notePlainAdd(const uint8_t* vertices, uint32_t count, uint32_t stride, uint32_t primitive, uint32_t srcBlend);
    void noteOver(const uint8_t* vertices, uint32_t count, uint32_t stride, uint32_t primitive, uint32_t srcBlend,
                  uint32_t dstBlend);
};

}  // namespace uagfx::dx7
