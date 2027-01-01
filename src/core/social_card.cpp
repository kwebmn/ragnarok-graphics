#include "core/social_card.hpp"

namespace uagfx::socialcard {

int tabParam(Tab t) { return t == Tab::Friends ? 1 : 2; }

int gameButton(Action a) {
    switch (a) {
        case Action::Whisper: return 0xa6;
        case Action::Remove: return 0xa9;
        case Action::Leave: return 0xaa;
        case Action::Settings: return 0xa8;
        case Action::Close: break;
    }
    return 0x87;
}

std::vector<int> order(const std::vector<Entry>& entries, Tab t) {
    std::vector<int> out;
    const auto take = [&](auto which) {
        for (size_t i = 0; i < entries.size(); ++i)
            if (which(entries[i])) out.push_back(int(i));
    };
    if (t == Tab::Party) {
        take([](const Entry&) { return true; });
    } else {
        take([](const Entry& e) { return e.online && !e.self; });
        take([](const Entry& e) { return !e.online && !e.self; });
    }
    return out;
}

int onlineCount(const std::vector<Entry>& entries, Tab t) {
    int n = 0;
    for (const int i : order(entries, t)) n += entries[size_t(i)].online;
    return n;
}

std::vector<Item> menu(Tab t, const Entry& e, bool leader, bool elsewhere, bool invite, int marks) {
    std::vector<Item> out;
    if (e.self) {
        if (t == Tab::Party) out.push_back(Item::Leave);
        return out;
    }
    if (e.online) out.push_back(Item::Whisper);
    if (t == Tab::Party) {
        if (leader) out.push_back(Item::Expel);
        out.push_back(Item::AddFriend);
        if (e.online && elsewhere) out.push_back(Item::Route);
        if (marks == 1) out.push_back(Item::HideMarks);  // 3.0.27-beta.10 (#292)
        if (marks == 2) out.push_back(Item::ShowMarks);
    } else {
        if (invite) out.push_back(Item::Invite);  // 3.0.24-beta.27
        out.push_back(Item::RemoveFriend);
    }
    out.push_back(Item::CopyName);
    return out;
}

bool nameInvite(Tab t, bool inParty) { return t == Tab::Party && inParty; }

bool settingsHere(Tab t, bool inParty) { return t == Tab::Friends || inParty; }

bool nameCreate(Tab t, bool inParty) { return t == Tab::Party && !inParty; }

bool keyAgain(bool hiddenByUs, bool shownAgain, int tabNow, int tabHidden) {
    return hiddenByUs && shownAgain && tabNow == tabHidden;
}

std::string organizeLine(const std::string& name) {
    const size_t from = name.find_first_not_of(' '), to = name.find_last_not_of(' ');
    if (from == std::string::npos) return "";
    const std::string bare = name.substr(from, to - from + 1);
    return bare.size() > 23 ? "" : "/organize " + bare;
}

}  // namespace uagfx::socialcard
