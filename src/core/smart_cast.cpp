#include "core/smart_cast.hpp"

#include "core/view3d.hpp"

namespace uagfx::smartcast {

bool began(const Wait& before, const Wait& after) {
    if (after.kind == 0) return false;
    return before.kind == 0 || before.kind != after.kind || before.skill != after.skill || before.level != after.level;
}

Choice choose(const Wait& w, const Under& u, uint32_t own, bool ctrl, bool shift) {
    Choice c;
    // the taming item's catch (10000) is the game's own message, not a skill's
    if (ctrl || view3d::companionSkill(w.skill) || w.skill == 10000) return c;
    if (u.member) {  // the party panel's row: a friend's skill on the member, a place's on its cell
        if (w.kind == 4 || w.kind == 1) c = Choice{Way::OnMember, u.member, 0, 0};
        return c;
    }
    if (w.kind == 1) {
        if (u.cell) c = Choice{Way::AtCell, 0, u.x, u.y};
        return c;
    }
    if ((w.kind != 2 && w.kind != 4) || !u.actor) return c;
    // the 3D view's rule of whom (view3d::skillTargetOf) - but nothing fit under the cursor is the game's aim here,
    // not the character itself
    const uint32_t target = view3d::skillTargetOf(w.kind, u.actor, u.actorClass, 0, own, shift);
    if (!target || (target == own && u.actor != own)) return c;
    return Choice{Way::OnActor, target, 0, 0};
}

}  // namespace uagfx::smartcast
