#include "core/item_packets.hpp"
#include "core/item_state.hpp"

#include "test.hpp"

using namespace uagfx;
namespace is = uagfx::itemstate;

namespace {
using Bytes = std::vector<uint8_t>;
void w16(Bytes& b, size_t at, uint16_t v) { b[at] = uint8_t(v), b[at + 1] = uint8_t(v >> 8); }
void w32(Bytes& b, size_t at, uint32_t v) {
    for (int i = 0; i < 4; ++i) b[at + size_t(i)] = uint8_t(v >> (8 * i));
}
// 0x01f0 / 0x01ee: stackables, 18 bytes each from 4 - index, id, type, identified, amount, equip, cards
Bytes stackList(uint16_t cmd, const std::vector<std::pair<uint16_t, uint16_t>>& indexAmount, uint16_t id = 501) {
    Bytes b(4 + indexAmount.size() * 18, 0);
    w16(b, 0, cmd);
    w16(b, 2, uint16_t(b.size()));
    for (size_t k = 0; k < indexAmount.size(); ++k) {
        const size_t at = 4 + k * 18;
        w16(b, at, indexAmount[k].first);
        w16(b, at + 2, id);
        b[at + 5] = 1;
        w16(b, at + 6, indexAmount[k].second);
        w16(b, at + 10, 4001);  // a card
    }
    return b;
}
// 0x00a6 / 0x00a4: equipment, 20 each - index, id, type, identified, location, equipped, attribute, refine, cards
Bytes equipList(uint16_t cmd, uint16_t index, uint16_t id, uint8_t refine) {
    Bytes b(24, 0);
    w16(b, 0, cmd);
    w16(b, 2, 24);
    w16(b, 4, index);
    w16(b, 6, id);
    b[9] = 1;
    w16(b, 10, 2);
    b[15] = refine;
    return b;
}
Bytes added(uint16_t index, uint32_t amount, uint16_t id) {  // 0x00f4
    Bytes b(21, 0);
    w16(b, 0, 0x00f4);
    w16(b, 2, index);
    w32(b, 4, amount);
    w16(b, 8, id);
    b[10] = 1;
    return b;
}
Bytes removed(uint16_t index, uint32_t amount) {  // 0x00f6
    Bytes b(8, 0);
    w16(b, 0, 0x00f6);
    w16(b, 2, index);
    w32(b, 4, amount);
    return b;
}
}  // namespace

// 3.0.24-beta.4 (stage 1 «Склад»): the storage as the server tells it - its lists (stackables and equipment), its count
TEST(item_state_storage_list_and_count) {
    is::State s;
    s.feed(stackList(0x01f0, {{1, 30}, {2, 5}}).data(), 4 + 2 * 18);
    const Bytes eq = equipList(0x00a6, 3, 2101, 7);
    s.feed(eq.data(), eq.size());
    Bytes count(6, 0);
    w16(count, 0, 0x00f2), w16(count, 2, 3), w16(count, 4, 600);
    s.feed(count.data(), count.size());
    CHECK_EQ(s.storage().size(), size_t(3));
    CHECK(s.storageOpen());
    CHECK_EQ(s.storageMost(), 600);
    const is::Item* sword = s.find(is::Where::Storage, 3);
    CHECK(sword && sword->id == 2101 && sword->refine == 7 && sword->amount == 1u);
    const is::Item* first = s.find(is::Where::Storage, 1);
    CHECK(first && first->amount == 30u && first->cards[0] == 4001);
}

// a thing in, the same once more (its amount grows), out to none (gone); the storage closed
TEST(item_state_storage_add_remove_close) {
    is::State s;
    Bytes b = added(4, 5, 501);
    auto c = s.feed(b.data(), b.size());
    CHECK(c && c->where == is::Where::Storage && c->index == 4 && c->delta == 5);
    s.feed(b.data(), b.size());
    CHECK(s.find(is::Where::Storage, 4) && s.find(is::Where::Storage, 4)->amount == 10u);
    b = removed(4, 10);
    c = s.feed(b.data(), b.size());
    CHECK(c && c->delta == -10);
    CHECK(s.find(is::Where::Storage, 4) == nullptr);
    const Bytes close{0xf8, 0x00};
    c = s.feed(close.data(), close.size());
    CHECK(!s.storageOpen() && c && c->closed);
}

// the bag: a thing taken (0x00a0, its result 0), a refusal (result not 0) changes nothing, out (0x00af), used (0x01c8)
TEST(item_state_bag_add_and_delete) {
    is::State s;
    Bytes a(23, 0);
    w16(a, 0, 0x00a0), w16(a, 2, 7), w16(a, 4, 3), w16(a, 6, 512), a[8] = 1;
    s.feed(a.data(), a.size());
    CHECK(s.find(is::Where::Bag, 7) && s.find(is::Where::Bag, 7)->amount == 3u);
    a[22] = 2;  // «too heavy»
    CHECK(!s.feed(a.data(), a.size()));
    CHECK_EQ(s.find(is::Where::Bag, 7)->amount, 3u);
    Bytes d(6, 0);
    w16(d, 0, 0x00af), w16(d, 2, 7), w16(d, 4, 1);
    const auto c = s.feed(d.data(), d.size());
    CHECK(c && c->where == is::Where::Bag && c->delta == -1);
    Bytes u(13, 0);
    w16(u, 0, 0x01c8), w16(u, 2, 7), w16(u, 4, 512), w16(u, 10, 0), u[12] = 1;
    s.feed(u.data(), u.size());
    CHECK(s.find(is::Where::Bag, 7) == nullptr);  // none left
}

