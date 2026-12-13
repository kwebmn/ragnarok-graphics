#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace uagfx::voiceline {

// 3.0.26-beta.14 (the owner 13.12: «можно сделать чтото типа активируешь режим кнопкой, например микрофончик и все
// что говоришь падает в чат?»; his answers: a phrase goes by itself in 2 s, Esc cancels it; Windows' own recogniser;
// a microphone button at the chat): the phrases Windows hears put into the chat's own line and sent. No Windows here.
constexpr uint64_t kSendAfterMs = 2000;          // a phrase waits in the line this long
constexpr uint64_t kQuietOffMs = 5 * 60 * 1000;  // no phrase this long: the microphone goes off by itself

// A phrase as the chat takes it: spaces trimmed and single, one final full stop gone (the chat's lines have none; «?»
// and «!» stay); "" none worth a line (no letter or digit in it)
std::string tidy(const std::string& utf8);

// The words the voice left in the line: the whole line as it left them, and when they go by themselves
struct Pending {
    std::string text;    // "" none
    bool armed = false;  // go by themselves at `sendAt`; false: the player's words were there first - Enter sends
    uint64_t sendAt = 0;
};

// A phrase heard (tidied), the line's words now -> the line's new words (`out`). An empty line, or the voice's own
// words still as it left them: the phrase joins them and the whole line goes kSendAfterMs from `now` (one more phrase
// in that time starts the wait anew); the player's own words there: the phrase after them, a space between, and Enter
// sends. false: nothing put - an empty phrase, or the line would pass `most` letters
bool put(Pending& p, const std::string& line, const std::string& phrase, size_t most, uint64_t now, std::string& out);

// Each frame: the line no longer as the voice left it (a letter typed, Backspace, sent, cleared) - nothing pending
void watch(Pending& p, const std::string& line);

// The pending words' time came, and they are still the line's
bool due(const Pending& p, const std::string& line, uint64_t now);

// Whole seconds left before they go (rounded up; 0 when not armed) - the bar's «through 2 s»
int secondsLeft(const Pending& p, uint64_t now);

// The microphone as the chat shows it
enum class State : uint8_t { Off, Starting, Listening, Paused, Failed };

// 3.0.26-beta.16 (Whisper): the player speaks again while a phrase waits to go - it waits on, kHoldMs at most (the
// next words join it when they come); rearm: the words came to nothing - its kSendAfterMs anew. Only an armed phrase.
constexpr uint64_t kHoldMs = 20000;
void hold(Pending& p, uint64_t now);
void rearm(Pending& p, uint64_t now);
// 3.0.26-beta.18: the microphone off - by its button (the player done speaking) or its recogniser gone: a waiting
// phrase goes in kSendAfterMs, a hold dropped (no «faded» comes any more); `keep` false (a setting off, the game
// behind): not by itself - Enter sends it
void micOff(Pending& p, uint64_t now, bool keep);

// Why the microphone stopped (win/voice_input): the bar's words say what to do about it. 3.0.26-beta.16: uaro-voice.exe
// and Whisper in place of Windows' recogniser
enum class Problem : uint8_t {
    None,
    NoModel,     // the speech model not downloaded (Alt+O - Interface - Chat)
    Model,       // the model did not load (a damaged file): download it again
    OldCpu,      // no AVX2 (FMA, F16C) - Whisper's build needs them
    Microphone,  // no microphone, or it is busy (waveIn's code)
    Quiet,       // kQuietOffMs without a phrase: off by itself
    NoHelper,    // uaro-voice.exe missing, or it did not start, or it ended
    Other,       // anything else (its code in the log)
};

// uaro-voice.exe's «fail» problem word -> the problem
Problem problemOf(const std::string& word);
// [interface] chat_voice_language as written -> «auto», «uk», «ru» or «en» (3.0.26-beta.14's Windows tags «ru-RU»,
// «en-US» read as their language; any other - «auto»)
std::string languageCode(const std::string& setting);

}  // namespace uagfx::voiceline
