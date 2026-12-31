#include "win/storage_window.hpp"

#include "core/item_ui.hpp"
#include "core/layout.hpp"
#include "core/settings/strings.hpp"
#include "core/ui_style.hpp"
#include "pad/core/config/bindings.hpp"
#include "win/game_item.hpp"
#include "win/game_memory.hpp"
#include "win/item_net.hpp"
#include "win/item_window.hpp"
#include "win/log.hpp"
#include "win/words.hpp"

namespace uagfx::win::storagewin {
namespace {

namespace iw = uagfx::itemwin;
using itemactions::Kind;
using settings::Text;
using winstack::Win;

constexpr uint32_t kCount = gameitem::kStorageList + 4;  // uaRO.exe's: how many things the storage's list has

constexpr PlacedWindow::Kept kKept{"storage", layout::kStorageState, {0.30f, 0.23f}, uistyle::itemScale};
constexpr ThingsWindow::About kAbout{
    "storage",
    "storage: [interface] storage",
    "storage: the game's storage window",
    "tab",
    {gamewnd::kManager + 0x114, 0x69B938, 0x4BB8A0, 0x4BB6C0},  // UI window 0x21: from 0x00f2 to 0x00f8
    500,
    Kind::ToStorage,
    windrag::Kind::Stored,
    padcarry::From::Storage,
};

struct State final : ThingsWindow {
    State() : ThingsWindow(Win::Storage, kKept, kAbout) {}
    int places = 0, most = 0;  // the server's 0x00f2, which comes after its things; 0: not yet
    uint32_t countRead = 0;
    bool bagAsked = false;  // just opened: «Речі» beside it, made before the game draws its windows

    void readThings() override {
        readServer(itemnet::state().storage(), gameitem::kStorageList);
        countRead = read32(kCount);
        show.weight = places, show.weightMost = most, show.zeny = -1;
    }
    bool stale() const override { return read32(kCount) != countRead; }
    // 3.0.29-beta.53 (seen live): a guild's comes here too, and was noted as the account's own - which was forgotten
    std::optional<stashbook::Kind> keptAs() const override { return stashbook::storageOf(most); }

    void opened() override { bagAsked = true; }
    void closed() override {
        bagAsked = false;
        places = most = 0;  // the next one's own, never this one's
    }
    void gameDraws() override {
        if (bagAsked) itemswin::open();
        bagAsked = false;
    }
    void closeIt() override { itemnet::ask(Kind::CloseStorage, 0, 0); }  // the server closes it, the game's window too

    bool lights(windrag::Kind dragged) const override {
        return dragged == windrag::Kind::Item || dragged == windrag::Kind::Carted;
    }
    std::optional<Kind> way() const override { return Kind::FromStorage; }
    std::optional<Kind> wayOver(std::optional<Win> under) const override {
        if (under == Win::Storage) return std::nullopt;
        return under == Win::Cart ? Kind::StorageToCart : Kind::FromStorage;
    }

    iw::Texts words() const override {
        iw::Texts t = tabWords();
        t.title = say(keptAs() == stashbook::Kind::Guild ? Text::StorageGuild : Text::StorageTitle);
        t.weight = say(Text::StoragePlaces);
        t.keys = say(itemui::hintOf(itemui::Window::Storage));
        t.all = say(Text::StorageTake);
        if (padNow) {
            t.all = std::string(uapad::buttonLabel(0)) + ": " + say(Text::StoragePadTake);
            t.info = settings::fmt(say(Text::StoragePadMore), {uapad::buttonLabel(2), uapad::buttonLabel(3)});
        }
        return t;
    }
    std::string pickedWords(size_t n) const override {
        return settings::fmt(say(Text::StorageTakePicked), {std::to_string(n)});
    }

    // 3.0.24-beta.51 (the audit 28.11, S1): its own buttons - the shown in order, all of the bag's «Різне» into it, all
    // that the tab shows into the bag («Усе» unsearched is the whole storage: too much)
    bool partShown() const { return show.tab != iw::Tab::All || !show.search.empty(); }
    std::vector<uikit::itemgrid::ActV> acts() const override {
        std::vector<uikit::itemgrid::ActV> buttons{{say(Text::StorageSort), sorted, hoverAct == 0},
                                                   {say(Text::StoragePutEtc), false, hoverAct == 1}};
        if (partShown()) buttons.push_back({say(Text::StorageTakeTab), false, hoverAct == 2});
        return buttons;
    }
    void act(int which) override {
        if (which == 0) {
            sorted = !sorted;
            show.scroll = 0;
        } else if (which == 1) {
            itemswin::putAll(iw::Tab::Etc, "«Покласти все з «Різне»»");
        } else if (which == 2 && partShown()) {
            queue(Kind::FromStorage, shownPlaces(), "«Забрати все з вкладки»");
        }
    }
};

State& state() {
    static State s;
    return s;
}

}  // namespace

ThingsWindow& window() { return state(); }

void packet(const packets::Event& e) {
    const auto* c = std::get_if<packets::StorageCount>(&e);
    if (!c) return;
    State& s = state();
    if (!s.most)
        LOG_INFO("storage: %s open - «Склад» shows it (%d of %d places)",
                 stashbook::storageOf(c->most) == stashbook::Kind::Guild ? "the guild's storage" : "the Kafra storage",
                 int(c->count), int(c->most));
    s.places = c->count;
    s.most = c->most;
    s.readAt = 0;
}

}  // namespace uagfx::win::storagewin
