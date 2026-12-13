// uaro-voice.exe (3.0.26-beta.16; the owner 13.12: «А, но только если мы активируем эту опцию в настройках и там
// предлагаем скачать модель»): the chat's microphone with Whisper on the player's PC, a 64-bit process of its own the
// game (ddraw.dll, win/voice_input) runs while the microphone is on - its models' 400 MB never in the game's 32-bit
// one, its threads below the game's priority. It talks in core/voice_pipe's lines on its standard output; the game's
// orders come on its standard input (closed: the game is gone - it ends).
//   uaro-voice.exe --listen --models DIR [--language auto|uk|ru|en]   the microphone -> phrases -> words
//   uaro-voice.exe --download --models DIR                            the models into DIR (core/voice_model)
//   uaro-voice.exe --file WAV --models DIR [--language L]             a WAV's phrases (the MCP's check, no microphone)
//   uaro-voice.exe --selftest --models DIR [--language L]             the same with its own clip (3.0.26-beta.17)
// --language "auto:uk" / "auto:ru" (3.0.26-beta.17): auto leaning to the game's language (core/voice_lang)
#include <windows.h>
#include <mmsystem.h>
#include <shellapi.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "core/voice_model.hpp"
#include "core/voice_pipe.hpp"
#include "core/voice_text.hpp"
#include "voice/download.hpp"
#include "voice/listen.hpp"
#include "voice/recognizer.hpp"

using namespace uagfx;
using voicepipe::Kind;
using voicepipe::Message;

namespace {

std::mutex g_outLock;
HANDLE g_out = nullptr;
std::atomic<bool> g_quit{false};

void say(const Message& m) {
    const std::string l = voicepipe::line(m);
    std::lock_guard<std::mutex> lock(g_outLock);
    DWORD written = 0;
    if (!WriteFile(g_out, l.data(), DWORD(l.size()), &written, nullptr)) g_quit = true;  // the game is gone
}

void say(Kind k) {
    Message m;
    m.kind = k;
    say(m);
}

void sayLog(const std::string& text) {
    Message m;
    m.kind = Kind::Log;
    m.text = text;
    say(m);
}

void sayFail(const char* problem, uint32_t code, const std::string& text) {
    Message m;
    m.kind = Kind::Fail;
    m.problem = problem;
    m.code = code;
    m.text = text;
    say(m);
}

void whisperError(const char* line) { sayLog(std::string("whisper: ") + line); }

std::string utf8(const std::wstring& w) {
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(size_t(n > 0 ? n : 0), '\0');
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), &s[0], n, nullptr, nullptr);
    return s;
}

// Whisper's threads: half the processor's (the game keeps the rest), 2 to 6
int threadsToUse() {
    const unsigned n = std::thread::hardware_concurrency();
    const int half = int(n / 2);
    return half < 2 ? 2 : half > 6 ? 6 : half;
}

bool loadModels(voice::Recognizer& r, const std::wstring& models, int threads) {
    const std::string dir = utf8(models);
    const std::vector<voicemodel::File>& f = voicemodel::files();
    std::string error;
    const auto began = std::chrono::steady_clock::now();
    if (!r.load(dir + "\\" + f[0].name, dir + "\\" + f[1].name, threads, error)) {
        sayFail("model", 0, error);
        return false;
    }
    const long ms = long(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() -
                                                                                 began).count());
    sayLog("the models read in " + std::to_string(ms) + " ms, " + std::to_string(threads) + " threads");
    return true;
}

// A phrase's words to the game: kept (heard) or thrown away (dropped, with what Whisper wrote)
void tell(const voice::Heard& h) {
    if (h.uk + h.ru + h.en > 0.f) {  // 3.0.26-beta.17: auto's odds for the log (the words never there)
        char odds[128];
        std::snprintf(odds, sizeof odds, "auto: uk %.2f, ru %.2f, en %.2f (of all: %s %.2f) - %s", double(h.uk),
                      double(h.ru), double(h.en), h.top.c_str(), double(h.topP), h.language.c_str());
        sayLog(odds);
    }
    Message m;
    m.language = h.language;
    m.ms = h.ms;
    const std::string kept = voicetext::clean(h.text);
    m.kind = kept.empty() ? Kind::Dropped : Kind::Heard;
    m.text = kept.empty() ? h.text : kept;
    say(m);
}

