#include "core/pet_card.hpp"

namespace uagfx::petcard {

int hungerState(int hunger) {
    return hunger <= 10 ? 0 : hunger <= 25 ? 1 : hunger <= 75 ? 2 : hunger <= 90 ? 3 : 4;
}

int intimacyState(int intimacy) {
    return intimacy <= 100 ? 0 : intimacy <= 250 ? 1 : intimacy <= 750 ? 2 : intimacy <= 900 ? 3 : 4;
}

int gameChoice(Command c) { return int(c); }

bool allowed(const Info& i, Command c) { return c != Command::Unequip || i.accessory; }

}  // namespace uagfx::petcard
