#include "pad/core/logic/blockers.hpp"

namespace uapad {

// No default: the compiler names a part added to Blocker and not told here
bool isPanel(Blocker b) {
    switch (b) {
        case Blocker::Minimap:
        case Blocker::Buffs:
        case Blocker::BuffsLines:
        case Blocker::Character:
        case Blocker::Target:
        case Blocker::Party:
        case Blocker::Hotbar:
        case Blocker::Hotbar2:
        case Blocker::Hotbar3:
        case Blocker::HotbarOwn:
        case Blocker::Chat:
        case Blocker::Tracker:
        case Blocker::NextStep:
        case Blocker::Hunt:
        case Blocker::Mvp:
            return true;
        case Blocker::Panel:
        case Blocker::Card:
        case Blocker::Reference:
        case Blocker::BigMap:
        case Blocker::Items:
        case Blocker::Stats:
        case Blocker::HudEdit:
        case Blocker::PadTiles:
        case Blocker::PadAssign:
        case Blocker::Skills:
        case Blocker::Equip:
        case Blocker::Npc:
        case Blocker::Shop:
        case Blocker::Storage:
        case Blocker::Trade:
        case Blocker::Menu:
        case Blocker::ItemCard:
        case Blocker::SkillCard:
        case Blocker::Ask:
        case Blocker::Message:
        case Blocker::Login:
        case Blocker::CharSelect:
        case Blocker::CharMake:
        case Blocker::Cart:
        case Blocker::Vending:
        case Blocker::Pick:
        case Blocker::PartySetup:
        case Blocker::Pet:
        case Blocker::Homun:
        case Blocker::Merc:
        case Blocker::Options:
        case Blocker::Social:
        case Blocker::Servers:
        case Blocker::Guild:
        case Blocker::MyShop:
        case Blocker::WhisperSetup:
        case Blocker::Macros:
        case Blocker::LoginBar:
        case Blocker::ShelfToast:
        case Blocker::Tip:
        case Blocker::Emotes:
        case Blocker::Commands:
        case Blocker::ChatRoom:
        case Blocker::Room:
        case Blocker::Popup:
        case Blocker::Whispers:
        case Blocker::MercBlock:
        case Blocker::VendSetup:
        case Blocker::Recap:
        case Blocker::SlotCard:
        case Blocker::Collection:
        case Blocker::PartyFrames:
        case Blocker::NextStepAsk:
        case Blocker::Quests:
        case Blocker::Uaui:
            break;
    }
    return false;
}

bool overPanels(const Blocked* parts, int count, int x, int y) {
    for (int i = 0; i < count; ++i) {
        const Blocker b = Blocker(i);
        if (b == Blocker::HudEdit || b == Blocker::Uaui || isPanel(b)) continue;
        if (blockedAt(parts + i, 1, x, y) == 0) return true;
    }
    return false;
}

}  // namespace uapad
