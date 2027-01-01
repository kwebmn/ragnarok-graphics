#include "core/shield_look.hpp"

namespace uagfx::shieldlook {

int like(int item) {
    switch (item) {
        case 2112:  // Novice Guard
        case 2146:  // Silver Guard
        case 2149:  // Upg Guard
        case 2154:  // Toy Shield
            return Guard;
        case 2113:  // Novice Shield - the round ones
        case 2114:  // Stone Buckler
        case 2123:  // Orleans's Plate
        case 2126:  // Old Shield
        case 2135:  // Shadow Guard
        case 2136:  // Cracked Buckler
        case 2147:  // Round Buckler
        case 2148:  // Rosa Shield
        case 2150:  // Upg Buckler
            return Buckler;
        case 2115:  // Valkyrja's Shield - a long one in a frame
        case 2116:  // Angelic Guard
        case 2124:  // Thorny Shield
        case 2125:  // Strong Shield
        case 2133:  // Tournament Shield
        case 2134:  // Shield of Naga
        case 2137:  // Neo Valkyrja's Shield
        case 2138:  // Bradium Shield
        case 2145:  // Time Keeper Shield
        case 2151:  // Upg Shield
        case 2153:  // Imperial Guard
            return Shield;
        case 2122:  // Platinum Shield - a long one of bare steel
        case 2127:  // Sakray Test Shield: Sacred Mission's picture
        case 2128:  // Sacred Mission with a slot, as the game shows the one without
        case 2130:  // Cross Shield
        case 2132:  // Shell of Resistance: Holy Guard's picture
        case 2140:  // Energy Rune Guard
        case 2152:  // Anti-Demon Shield: Cross Shield's picture
            return Mirror;
        default: return None;
    }
}

const char* name(int look) {
    switch (look) {
        case Guard: return "the Guard";
        case Buckler: return "the Buckler";
        case Shield: return "the Shield";
        case Mirror: return "the Mirror Shield";
        default: return "nothing";
    }
}

}  // namespace uagfx::shieldlook
