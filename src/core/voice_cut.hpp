#pragma once
#include <cstdint>

namespace uagfx::voicecut {

// 3.0.26-beta.16 (the owner 13.12: «А, но только если мы активируем эту опцию в настройках и там предлагаем скачать
// модель» - Whisper on the player's PC): the microphone's stream cut into phrases by Silero's speech probability, one
// a window of 512 samples (32 ms at 16 kHz). A phrase starts with two windows sure of speech, goes on while they stay
// over «off», ends after 22 windows (704 ms) under it; 10 windows before its first speech and 6 after its last kept
// (the word's first sound, its last); under 8 windows of speech it is a click or a cough, not a phrase; 15 s at most.
constexpr int kRate = 16000;   // samples a second: Whisper's and Silero's
constexpr int kWindow = 512;   // Silero's window
constexpr int kMostWindows = 469;  // 15 s
constexpr int kMostSamples = kMostWindows * kWindow;

struct Phrase {
    uint64_t from = 0, to = 0;  // samples since the stream began: [from, to)
};

struct Cutter {
    float on = 0.5f, off = 0.35f;
    int startWindows = 2, endWindows = 22, preWindows = 10, postWindows = 6, minSpeech = 8;
    uint64_t windows = 0;  // pushed so far
    bool speaking = false;
    uint64_t firstSpeech = 0, lastSpeech = 0;  // windows' numbers
    uint64_t start = 0;    // the phrase's first window (its margin before included)
    uint64_t lastEnd = 0;  // where the phrase before ended
    int run = 0;      // before the start: speech windows in a row; after it: silent ones in a row
    int speech = 0;   // the phrase's speech windows
    int faded = 0;    // phrases begun that came to nothing (too little speech): counted
    // One window's probability; true: a phrase ended (`out`)
    bool push(float probability, Phrase& out);
    // The stream stopped: the phrase under way ends here, when it has enough speech
    bool flush(Phrase& out);
};

}  // namespace uagfx::voicecut
