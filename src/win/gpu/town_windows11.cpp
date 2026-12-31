#include <windows.h>

#include <d3d11.h>

#include <algorithm>

#include "core/town_windows.hpp"
#include "win/gpu/renderer11.hpp"
#include "win/log.hpp"

namespace uagfx::gpu {
namespace {
template <typename T>
void drop(T*& p) {
    if (p) p->Release();
    p = nullptr;
}
}  // namespace

// 3.0.29-beta.36 (town_windows.cpp, as Direct3D 12's): the towns' marked windows - a wall's marks made when its draw
// first asks for them, two a frame, let go by day and on the next map

float Renderer11::windowsLit() const {
    if (!effects_.nightWindows || !outdoors_) return 0.0f;
    return townwin::lit(effects_.nightNow, effects_.nightStrength,
                        effects_.seasons && effects_.seasonWindows, year_.snow);
}

void Renderer11::dropWindowPictures() {
    for (auto& w : windowPics_) {
        drop(w.second.srv);
        drop(w.second.texture);
    }
    windowPics_.clear();
}

void Renderer11::windowPicturesFrame() {
    windowsLeft_ = 2;
    if (!windowPics_.empty() && (windowsMap_ != map_ || windowsLit() <= 0.0f)) dropWindowPictures();
}

ID3D11ShaderResourceView* Renderer11::windowsOf(const Texture& t) {
    if (!townwin::burning(t.windows) || windowsLit() <= 0.0f) return nullptr;
    const auto it = windowPics_.find(t.windows);
    if (it != windowPics_.end()) return it->second.srv;
    if (windowsLeft_ <= 0) return nullptr;
    --windowsLeft_;
    WindowPic made;
    townwin::Picture p;
    if (townwin::picture(t.windows, p)) {
        std::vector<D3D11_SUBRESOURCE_DATA> data(p.levels.size());
        for (size_t l = 0; l < p.levels.size(); ++l) {
            data[l].pSysMem = p.levels[l].data();
            data[l].SysMemPitch = UINT(std::max(p.width >> l, 1)) * 4;
        }
        D3D11_TEXTURE2D_DESC d{};
        d.Width = UINT(p.width);
        d.Height = UINT(p.height);
        d.MipLevels = UINT(p.levels.size());
        d.ArraySize = 1;
        d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        d.SampleDesc.Count = 1;
        d.Usage = D3D11_USAGE_IMMUTABLE;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        if (FAILED(device_->CreateTexture2D(&d, data.data(), &made.texture)) ||
            FAILED(device_->CreateShaderResourceView(made.texture, nullptr, &made.srv))) {
            drop(made.srv);
            drop(made.texture);
        }
    }
    if (windowPics_.empty()) {
        windowsMap_ = map_;
        LOG_INFO("night windows: the marked ones of %s's houses lit (%d textures known, Direct3D 11)", map_.c_str(),
                 townwin::count());
    }
    windowPics_[t.windows] = made;  // none: not tried again on this map
    return made.srv;
}

}  // namespace uagfx::gpu
