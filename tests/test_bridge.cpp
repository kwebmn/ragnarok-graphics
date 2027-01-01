#include <algorithm>
#include <cstring>
#include <vector>

#include "core/bridge_outbox.hpp"
#include "core/bridge_protocol.hpp"
#include "core/bridge_ring.hpp"
#include "core/bridge_wire.hpp"
#include "core/config.hpp"
#include "core/d3d7.hpp"
#include "core/seasons.hpp"
#include "core/settings/schema.hpp"
#include "test.hpp"

using namespace uagfx;
using namespace uagfx::bridge;

namespace {

FrameRecord sampleRecord() {
    FrameRecord r;
    r.clear(ClearCmd{3, 0xFF102030, 0.5f, Rect{1, 2, 30, 40}});
    r.viewport(ViewportCmd{Rect{0, 0, 640, 480}, 0.25f, 0.75f});
    DrawSetup s;
    s.zEnable = true;
    s.blend = true;
    s.srcBlend = d3d7::BLEND_SRCALPHA;
    s.fogColor = 0x00ABCDEF;
    s.stage[1].borderColor = 0x80112233;
    s.ui = true;
    DrawCmd d;
    d.state = r.addState(s);
    d.texture[0] = 0x40000001;
    d.keyed[1] = true;
    d.effect = 2;        // 0.28: the game's effect the draw is of
    d.effectSeed = 201;
    d.effectId = 33;  // 2.7.21: the game's own effect number (Ruwach's)
    d.primitive = d3d7::PT_TRIANGLESTRIP;
    d.fvf = d3d7::FVF_TL2;
    d.twin = 7;
    d.twinTile[0] = -3;
    d.twinTile[1] = 9;
    d.twinScale = 2.625;
    std::vector<uint8_t> vertices(3 * FrameRecord::stride(d3d7::FVF_TL2));
    for (size_t i = 0; i < vertices.size(); ++i) vertices[i] = uint8_t(i * 7);
    const uint16_t indices[3] = {2, 0, 1};
    r.draw(d, vertices.data(), 3, indices, 3);
    const uint32_t pixels[6] = {1, 2, 3, 4, 5, 6};
    r.upload(0x40000002, 1, Rect{4, 4, 7, 6}, pixels, {}, PixelFormat::A4R4G4B4);  // 2.5.18: full colours
    r.writeTarget(Rect{0, 0, 2, 1}, pixels + 4);
    // 0.13: cells; 2.5.23: the second a dyed frame's, its own colours along
    r.upload(0x40000003, 0, Rect{0, 0, 3, 2}, pixels, {{Rect{0, 0, 1, 1}, 1}, {Rect{2, 0, 3, 2}, 4, 0, 3}},
             PixelFormat::Unknown, {{}, {7, 8}});
    return r;
}

std::vector<uint8_t> bytesOf(const FrameRecord& r) {
    std::vector<uint8_t> out;
    WireWriter w(out);
    writeRecord(w, r);
    return out;
}

}  // namespace

