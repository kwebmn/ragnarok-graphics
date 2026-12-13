#pragma once
#include <cstddef>
#include <string>
#include <vector>

struct whisper_context;
struct whisper_state;
struct whisper_vad_context;

namespace uagfx::voice {

// 3.0.26-beta.16 (the owner 13.12: «А, но только если мы активируем эту опцию в настройках и там предлагаем скачать
// модель»): whisper.cpp on the player's PC - Silero's speech probability for the microphone's windows, Whisper's words
// for a phrase. Ukrainian, Russian or English: «auto» takes the likeliest of the three (a phrase's own language).
struct Heard {
    std::string text;      // as Whisper wrote it ("" none)
    std::string language;  // "uk", "ru", "en"
    int ms = 0;            // the time it took
    float noSpeech = 0.f;  // Whisper's own «no speech here» probability
    float uk = 0.f, ru = 0.f, en = 0.f;  // «auto»: the three languages' probabilities (0: a language given)
    std::string top;  // 3.0.26-beta.18 «auto»: the likeliest of all Whisper's languages (the three's odds low: which)
    float topP = 0.f;
};

class Recognizer {
public:
    Recognizer() = default;
    Recognizer(const Recognizer&) = delete;
    Recognizer& operator=(const Recognizer&) = delete;
    ~Recognizer();
    // The models' files (UTF-8 paths); `threads` for Whisper (Silero takes one)
    bool load(const std::string& model, const std::string& vad, int threads, std::string& error);
    // Silero's probability for each whole window of 512 samples (16 kHz, -1..1), its state carried on between calls
    bool speech(const float* samples, size_t n, std::vector<float>& probabilities);
    void resetSpeech();
    // A phrase's samples -> its words; `language` "auto", "uk", "ru" or "en" (3.0.26-beta.17: "auto:uk", "auto:ru" -
    // auto leaning to the game's language, core/voice_lang)
    bool hear(const float* samples, size_t n, const std::string& language, Heard& out, std::string& error);

private:
    whisper_context* ctx_ = nullptr;
    whisper_state* state_ = nullptr;
    whisper_vad_context* vad_ = nullptr;
    int threads_ = 4;
};

// whisper.cpp's and ggml's own log lines: only their errors, to `sink` (nullptr: none)
void quietLogs(void (*sink)(const char* line));

}  // namespace uagfx::voice
