#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace uagfx::voicepipe {

// 3.0.26-beta.16 (the chat's microphone with Whisper): uaro-voice.exe and the game talk in lines of UTF-8 over its
// standard output and input. Its messages: «ready N» (the models read, the microphone open; N threads), «speech» (a
// phrase began), «paused», «heard LANG MS WORDS», «dropped LANG MS WHY» (Whisper's words thrown away), «fail PROBLEM
// CODE DETAIL» (it stops), «got DONE TOTAL» and «done» (the models' download), «log WORDS» (for the game's log),
// «silent» (5 s of the microphone's digital silence: muted, or Windows keeps desktop programs from it), «faded» (a
// phrase begun came to nothing - a cough: no words to wait for)
enum class Kind : uint8_t { None, Ready, Speech, Paused, Heard, Dropped, Fail, Got, Done, Log, Silent, Faded };

struct Message {
    Kind kind = Kind::None;
    int threads = 0;        // Ready
    std::string language;   // Heard, Dropped: "uk", "ru", "en"
    int ms = 0;             // Heard, Dropped: Whisper's time
    std::string text;       // Heard: the words; Dropped: why; Fail: what failed; Log
    std::string problem;    // Fail: "model", "mic", "memory", "other"
    uint32_t code = 0;      // Fail: Windows' code
    uint64_t done = 0, total = 0;  // Got
};

std::string line(const Message& m);  // with its «\n»; the words' own line breaks become spaces
bool parse(const std::string& line, Message& m);
// The pipe's bytes so far -> its whole lines (without «\r\n»); a line not yet ended stays in `buffer`
std::vector<std::string> lines(std::string& buffer);

// The game's orders: «pause» (the microphone closed, the models kept), «resume», «language uk|ru|en|auto», «quit»
enum class OrderKind : uint8_t { Pause, Resume, Language, Quit };
struct Order {
    OrderKind kind = OrderKind::Pause;
    std::string value;
};
std::string orderLine(OrderKind k, const std::string& value = std::string());
bool parseOrder(const std::string& line, Order& o);

}  // namespace uagfx::voicepipe