TEST(bridge_a_record_crosses_field_by_field) {
    // Part 3: the 64-bit renderer gets exactly what the driver recorded.
    const FrameRecord a = sampleRecord();
    const std::vector<uint8_t> bytes = bytesOf(a);
    FrameRecord b;
    WireReader rd(bytes.data(), bytes.size());
    CHECK(readRecord(rd, b));
    CHECK_EQ(rd.left(), size_t(0));
    CHECK(bytesOf(b) == bytes);  // every part, written again, gives the same bytes
    CHECK_EQ(b.draws().size(), size_t(1));
    const DrawCmd& d = b.draws()[0];
    CHECK_EQ(d.twinScale, 2.625);
    CHECK_EQ(d.twinTile[0], -3);
    CHECK(d.keyed[1] && !d.keyed[0]);
    CHECK_EQ(int(d.effect), 2);
    CHECK_EQ(int(d.effectSeed), 201);
    CHECK_EQ(int(d.effectId), 33);
    CHECK(b.states()[0] == a.states()[0]);
    CHECK(b.vertexBytes() == a.vertexBytes());
    CHECK(b.indices() == a.indices());
    CHECK(b.pixels() == a.pixels());
    CHECK(b.uploads()[0].rect == (Rect{4, 4, 7, 6}));
    CHECK_EQ(b.uploads()[0].slotCount, 0u);
    CHECK_EQ(int(b.uploads()[0].fullFrom), int(PixelFormat::A4R4G4B4));
    CHECK_EQ(int(b.uploads()[1].fullFrom), 0);
    CHECK_EQ(b.uploads()[1].firstSlot, 0u);
    CHECK_EQ(b.uploads()[1].slotCount, 2u);
    CHECK(b.slots() == a.slots());
    CHECK(b.slots()[1].rect == (Rect{2, 0, 3, 2}));
    CHECK_EQ(b.slots()[1].source, 4);  // 0.16: what sprite the frame is of
    CHECK_EQ(int(b.slots()[1].gait), 3);  // 3.0.25-beta.42: its monster's way of going
    CHECK_EQ(int(b.slots()[0].gait), 0);
    CHECK_EQ(b.slots()[0].own, 0u);
    CHECK(b.slots()[1].own != 0);  // 2.5.23
    CHECK_EQ(b.pixels()[b.slots()[1].own - 1], 7u);
    CHECK_EQ(b.pixels()[b.slots()[1].own], 8u);
}

namespace {

// A frame of many draws of both vertex kinds, with and without indices, its states, uploads, cells and target writes
FrameRecord busyRecord() {
    FrameRecord r = sampleRecord();
    for (int k = 0; k < 40; ++k) {
        DrawSetup s;
        s.zEnable = k % 2 == 0;
        s.zWrite = k % 3 == 0;
        s.srcBlend = uint8_t(k % 13);
        s.fogColor = 0x01020304u * uint32_t(k + 1);
        s.stage[0].colorOp = uint8_t(k % 7);
        DrawCmd d;
        d.state = r.addState(s);
        d.texture[0] = 0x40000000u + uint32_t(k);
        d.texture[1] = k % 4 == 0 ? 0x40001000u + uint32_t(k) : 0;
        d.keyed[0] = k % 5 == 0;
        d.keyed[1] = k % 6 == 0;
        d.effect = uint8_t(k % 9);
        d.effectSeed = uint8_t(k * 37);
        d.effectId = uint16_t(k * 1000 + 7);
        d.primitive = k % 2 ? d3d7::PT_TRIANGLELIST : d3d7::PT_TRIANGLESTRIP;
        d.fvf = k % 3 ? d3d7::FVF_TL1 : d3d7::FVF_TL2;
        d.twin = uint32_t(k % 4);
        d.twinTile[0] = -k;
        d.twinTile[1] = k * 3;
        d.twinScale = 1.0 + k * 0.125;
        const uint32_t n = uint32_t(3 + k % 5);
        std::vector<uint8_t> vertices(n * FrameRecord::stride(d.fvf));
        for (size_t i = 0; i < vertices.size(); ++i) vertices[i] = uint8_t(i * 13 + k);
        const uint16_t indices[6] = {0, 1, 2, 2, 1, 0};
        r.draw(d, vertices.data(), n, k % 4 == 1 ? nullptr : indices, 6);
        if (k % 10 == 0)
            r.clear(ClearCmd{uint32_t(k), 0xFF000000u + uint32_t(k), 0.25f * float(k), Rect{k, 0, k + 5, 5}});
    }
    return r;
}

uint64_t fnv(const std::vector<uint8_t>& b) {
    uint64_t h = 0xcbf29ce484222325ull;
    for (uint8_t c : b) h = (h ^ c) * 0x100000001b3ull;
    return h;
}

}  // namespace