// The microphone: waveIn at 16 kHz, mono, 16-bit - 8 buffers of 100 ms; their «done» signals one event
struct Microphone {
    static constexpr int kBuffers = 8, kSamples = 1600;
    HWAVEIN h = nullptr;
    HANDLE event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    WAVEHDR hdr[kBuffers]{};
    std::vector<int16_t> data[kBuffers];
    int next = 0;

    MMRESULT open() {
        WAVEFORMATEX f{};
        f.wFormatTag = WAVE_FORMAT_PCM;
        f.nChannels = 1;
        f.nSamplesPerSec = 16000;
        f.wBitsPerSample = 16;
        f.nBlockAlign = 2;
        f.nAvgBytesPerSec = 32000;
        MMRESULT r = waveInOpen(&h, WAVE_MAPPER, &f, DWORD_PTR(event), 0, CALLBACK_EVENT);
        if (r != MMSYSERR_NOERROR) {
            h = nullptr;
            return r;
        }
        for (int i = 0; i < kBuffers; ++i) {
            data[i].assign(kSamples, 0);
            hdr[i] = WAVEHDR{};
            hdr[i].lpData = reinterpret_cast<LPSTR>(data[i].data());
            hdr[i].dwBufferLength = DWORD(kSamples * 2);
            waveInPrepareHeader(h, &hdr[i], sizeof(WAVEHDR));
            waveInAddBuffer(h, &hdr[i], sizeof(WAVEHDR));
        }
        next = 0;
        r = waveInStart(h);
        if (r != MMSYSERR_NOERROR) close();
        return r;
    }

    void close() {
        if (!h) return;
        waveInReset(h);
        for (int i = 0; i < kBuffers; ++i) waveInUnprepareHeader(h, &hdr[i], sizeof(WAVEHDR));
        waveInClose(h);
        h = nullptr;
    }

    // The filled buffers in their order, each given back to the device after `f` read it
    template <class F>
    void take(F f) {
        while (h && (hdr[next].dwFlags & WHDR_DONE)) {
            f(data[next].data(), size_t(hdr[next].dwBytesRecorded / 2));
            waveInAddBuffer(h, &hdr[next], sizeof(WAVEHDR));
            next = (next + 1) % kBuffers;
        }
    }
};

// What the microphone's thread and Whisper's share
struct Shared {
    std::mutex lock;
    std::condition_variable wake;
    std::deque<std::vector<float>> phrases;
    std::string language = "auto";
    bool paused = false;
    int threads = 0;
};

void hearing(voice::Recognizer& r, Shared& s) {
    while (!g_quit) {
        std::vector<float> phrase;
        std::string language;
        {
            std::unique_lock<std::mutex> lock(s.lock);
            s.wake.wait_for(lock, std::chrono::milliseconds(200), [&] { return !s.phrases.empty() || g_quit; });
            if (s.phrases.empty()) continue;
            phrase = std::move(s.phrases.front());
            s.phrases.pop_front();
            language = s.language;
        }
        voice::Heard h;
        std::string error;
        if (r.hear(phrase.data(), phrase.size(), language, h, error)) tell(h);
        else sayLog("a phrase not heard: " + error);
    }
}

