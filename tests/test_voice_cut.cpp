#include "core/voice_cut.hpp"

#include <vector>
#include "test.hpp"

using namespace uagfx::voicecut;

namespace {

// Windows' probabilities pushed in turn; the phrases that ended
std::vector<Phrase> run(Cutter& c, const std::vector<std::pair<int, float>>& spans) {
    std::vector<Phrase> got;
    for (const auto& [count, p] : spans)
        for (int i = 0; i < count; ++i) {
            Phrase ph;
            if (c.push(p, ph)) got.push_back(ph);
        }
    return got;
}

}  // namespace

// 3.0.26-beta.16 (the owner 13.12: «А» - Whisper on the player's PC): silence is no phrase
TEST(voice_cut_silence_is_no_phrase) {
    Cutter c;
    CHECK(run(c, {{200, 0.05f}}).empty());
    CHECK(!c.speaking);
}

// A second of speech between silences: one phrase from 10 windows before its first speech window to 6 after its last
TEST(voice_cut_one_phrase_with_its_margins) {
    Cutter c;
    const std::vector<Phrase> got = run(c, {{31, 0.02f}, {31, 0.9f}, {40, 0.02f}});
    CHECK_EQ(got.size(), size_t(1));
    CHECK_EQ(got[0].from, uint64_t((31 - 10) * kWindow));
    CHECK_EQ(got[0].to, uint64_t((31 + 31 + 6) * kWindow));
    CHECK(!c.speaking);
}

// The phrase ends after 22 silent windows (704 ms) - not before
TEST(voice_cut_ends_after_the_silence_it_waits) {
    Cutter c;
    CHECK(run(c, {{10, 0.02f}, {20, 0.9f}, {21, 0.02f}}).empty());
    CHECK(c.speaking);
    CHECK_EQ(run(c, {{1, 0.02f}}).size(), size_t(1));
}

// A click or a cough (under 8 windows of speech) is no phrase
TEST(voice_cut_a_blip_is_no_phrase) {
    Cutter c;
    CHECK(run(c, {{10, 0.02f}, {5, 0.95f}, {40, 0.02f}}).empty());
    CHECK(!c.speaking);
}

// One window over the bar starts nothing: two in a row do
TEST(voice_cut_needs_two_windows_to_start) {
    Cutter c;
    CHECK(run(c, {{10, 0.02f}, {1, 0.9f}, {1, 0.02f}}).empty());
    CHECK(!c.speaking);
    run(c, {{2, 0.9f}});
    CHECK(c.speaking);
}

// A pause shorter than the end's silence inside the speech keeps one phrase
TEST(voice_cut_a_short_pause_keeps_one_phrase) {
    Cutter c;
    const std::vector<Phrase> got = run(c, {{20, 0.02f}, {15, 0.9f}, {15, 0.02f}, {15, 0.9f}, {30, 0.02f}});
    CHECK_EQ(got.size(), size_t(1));
    CHECK_EQ(got[0].from, uint64_t(10 * kWindow));
    CHECK_EQ(got[0].to, uint64_t((20 + 45 + 6) * kWindow));
}

// Between «off» and «on» the speech goes on (a softer syllable); under «off» it is silence
TEST(voice_cut_holds_between_its_two_bars) {
    Cutter c;
    run(c, {{20, 0.02f}, {10, 0.9f}, {40, 0.4f}});
    CHECK(c.speaking);
    CHECK_EQ(run(c, {{22, 0.3f}}).size(), size_t(1));
}

// 15 s of speech without a pause: cut there, the rest a phrase of its own
TEST(voice_cut_cuts_a_long_phrase_at_15_s) {
    Cutter c;
    std::vector<Phrase> got = run(c, {{10, 0.02f}, {600, 0.9f}, {30, 0.02f}});
    CHECK_EQ(got.size(), size_t(2));
    CHECK_EQ(got[0].from, uint64_t(0));
    CHECK_EQ(got[0].to - got[0].from <= uint64_t(kMostSamples), true);
    CHECK_EQ(got[1].from >= got[0].to - uint64_t(10 * kWindow), true);
    CHECK_EQ(got[1].to, uint64_t((10 + 600 + 6) * kWindow));
}

// The stream stopped (the microphone paused, off) mid-phrase: the phrase so far, when long enough
TEST(voice_cut_flush_gives_the_phrase_so_far) {
    Cutter c;
    run(c, {{20, 0.02f}, {30, 0.9f}});
    Phrase ph;
    CHECK(c.flush(ph));
    CHECK_EQ(ph.from, uint64_t(10 * kWindow));
    CHECK_EQ(ph.to, uint64_t(50 * kWindow));
    CHECK(!c.speaking);
    CHECK(!c.flush(ph));
    run(c, {{3, 0.9f}});
    CHECK(!c.flush(ph));  // 3 windows: too short
}

// A phrase begun that comes to nothing (a cough: under 8 windows of speech) is counted - the chat's waiting words go
// in their 2 s again (core/voice_pipe «faded»), not the 20 s they wait while a phrase is under way; a phrase is not
// counted, nor a stream's end with nothing under way
TEST(voice_cut_counts_what_faded) {
    Cutter c;
    run(c, {{10, 0.02f}, {5, 0.95f}, {40, 0.02f}});
    CHECK_EQ(c.faded, 1);
    run(c, {{31, 0.9f}, {40, 0.02f}});
    CHECK_EQ(c.faded, 1);
    run(c, {{3, 0.95f}});
    Phrase ph;
    CHECK(!c.flush(ph));
    CHECK_EQ(c.faded, 2);
    CHECK(!c.flush(ph));
    CHECK_EQ(c.faded, 2);
}
