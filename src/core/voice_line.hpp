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

// Why the microphone stopped (win/voice_input): the bar's words say what to do about it
enum class Problem : uint8_t {
    None,
    NoSpeech,    // no speech recogniser in this Windows (7 and 8, a stripped one: its class not registered)
    Privacy,     // «Online speech recognition» off in Windows' privacy settings (0x80045509)
    Language,    // the language has no dictation in this Windows
    Microphone,  // no microphone, or Windows keeps desktop programs from it
    Network,     // the recogniser's online service out of reach
    Quiet,       // kQuietOffMs without a phrase: off by itself
    Other,       // anything else (its code in the log)
    NoLanguage,  // 3.0.26-beta.15: no speech language installed in Windows at all (Settings - Speech)
};

// A failed step's HRESULT -> the problem
Problem problemOfCode(uint32_t hr);
// A finished recognition's status (SpeechRecognitionResultStatus) -> the problem; None: listen on (success, silence,
// a too quiet or noisy phrase, a pause too long, cancelled)
Problem problemOfStatus(int status);

// The language asked ([interface] chat_voice_language; "" Windows' own) among those the recogniser takes down (BCP-47
// tags, "ru-RU"): the tag to use - the asked one or one of its language ("ru" for "ru-RU"); "" Windows' own, and
// `missing` set when one was asked and is not there
std::string chooseLanguage(const std::string& asked, const std::vector<std::string>& offered, bool& missing);
// 3.0.26-beta.15 (the owner's PC 13.12: no languages, no own one, 0x80070490 making the recogniser): Windows has no
// speech language installed - none offered for dictation and no speech language of its own
bool noSpeechLanguage(const std::vector<std::string>& offered, const std::string& own);

}  // namespace uagfx::voiceline