// a list of hundreds is read whole (the packet's own length, not a cut)
TEST(item_state_long_list_not_cut) {
    std::vector<std::pair<uint16_t, uint16_t>> many;
    for (uint16_t i = 1; i <= 300; ++i) many.push_back({i, 1});
    const Bytes b = stackList(0x01f0, many);
    CHECK_EQ(b.size(), size_t(5404));
    is::State s;
    s.feed(b.data(), b.size());
    CHECK_EQ(s.storage().size(), size_t(300));
    // a short or broken packet changes nothing
    s.feed(b.data(), 10);
    CHECK_EQ(s.storage().size(), size_t(300));
}

// 3.0.24-beta.8 (stage 2 «Візок»): the cart - its lists (0x01ef, 0x0122), a thing in (0x0124) and out (0x0125), its
// count (0x0121), emptied (0x012b)
TEST(item_state_the_cart) {
    is::State s;
    const Bytes list = stackList(0x01ef, {{2, 40}, {3, 1}});
    s.feed(list.data(), list.size());
    CHECK_EQ(s.cart().size(), size_t(2));
    Bytes in = added(4, 7, 909);
    in[0] = 0x24, in[1] = 0x01;
    auto c = s.feed(in.data(), in.size());
    CHECK(c && c->where == is::Where::Cart && c->index == 4 && c->delta == 7);
    Bytes out = removed(2, 15);
    out[0] = 0x25, out[1] = 0x01;
    c = s.feed(out.data(), out.size());
    CHECK(c && c->where == is::Where::Cart && c->delta == -15);
    CHECK(s.find(is::Where::Cart, 2) && s.find(is::Where::Cart, 2)->amount == 25u);
    Bytes info(14, 0);
    w16(info, 0, 0x0121), w16(info, 2, 3), w16(info, 4, 100), w32(info, 6, 1500), w32(info, 10, 8000);
    s.feed(info.data(), info.size());
    CHECK_EQ(s.cartMost(), 100);
    CHECK_EQ(s.cartWeight(), 1500);
    const Bytes clear{0x2b, 0x01};
    c = s.feed(clear.data(), clear.size());
    CHECK(s.cart().empty() && c && c->where == is::Where::Cart && c->closed);
}

// 3.0.24-beta.20 (part 2 task 2): a thing used - 0x01c8 goes to everyone around (uAthena clif_useitemack, AREA):
// only our own account's changes our bag; 0x00a8 - not used; 0x00aa / 0x00ac - worn, taken off, or refused
TEST(item_state_use_answers_are_ours_alone) {
    is::State s;
    s.setSelf(2000123);
    s.feed(stackList(0x01ee, {{7, 10}}).data(), stackList(0x01ee, {{7, 10}}).size());
    Bytes used(13, 0);
    w16(used, 0, 0x01c8);
    w16(used, 2, 7);
    w16(used, 4, 501);
    w32(used, 6, 2000999);  // another's, nearby
    w16(used, 10, 3);
    used[12] = 1;
    CHECK(!s.feed(used.data(), used.size()).has_value());
    CHECK(s.find(is::Where::Bag, 7) && s.find(is::Where::Bag, 7)->amount == 10u);
    w32(used, 6, 2000123);  // ours: 9 left
    w16(used, 10, 9);
    const auto c = s.feed(used.data(), used.size());
    CHECK(c && c->index == 7 && c->delta == -1 && s.find(is::Where::Bag, 7)->amount == 9u);
    Bytes refused(7, 0);  // 0x00a8: not used
    w16(refused, 0, 0x00a8);
    w16(refused, 2, 7);
    const auto r = s.feed(refused.data(), refused.size());
    CHECK(r && r->index == 7 && r->delta == 0 && r->result == 1);
}

TEST(item_state_equip_answers) {
    is::State s;
    Bytes worn(7, 0);
    w16(worn, 0, 0x00aa);
    w16(worn, 2, 9);
    w16(worn, 4, 2);
    worn[6] = 1;
    auto c = s.feed(worn.data(), worn.size());
    CHECK(c && c->where == is::Where::Bag && c->index == 9 && c->delta == 0 && c->result == 0);
    worn[6] = 0;  // refused
    c = s.feed(worn.data(), worn.size());
    CHECK(c && c->result == 1);
    w16(worn, 0, 0x00ac);  // taken off
    worn[6] = 1;
    c = s.feed(worn.data(), worn.size());
    CHECK(c && c->index == 9 && c->result == 0);
}

// 3.0.29-beta.55 (two players' reports: arrows worn, and 2 s later «no answer»): the server says so by a packet of its
// own (uAthena clif_arrowequip), not by the gear's
TEST(item_state_arrows_worn) {
    is::State s;
    Bytes b(4, 0);
    w16(b, 0, 0x013c);
    w16(b, 2, 16);
    CHECK_EQ(itempackets::serverLength(0x013c), 4);
    const auto c = s.feed(b.data(), b.size());
    CHECK(c && c->where == is::Where::Bag && c->index == 16 && c->delta == 0 && c->result == 0);
    CHECK(!s.feed(b.data(), 3));  // cut short
}

// 3.0.24-beta.136 (the tester's guild storage, R-DZPF2T: clothes under «Витратне»): each list's thing keeps the
// server's kind (its byte +4) - the storage window's tab for a thing the game's own list does not give
TEST(item_state_lists_keep_the_kind) {
    is::State s;
    Bytes st = stackList(0x01f0, {{1, 30}});
    st[4 + 4] = 2;  // usable
    s.feed(st.data(), st.size());
    Bytes eq = equipList(0x00a6, 3, 2101, 0);
    eq[4 + 4] = 5;  // armour
    s.feed(eq.data(), eq.size());
    CHECK(s.storage().size() == 2);
    CHECK(s.storage()[0].type == 2);
    CHECK(s.storage()[1].type == 5);
    CHECK(s.storage()[1].places == 2);
}
