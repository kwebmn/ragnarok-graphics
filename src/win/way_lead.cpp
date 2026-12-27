#include "win/way_lead.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>

#include "core/char_status.hpp"
#include "core/reference_index.hpp"
#include "win/game_camera.hpp"
#include "win/log.hpp"
#include "win/minimap_proto.hpp"
#include "win/reference_load.hpp"

namespace uagfx::win {
namespace {

WayLead*& last() {
    static WayLead* l = nullptr;
    return l;
}

}  // namespace

void WayLead::start() {
    if (last() && last() != this) last()->end();
    last() = this;
    on_ = true;
    led_ = nextstep::Goal{};
}

void WayLead::stop() {
    if (!on_) return;
    std::string to;
    bool walk = true;
    int x = 0, y = 0;
    if (led_.x >= 0 && minimapproto::plotted(x, y) && x == led_.x && y == led_.y) minimapproto::clearPlot();
    if (led_.x < 0 && minimapproto::following(to, walk) && to == led_.map) minimapproto::unfollow();
    end();
}

bool WayLead::frame(const nextstep::Now& now, const nextstep::Goal& g) {
    if (!on_) return true;
    std::string to;
    bool walk = true;
    int x = 0, y = 0;
    const bool near_ = g.x >= 0 && std::max(std::abs(now.x - g.x), std::abs(now.y - g.y)) <= 5;
    const bool shown = g.x >= 0 ? near_ || minimapproto::plotted(x, y)
                                : minimapproto::following(to, walk) && to == g.map;
    const nextstep::WayTurn turn = nextstep::wayTurn(g, led_, now.map, readGameMap(), shown);
    if (turn == nextstep::WayTurn::Wait) return false;  // F219: another map
    if (g.map.empty()) {
        stop();
        return true;
    }
    if (turn == nextstep::WayTurn::Make) {
        if (!minimapproto::hasMap(now.map)) return true;  // the minimap has not the new map yet
        if (g.x >= 0) {
            if (minimapproto::following(to, walk)) minimapproto::unfollow();
            if (!minimapproto::plotTo(g.x, g.y)) return true;
        } else {
            minimapproto::clearPlot();
            const auto ix = reference::index();
            charstatus::Status c;
            const int zeny = readOwnStatus(c) ? c.zeny : 0;
            minimapproto::follow(g.map, !ix || nextstep::onFoot(*ix, now.map, now.x, now.y, g.map, zeny));
        }
        led_ = g;
        LOG_INFO("%s: the way to %s %d, %d", who_, g.map.c_str(), g.x, g.y);
        return true;
    }
    if (turn == nextstep::WayTurn::Lost) end();  // the player took it away
    return true;
}

}  // namespace uagfx::win
