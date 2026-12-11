#include <windows.h>

#include <d3d11.h>

#include <algorithm>
#include <string>

#include "core/game_camera.hpp"
#include "core/holiday.hpp"
#include "core/holiday_tree.hpp"
#include "core/holiday_sprites.hpp"
#include "core/outdoors.hpp"
#include "core/view3d.hpp"
#include "win/gpu/renderer11.hpp"
#include "win/log.hpp"

namespace uagfx::gpu {

// 3.0.25-beta.6 (the owner 9.12 «делай все, все нравится» - the seasons page's 21 and 23): the holiday's lights on
// Direct3D 11, as Direct3D 12's (holiday.cpp) - a town's garlands along its roofs and the new year's fireworks, turned
// to the screen (core/holiday_sprites) and added over the world by holiday_vs/holiday_ps, after the sky

namespace {

template <typename T>
void drop(T*& p) {
    if (p) p->Release();
    p = nullptr;
}

struct Clock {
    int month = 1, day = 1, hour = 0, minute = 0;
    double second = 0.0;
};

Clock localClock() {
    SYSTEMTIME t;
    GetLocalTime(&t);
    return Clock{int(t.wMonth), int(t.wDay), int(t.wHour), int(t.wMinute),
                 double(t.wSecond) + double(t.wMilliseconds) / 1000.0};
}

}  // namespace

bool Renderer11::garlandsWanted() const {
    if (!effects_.seasons || !effects_.holidayGarlands || !outdoors_ || !town(map_)) return false;
    const Clock c = localClock();
    return holiday::on(effects_.holiday, c.month, c.day);
}

// 3.0.25-beta.41 (as holiday.cpp's): the tree in Prontera's map as win/updates_hook puts it there; .46 the five
// towns' too
bool Renderer11::holidayTreeShown() const {
    if (!effects_.seasons || !holiday::treeShown(map_, effects_.holidayTree, effects_.holidayTownTrees)) return false;
    const Clock c = localClock();
    return holiday::on(effects_.holiday, c.month, c.day);
}

// 3.0.25-beta.46 (as holiday.cpp's): the first star of the Holy Supper in the 3D sky
int Renderer11::firstStarPartNow() const {
    if (!effects_.seasons || !effects_.holidayStar || !outdoors_) return 0;
    const Clock c = localClock();
    if (!holiday::firstStarOn(effects_.holiday, c.month, c.day, c.hour)) return 0;
    float way[3] = {0.0f, 0.0f, 0.0f};
    const bool lit = mapSun(way);
    const int part = view3d::firstStarPart(effects_.dayCycle, way);
    if (firstStarToldFor_ != map_) {
        firstStarToldFor_ = map_;
        LOG_INFO("3D sky: the first star over %s - %d of 256 round the horizon (%s), as the night comes (Direct3D 11)",
                 map_.c_str(), part >> view3d::kFirstStarShift,
                 !lit ? "no light known" : effects_.dayCycle ? "where the sun sets at 20:00" : "by the map's light");
    }
    return part;
}

float Renderer11::fireworksNow() const {
    if (!effects_.seasons || !effects_.holidayFireworks || !outdoors_) return 0.0f;
    const Clock c = localClock();
    return holiday::fireworksAt(effects_.holiday, c.month, c.day, c.hour, c.minute, c.second);
}

bool Renderer11::iciclesWanted() const {
    return effects_.seasons && effects_.seasonIcicles && outdoors_ && year_.snow > 0.0f && town(map_);
}

bool Renderer11::breathWanted() const {
    return effects_.seasons && effects_.seasonBreath && outdoors_ && year_.snow > 0.0f;
}

// 3.0.25-beta.13: the players' mouths this frame (core/breath mouthsOf) and the breath followed on
breath::TextureOf Renderer11::spriteCellsOf() {
    return [this](uint32_t id, breath::TextureCells& t) {
        const auto it = textures_.find(id);
        if (it == textures_.end()) return false;
        t.cells = &it->second.cells;
        t.width = it->second.width;
        t.height = it->second.height;
        return true;
    };
}

void Renderer11::noteBreath(const FrameRecord& rec, size_t from) {
    breathNoted_ = true;
    if (!cameraValid_) return;
    const std::vector<breath::Mouth> mouths =
        breath::mouthsOf(rec, from, spriteCellsOf(), viewToWorld_, camera::projectionFor(gameWidth_, gameHeight_));
    breathTracker_.update(mouths, waterTime(), windNow_.x * windNow_.strength, windNow_.z * windNow_.strength);
    if (breathLoggedMap_ != map_ && !mouths.empty()) {
        breathLoggedMap_ = map_;
        LOG_INFO("breath: on %s - %u characters breathing in the frost (Direct3D 11)", map_.c_str(),
                 unsigned(mouths.size()));
    }
}

// 3.0.25-beta.42 ([effects] footprints_by_gait; as Direct3D 12's holiday.cpp): the frame's round shadows with the
// gaits of the layers standing on them (core/gait), noteFoot taking each shadow's; told once a map
void Renderer11::noteGaits(const FrameRecord& rec, size_t from) {
    gaitsNoted_ = true;
    frameGaits_ = gait::shadowsOf(rec, from, spriteCellsOf());
    if (gaitsLoggedMap_ == map_) return;
    unsigned by[5] = {};
    for (const gait::ShadowGait& s : frameGaits_) ++by[std::min(size_t(s.gait), size_t(4))];
    if (!by[2] && !by[3] && !by[4]) return;
    gaitsLoggedMap_ = map_;
    LOG_INFO("footprints by gait on %s: %u round shadows - %u on feet, %u hopping, %u crawling, %u flying, %u not "
             "known (Direct3D 11)",
             map_.c_str(), unsigned(frameGaits_.size()), by[1], by[2], by[3], by[4], by[0]);
}

void Renderer11::applyHoliday() {
    holidayDone_ = true;
    if (!holidayVs_ || !holidayPs_ || !cameraValid_ || !target_.texture) return;
    const bool wantGarlands = garlandsWanted();
    const float fireworks = fireworksNow();
    static const std::vector<garlands::Bulb> kNone;
    const std::vector<garlands::Bulb>& bulbs = wantGarlands ? mapWorld_.garlands() : kNone;
    holiday_sprites::Winter winter;  // 3.0.25-beta.13
    if (iciclesWanted() && !mapWorld_.icicles().empty()) winter.icicles = &mapWorld_.icicles();
    if (breathWanted() && !breathTracker_.puffs().empty()) winter.puffs = &breathTracker_.puffs();
    if (bulbs.empty() && fireworks <= 0.0f && !winter.icicles && !winter.puffs) return;
    if (!depthViews()) return;
    const float* m = viewToWorld_;
    const int w = target_.width, ht = target_.height;
    holiday_sprites::View v;
    v.viewToWorld = m;
    v.proj = camera::projectionFor(gameWidth_, gameHeight_);
    v.scale = float(scale_);
    v.width = w;
    v.height = ht;
    v.wide = camera::wideView();
    v.axes = mapWorld_.axes();
    if (cameraTargetZ_ > 0.0f) {  // the point the camera looks at: the character
        const float tz = cameraTargetZ_;
        v.centre[0] = tz * m[6] + m[9];
        v.centre[1] = tz * m[7] + m[10];
        v.centre[2] = tz * m[8] + m[11];
        v.centreKnown = true;
    }
    static holiday_sprites::Frame frame;  // 120 KB: not on the stack
    const float night = float(std::clamp(effects_.nightNow, 0, 100)) / 100.0f;
    holiday_sprites::build(v, bulbs, winter, night, double(waterTime()), fireworks, frame);
    if (holidayLoggedMap_ != map_ || (fireworks > 0.0f) != holidayFireworksLogged_) {
        holidayLoggedMap_ = map_;
        holidayFireworksLogged_ = fireworks > 0.0f;
        LOG_INFO("holiday lights: on %s - %u garland bulbs (%u in sight), %u icicles (%u in sight)%s", map_.c_str(),
                 unsigned(bulbs.size()), frame.bulbs, winter.icicles ? unsigned(winter.icicles->size()) : 0u,
                 frame.icicles, fireworks > 0.0f ? ", the fireworks" : "");
    }
    if (!frame.count) return;
    if (!holidayData_) {
        D3D11_TEXTURE2D_DESC d{};
        d.Width = UINT(holiday_sprites::kMost * 3);
        d.Height = 1;
        d.MipLevels = d.ArraySize = 1;
        d.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
        d.SampleDesc.Count = 1;
        d.Usage = D3D11_USAGE_DEFAULT;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        if (FAILED(device_->CreateTexture2D(&d, nullptr, &holidayData_)) ||
            FAILED(device_->CreateShaderResourceView(holidayData_, nullptr, &holidayDataSrv_))) {
            drop(holidayData_);
            LOG_ERROR("holiday lights: no memory for their list (Direct3D 11): none");
            drop(holidayPs_);  // not tried again
            return;
        }
    }
    D3D11_RECT clip{LONG(std::clamp(frame.x0, 0.0f, float(w))), LONG(std::clamp(frame.y0, 0.0f, float(ht))),
                    LONG(std::clamp(frame.x1 + 1.0f, 0.0f, float(w))),
                    LONG(std::clamp(frame.y1 + 1.0f, 0.0f, float(ht)))};
    if (clip.right <= clip.left || clip.bottom <= clip.top) return;
    const D3D11_BOX box{0, 0, 0, UINT(frame.count * 3), 1, 1};
    ctx_->UpdateSubresource(holidayData_, 0, &box, frame.data, UINT(frame.count * 3 * sizeof frame.data[0]), 0);
    Constants c{};
    const camera::Projection& proj = v.proj;
    const float pv[6] = {proj.f0, proj.f1, proj.cx, proj.cy, proj.nearZ, proj.farZ};
    std::copy(pv, pv + 6, c.projection);
    c.targetSize[0] = float(w);
    c.targetSize[1] = float(ht);
    c.scale = v.scale;
    c.uiPixels[0] = float(w);
    c.uiPixels[1] = float(ht);
    targetBound_ = false;  // the next draw binds the target, the viewport and the game's shaders again
    ID3D11ShaderResourceView* none[4] = {nullptr, nullptr, nullptr, nullptr};
    ctx_->PSSetShaderResources(0, 4, none);
    ctx_->OMSetRenderTargets(1, &target_.rtv, nullptr);
    const D3D11_VIEWPORT vp{0.0f, 0.0f, float(w), float(ht), 0.0f, 1.0f};
    ctx_->RSSetViewports(1, &vp);
    ctx_->RSSetScissorRects(1, &clip);
    setConstants(c);
    ctx_->OMSetBlendState(blendState(true, d3d7::BLEND_ONE, d3d7::BLEND_INVSRCALPHA,
                                     D3D11_COLOR_WRITE_ENABLE_RED | D3D11_COLOR_WRITE_ENABLE_GREEN |
                                         D3D11_COLOR_WRITE_ENABLE_BLUE),
                          nullptr, 0xFFFFFFFF);
    ctx_->OMSetDepthStencilState(depthState(false, false, d3d7::CMP_ALWAYS), 0);
    ctx_->RSSetState(rasterState(d3d7::CULL_NONE));
    ctx_->IASetInputLayout(nullptr);
    ctx_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx_->VSSetShader(holidayVs_, nullptr, 0);
    ctx_->PSSetShader(holidayPs_, nullptr, 0);
    ctx_->VSSetConstantBuffers(0, 1, &constants_);
    ctx_->PSSetConstantBuffers(0, 1, &constants_);
    passSamplers();
    ctx_->VSSetShaderResources(1, 1, &holidayDataSrv_);  // the vertex shader places the quads from the list
    ID3D11ShaderResourceView* views[4] = {nullptr, holidayDataSrv_, nullptr, depthSrv_};
    ctx_->PSSetShaderResources(0, 4, views);
    ctx_->Draw(UINT(6 * frame.count), 0);
    ctx_->PSSetShaderResources(0, 4, none);
    ctx_->VSSetShaderResources(1, 1, none);
    const D3D11_RECT whole{0, 0, w, ht};
    ctx_->RSSetScissorRects(1, &whole);
}

}  // namespace uagfx::gpu
