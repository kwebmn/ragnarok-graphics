#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/guild_card.hpp"
#include "core/window_panel.hpp"

namespace uagfx::win {

// 3.0.19-beta.1 (the testers: «не видно значок ГІ твоеї»): the guild's emblem from the game's own file (core guildcard
// emblemPixels), as large as the window's head and «Інформація» show it at `scale`
class GuildEmblem {
public:
    void read(uint32_t guild, uint32_t emblem, float scale);  // once; its file not there yet: again every 3 s
    const panel::Picture& head() const { return head_; }
    const panel::Picture& large() const { return large_; }
    uint64_t stamp() const;  // another with another picture

private:
    panel::Picture head_, large_;
    uint64_t of_ = 0, at_ = 0;
};

// 3.0.27-beta.4 (the owner 15.12: «5. все делать»): the game's emblem folder (<client>\emblem\*.bmp - where its own
// emblem window looks), for the master's list: each picture's size and packed bytes, itself at the list's size
class EmblemFolder {
public:
    struct Shown {
        std::string bytes;
        panel::Picture picture;
    };
    void read(float scale);           // every 3 s at most; its pictures again only when its files are others
    void look() { files_ = at_ = 0; }  // opened: at once
    uint64_t stamp() const { return files_; }

    std::vector<guildcard::EmblemFile> files;
    std::vector<Shown> shown;  // ... in the same order

private:
    uint64_t files_ = 0, at_ = 0;
};
std::string emblemFolder();  // its path

}  // namespace uagfx::win
