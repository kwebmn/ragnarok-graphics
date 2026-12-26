#include "win/char_figure.hpp"

#include <windows.h>

#include <cmath>
#include <utility>

#include "win/head_picture.hpp"
#include "win/hero_picture.hpp"
#include "win/log.hpp"
#include "win/pack_pictures.hpp"

namespace uagfx::win {
namespace {

constexpr float kShare = 0.92f;  // how much of its round ground the figure takes

double clockMs() {
    LARGE_INTEGER now, f;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&f);
    return double(now.QuadPart) * 1000.0 / double(f.QuadPart);
}

heropicture::Looks looksOf(const charinfo::Info& who, int sex) {
    heropicture::Looks l;
    l.job = who.job;
    l.sex = sex;
    l.head = who.hair;
    l.colour = who.hairColour;
    l.low = who.low;
    l.top = who.top;
    l.middle = who.middle;
    l.cloth = who.clothes;
    l.options = who.options;  // its weapon and shield left out: the standing frame shows none
    return l;
}

panel::Picture pictureOf(spritefile::Image&& im) {
    panel::Picture p;
    p.width = im.w;
    p.height = im.h;
    p.px = std::move(im.argb);
    return p;
}

}  // namespace

const panel::Picture* CharFigures::of(const charinfo::Info& who, int sex, int side, bool whole) {
    if (whole) {
        std::string key;
        for (const int v : {who.job, sex, who.hair, who.hairColour, who.clothes, who.low, who.top, who.middle,
                            int(who.options), packpictures::iconsStamp()})
            key += std::to_string(v) + ':';
        auto it = figures_.find(key);
        if (it == figures_.end()) {
            if (left_ <= 0) return nullptr;
            --left_;
            ++made_;
            Figure f;
            std::string from;
            const double began = clockMs();
            const bool ok = heropicture::figure(looksOf(who, sex), 0, f.whole, &from);
            if (told_++ < 20)
                LOG_INFO("characters: %s in %.0f ms - %s", ok ? "a figure" : "no figure, its head alone",
                         clockMs() - began, from.c_str());
            it = figures_.emplace(std::move(key), std::move(f)).first;
        }
        Figure& f = it->second;
        if (f.whole.w > 0) {
            auto fit = f.fits.find(side);
            if (fit == f.fits.end()) {
                const int in = int(std::lround(float(side) * kShare));
                fit = f.fits.emplace(side, pictureOf(spritefile::filled(f.whole, in, in))).first;
            }
            return &fit->second;
        }
    }
    const std::string key = std::to_string(sex) + ':' + std::to_string(who.hair) + ':' +
                            std::to_string(who.hairColour) + ':' + std::to_string(side);
    auto it = heads_.find(key);
    if (it == heads_.end()) {
        panel::Picture p;
        headpicture::make(sex, who.hair, who.hairColour, side, p);
        ++made_;
        it = heads_.emplace(key, std::move(p)).first;
    }
    return it->second.width > 0 ? &it->second : nullptr;
}

void CharFigures::clear() {
    figures_.clear();
    heads_.clear();
}

}  // namespace uagfx::win
