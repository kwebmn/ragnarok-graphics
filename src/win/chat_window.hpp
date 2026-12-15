#pragma once
#include "core/chat_panel.hpp"
#include <string>
#include <vector>
#include <windows.h>

#include "core/frame.hpp"
#include "core/game_packets.hpp"

namespace uagfx::gpu {
class Renderer;
}

namespace uagfx::win::chatwin {

// 3.0.11-beta.41 (stage 8 of the new interface; the owner: «делай чат»): [interface] chat - the chat redrawn at the
// bottom left (core/chat_panel). Its lines: what the game pushes into its own chat - the windows' manager's message 1
// (FUN_004db310: the words and their colour; message 0x14 the same), hooked at its entry, told apart by its caller
// (the packets' handlers of the chat near, the party's, the guild's, whispers, announcements); the battle's from the
// packets. The game's chat window (UI window 1, g_windowMgr + 0x84) keeps working out of sight - moved off the
// screen, its edit still taking the keys (the IME's words): its words, caret, the whisper's name and the send mode
// (DAT_00772d60) shown in the new one's input row, a click there giving it the keys. On the game's thread.
void install();
// 3.0.24-beta.34 (the MCP's game tool): the chat's last `n` lines, the oldest first (the battle log's aside)
std::vector<chatpanel::Line> lastLines(size_t n);
void packet(const packets::Event& e);
void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight);
// 3.0.11-beta.240: [interface] chat_fade - idle this many seconds, its ground fades (its tabs and input stay); 0 never
void setFade(int seconds);
void setLog(bool on);  // 3.0.13-beta.3: [interface] chat_log
void setLongLines(bool on);  // 3.0.13-beta.12: [interface] long_chat
// 3.0.26-beta.3 (way B, stages 1-2): [interface] chat_own_line - the chat's own line and one owner of the keys
void setOwnLine(bool on);
// 3.0.26-beta.5 (the chat's way B, stage 4): [interface] chat_look - the original's strip (true) or the card
void setLook(bool classic);
// 3.0.26-beta.6 (stage 5a): [interface] chat_mention - one's own name in another one's line: 0 nothing, 1 a gold
// mark, 2 the mark and a soft chime; chat_times - «14:32» before each line; chat_person_tabs - a tab for each one
// whispered with
void setMention(int way);
void setTimes(bool on);
void setPersonTabs(bool on);
// 3.0.26-beta.8: [interface] chat_events_one_row - the events in «Усі» one faint row each (off: whole, in colour)
void setEventsOneRow(bool on);
// 3.0.26-beta.14 (the owner 13.12: «кнопка микрофон у чата»): [interface] chat_voice - the microphone at the line
// (win/voice_input: uaro-voice.exe and Whisper since 3.0.26-beta.16); chat_voice_language - "auto", "uk", "ru",
// "en"
void setVoice(bool on, const std::string& language);
// Esc while a heard phrase waits to go: the phrase gone (before every other key's owner - no window closes by it)
bool voiceKey(UINT m, WPARAM wp, LPARAM lp);
// The game behind (its frames stopped: Context::behind) - the microphone paused, a waiting phrase kept for Enter
void voiceBehind(HWND game);
// The MCP's voice tool: a phrase as if heard (`dry`: its time comes and it is not sent - logged), a WAV file's
// phrases through uaro-voice.exe and Whisper (3.0.26-beta.16: no microphone - the log's «voice: check» lines), or the
// microphone's state
std::string voiceCheck(const std::string& phrase, bool dry, const std::string& wav, bool selftest);
// 3.0.26-beta.7 (stage 5b) for the key hints: words chosen in its rows; how many times they were copied (Ctrl+C or the
// menu) and things put into its line (putIntoLine); its line taking words (the chat shown)
bool wordsChosen();
uint32_t copies();
uint32_t puts();
bool takesWords();
bool pointerOverRows();  // 3.0.26-beta.10: the pointer over its rows (a drag chooses words)
bool pointerOverChat();  // 3.0.26-beta.35: the pointer over any of its parts (the exp strip's tip not there)
// 3.0.26-beta.7 (R-B3F24Y): an Enter now an NPC's (its talk open or just over) or a new map's or a teleport's - the
// walk mode opens no line by it
bool enterKept();
// The own line for the pad's keyboard (win/osk_window): on, its words, new words, sent (every piece by the chat
// window's own Enter)
bool ownLineOn();
std::string ownLineText();
void setOwnLineText(const std::string& utf8);
void sendOwnLine();
// 3.0.13-beta.3: [interface] chat_party, chat_guild, chat_own, chat_others - the lines coming from now in them
void setColours(const std::string& party, const std::string& guild, const std::string& own, const std::string& others);
// 3.0.11-beta.241: a press on its corner - its own (its size), not the interface's drag of the whole chat
bool ownsPress(HWND game, LPARAM lp);
void draw(FrameRecord& record, gpu::Renderer& renderer);
bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result);
// F10 its height, Alt+F10 folded to its input, Tab the channel - while it shows
// 3.0.11-beta.284 (the owner's feature 17): Ctrl+F in the chat's field - search its lines (before «Довідник»'s)
bool searchKey(UINT m, WPARAM wp, LPARAM lp);
bool key(UINT m, WPARAM wp, LPARAM lp);
// 3.0.11-beta.98: the game's chat line holds no words (the NPC talk's keys 1-9, Enter, Esc are its own then)
bool inputEmpty();
// 3.0.18-beta.208 (the walk mode): the game's focus is the chat's words or name field, or no field at all
bool focusInChat();
// 3.0.26-beta.27: the world's keys (walking, Space acting, the arrows, the 3D view's) may take a key - no field has the
// game's focus or the chat's words line has it; not its whisper's name field (its letters type the name)
bool keysToWorld();
// 3.0.23-beta.14: taken up by a click on it, Enter on an empty line or a letter (core/chat_panel engagedAfter)
bool engaged();
// 3.0.26-beta.34 (the owner 15.12 «да»): Esc is the own line's now - its caret in it (core/chat_keys escForLine): the
// windows' Esc, the NPC picture's and the game's menu wait for the next one
bool escForLine();
// 3.0.26-beta.3 (the owner 13.12: «стрелки работают в чате когда там курсор»): the arrows are not the chat's - no
// caret in its own line (the old way: its line empty and not taken up)
bool arrowsFree();
void clearLine();  // the words' field emptied (the walk mode's Esc)
bool gameBattle();  // the game's battle mode (/bm) on
bool gameBattleTyping();  // 3.0.26-beta.8: its typing on (the game's Enter switches it; Space no more - core/chat_keys)
// 3.0.18-beta.134 (the pad analysis: chat on the controller): the channel round (near, party, guild - as Tab), the
// history scrolled `by` lines (up +)
void padChannel();
// 3.0.18-beta.147: a whisper to this one (UTF-8) - its name in the game's field, the words' field takes the keys
bool whisperTo(const std::string& utf8Name);
// 3.0.18-beta.242 (the reference's Shift+click on a name): `utf8` («[Poring]») after the chat line's words (a space
// between), the line given the keys; false: no chat line, or the line would be longer than it takes
bool putIntoLine(const std::string& utf8);
void padScroll(int by);
// Its box in the target while it shows (the hotbar keeps clear of it); false: not shown
bool panelBox(int& x, int& y, int& w, int& h);
// 3.0.11-beta.53: just before the game draws its windows (win/windows_draw) - its own chat kept out of sight
void beforeGameDraw();

}  // namespace uagfx::win::chatwin
