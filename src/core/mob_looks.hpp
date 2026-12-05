#pragma once
#include <functional>
#include <string>

// 3.0.24-beta.137 (the owner 5.12 on the uAthena update, «надо делать»): the server sends uaRO.exe a known monster's
// class for each of the 1471 it cannot draw (its db/mob_oldclient.txt; tools/mob_looks.py makes mob_looks_data.inc) -
// the driver's cards and «Довідник» then named the look-alike. The name the server tells for the actor (0x0095) is
// the real one's: of the monsters sent as that class, the one so named.
namespace uagfx::moblooks {

bool isLook(int cls);  // some monster is sent to this client as cls

// The real monster of an actor sent as `cls`, named `name` by the server: the monster sent as cls whose name
// (`nameOf`, the reference's) is that name; cls itself when it is so named, when none is, or no name is known
int realOf(int cls, const std::string& name, const std::function<std::string(int)>& nameOf);

}  // namespace uagfx::moblooks
