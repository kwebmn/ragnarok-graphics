#pragma once
#include <cstdint>
#include <vector>

// 3.0.29-beta.50: uaRO.exe's world mode (its CGameMode, at 0x74B57C while it runs) and what it is told: 22 modules had
// its address, its SendMsg's and the check of both written out each
namespace uagfx::win::gamemode {

uint32_t standing();  // the mode there with this build's SendMsg; 0: the login's, another build's
uint32_t now();       // the same while a world is shown
// Its SendMsg with a message and three words, as the game's own windows send it
int send(uint32_t mode, int msg, int a = 0, int b = 0, int c = 0);
bool tell(int msg, int a = 0, int b = 0, int c = 0);  // to the world shown; false: none
// The actors' names asked of the server by the game's own request (the packet 0x0094); false: no world shown, or this
// build has the request elsewhere (told once)
bool askNames(const std::vector<uint32_t>& ids);

}  // namespace uagfx::win::gamemode
