#pragma once
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace uagfx::stashbook {

// 3.0.11-beta.286 (the owner's feature 15): what each of the player's characters carries and keeps, as last seen -
// a bag and a cart by the character, the storage by the account (the server's is the account's) - kept in
// uaro-graphics\stash.txt, one line a place: «<kind> <owner> <id>:<count>,... [<who>]» (kind bag, cart, storage or
// guild; the owner a character's name, an account's or a guild's number, its spaces as %20). Searched from «Речі» and
// «Склад»: where else a thing with those words lies.
// 3.0.29-beta.53 (seen live 31.12): a guild's storage apart from the account's own, which it was noted as («Ще: Склад
// ×1284 · Склад ×1284», one's own forgotten); another account's storage by the character that opened it last (who)
enum class Kind : int { Bag, Cart, Storage, Guild };
struct Place {
    Kind kind = Kind::Bag;
    std::string owner;
    std::string who{};  // a storage's: the character that opened it last; no part of what the place is
    bool operator<(const Place& o) const { return kind != o.kind ? kind < o.kind : owner < o.owner; }
    bool operator==(const Place& o) const { return kind == o.kind && owner == o.owner; }
};
// The two come by the same packets, told apart by the most places of 0x00f2 alone: the server's an account's 1000, a
// guild's 2338 (uAthena's mmo.h MAX_STORAGE, MAX_GUILD_STORAGE); none: not told yet
std::optional<Kind> storageOf(int mostPlaces);

class Book {
public:
    // True: changed. A guild's storage: those of the accounts' that were this one (nine of ten things the same) go
    bool note(const Place& p, const std::map<int, int>& counts);
    std::string text() const;
    static Book parse(const std::string& text);
    // The places other than `here`s holding things `wanted` says yes to, each with their count, the most first
    std::vector<std::pair<Place, int>> find(const std::function<bool(int id)>& wanted,
                                             const std::vector<Place>& here) const;

private:
    struct Kept {
        std::string who;
        std::map<int, int> counts;
    };
    std::map<Place, Kept> places_;
};

struct Texts {
    std::string also, storage, cart;  // «Ще: {1}», «Склад», «візок»
    std::string guild{};              // «Склад гільдії»
    std::string other{};              // «інший акаунт»: a storage noted before it was asked who opened it
};
// «Ще: Склад ×12 · Анна ×3 · Анна, візок ×1 · Склад (Борис) ×7»: a bag by its character's name alone, a storage of
// none of `own` (the account and the guild played now) by who opened it; "" none
std::string line(const std::vector<std::pair<Place, int>>& found, const Texts& t, const std::vector<Place>& own = {},
                 size_t most = 4);

}  // namespace uagfx::stashbook