// 3.0.6-beta.3 (R-ZSDWYU: WireWriter::bytes the driver's busiest place in a FirePro laptop's game thread - eighteen
// calls a draw): the record written by kinds at once is the same bytes as written field by field before
TEST(bridge_a_busy_record_writes_the_same_bytes_as_before) {
    const std::vector<uint8_t> bytes = bytesOf(busyRecord());
    // as written field by field (3.0.6-beta.2: 12655 bytes); 3.0.18-beta.178: a byte more a draw (sharpCopy) and an
    // upload (own); 3.0.20-beta.68: four more a draw (sharpArt) - 41 draws; 3.0.20-beta.78: a byte more (overAll)
    CHECK_EQ(bytes.size(), size_t(12905));  // 3.0.25-beta.42: each cell's gait
    CHECK_EQ(fnv(bytes), uint64_t(0xfc90d9fc51447fa3ull));

    FrameRecord back;
    WireReader rd(bytes.data(), bytes.size());
    CHECK(readRecord(rd, back) && rd.left() == 0);
    CHECK(bytesOf(back) == bytes);
    CHECK_EQ(back.draws().size(), size_t(41));
    CHECK_EQ(back.draws()[40].twinScale, 1.0 + 39 * 0.125);
    CHECK_EQ(int(back.draws()[40].effectId), 39 * 1000 + 7);
    CHECK_EQ(back.draws()[2].indexCount, 0u);  // k 1: no indices
}

// 3.0.20-beta.78 (R-SCCWB2, R-HZD6EP: no damage numbers in the 3D view): a draw of a sprite the game keeps over
// everything (core view3d::overAll) reaches the renderer told so - [view3d] near_fade leaves it whole
TEST(bridge_a_draw_kept_over_everything_crosses) {
    FrameRecord a;
    DrawSetup s;
    DrawCmd d;
    d.state = a.addState(s);
    d.primitive = d3d7::PT_TRIANGLESTRIP;
    d.fvf = d3d7::FVF_TL1;
    const std::vector<uint8_t> vertices(4 * FrameRecord::stride(d3d7::FVF_TL1), 1);
    a.draw(d, vertices.data(), 4, nullptr, 0);
    d.overAll = true;
    a.draw(d, vertices.data(), 4, nullptr, 0);
    const std::vector<uint8_t> bytes = bytesOf(a);
    FrameRecord b;
    WireReader rd(bytes.data(), bytes.size());
    CHECK(readRecord(rd, b) && rd.left() == 0);
    CHECK_EQ(b.draws().size(), size_t(2));
    CHECK(!b.draws()[0].overAll && b.draws()[1].overAll);
    CHECK(!b.draws()[1].sharpCopy && b.draws()[1].sharpArt == 0);  // its neighbours as they were
}

TEST(bridge_a_cells_own_colours_past_the_pixels_are_refused) {
    // 2.5.23: the cell's own colours must lie within the record's pixels
    FrameRecord a;
    const uint32_t pixels[2] = {1, 2};
    a.upload(1, 0, Rect{0, 0, 2, 1}, pixels, {{Rect{0, 0, 2, 1}, 1}}, PixelFormat::Unknown, {{3, 4}});
    CHECK_EQ(a.slots()[0].own, 3u);  // after the upload's two pixels
    std::vector<uint8_t> bytes = bytesOf(a);
    FrameRecord b;
    WireReader ok(bytes.data(), bytes.size());
    CHECK(readRecord(ok, b));
    // the cell as it crosses: its rectangle, its source, its own colours' place - moved past the pixels
    const uint8_t cell[21] = {0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 1, 0, 0, 0, 1, 3, 0, 0, 0};
    const auto at = std::search(bytes.begin(), bytes.end(), cell, cell + 21);
    CHECK(at != bytes.end());
    if (at == bytes.end()) return;
    *(at + 17) = 4;  // 3 -> 4: its second texel past the end
    WireReader rd(bytes.data(), bytes.size());
    CHECK(!readRecord(rd, b));
}

