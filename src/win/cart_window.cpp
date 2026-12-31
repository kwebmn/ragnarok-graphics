#include "win/cart_window.hpp"

#include "core/cart_window.hpp"
#include "core/item_ui.hpp"
#include "core/layout.hpp"
#include "core/settings/strings.hpp"
#include "core/ui_style.hpp"
#include "pad/core/config/bindings.hpp"
#include "pad/win/runtime.hpp"
#include "win/game_item.hpp"
#include "win/game_memory.hpp"
#include "win/item_net.hpp"
#include "win/log.hpp"
#include "win/my_shop.hpp"
#include "win/vend_setup.hpp"
#include "win/words.hpp"

namespace uagfx::win::cartwin {
namespace {

namespace iw = uagfx::itemwin;
using itemactions::Kind;
using settings::Text;
using winstack::Win;

// uaRO.exe's: how many things the cart's list has; the server's 0x0121 as the game keeps it - the things, their most,
// the weight and its most
constexpr uint32_t kCount = gameitem::kCartList + 4, kNumbers = 0x77192C;

constexpr PlacedWindow::Kept kKept{"cart", layout::kCartState, {0.72f, 0.23f}, uistyle::itemScale};
constexpr ThingsWindow::About kAbout{
    "cart",
    "cart: [interface] cart",
    "cart: the game's cart window",
    "tab",
    {gamewnd::kManager + 0x140, 0x69B770, 0x4B7BD0, 0x4B7AD0},  // UI window 0x28
    500,
    Kind::ToCart,
    windrag::Kind::Carted,
    std::nullopt,
};

struct State final : ThingsWindow {
    State() : ThingsWindow(Win::Cart, kKept, kAbout) {}
    int32_t numbers[4] = {};
    uint32_t countRead = 0;

    void readThings() override {
        readServer(itemnet::state().cart(), gameitem::kCartList);
        countRead = read32(kCount);
        readGame(kNumbers, numbers, sizeof numbers);
        show.weight = numbers[2], show.weightMost = numbers[3], show.zeny = -1;
    }
    bool stale() const override { return read32(kCount) != countRead; }
    std::optional<stashbook::Kind> keptAs() const override { return stashbook::Kind::Cart; }
    void opened() override {
        LOG_INFO("cart: the cart open - «Візок» shows it (%d of %d things, weight %d of %d)", int(numbers[0]),
                 int(numbers[1]), int(numbers[2]), int(numbers[3]));
    }

    bool lights(windrag::Kind dragged) const override {
        return dragged == windrag::Kind::Item || dragged == windrag::Kind::Stored;
    }
    std::optional<Kind> way() const override { return Kind::FromCart; }
    std::optional<Kind> wayOver(std::optional<Win> under) const override {
        if (under == Win::Cart) return std::nullopt;
        return under == Win::Storage ? Kind::CartToStorage : Kind::FromCart;
    }

    iw::Texts words() const override {
        iw::Texts t = tabWords();
        t.title = cartwindow::title(say(Text::CartTitle), numbers[0], numbers[1]);
        t.hotkey = "Alt+W";
        t.weight = say(Text::CharWeight);
        t.keys = say(itemui::hintOf(itemui::Window::Cart));
        t.all = say(Text::StorageTake);
        if (padNow) {
            t.all = std::string(uapad::buttonLabel(0)) + ": " + say(Text::StoragePadTake);
            t.info = settings::fmt(say(Text::CartPadCard), {uapad::buttonLabel(3)});
        }
        return t;
    }
    std::string pickedWords(size_t n) const override {
        return settings::fmt(say(Text::StorageTakePicked), {std::to_string(n)});
    }
    // 3.0.24-beta.21: with nothing picked the same button opens a shop, when the character can (Vending) and none is
    // open or being made
    std::string footerWords() const override {
        const bool shopNow = vendsetupwin::shown() || myshopwin::shown();
        return itemui::offersShop(uapad::runtime::skillLevel(itemui::kVendingSkill), 0, shopNow)
                   ? say(Text::VendSetupTitle)
                   : std::string();
    }
    void footerPressed() override {
        const int level = uapad::runtime::skillLevel(itemui::kVendingSkill);
        if (level <= 0) return;
        const bool sent = uapad::runtime::useSkillOnSelf(itemui::kVendingSkill, uint16_t(level));
        if (tell()) LOG_INFO("cart: «Відкрити лавку» - Vending %d %s", level, sent ? "used" : "not sent");
    }
};

}  // namespace

ThingsWindow& window() {
    static State s;
    return s;
}

}  // namespace uagfx::win::cartwin