void listening(voice::Recognizer& r, Shared& s) {
    Microphone mic;
    voice::Listener listener(r);
    bool open = false;
    uint64_t sinceOpen = 0;
    bool sound = false, toldSilent = false;
    std::vector<float> samples;
    while (!g_quit) {
        bool paused;
        {
            std::lock_guard<std::mutex> lock(s.lock);
            paused = s.paused;
        }
        if (paused && open) {
            mic.close();
            open = false;
            std::vector<std::vector<float>> dropped;
            listener.flush(dropped);  // a phrase cut by the pause is no phrase
            say(Kind::Paused);
        } else if (!paused && !open) {
            const MMRESULT e = mic.open();
            if (e != MMSYSERR_NOERROR) {
                sayFail("mic", e, "waveInOpen");
                g_quit = true;
                break;
            }
            open = true;
            sinceOpen = 0;
            sound = toldSilent = false;
            Message ready;
            ready.kind = Kind::Ready;
            ready.threads = s.threads;
            say(ready);
        }
        if (!open) {
            Sleep(100);
            continue;
        }
        WaitForSingleObject(mic.event, 200);
        mic.take([&](const int16_t* pcm, size_t n) {
            samples.resize(n);
            for (size_t i = 0; i < n; ++i) {
                samples[i] = float(pcm[i]) / 32768.f;
                sound = sound || pcm[i] != 0;
            }
            sinceOpen += n;
            if (!sound && !toldSilent && sinceOpen >= 5u * 16000u) {
                toldSilent = true;
                say(Kind::Silent);
            }
            std::vector<std::vector<float>> phrases;
            bool began = false;
            const int faded = listener.faded();
            if (!listener.feed(samples.data(), n, phrases, began)) return;
            if (listener.faded() != faded) say(Kind::Faded);  // before a phrase begun after it
            if (began) say(Kind::Speech);
            if (phrases.empty()) return;
            {
                std::lock_guard<std::mutex> lock(s.lock);
                for (std::vector<float>& p : phrases) s.phrases.push_back(std::move(p));
            }
            s.wake.notify_one();
        });
    }
    mic.close();
}

int listen(const std::wstring& models, const std::string& language) {
    voice::Recognizer r;
    const int threads = threadsToUse();
    if (!loadModels(r, models, threads)) return 1;
    Shared s;
    s.language = language;
    s.threads = threads;
    std::thread whisper(hearing, std::ref(r), std::ref(s));
    std::thread mic(listening, std::ref(r), std::ref(s));
    // the game's orders until it closes the pipe (or asks to quit)
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
    std::string buffer;
    char buf[512];
    while (!g_quit) {
        DWORD n = 0;
        if (!ReadFile(in, buf, sizeof buf, &n, nullptr) || n == 0) break;
        buffer.append(buf, n);
        for (const std::string& l : voicepipe::lines(buffer)) {
            voicepipe::Order o;
            if (!voicepipe::parseOrder(l, o)) continue;
            std::lock_guard<std::mutex> lock(s.lock);
            if (o.kind == voicepipe::OrderKind::Quit) g_quit = true;
            else if (o.kind == voicepipe::OrderKind::Pause) s.paused = true;
            else if (o.kind == voicepipe::OrderKind::Resume) s.paused = false;
            else if (o.kind == voicepipe::OrderKind::Language) s.language = o.value;
        }
    }
    g_quit = true;
    s.wake.notify_all();
    mic.join();  // the microphone closed before the end
    ExitProcess(0);  // Whisper may be mid-phrase: no waiting for it
}

int download(const std::wstring& models) {
    std::string error;
    const bool ok = voice::downloadModels(models, [](uint64_t done, uint64_t total) {
        Message m;
        m.kind = Kind::Got;
        m.done = done;
        m.total = total;
        say(m);
    }, error);
    if (!ok) {
        sayFail("download", 0, error);
        return 1;
    }
    say(Kind::Done);
    return 0;
}

