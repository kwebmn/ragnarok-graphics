#pragma once
#include <windows.h>

#include <string>

#include <cstdint>

#include "core/accounts.hpp"
#include "core/login_view.hpp"
#include "core/server_status.hpp"
#include "pad/core/logic/npc_hint.hpp"
#include "core/frame.hpp"

namespace uagfx::gpu {
class Renderer;
}

namespace uagfx::win::loginwin {

// 3.0.11-beta.151 (task 3 of the remaining windows, the login's part): [interface] login - the game's login window (UI
// window 3 at g_windowMgr + 0x88, its class 0x697A70, SendMsg FUN_00457280: its account's field + 0x60, its
// password's + 0x64 - the one drawn as '*', told by that mask since 3.0.11-beta.170 (R-4TNJP8: .151 had them the wrong
// way round), «Запам'ятати» + 0x68) in the new look (core/login_card) at the screen's middle: the game's window
// moved off the screen (its fields keep the keys - typing, Tab, Enter as before), their words shown as they have them
// (the password as dots, its length only), a click on a field gives it the keys (the manager's SetFocus 0x4CE510),
// «Увійти», «Вийти» and the box press its own buttons, the registration opens uaro.kiev.ua's page. On the game's
// thread.
// 3.0.11-beta.173: `status` - [interface] login_status, the server's status line at the screen's foot;
// 3.0.11-beta.174: `news` - [interface] login_news, the site's event or news now above it
// 3.0.11-beta.177: `view` - [interface] login_view («Класичний», «Полиця», «Продовжити»)
void frame(HWND game, bool on, bool status, bool news, loginview::View view, unsigned codePage, double k,
           int targetWidth, int targetHeight);
// 3.0.11-beta.172: the card holds the game's login now (on, the window there, its fields known by their mask)
bool active();
// 3.0.29-beta.72: the login the game sends now, as its window showed it last ("" not the card's)
std::string sending();
// 3.0.11-beta.172: the login typed into the game's field the last time the card saw it (UTF-8)
const std::string& account();
// 3.0.11-beta.173: the game's «Failed to Connect to Server.» for the login (Down); 3.0.29-beta.72: or «Server Closed.»
// on the way in (NotReady; the character chosen already: the shelf's password and the same character again). True: told
// on the card's status line, the login sent again by itself - the game's box answered unseen (win/msg_box); false: the
// box is the player's only word of it (the line off, no login of the card's on its way, no password for it)
bool connectFailed(srvstatus::State why);
// 3.0.22-beta.3 (idea 2, core/net_reconnect): the game back at its login after a network drop - the login played last
// logged in again with «Одразу в гру» once its window shows (a minute at most), if «Полиця» keeps its password
void relogin();
void draw(FrameRecord& record, gpu::Renderer& renderer);
// 3.0.25-beta.7 (the seasons page's 27: «зимний экран входа»): snow falling over the login screen, under its card
// (core/login_snow) - [effects] seasons and season_login, December to February
void setWinter(bool on);
// 3.0.11-beta.203 (the tester: «приховав це додатковим вікном завантаження»): the veil over the way into the game a
// one-click login goes by itself (core/enter_veil) - over the windows, under the cursor
// 3.0.11-beta.261 (the tester: «після вибору персонажа, 2 вікна завантаження. 1 в новому стилі, після нього в
// старому»): the veil over the way in after «Увійти» in the character select too - its name and «job · level» (UTF-8)
void veilOver(const std::string& name, const std::string& line);
bool veilOn();  // 3.0.18-beta.164: the veil shows (win/map_entry_hook tells its wait on it then)
// 3.0.11-beta.175 (the login concept's shelf): «kweb додано на полицю · Скасувати» at the screen's top for 6 s after
// the login the card sent was accepted and put on the shelf - drawn over the windows (the character select, or the
// world with «Одразу в гру»), its «Скасувати» takes the login off again
bool toastMouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result);
// 3.0.11-beta.176 (a click on the shelf enters): a shelf row's login and password into the game's fields, sent at
// once as accounts::planFor says (Shift held: the character select shown; no password, or refused: the keys to the
// password's field), «Одразу в гру» handed to the character select. False: the game's login is not there.
// .177: «Інший персонаж» - the select; .181: `character` - «Персонажі»'s, entered with (its password typed first)
bool loginWith(const accounts::Account& a, bool stopAtSelect = false, const std::string& character = std::string());
// 3.0.11-beta.176: the keys while «Полиця» shows (← → Enter, a label typed in; a login typed - the card for it)
bool key(UINT m, WPARAM wp, LPARAM lp);
// 3.0.11-beta.179 (the login concept: the pad on the login screen): «Полиця» - ◀ ▶ the card, A plays, X another
// account, Y the card's menu (↑ ↓ A, B closes); «Продовжити» - A plays, X another character, Y the next account; the
// card - A «Увійти», B back to the shelf; B elsewhere asks first (B again within 3 s presses «Вийти», A stays)
enum class PadCommand : uint8_t { Left, Right, Up, Down, A, B, X, Y };
void padCommand(PadCommand c);
uapad::LoginHint padHint();  // the hint line the controller's bar shows now
bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result);
bool shown();
void beforeGameDraw();
bool box(int& x, int& y, int& w, int& h);

}  // namespace uagfx::win::loginwin