TEST(bridge_a_damaged_record_is_refused) {
    const std::vector<uint8_t> bytes = bytesOf(sampleRecord());
    FrameRecord r;
    for (size_t cut : {size_t(0), size_t(3), bytes.size() / 2, bytes.size() - 1}) {
        WireReader rd(bytes.data(), cut);
        CHECK(!readRecord(rd, r));
        CHECK(r.empty());
    }
    std::vector<uint8_t> bad = bytes;
    bad[4 + 0] = 9;  // the first command's type: past WriteTarget
    WireReader rd(bad.data(), bad.size());
    CHECK(!readRecord(rd, r));
    bad = bytes;
    bad[5] = 200;  // the first command's index: no such clear
    WireReader rd2(bad.data(), bad.size());
    CHECK(!readRecord(rd2, r));
}

TEST(bridge_chunks_make_the_message_again) {
    Assembler a;
    const uint8_t part1[3] = {1, 2, 3};
    const uint8_t part2[2] = {4, 5};
    CHECK(a.feed(ChunkHeader{9, 3, 5, 0}, part1));
    CHECK(!a.complete());
    CHECK(a.feed(ChunkHeader{9, 2, 5, 3}, part2));
    CHECK(a.complete());
    CHECK_EQ(a.size(), uint32_t(5));
    CHECK(std::memcmp(a.data(), "\x01\x02\x03\x04\x05", 5) == 0);
    CHECK(!a.feed(ChunkHeader{9, 2, 5, 4}, part2));  // not where the last one ended
    CHECK(!a.complete());
}

TEST(bridge_carries_set_studio) {
    // 2.3, uaRO Studio's keys in the game: the X-ray, a pick at the cursor, A/B of the picked texture
    std::vector<uint8_t> buf;
    WireWriter w(buf);
    writeStudioKeys(w, StudioKeys{5, 640, -3});
    WireReader r(buf.data(), buf.size());
    StudioKeys k;
    CHECK(readStudioKeys(r, k) && k.flags == 5 && k.x == 640 && k.y == -3);
    WireReader cut(buf.data(), 4);
    CHECK(!readStudioKeys(cut, k));
}

// 3.0.19-beta.28 (R-G6GF3A): a block of a frame's size appended whole - by insert, no zeros first - between fields
TEST(bridge_a_big_block_appended_whole) {
    std::vector<uint8_t> out = {1, 2};
    WireWriter w(out);
    std::vector<uint8_t> big(100000);
    for (size_t i = 0; i < big.size(); ++i) big[i] = uint8_t(i * 13 + 5);
    w.bytes(big.data(), big.size());
    w.u32(7);
    CHECK_EQ(out.size(), size_t(2 + 100000 + 4));
    CHECK(out[0] == 1 && out[1] == 2);
    CHECK(std::equal(big.begin(), big.end(), out.begin() + 2));
    CHECK(out[100002] == 7 && out[100003] == 0);
}

// 3.0.19-beta.29 (R-63EH75: in the 3D view the game's thread copied a frame's megabytes into a message, then the
// message into the shared ring - its copies 14 %): the record put straight into room of its size, the same bytes
TEST(bridge_a_record_put_in_place_is_the_same_bytes) {
    const FrameRecord busy = busyRecord();
    CHECK_EQ(recordBytes(busy), size_t(12905));  // 3.0.25-beta.42: a byte more a cell (its gait), two cells
    std::vector<uint8_t> room(recordBytes(busy));
    CHECK(putRecord(room.data(), busy) == room.data() + room.size());
    CHECK_EQ(fnv(room), uint64_t(0xfc90d9fc51447fa3ull));  // as written field by field (above)
    const FrameRecord kinds[2] = {FrameRecord{}, sampleRecord()};
    for (const FrameRecord& r : kinds) {
        std::vector<uint8_t> in(recordBytes(r));
        CHECK(putRecord(in.data(), r) == in.data() + in.size());
        CHECK(in == bytesOf(r));
    }
}

// The interface's draws known again in a record read from its bytes (Command::ui, as the driver's record has them)
TEST(bridge_a_record_read_back_knows_its_interface) {
    const FrameRecord busy = busyRecord();
    const std::vector<uint8_t> bytes = bytesOf(busy);
    FrameRecord back;
    WireReader rd(bytes.data(), bytes.size());
    CHECK(readRecord(rd, back));
    CHECK_EQ(back.firstInterface(), busy.firstInterface());
    CHECK_EQ(back.firstInterface(), size_t(2));  // sampleRecord's draw after its clear and viewport
    CHECK(back.commands()[2].ui && !back.commands()[3].ui);
}

