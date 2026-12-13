#include "voice/recognizer.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "whisper.h"

#include "core/voice_lang.hpp"

#ifdef _WIN32
#include <windows.h>
#endif

namespace uagfx::voice {
namespace {

void (*g_sink)(const char*) = nullptr;

void logLine(enum ggml_log_level level, const char* text, void*) {
    if (level == GGML_LOG_LEVEL_ERROR && g_sink && text) g_sink(text);
}

// A model's file by its UTF-8 path (a client in «C:\Ігри\uaRO» too): whisper.cpp's own opening takes the ANSI one
FILE* openFile(const std::string& path) {
#ifdef _WIN32
    const int n = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
    std::wstring w(size_t(n > 0 ? n : 1), L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, &w[0], n);
    return _wfopen(w.c_str(), L"rb");
#else
    return std::fopen(path.c_str(), "rb");
#endif
}

size_t readFrom(void* f, void* out, size_t size) { return std::fread(out, 1, size, static_cast<FILE*>(f)); }
bool atEnd(void* f) { return std::feof(static_cast<FILE*>(f)) != 0; }
void closeFile(void* f) { std::fclose(static_cast<FILE*>(f)); }

whisper_model_loader loaderOf(FILE* f) {
    whisper_model_loader l{};
    l.context = f;
    l.read = readFrom;
    l.eof = atEnd;
    l.close = closeFile;
    return l;
}

constexpr int kRate = WHISPER_SAMPLE_RATE;
// The encoder's window: the phrase and a second more, at least 3 s (shorter ones loop on their words), 30 s at most -
// 50 of its frames a second
int windowOf(size_t samples) {
    const double seconds = double(samples) / kRate;
    return std::clamp(int(std::ceil((seconds + 1.0) * 50.0)), 150, 1500);
}

}  // namespace

void quietLogs(void (*sink)(const char* line)) {
    g_sink = sink;
    whisper_log_set(logLine, nullptr);
}

Recognizer::~Recognizer() {
    if (vad_) whisper_vad_free(vad_);
    if (state_) whisper_free_state(state_);
    if (ctx_) whisper_free(ctx_);
}

bool Recognizer::load(const std::string& model, const std::string& vad, int threads, std::string& error) {
    threads_ = std::max(1, threads);
    FILE* f = openFile(model);
    if (!f) {
        error = "cannot open " + model;
        return false;
    }
    whisper_context_params cp = whisper_context_default_params();
    cp.use_gpu = false;
    whisper_model_loader l = loaderOf(f);
    ctx_ = whisper_init_with_params_no_state(&l, cp);  // closes the file
    if (!ctx_) {
        error = "Whisper did not take " + model;
        return false;
    }
    state_ = whisper_init_state(ctx_);
    if (!state_) {
        error = "no memory for Whisper's state";
        return false;
    }
    FILE* v = openFile(vad);
    if (!v) {
        error = "cannot open " + vad;
        return false;
    }
    whisper_vad_context_params vp = whisper_vad_default_context_params();
    vp.n_threads = 1;
    vp.use_gpu = false;
    whisper_model_loader vl = loaderOf(v);
    vad_ = whisper_vad_init_with_params(&vl, vp);
    std::fclose(v);  // Silero's loader leaves it open (Whisper's closes its own)
    if (!vad_) {
        error = "Silero did not take " + vad;
        return false;
    }
    return true;
}

bool Recognizer::speech(const float* samples, size_t n, std::vector<float>& probabilities) {
    probabilities.clear();
    const size_t whole = n - n % 512;
    if (!vad_ || whole == 0) return true;
    if (!whisper_vad_detect_speech_no_reset(vad_, samples, int(whole))) return false;
    const int count = whisper_vad_n_probs(vad_);
    const float* p = whisper_vad_probs(vad_);
    probabilities.assign(p, p + count);
    return true;
}

void Recognizer::resetSpeech() {
    if (vad_) whisper_vad_reset_state(vad_);
}

bool Recognizer::hear(const float* samples, size_t n, const std::string& language, Heard& out, std::string& error) {
    const auto began = std::chrono::steady_clock::now();
    out = Heard{};
    if (!ctx_ || !state_) {
        error = "no model";
        return false;
    }
    // under 1 s Whisper takes nothing: silence after it
    std::vector<float> padded;
    if (n < size_t(kRate) * 6 / 5) {
        padded.assign(samples, samples + n);
        padded.resize(size_t(kRate) * 6 / 5, 0.f);
        samples = padded.data();
        n = padded.size();
    }
    const int window = windowOf(n);
    std::string lang, lean;  // 3.0.26-beta.17: «auto:uk» - auto, leaning to the game's language
    voicelang::split(language, lang, lean);
    if (lang != "uk" && lang != "ru" && lang != "en") {
        if (whisper_pcm_to_mel_with_state(ctx_, state_, samples, int(n), threads_) != 0) {
            error = "Whisper's spectrogram failed";
            return false;
        }
        whisper_state_set_audio_ctx(state_, window);
        std::vector<float> p(size_t(whisper_lang_max_id() + 1), 0.f);
        if (whisper_lang_auto_detect_with_state(ctx_, state_, 0, threads_, p.data()) < 0) {
            error = "Whisper's language detection failed";
            return false;
        }
        const float uk = p[size_t(whisper_lang_id("uk"))], ru = p[size_t(whisper_lang_id("ru"))],
                    en = p[size_t(whisper_lang_id("en"))];
        lang = voicelang::pick(uk, ru, en, lean);
        out.uk = uk, out.ru = ru, out.en = en;
        int top = 0;
        for (int i = 1; i <= whisper_lang_max_id(); ++i)
            if (p[size_t(i)] > p[size_t(top)]) top = i;
        out.top = whisper_lang_str(top);
        out.topP = p[size_t(top)];
    }
    whisper_full_params wp = whisper_full_default_params(WHISPER_SAMPLING_GREEDY);
    wp.n_threads = threads_;
    wp.language = lang.c_str();
    wp.detect_language = false;
    wp.translate = false;
    wp.no_context = true;
    wp.single_segment = true;
    wp.no_timestamps = true;
    wp.print_special = wp.print_progress = wp.print_realtime = wp.print_timestamps = false;
    wp.suppress_blank = true;
    wp.suppress_nst = true;
    wp.audio_ctx = window;
    wp.max_tokens = int(double(n) / kRate * 10.0) + 24;  // a loop stops there
    if (whisper_full_with_state(ctx_, state_, wp, samples, int(n)) != 0) {
        error = "Whisper failed on the phrase";
        return false;
    }
    const int segments = whisper_full_n_segments_from_state(state_);
    for (int i = 0; i < segments; ++i) {
        const char* t = whisper_full_get_segment_text_from_state(state_, i);
        if (t) out.text += t;
        out.noSpeech = std::max(out.noSpeech, whisper_full_get_segment_no_speech_prob_from_state(state_, i));
    }
    out.language = lang;
    out.ms = int(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - began)
                     .count());
    return true;
}

}  // namespace uagfx::voice
