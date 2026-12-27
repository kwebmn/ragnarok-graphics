#pragma once
#include <cstdint>

namespace uagfx::ai::putin {

// 3.0.28-beta.3 (the look at the top view 27.12): how many of the pack's pictures, read and decoded, go onto the card
// in one of the renderer's pictures. Until now 4 million texels, whatever time there was: a town's 260 pictures came in
// over dozens of frames after it was seen, the blurred ones among them turning sharp one by one. Now by the time the
// renderer has (core/put_up), and in the pauses of the map's load.
constexpr double kAlways = 4.0 * 1024 * 1024;  // texels a picture without a look at the time, as before
constexpr double kMost = 32.0 * 1024 * 1024;   // in one picture: 128 MB copied
constexpr double kBytesATexel = 4.2;           // the first level with its rows padded

struct Now {
    bool pause = false;    // between the game's messages, its map not seen yet
    double mostMs = 4.0;   // the time there is
    double ms = 0.0;       // spent so far
    double texels = 0.0;   // put in so far
    uint64_t room = 0;     // left in the list's upload buffer
    uint64_t kept = 0;     // of it, for the picture's own
};
bool more(const Now& now, double next);  // `next`: the texels of the next one

// How a map's pictures came, for the log: drawn plain at first, the last of them sharp
class Watch {
  public:
    void map();                    // a new one
    // a picture in; plainAt: when its texture was first drawn plain on this map (below 0: not)
    void ready(double plainAt, double nowMs);
    void plain(double nowMs);      // a texture drawn while its picture is on its way, once each
    void picture(double nowMs) { if (firstMs_ < 0) firstMs_ = nowMs; }  // the map seen
    bool due(double nowMs) const;  // all that were seen plain are in for two seconds, or ten have passed: told once
    void told() { told_ = true; }
    uint32_t before() const { return before_; }  // in before the map was seen
    uint32_t after() const { return after_; }
    uint32_t seenPlain() const { return plain_; }
    double plainMs() const { return shown_ ? plainMs_ / shown_ : 0.0; }  // stood plain on average
    double plainMost() const { return plainMost_; }
    double lastMs() const { return lastMs_ < 0 || firstMs_ < 0 ? 0.0 : lastMs_ - firstMs_; }

  private:
    double firstMs_ = -1, lastMs_ = -1;
    uint32_t before_ = 0, after_ = 0, plain_ = 0, waiting_ = 0;
    double plainMs_ = 0, plainMost_ = 0;
    uint32_t shown_ = 0;
    bool told_ = false;
};

}  // namespace uagfx::ai::putin
