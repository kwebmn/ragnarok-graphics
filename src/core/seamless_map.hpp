#pragma once

namespace uagfx::seamless {

// 3.0.25-beta.21 (RO Classic+'s «no loading screens», the owner's pick 10.12, «нужно сделать так чтобы эту функцию
// можно было включать и выключать»): [interface] seamless_maps - a map changed from the world keeps the world's last
// picture on the screen while the next map loads instead of the game's loading picture. The players' logs of 10.12:
// 0.09-0.7 s from the loading picture to the world (a few 1.2-2.2 s), the old map's last frame 0.14-0.17 s before the
// first loading picture with no frame between them. A load past kMostMs shows the loading picture from then on (a
// picture standing still that long passes for a hang); the first map after the character list shows it as ever.
constexpr double kMostMs = 2500.0;

class Hold {
public:
    // A frame at `ms` (one clock): the switch on, a map loading now (the game's map start or the driver's load watch),
    // the frame's picture the world of a map. True: the frame is not shown - the screen keeps the picture it has.
    bool frame(double ms, bool on, bool loading, bool world);
    // The frame that let a hold go: how long it held (ms) - by the load's end or by kMostMs (endedLong); below 0 on
    // every other frame
    double endedMs() const { return endedMs_; }
    bool endedLong() const { return endedLong_; }

private:
    bool lastWorld_ = false;  // the last frame outside a load was the world's
    bool inLoad_ = false;
    bool holding_ = false;
    double from_ = 0.0;  // the load's first frame
    double endedMs_ = -1.0;
    bool endedLong_ = false;
};

}  // namespace uagfx::seamless
