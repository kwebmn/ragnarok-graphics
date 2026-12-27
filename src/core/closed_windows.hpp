#pragma once
#include <array>
#include <bitset>
#include <cstdint>
#include <string>
#include <vector>

namespace uagfx::closedwin {

// 3.0.18-beta.120 (the concept «Ігровий інтерфейс», Claude Doc 3zHfHfPfhA5nCjqGU5xb1Z, stage 2: «✕
// на каждом окне»): our own windows the player closed with ✕ - hidden, not switched off (their switches
// stay on); opened again by the character block's icons or their keys; kept in uaro-graphics\closed-windows.txt, a key
// a line
enum class Window : uint8_t { Hunt, Mvp, Party, Target, Count };  // «Відстеження» keeps its own (its ✕ hides it)
using Set = std::bitset<size_t(Window::Count)>;
const char* keyOf(Window w);  // "hunt", "mvp", "party", "target"
Set read(const std::string& text);
std::string write(const Set& s);
inline bool has(const Set& s, Window w) { return s.test(size_t(w)); }
inline void set(Set& s, Window w, bool closed) { s.set(size_t(w), closed); }

// 3.0.18-beta.120 (stage 3): the character block's second row - our windows («Довідник»,
// «Полювання», «Таймери босів», «Відстеження», «Група», «Що мене
// вбило», «Налаштування»), each shown when its switch is on (settings always)
// 3.0.21-beta.12 (the owner: «думаю также пора кнопку в интерфейс с 3д режимами вставить»): and the 3D view's two
// looks - «Вигляд з-за спини», «Вигляд від першої особи» -, each its own button (pressed: that view; pressed while
// lit: the game's own view back - core view3d::pressed), after our windows and before «Налаштування»; shown where
// the 3D view works and [interface] view3d_buttons is on. No Ctrl letter of their own: Ctrl+Shift+V walks the views
// 3.0.25-beta.22 (RO Classic+ 3 and 4 - the owner 10.12 «1, 3,4,5,6,7,8,9»): «Колекція» after «Що мене вбило» while
// [interface] collection is on, its key Ctrl+L
enum class Own : uint8_t { Reference, Hunt, Mvp, Tracker, Party, Recap, Settings, Behind, Eyes, Collection,
                           NextStep,  // 3.0.27-beta.89: «Что дальше» - the controller's tile alone, never in row()
                           Quests,    // 3.0.27-beta.92: «Квесты» after «Колекція», its key Ctrl+U
                           Count };
struct Switches {
    bool reference = false, hunt = false, mvp = false, tracker = false, party = false, recap = false;
    bool view3d = false;
    bool collection = false;  // 3.0.25-beta.22
    bool quests = false;      // 3.0.27-beta.92
};
std::vector<Own> row(const Switches& on);
// 3.0.18-beta.125 (item 2: «Клавіші»): each window's Ctrl letter by Own ('A'..'Z', 0 none;
// «Довідник»'s F and «Налаштування»'s Alt+O their own, fixed) - [interface] key_hunt, key_mvp,
// key_tracker, key_party, key_recap, key_collection (3.0.25-beta.22), key_quests
using Keys = std::array<char, size_t(Own::Count)>;
constexpr Keys kDefaultKeys = {'F', 'H', 'B', 'J', 'G', 'K', 0, 0, 0, 'L', 0, 'U'};
// The letters the game leaves free with Ctrl (uaRO.exe FUN_004d96e0 takes A, E, O, P, Q, R, T, V with it; ours F, M,
// W; C, X, Z, S the fields' own) - a key's choices
constexpr const char* kFreeLetters = "BDGHIJKLNUY";
// Ctrl+letter's window among the five (not «Довідник»'s Ctrl+F - its own); false: none of ours
bool ownOfKey(unsigned vk, const Keys& keys, Own& out);
// "Ctrl+H"; «Довідник» "Ctrl+F", «Налаштування» "Alt+O", the 3D view's looks "Ctrl+Shift+V"; "" none
std::string keyName(Own o, const Keys& keys);

}  // namespace uagfx::closedwin
