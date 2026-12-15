#pragma once
// 3.0.26-beta.4 (the chat's way B, stage 3 - docs/superpowers/specs/2026-12-13-chat-b-design.md): each line the game
// pushes into its chat takes the kind of the chat packet whose words it carries. The packet tap (win/packet_tap) sees
// a packet before the game handles it and the game's handler pushes its line, or its rows when it cuts a long one,
// right after; a line no packet carries is the game's own. The events' lines: the game's echo of a pick-up, a
// screenshot's file, an experience of nothing; the same line again counted («×N»)
#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>

#include "core/chat_panel.hpp"

namespace uagfx::chatmatch {

constexpr uint64_t kKeepMs = 3000;            // a packet's words wait this long for their line
constexpr uint64_t kLiveMs = 10 * 60 * 1000;  // the tap counts as working this long after a packet it saw
constexpr size_t kCutAtLeast = 80;            // a row this long may be one the game cut: its next row follows
constexpr size_t kFirstRowAtLeast = 40;       // a part of a packet's words shorter than this is no row of a cut
constexpr uint64_t kMergeMs = 1500;           // the game's echo of a pick-up this close to it
constexpr size_t kShortLetters = 40;          // a short line's letters at most

class Matcher {
public:
    // A chat packet's words as the game's bytes, its source and its speaker (a whisper's; "" none)
    void heard(chatpanel::Source source, const std::string& words, const std::string& who, uint64_t ms);
    // 0x0098: the next line pushed is the whisper's answer - the own whisper sent, or why it was not
    void whisperResult(uint64_t ms);
    // Any packet the tap saw: the tap works
    void saw(uint64_t ms);
    bool live(uint64_t ms) const;
    // A pushed line's source: the packet whose words it carries - whole, a row of them in turn, after a head
    // («( From NAME ) : »); Source::Other and `known` false - no packet's. `who`: the packet's speaker
    chatpanel::Source match(const std::string& pushed, uint64_t ms, bool& known, std::string& who);

private:
    struct Heard {
        chatpanel::Source source = chatpanel::Source::Other;
        std::string rest;  // its words not pushed yet
        std::string who;
        uint64_t ms = 0;
        bool answer = false;   // 0x0098's: the next line whatever its words
        bool started = false;  // a row of it pushed already
    };
    struct Next {  // a long row of an answer: the row right after it is the same answer's
        bool on = false;
        chatpanel::Source source = chatpanel::Source::Other;
        std::string who;
        uint64_t ms = 0;
    };
    std::deque<Heard> q_;
    Next next_;
    uint64_t sawAt_ = 0;
    bool sawAny_ = false;
};

// The letters of UTF-8 words
size_t letters(const std::string& utf8);
// The game's own line of a pick-up («You got Tongue (1).») of the thing just picked up - its echo of ours
bool pickupEcho(const std::string& pushed, const std::string& itemName);
// `next` the same line as `last` (its kind, its speaker, its words) within a minute: «×N» on `last` (its count and
// time on), true; a battle line never; false - a line of its own. 3.0.27-beta.1 (the owner 15.12: «системные
// сообщения объединять в одну строку плохая идея, не красиво»): the game's short lines no longer merge «a · b»
bool sameAgain(chatpanel::Line& last, const chatpanel::Line& next);
// A line with a picture's path («...\ScreenShot\screen0042.jpg»): its file's name
bool screenshotLine(const std::string& text, std::string& file);
// The server's experience line with both gains 0 («Experience Gained Base:0 (0.00%) Job:0 (0.00%)»)
bool emptyExp(const std::string& text);

}  // namespace uagfx::chatmatch