// A WAV's phrases (16 kHz, mono, 16-bit), as the microphone's would be: the MCP's check without a microphone
int wavPhrases(const std::string& bytes, const std::wstring& models, const std::string& language) {
    const size_t data = bytes.find("data");
    if (bytes.size() < 44 || bytes.compare(0, 4, "RIFF") != 0 || data == std::string::npos) {
        sayFail("file", 0, "not a WAV file");
        return 1;
    }
    std::vector<float> pcm((bytes.size() - data - 8) / 2);
    for (size_t i = 0; i < pcm.size(); ++i) {
        int16_t v;
        std::memcpy(&v, bytes.data() + data + 8 + i * 2, 2);
        pcm[i] = float(v) / 32768.f;
    }
    voice::Recognizer r;
    if (!loadModels(r, models, threadsToUse())) return 1;
    voice::Listener l(r);
    std::vector<std::vector<float>> phrases;
    for (size_t at = 0; at < pcm.size(); at += 1600) {
        bool began = false;
        l.feed(pcm.data() + at, std::min<size_t>(1600, pcm.size() - at), phrases, began);
    }
    l.flush(phrases);
    for (const std::vector<float>& p : phrases) {
        voice::Heard h;
        std::string error;
        if (r.hear(p.data(), p.size(), language, h, error)) tell(h);
        else sayLog("a phrase not heard: " + error);
    }
    say(Kind::Done);
    return 0;
}

int file(const std::wstring& path, const std::wstring& models, const std::string& language) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) {
        sayFail("file", GetLastError(), utf8(path));
        return 1;
    }
    std::string bytes;
    char buf[65536];
    DWORD n = 0;
    while (ReadFile(f, buf, sizeof buf, &n, nullptr) && n > 0) bytes.append(buf, n);
    CloseHandle(f);
    return wavPhrases(bytes, models, language);
}

// 3.0.26-beta.17: its own clip (selftest.rc - a Ukrainian phrase and a Russian one): the check with no file on the PC
int selftest(const std::wstring& models, const std::string& language) {
    const HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(1), RT_RCDATA);
    const HGLOBAL g = r ? LoadResource(nullptr, r) : nullptr;
    const void* p = g ? LockResource(g) : nullptr;
    if (!p) {
        sayFail("file", GetLastError(), "no built-in clip");
        return 1;
    }
    sayLog("the built-in clip: a Ukrainian phrase, then a Russian one (LibriVox)");
    return wavPhrases(std::string(static_cast<const char*>(p), SizeofResource(nullptr, r)), models, language);
}

// Windows 10 1709 and newer may throttle a process with no window of its own (EcoQoS: a laptop's slow cores at a low
// clock) - the phrases would come seconds late; asked by name, these headers being Windows 7's. Older Windows: nothing
void noThrottling() {
    struct Throttling {  // PROCESS_POWER_THROTTLING_STATE
        ULONG version, controlMask, stateMask;
    };
    using SetFn = BOOL(WINAPI*)(HANDLE, int, LPVOID, DWORD);
    const HMODULE k = GetModuleHandleW(L"kernel32.dll");
    const SetFn set =
        k ? reinterpret_cast<SetFn>(reinterpret_cast<void*>(GetProcAddress(k, "SetProcessInformation"))) : nullptr;
    Throttling t{1, 0x1, 0};  // its version 1, the execution speed's throttling off
    if (set) set(GetCurrentProcess(), 4 /* ProcessPowerThrottling */, &t, sizeof t);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    g_out = GetStdHandle(STD_OUTPUT_HANDLE);
    SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS);  // the game first
    noThrottling();
    voice::quietLogs(whisperError);
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::wstring mode, models, wav;
    std::string language = "auto";
    for (int i = 1; argv && i < argc; ++i) {
        const std::wstring a = argv[i];
        const bool more = i + 1 < argc;
        if (a == L"--listen" || a == L"--download" || a == L"--selftest") mode = a;
        else if (a == L"--file" && more) mode = a, wav = argv[++i];
        else if (a == L"--models" && more) models = argv[++i];
        else if (a == L"--language" && more) language = utf8(argv[++i]);
    }
    if (models.empty()) {
        sayFail("other", 0, "no --models");
        return 2;
    }
    if (mode == L"--download") return download(models);
    if (mode == L"--file") return file(wav, models, language);
    if (mode == L"--selftest") return selftest(models, language);
    if (mode == L"--listen") return listen(models, language);
    sayFail("other", 0, "no --listen, --download, --file or --selftest");
    return 2;
}