// 3.0.27-beta.44: the photo mode's record - the interface out but for its place, a draw of no corners - crosses whole
TEST(bridge_the_photo_modes_record_keeps_the_interfaces_place) {
    FrameRecord photo = busyRecord();
    const size_t place = photo.firstInterface();
    CHECK(photo.dropInterface() > 0);
    CHECK_EQ(photo.firstInterface(), place);
    const std::vector<uint8_t> bytes = bytesOf(photo);
    FrameRecord back;
    WireReader rd(bytes.data(), bytes.size());
    CHECK(readRecord(rd, back));
    CHECK_EQ(back.firstInterface(), place);
    CHECK_EQ(back.interfaceDraw(1), back.commands().size());  // the only one
    CHECK_EQ(back.draws()[back.commands()[place].index].vertexCount, 0u);
}

namespace {

// A ring over plain memory as the shared block lays it out: 256 bytes of chunks, at most 112 bytes a chunk
struct TestRing {
    alignas(16) uint8_t area[sizeof(RingHeader) + 256] = {};
    Ring ring{area, sizeof area};
    TestRing() { ring.init(); }
};

}  // namespace

// 3.0.19-beta.29 (R-63EH75): room for a chunk filled in place - seen by the reader once committed, as tryWrite's
TEST(bridge_ring_reserved_room_is_seen_once_committed) {
    TestRing t;
    CHECK_EQ(t.ring.maxChunk(), 112u);
    uint8_t* room = t.ring.reserve(7, 20, 0, 20);
    CHECK(room != nullptr);
    if (!room) return;
    for (int i = 0; i < 20; ++i) room[i] = uint8_t(i + 1);
    ChunkHeader h{};
    const uint8_t* data = nullptr;
    CHECK(!t.ring.peek(h, data));  // not before the commit
    t.ring.commit();
    CHECK(t.ring.peek(h, data));
    CHECK(h.type == 7 && h.size == 20 && h.total == 20 && h.offset == 0);
    CHECK(data == room && data[0] == 1 && data[19] == 20);
    t.ring.consume();
    CHECK(!t.ring.peek(h, data));
    CHECK(t.ring.reserve(7, 113, 0, 113) == nullptr);  // past maxChunk
}

TEST(bridge_ring_reserved_room_goes_to_the_start_past_the_end) {
    TestRing t;
    const uint8_t a[100] = {};
    CHECK(t.ring.tryWrite(1, 100, 0, a, 100));  // 16 + 100 -> 128 bytes: 0-127
    CHECK(t.ring.tryWrite(2, 80, 0, a, 80));    // 96 bytes: 128-223, 32 left at the end
    ChunkHeader h{};
    const uint8_t* data = nullptr;
    CHECK(t.ring.peek(h, data) && h.type == 1);
    t.ring.consume();  // 0-127 free again
    uint8_t* room = t.ring.reserve(3, 60, 0, 60);  // 80 bytes: not in the 32 at the end - at the start, past padding
    CHECK(room == t.area + sizeof(RingHeader) + sizeof(ChunkHeader));
    if (!room) return;
    std::memset(room, 0xAB, 60);
    t.ring.commit();
    CHECK(t.ring.peek(h, data) && h.type == 2);
    t.ring.consume();
    CHECK(t.ring.peek(h, data) && h.type == 3 && h.size == 60);  // the padding passed over
    CHECK(data == room && data[0] == 0xAB && data[59] == 0xAB);
}

