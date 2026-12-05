#pragma once
#include <cstddef>

// 3.0.24-beta.151 (R-NX46YS, 3.12: a crash in uaRO.exe's name builder FUN_0062e680 - a player's figure (CPc) was sent
// class 6022, a mercenary's, by the server's packet 0x22c): the game finds a class's name (the body's .act and .spr
// paths, its palette) in the session's names table with no bound - 6022 read 2072 entries in, past the table's end.
// A player figure's class is checked against the table before the game takes it (win/actor_class_guard).
namespace uagfx::actorclass {

// The class's place in the session's names table as the game's lookup takes it (past 3950: 3950 off), -1 none
long long place(int cls);
// The class a player's figure takes: `cls` when the table (`names` entries) has a name for it; else the one it had
// (`now`) when that has; else 0 (a novice). `names` 0 (the table not read): `cls` as it is
int safe(int cls, int now, size_t names);

}  // namespace uagfx::actorclass
