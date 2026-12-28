// 3.0.27-beta.11 (RO Classic+ idea 19, «плавная камера»; the owner 16.12 «можно сделать все»): [camera] smooth -
// the turn, the tilt and the zoom glide softer and the same at any frame rate: the game's own ease
// (a tenth of the way a frame) given its share by the time since its last call. Off by default.
#include <algorithm>
#include <cmath>

#include "core/config.hpp"
#include "core/live_config.hpp"
#include "core/settings/schema.hpp"
#include "core/smooth_camera.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(smooth_camera_share_by_time) {
    CHECK(smoothcam::share(0.0) == 0.0f);
    const float frame = smoothcam::share(1000.0 / 60.0);
    CHECK(std::fabs(frame - float(1.0 - std::exp(-(1000.0 / 60.0) / smoothcam::kTauMs))) < 1e-6f);
    CHECK(frame < smoothcam::kGameShare);  // softer than the game's tenth at 60 frames a second
    CHECK(smoothcam::share(1e9) <= 1.0f && smoothcam::share(1e9) > 0.99f);
    CHECK(smoothcam::share(-1.0) == smoothcam::kGameShare);  // the first call: the game's own
    CHECK(smoothcam::share(std::nan("")) == smoothcam::kGameShare);
}

TEST(smooth_camera_the_same_at_any_frame_rate) {
    const auto left = [](double fps, double seconds) {
        double rest = 1.0;
        const int frames = int(std::lround(fps * seconds));
        for (int i = 0; i < frames; ++i) rest -= rest * double(smoothcam::share(1000.0 / fps));
        return rest;
    };
    CHECK(std::fabs(left(30, 0.5) - left(144, 0.5)) < 0.01);
    CHECK(std::fabs(left(60, 0.3) - std::exp(-300.0 / smoothcam::kTauMs)) < 0.01);
    CHECK(left(60, 1.5) < 0.01);  // there within a second and a half
}

TEST(smooth_camera_the_game_code_it_changes) {
    const std::array<uint8_t, 6> tenth = smoothcam::fmulAt(smoothcam::kGameTenth);  // fmul dword ptr [0x69c5fc]
    const uint8_t game[6] = {0xD8, 0x0D, 0xFC, 0xC5, 0x69, 0x00};
    for (int i = 0; i < 6; ++i) CHECK(tenth[size_t(i)] == game[i]);
    const std::array<uint8_t, 5> call = smoothcam::callTo(smoothcam::kEaseCall, smoothcam::kEaseFn);
    const uint8_t own[5] = {0xE8, 0x39, 0x06, 0x00, 0x00};  // uaRO.exe 0x4fa662: call 0x4faca0
    for (int i = 0; i < 5; ++i) CHECK(call[size_t(i)] == own[i]);
    const std::array<uint8_t, 5> back = smoothcam::callTo(0x10000000u, 0x0FFFFFF0u);  // a call back
    CHECK(back[0] == 0xE8 && back[1] == 0xEB && back[4] == 0xFF);
}

TEST(smooth_camera_switch_off_by_default_at_once) {
    const Config d = parseConfig("");
    CHECK(!d.cameraSmooth);
    const Config on = parseConfig("[camera]\nsmooth = 1\n");
    CHECK(on.cameraSmooth);
    const LiveUpdate u = liveUpdate(d, on);
    CHECK_EQ(u.applied.size(), size_t(1));
    CHECK(u.next.cameraSmooth);
    CHECK(appliesNow("camera.smooth"));
    const settings::IniSetting* row = settings::findSetting("camera.smooth");
    CHECK(row && row->page == settings::Page::Game && row->control == settings::Control::Check);
    CHECK(!classicLook(on).cameraSmooth);
}

TEST(smooth_camera_follows_evenly) {
    // a character walking 0.15 a ms, frames of 20 ms, the game's steps of 16: the camera's way a frame once it keeps up
    const auto uneven = [](bool even) {
        double camera = 0, least = 1e9, most = 0;
        int steps = 0;
        for (int i = 1; i <= 200; ++i) {
            const double now = i * 20.0, was = camera;
            const int n = int(now / 16.0) - steps;
            steps += n;
            for (int k = 0; k < std::max(n, 1); ++k)  // the view's call for each step, the second at the same time
                camera += (now * 0.15 - camera) * (even ? smoothcam::followShare(k ? 0.0 : 20.0) : 0.1f);
            if (i > 100) least = std::min(least, camera - was), most = std::max(most, camera - was);
        }
        return most / least;
    };
    CHECK(uneven(false) > 1.6);
    CHECK(uneven(true) < 1.01);
    CHECK(std::fabs(smoothcam::followShare(16.0) - 0.1f) < 1e-5f);
    CHECK(smoothcam::followShare(-1.0) == smoothcam::kGameShare);
    CHECK(parseConfig("").cameraEven);
    CHECK(!parseConfig("[camera]\neven = 0\n").cameraEven);
    CHECK(appliesNow("camera.even"));
}

TEST(smooth_camera_turns_the_same_at_144) {
    const auto left = [](bool even, double fps) {  // of a turn, 100 ms on
        double rest = 1.0;
        for (int i = 0; i < int(std::lround(fps / 10)); ++i)
            rest *= 1.0 - double(smoothcam::sharesOf(false, even, 1000.0 / fps).turn);
        return rest;
    };
    CHECK(left(false, 60) > 2 * left(false, 144));
    CHECK(std::fabs(left(true, 60) - left(true, 144)) < 0.03);
    CHECK(smoothcam::sharesOf(true, true, 16.0).turn == smoothcam::share(16.0));  // the softer one's own
    CHECK(smoothcam::sharesOf(true, false, 16.0).follow == smoothcam::kGameShare);
}