TEST(bridge_ring_reserve_refuses_without_room) {
    TestRing t;
    const uint8_t a[112] = {};
    CHECK(t.ring.tryWrite(1, 112, 0, a, 112));
    CHECK(t.ring.tryWrite(2, 112, 0, a, 112));  // full: 2 x 128
    CHECK(t.ring.reserve(3, 1, 0, 1) == nullptr);
    ChunkHeader h{};
    const uint8_t* data = nullptr;
    CHECK(t.ring.peek(h, data) && h.type == 1 && h.size == 112);  // what was there untouched
    t.ring.consume();
    CHECK(t.ring.reserve(3, 1, 0, 1) != nullptr);  // room again
}

// 3.0.27-beta.50 (the bridge's one room for every message: 3.0.27-beta.48's log of 22.12 - a model's 18582 bytes, the
// first sixteen of them a texture's): a message begun while another waits for room in the ring writes into a room of
// its own
TEST(bridge_a_message_begun_while_another_waits_keeps_out_of_its_bytes) {
    Outbox box;
    std::vector<uint8_t>& model = box.open();
    for (int i = 0; i < 300; ++i) model.push_back(uint8_t(i));
    const uint8_t* const place = model.data();
    {
        std::vector<uint8_t>& texture = box.open();
        CHECK(texture.empty());
        WireWriter w(texture);
        for (uint32_t v : {0x40000107u, 64u, 64u, 1u}) w.u32(v);
        CHECK_EQ(box.depth(), size_t(2));
        box.close();
    }
    CHECK_EQ(box.depth(), size_t(1));
    CHECK_EQ(model.size(), size_t(300));
    CHECK(model.data() == place);  // the ring copies from the place it was given
    bool whole = true;
    for (int i = 0; i < 300; ++i) whole = whole && model[size_t(i)] == uint8_t(i);
    CHECK(whole);
    box.close();
}

TEST(bridge_a_messages_room_is_emptied_and_keeps_its_memory) {
    Outbox box;
    box.open().resize(100000);
    box.close();
    std::vector<uint8_t>& next = box.open();
    CHECK(next.empty());
    CHECK(next.capacity() >= 100000);
    // many deep: the first one's room stands where it stood
    std::vector<uint8_t>* deeper = nullptr;
    for (int i = 0; i < 40; ++i) deeper = &box.open();
    next.push_back(7);
    deeper->push_back(9);
    CHECK_EQ(next.size(), size_t(1));
    CHECK_EQ(int(next[0]), 7);
    for (int i = 0; i < 41; ++i) box.close();
    CHECK_EQ(box.depth(), size_t(0));
    box.close();  // one too many: nothing
    CHECK_EQ(box.depth(), size_t(0));
}

// ... and a texture with another message's numbers (a model's: its map's serial wide, as many pictures high, a
// texture's id its levels) never comes to the card: six renderers died in such a texture's making (R-U5PP9T, R-EGT98G,
// R-JW5W4N, R-9KGWXS, R-QYF9Z9, R-5CCAWA)
TEST(bridge_a_texture_no_card_makes_is_refused) {
    CHECK(textureMakes(64, 64, 1));
    CHECK(textureMakes(1, 1, 1));
    CHECK(textureMakes(256, 256, 9));
    CHECK(textureMakes(256, 32, 9));      // down to 1x1 by the longer side
    CHECK(textureMakes(16384, 16384, 15));
    CHECK(!textureMakes(256, 256, 10));   // a level past 1x1
    CHECK(!textureMakes(3, 7, 0x40000107));
    CHECK(!textureMakes(0, 64, 1));
    CHECK(!textureMakes(64, -1, 1));
    CHECK(!textureMakes(955, 19785, 1));
    CHECK(!textureMakes(64, 64, 0));
}

// 3.0.25-beta.3 (the trodden paths): the map's warps' cells cross to the renderer, which reads the map's .gat itself
TEST(bridge_map_warps_cross) {
    std::vector<uint8_t> bytes;
    WireWriter w(bytes);
    writeMapWarps(w, "prt_fild08", {{16, 187}, {170, 378}, {371, 212}});
    WireReader rd(bytes.data(), bytes.size());
    std::string map;
    std::vector<std::pair<int, int>> warps;
    CHECK(readMapWarps(rd, map, warps));
    CHECK(map == "prt_fild08");
    CHECK(warps.size() == 3 && warps[1].first == 170 && warps[1].second == 378);
    std::vector<std::pair<int, int>> many(300, {5, 5});  // a broken count: at most kMostWarps read
    bytes.clear();
    writeMapWarps(w, "x", many);
    WireReader rd2(bytes.data(), bytes.size());
    CHECK(readMapWarps(rd2, map, warps) && warps.size() == size_t(kMostWarps));
}

