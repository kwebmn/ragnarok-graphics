#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>

#include "core/winter_sound.hpp"
#include "test.hpp"

using namespace uagfx;

// 3.0.25-beta.6 (the owner 9.12 «делай все, все нравится» - the seasons page's 25; my call: the sounds made by the
// driver itself): the winter's map sounds, its wind, the snow's crunch under the steps

namespace {

bool near(float a, float b) { return std::fabs(a - b) < 1e-4f; }

float rms(const std::vector<int16_t>& s, size_t from, size_t count) {
    double sum = 0.0;
    for (size_t i = from; i < from + count && i < s.size(); ++i) sum += double(s[i]) * double(s[i]);
    return float(std::sqrt(sum / double(std::max<size_t>(count, 1))));
}

}  // namespace

TEST(winter_sound_the_map_sounds_in_winter) {
    using winter_sound::gainOf;
    CHECK(gainOf("se_prtbird_01.wav") == 0.0f);  // the songbirds gone
    CHECK(gainOf("SE_PRTBIRD_05.WAV") == 0.0f);
    CHECK(gainOf("se_bug02.wav") == 0.0f);  // the insects and the frogs asleep
    CHECK(gainOf("se_pay_grassbug03.wav") == 0.0f);
    CHECK(gainOf("se_bee_01.wav") == 0.0f);
    CHECK(gainOf("se_moc_fly_1.wav") == 0.0f);
    CHECK(gainOf("se_frog01.wav") == 0.0f);
    CHECK(near(gainOf("se_prtthewaterofabrook.wav"), 0.4f));  // the brooks under ice
    CHECK(near(gainOf("se_water_fall01.wav"), 0.4f));
    CHECK(near(gainOf("se_littlewaves02.wav"), 0.6f));  // a lake's shore
    CHECK(gainOf("se_crow1.wav") == 1.0f);  // the crows, the gulls and the owl stay the winter
    CHECK(gainOf("se_gull02.wav") == 1.0f);
    CHECK(gainOf("se_owl01.wav") == 1.0f);
    CHECK(gainOf("se_field_wind_03.wav") == 1.0f);
    CHECK(gainOf("se_prtchbell_03.wav") == 1.0f);
    CHECK(gainOf("se_port_waves01.wav") == 1.0f);  // the sea's own
    CHECK(gainOf("se_subterranean_waterfall_01.wav") == 1.0f);  // under the ground no winter
    CHECK(gainOf("") == 1.0f);
    // by how much of the winter there is
    CHECK(near(winter_sound::gainIn("se_prtbird_01.wav", 0.0f), 1.0f));
    CHECK(near(winter_sound::gainIn("se_prtbird_01.wav", 0.5f), 0.5f));
    CHECK(near(winter_sound::gainIn("se_prtbird_01.wav", 1.0f), 0.0f));
    CHECK(near(winter_sound::gainIn("se_prtthewaterofabrook.wav", 1.0f), 0.4f));
    CHECK(near(winter_sound::gainIn("se_crow1.wav", 1.0f), 1.0f));
}

TEST(winter_sound_the_wind_gusts_and_loops) {
    const int rate = 22050;
    const std::vector<int16_t> w = winter_sound::windLoop(rate);
    CHECK(w.size() == size_t(rate) * size_t(winter_sound::kWindSeconds));
    int peak = 0;
    for (int16_t s : w) peak = std::max(peak, std::abs(int(s)));
    CHECK(peak > 3000 && peak < 30000);  // heard, never clipped
    // gusts: its loudness by the second rises and falls
    float lo = 1e9f, hi = 0.0f;
    for (int k = 0; k < winter_sound::kWindSeconds; ++k) {
        const float r = rms(w, size_t(k) * size_t(rate), size_t(rate));
        lo = std::min(lo, r);
        hi = std::max(hi, r);
    }
    CHECK(lo > 300.0f && hi > lo * 1.5f);
    // its end runs into its start (a loop with no click): the last samples near the first ones
    CHECK(std::abs(int(w.back()) - int(w.front())) < 2500);
    CHECK(std::fabs(rms(w, 0, 2205) - rms(w, w.size() - 2205, 2205)) < 0.5f * std::max(rms(w, 0, 2205), 1.0f));
    // low: it changes slowly sample to sample (a whisper, not a hiss)
    double step = 0.0;
    for (size_t i = 1; i < w.size(); ++i) step += std::abs(int(w[i]) - int(w[i - 1]));
    CHECK(step / double(w.size()) < 0.25 * double(rms(w, 0, w.size())));
}

TEST(winter_sound_a_crunch_a_step) {
    const int rate = 22050;
    const std::vector<int16_t> a = winter_sound::crunch(rate, 1), b = winter_sound::crunch(rate, 2);
    CHECK(a.size() > size_t(rate) * 12 / 100 && a.size() < size_t(rate) / 4);
    CHECK(a != b);                                // each step its own
    CHECK(a == winter_sound::crunch(rate, 1));    // the same seed the same
    size_t at = 0;
    int peak = 0;
    for (size_t i = 0; i < a.size(); ++i)
        if (std::abs(int(a[i])) > peak) peak = std::abs(int(a[i])), at = i;
    CHECK(peak > 4000 && peak < 30000);
    CHECK(at < a.size() / 2);                                                   // loud at once
    CHECK(rms(a, a.size() - size_t(rate) / 100, size_t(rate) / 100) < 0.05f * float(peak));  // and gone
}
