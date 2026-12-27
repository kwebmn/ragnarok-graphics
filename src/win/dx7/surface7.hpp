#pragma once
#include <windows.h>

#include <ddraw.h>

#include <memory>
#include <string>
#include <vector>

#include "core/blit.hpp"
#include "core/frame.hpp"
#include "core/image.hpp"
#include "core/sprite_cells.hpp"
#include "core/surface_ops.hpp"
#include "core/surface_plan.hpp"
#include "core/texture_levels.hpp"
#include "win/dx7/com_bases.hpp"

namespace uagfx::dx7 {

// IDirectDrawSurface7. Where the pixels live depends on the role (core/surface_plan.hpp):
// - Offscreen: an Image in CPU memory (the screen copy, the calibration readback, big pictures);
// - Texture: one level of TextureLevels, owned by the top level of the mip chain and sent to its GPU texture
//   before a draw samples it;
// - RenderTarget: the GPU target; Lock and GetDC go through the context's CPU copy (win::Shadow);
// - Primary: the window (Flip and Blt onto it show a frame); ZBuffer: the renderer's depth, no pixels.
// Surfaces created together with a top surface (the back buffer of a flip chain, mip levels) live and die with it
// and share its reference count, as in DirectDraw.
class Surface7 final : public Surface7Base {
public:
    static constexpr uint32_t kMagic = 0x37534655;  // "UFS7": tells our surfaces from anything else passed in

    // A new surface with one reference, or nullptr with the reason in error.
    static Surface7* create(const SurfacePlan& plan, DWORD caps, std::string& error);
    // A surface the client hands back to us; nullptr when it is not one of ours.
    static Surface7* from(IDirectDrawSurface7* s);
    // 3.0.20-beta.82 (core/texel_check.hpp): level 0's texels of r of the game's texture whose GPU texture is
    // `gpuTexture`, as an upload sends them - the renderer's check of its copy (Renderer::setGameTexels; called
    // from Context::flush, under the driver's lock); false: no such texture, or r not inside it
    static bool gameTexels(void* context, uint32_t gpuTexture, const Rect& r, std::vector<uint32_t>& out);

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** out) override;
    ULONG STDMETHODCALLTYPE AddRef() override;
    ULONG STDMETHODCALLTYPE Release() override;
    HRESULT STDMETHODCALLTYPE AddAttachedSurface(LPDIRECTDRAWSURFACE7 surface) override;
    HRESULT STDMETHODCALLTYPE Blt(LPRECT dstRect, LPDIRECTDRAWSURFACE7 srcSurface, LPRECT srcRect, DWORD flags,
                                  LPDDBLTFX fx) override;
    HRESULT STDMETHODCALLTYPE BltFast(DWORD x, DWORD y, LPDIRECTDRAWSURFACE7 srcSurface, LPRECT srcRect,
                                      DWORD flags) override;
    HRESULT STDMETHODCALLTYPE DeleteAttachedSurface(DWORD flags, LPDIRECTDRAWSURFACE7 surface) override;
    HRESULT STDMETHODCALLTYPE Flip(LPDIRECTDRAWSURFACE7 target, DWORD flags) override;
    HRESULT STDMETHODCALLTYPE GetAttachedSurface(LPDDSCAPS2 caps, LPDIRECTDRAWSURFACE7* out) override;
    HRESULT STDMETHODCALLTYPE GetCaps(LPDDSCAPS2 caps) override;
    HRESULT STDMETHODCALLTYPE GetColorKey(DWORD flags, LPDDCOLORKEY key) override;
    HRESULT STDMETHODCALLTYPE GetDC(HDC* out) override;
    HRESULT STDMETHODCALLTYPE GetPixelFormat(LPDDPIXELFORMAT format) override;
    HRESULT STDMETHODCALLTYPE GetSurfaceDesc(LPDDSURFACEDESC2 desc) override;
    HRESULT STDMETHODCALLTYPE IsLost() override;
    HRESULT STDMETHODCALLTYPE Lock(LPRECT rect, LPDDSURFACEDESC2 desc, DWORD flags, HANDLE event) override;
    HRESULT STDMETHODCALLTYPE ReleaseDC(HDC dc) override;
    HRESULT STDMETHODCALLTYPE Restore() override;
    HRESULT STDMETHODCALLTYPE SetClipper(LPDIRECTDRAWCLIPPER clipper) override;
    HRESULT STDMETHODCALLTYPE SetColorKey(DWORD flags, LPDDCOLORKEY key) override;
    HRESULT STDMETHODCALLTYPE Unlock(LPRECT rect) override;

