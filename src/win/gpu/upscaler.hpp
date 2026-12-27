#pragma once
#include <windows.h>

#include <d3d12.h>

namespace uagfx::gpu {

// Part 3: DLSS (uaro-render64.exe, through NVIDIA Streamline) for the renderer. The renderer draws the world at the
// upscaler's render size with a sub-pixel jitter, works out the motion of every pixel from the game's camera, and at
// each present asks for the world at the target's size; the interface goes on top afterwards. The renderer owns every
// texture; the upscaler records its work on the renderer's command list.
class Upscaler {
public:
    virtual ~Upscaler() = default;
    virtual const char* name() const = 0;  // "DLAA", "DLSS Quality", ...: for the log
    // 2.5.24: the frames shown a frame of the game since the last ask, with frame generation (the generated ones
    // too); 0 when it generated none - for the frame counter, twice a second
    virtual double shownPerFrame() { return 0.0; }
    // 2.5.25: the frames this present shows, the game's and the generated ones: 1 without frame generation
    virtual int shownPerPresent() const { return 1; }
    // The render size for an output of outW x outH; false when it cannot work at that size.
    virtual bool renderSize(int outW, int outH, int& renderW, int& renderH) = 0;

    struct Frame {
        ID3D12GraphicsCommandList* list = nullptr;
        ID3D12Resource* color = nullptr;   // render size: the world, jittered
        ID3D12Resource* depth = nullptr;   // render size, R32 (the game's depth, 0 near ... 1 far)
        ID3D12Resource* motion = nullptr;  // render size, R16G16: where each pixel was, minus where it is, in pixels
        ID3D12Resource* output = nullptr;  // output size, unordered access
        // 0.22.3, render size, R8: 1 where the history is not to be taken (characters, monsters, effects - they move
        // on their own, their motion is not the camera's); null: none.
        ID3D12Resource* bias = nullptr;
        D3D12_RESOURCE_STATES colorState{}, depthState{}, motionState{}, outputState{}, biasState{};  // left so
        int renderW = 0, renderH = 0, outW = 0, outH = 0;
        float jitter[2] = {0, 0};  // render pixels: how far the world's geometry was moved this frame
        bool reset = false;        // no history to use: the first frame, a new size, a camera jump
        // Row-major, row vectors, no jitter (Streamline's conventions).
        float viewToClip[16]{}, clipToView[16]{}, clipToPrevClip[16]{}, prevClipToClip[16]{};
        float nearZ = 0, farZ = 0, fovY = 0, aspect = 0;  // fovY in radians; aspect width / height
        float cameraPos[3]{}, cameraUp[3]{}, cameraRight[3]{}, cameraFwd[3]{};
    };
    // Records the upscale; false when it failed - the renderer then stretches the world itself. The command list's
    // state (heaps, root signature, pipeline, targets) is the renderer's to set again afterwards.
    virtual bool evaluate(const Frame& f) = 0;

    // Frame generation (DLSS-G), when it was asked for and the card has it: the frame's life around the present.
    struct Generation {
        ID3D12GraphicsCommandList* list = nullptr;  // submitted right before the present
        ID3D12Resource* hudless = nullptr;          // back buffer size: the picture without the interface
        ID3D12Resource* ui = nullptr;               // back buffer size: the interface, premultiplied
        D3D12_RESOURCE_STATES hudlessState{}, uiState{};
        RECT picture{};                             // where the picture is in the back buffer
        int backWidth = 0, backHeight = 0;
        bool on = false;  // generate around this frame: a world on screen with a known camera
    };
    // 3.0.28-beta.3 (core/finer): the world at the output's own size instead of its mode's; true: its size changed
    virtual bool setFine(bool) { return false; }
    // 0.62: the world drawn larger than the picture and only made smaller (supersampling with the interface at the
    // screen's pixels): no motion, no jitter, no evaluate - the renderer shrinks the world into the picture itself.
    virtual bool passthrough() const { return false; }
    // 0.75: the renderer runs it itself (its TAA) instead of evaluate()
    virtual bool inRenderer() const { return false; }
    virtual bool generates() const { return false; }
    virtual bool generating() const { return false; }   // on as of the last present: off takes a present to apply
    // 2.5.26: NVIDIA Reflex on (with frame generation, or [frames] reflex): the latency markers below every frame -
    // renderStart, presentStart right before the present, afterPresent after it (Reflex's sleep)
    virtual bool latencyMarkers() const { return false; }
    virtual void renderStart() {}                        // the frame's first commands arrived
    virtual void beforePresent(const Generation&) {}     // frame generation's inputs and options, before the submit
    virtual void presentStart() {}                       // 2.5.26: the present comes now
    virtual void afterPresent() {}                       // the next frame begins (latency markers, sleep)
    // Generation off now: before the swap chain changes size, and for frames without the upscale (Pause).
    virtual void suspend() {}
};

// 0.62: [display] ui_native - the world at render_scale, the interface at the picture's own pixels.
class Supersample : public Upscaler {
public:
    void setRatio(double r) { ratio_ = r; }
    const char* name() const override { return "supersampling (the interface at the screen's pixels)"; }
    bool renderSize(int outW, int outH, int& renderW, int& renderH) override {
        renderW = int(outW * ratio_ + 0.5);
        renderH = int(outH * ratio_ + 0.5);
        return ratio_ > 1.0 && renderW <= 16384 && renderH <= 16384;
    }
    bool evaluate(const Frame&) override { return false; }
    bool passthrough() const override { return true; }

private:
    double ratio_ = 1.0;
};

// 0.75: [display] taa - the renderer's own temporal anti-aliasing, for any graphics card (DLSS needs an NVIDIA RTX
// one): the world jittered at the picture's size, each frame blended into the last along its motion (taa_ps).
class Taa : public Upscaler {
public:
    const char* name() const override { return "TAA"; }
    bool renderSize(int outW, int outH, int& renderW, int& renderH) override {
        renderW = outW;
        renderH = outH;
        return outW > 0 && outH > 0;
    }
    bool evaluate(const Frame&) override { return false; }
    bool inRenderer() const override { return true; }
};

}  // namespace uagfx::gpu