// 3.0.24-beta.96 (the desktop check 30.11: [view3d] world_bend, haze, ease_seams, far_maps, world_sea and airships did
// nothing under Direct3D 12 - the effects' message to the 64-bit renderer stopped at near_maps, .62; the soft skills
// too): every switch and number of the effects the settings' schema binds crosses, each with a value not its default
TEST(bridge_every_effect_setting_crosses) {
    EffectSettings e;
    int other = 0;
    for (const settings::IniSetting* s : settings::effectKeys()) {
        const int was = s->field.value(e);  // a choice: a place in its list
        const bool choice = !s->tokens.empty() && s->min == s->max;
        s->field.set(e, choice ? (was + 1) % int(s->tokens.size()) : was == s->max ? s->min : s->max);
        other += s->field.value(e) != was ? 1 : 0;
    }
    CHECK_EQ(other, int(settings::effectKeys().size()));
    // 3.0.25-beta.9 (the desktop check 9.12: no garlands under Direct3D 12 with «Holiday» → «Always»): the choices
    // the 64-bit renderer goes by cross too
    e.holiday = 1;
    e.season = 4;
    e.weatherKind = 3;
    e.seasonRoadSnow = 2;  // 3.0.25-beta.37 (the .36 check 11.12: «sunk» and «banks» never told under Direct3D 12)
    e.seasonSnowTone = seasons::kToneWarm;  // 3.0.29-beta.65
    e.sleighShift = 123456;  // 3.0.25-beta.48: Ctrl+Shift+S's shift of the sleigh's clock
    std::vector<uint8_t> bytes;
    WireWriter w(bytes);
    writeEffects(w, e);
    WireReader rd(bytes.data(), bytes.size());
    EffectSettings got;
    CHECK(readEffects(rd, got));
    CHECK(got.holiday == 1 && got.season == 4 && got.weatherKind == 3);
    CHECK(got.seasonRoadSnow == 2);
    CHECK(got.seasonSnowTone == seasons::kToneWarm);
    CHECK(got.sleighShift == 123456);
    EffectSettings called = got;  // a press of the key alone is a change to send
    called.sleighShift += 1000;
    CHECK(!(called == got));
    for (const settings::IniSetting* s : settings::effectKeys()) {
        if (s->field.value(got) == s->field.value(e)) continue;
        std::printf("    not across: %s\n", settings::sectionKey(*s).c_str());
        CHECK_EQ(s->field.value(got), s->field.value(e));
    }
    CHECK(settings::effectKeys().size() > 280);
    CHECK(got.held == e.held && got.seasonFade == e.seasonFade);
    // an older driver's shorter message: what it sent read, the rest as it was
    std::vector<uint8_t> shorter(bytes.begin(), bytes.begin() + 40);
    WireReader cut(shorter.data(), shorter.size());
    EffectSettings old;
    CHECK(!readEffects(cut, old) || old.glow == e.glow);
}

// 3.0.29-beta.44 (the audit, task 19): the bridge's two sides know each other by the build's words, not by a number
// raised by hand
TEST(bridge_another_build_has_another_number) {
    static_assert(bridge::buildNumber("") == 2166136261u, "FNV-1a's start");
    CHECK(bridge::buildNumber("3.0.29-beta.44") == bridge::buildNumber("3.0.29-beta.44"));
    CHECK(bridge::buildNumber("3.0.29-beta.44") != bridge::buildNumber("3.0.29-beta.45"));
    CHECK(bridge::buildNumber("3.0.29") != bridge::buildNumber("3.0.29-beta.44"));
}