    SurfaceRole role() const { return role_; }
    Surface7* zBuffer() const { return zBuffer_; }
    // Textures: the GPU texture of the chain, whether it has a colour key, and the uploads a draw needs first.
    uint32_t gpuTexture() const { return top()->gpuTexture_; }
    bool colorKeyed() const { return colorKey().enabled; }
    // 3.0.28-beta.4: a new map's textures the game has written - into the record with its loading pictures and the
    // map's first ones, up to `most` bytes, not each with the draw it is first seen in; how many went
    static int sendWritten(FrameRecord& record, size_t most);
    void sync(FrameRecord& record);
    // 0.93: a sprite cache's: what the game wrote into the cell at texel (x, y) - sprite_exe::Source, 0 none.
    uint8_t spriteAt(float x, float y, bool* card = nullptr) const;  // 0.95: a card on the ground
    // 3.0.18-beta.178: ... the cell at texture coordinates (u, v) when it holds a number's frame (win/sharp_frames),
    // the cache's size in texels with it; nullptr otherwise. anySpriteNumber: whether any cell does (a draw's check)
    const sprite_cells::Cell* spriteNumberAt(float u, float v, int& width, int& height) const;
    bool anySpriteNumber() const { return top()->cells_.anyNumber(); }
    // 3.0.18-beta.184: a sprite cache (cells written in it) - never a skill's sheet of specks (win/sharp_specks)
    bool spriteCache() const { return top()->cells_.size() > 0; }
    // 2.5.18: what CTexture::Update just wrote into this texture (win/texture_hook.hpp) as its picture had it - w x h
    // texels at (x, y), pitch in texels - kept to go up in full colour; false: not kept.
    bool fullColour(int x, int y, int w, int h, const uint32_t* picture, int pitch);
    // 3.0.15-beta.1 (2.7.53's, back): a texture's top level in ARGB (rows from the top) - false for a surface that is
    // not a texture (core/effect_capture's textures)
    bool topArgb(std::vector<uint32_t>& out) const;
    // 3.0.18-beta.181: its top level written since it last went up (a new texture too) - core/texture_levels' dirty
    bool topDirty() const;
    int width() const { return width_; }
    int height() const { return height_; }

private:
    Surface7(SurfaceRole role, DWORD caps, int width, int height, PixelFormat format);
    ~Surface7() override;
    Surface7* top() { return root_ ? root_ : this; }
    const Surface7* top() const { return root_ ? root_ : this; }
    Rect bounds() const { return Rect{0, 0, width_, height_}; }
    Place place() const;
    Image& pixels();  // Offscreen and Texture only
    ColorKey colorKey() const;
    int pitch() const;
    void changed(const Rect& r);
    void describe(DDSURFACEDESC2& d, void* bits) const;
    HRESULT blit(BlitAction action, const Rect& dr, Surface7* src, const Rect& sr, const DDBLTFX* fx,
                 const ColorKey& key);
    void freeDc();

    uint32_t magic_ = kMagic;
    LONG refs_ = 1;
    SurfaceRole role_;
    DWORD caps_;
    int width_;
    int height_;
    PixelFormat format_;
    Image image_;                            // Offscreen
    ColorKey key_;                           // Offscreen; a texture keeps its key in TextureLevels
    std::unique_ptr<TextureLevels> levels_;  // Texture, top level only
    int level_ = 0;
    bool written_ = false;                   // Texture, top level only: by the game, since it was made
    unsigned born_ = 0;                      // likewise: the map start it was made in or after
    uint32_t gpuTexture_ = 0;                // Texture, top level only
    Surface7* root_ = nullptr;               // the top surface this one was created with
    Surface7* next_ = nullptr;               // owned: the back buffer of a primary, the next mip level
    Surface7* zBuffer_ = nullptr;            // counted: AddAttachedSurface
    IDirectDrawClipper* clipper_ = nullptr;  // counted
    bool locked_ = false;
    Rect lockRect_;
    sprite_cells::Cells cells_;  // 0.93: top level of a sprite cache - its cells and what each holds now
    HDC dc_ = nullptr;
    HBITMAP dib_ = nullptr;
    HGDIOBJ oldBitmap_ = nullptr;
    uint32_t* dibBits_ = nullptr;
    std::vector<uint32_t> dcBefore_;  // the frame as GetDC gave it: ReleaseDC writes back only what GDI changed
};

}  // namespace uagfx::dx7
