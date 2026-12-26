#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "core/callers64.hpp"
#include "test.hpp"

using namespace uagfx;
using namespace uagfx::callers64;

namespace {

// A process's memory: a 64-bit image with a table of its functions at 0x4000 and their unwind infos
struct Fake {
    uint64_t base = 0x140000000ull;
    std::vector<uint8_t> bytes = std::vector<uint8_t>(0x8000);
    std::vector<uint32_t> table;
    uint32_t infos = 0x5000;
    int reads = 0;

    Fake() {
        bytes[0] = 'M', bytes[1] = 'Z';
        put32(60, 0x80);
        std::memcpy(&bytes[0x80], "PE\0\0", 4);
        bytes[0x98] = 0x0B, bytes[0x99] = 0x02;
    }
    void put32(uint32_t at, uint32_t v) { std::memcpy(&bytes[at], &v, 4); }
    // the unwind info of a function: its flags, the frame register with its offset (in sixteens), its codes
    uint32_t info(uint8_t flags, uint8_t frame, const std::vector<uint8_t>& codes,
                  const std::vector<uint32_t>& rest = {}) {
        const uint32_t at = infos;
        bytes[at] = uint8_t(1 | flags << 3), bytes[at + 1] = 0, bytes[at + 2] = uint8_t(codes.size() / 2);
        bytes[at + 3] = frame;
        std::copy(codes.begin(), codes.end(), bytes.begin() + at + 4);
        uint32_t end = at + 4 + uint32_t((codes.size() / 2 + 1) / 2 * 4);
        for (uint32_t v : rest) put32(end, v), end += 4;
        infos = end;
        return at;
    }
    void function(uint32_t begin, uint32_t end, uint32_t info) {
        for (uint32_t v : {begin, end, info}) table.push_back(v);
        for (size_t i = 0; i < table.size(); ++i) put32(uint32_t(0x4000 + i * 4), table[i]);
        put32(0x80 + 24 + 112 + 24, 0x4000), put32(0x80 + 24 + 112 + 28, uint32_t(table.size() * 4));
    }
    std::vector<stackscan::Module> images() const { return {{base, bytes.size(), "ours.exe"}}; }
    static bool read(void* self, uint64_t at, uint8_t* out, size_t size) {
        Fake& f = *static_cast<Fake*>(self);
        ++f.reads;
        if (at < f.base || at - f.base + size > f.bytes.size()) return false;
        std::memcpy(out, &f.bytes[at - f.base], size);
        return true;
    }
};

std::string told(const std::vector<Caller>& calls) {
    std::string s;
    char one[40];
    for (const Caller& c : calls) {
        std::snprintf(one, sizeof one, "%s%x+%x", s.empty() ? "" : " ", c.function, c.place - c.function);
        s += one;
    }
    return s;
}

constexpr uint64_t kTop = 0x10000;  // the stack's

}  // namespace

TEST(callers64_go_out_by_what_each_function_did_with_the_stack) {
    Fake f;
    // 0x1000: push rbx; sub rsp, 0x20
    f.function(0x1000, 0x1100, f.info(0, 0, {5, 0x32, 1, 0x30}));
    // 0x1100: push rdi; push rsi; sub rsp, 0x1000 (a large one by a word); 0x1200: the same by two words, 0x90000
    f.function(0x1100, 0x1200, f.info(0, 0, {9, 0x01, 0x00, 0x02, 2, 0x60, 1, 0x70}));
    f.function(0x1200, 0x1300, f.info(0, 0, {7, 0x11, 0x00, 0x00, 0x09, 0x00}));
    std::vector<uint64_t> stack(0x90000 / 8 + 0x400);
    size_t at = 0;
    const auto call = [&](size_t words, uint32_t from) { at += words, stack[at++] = f.base + from; };
    call(0x20 / 8 + 1, 0x1150);           // 0x1000's frame, called from 0x1100's
    call(0x1000 / 8 + 2, 0x1250);         // that one's, from 0x1200's
    call(0x90000 / 8, 0x1010);            // that one's, from 0x1000's again, its beginning past
    call(0x20 / 8 + 1, 0x3000);           // from a place in none of the table: a leaf's, its caller at the top
    stack[at++] = 0x7FF000000000ull;      // no image's: the end
    Walker w(&Fake::read, &f);
    Registers r;
    r.rip = f.base + 0x1080, r.of[4] = kTop;
    const auto images = f.images();
    CHECK_EQ(told(w.walk(r, stack.data(), stack.size(), images, 16)), "1000+80 1100+50 1200+50 1000+10 0+3000");
    CHECK_EQ(w.walk(r, stack.data(), stack.size(), images, 2).size(), 2u);
    // the images' tables and each function's info read once
    const int reads = f.reads;
    w.walk(r, stack.data(), stack.size(), images, 16);
    CHECK_EQ(f.reads, reads);
    // the copy of the stack too short: as far as it goes
    CHECK_EQ(told(w.walk(r, stack.data(), 6, images, 16)), "1000+80 1100+50");
}

TEST(callers64_of_a_function_at_its_beginning_only_what_it_has_done) {
    Fake f;
    f.function(0x1000, 0x1100, f.info(0, 0, {5, 0x32, 1, 0x30}));
    f.function(0x2000, 0x2100, f.info(0, 0, {4, 0x42}));
    std::vector<uint64_t> stack(64);
    Walker w(&Fake::read, &f);
    const auto images = f.images();
    Registers r;
    r.of[4] = kTop;
    stack[0] = f.base + 0x2050;  // nothing done yet: the caller's place at the top
    r.rip = f.base + 0x1000;
    CHECK_EQ(told(w.walk(r, stack.data(), stack.size(), images, 16)), "1000+0 2000+50");
    stack[0] = 7, stack[1] = f.base + 0x2050;  // rbx pushed, the room not taken yet
    r.rip = f.base + 0x1001;
    CHECK_EQ(told(w.walk(r, stack.data(), stack.size(), images, 16)), "1000+1 2000+50");
    r.rip = f.base + 0x1004;
    CHECK_EQ(told(w.walk(r, stack.data(), stack.size(), images, 16)), "1000+4 2000+50");
}

TEST(callers64_by_a_frame_register_and_the_registers_kept) {
    Fake f;
    // 0x1000: push rbp; sub rsp, 0x40; lea rbp, [rsp+0x20] - and more room taken in its body, no one knows how much
    f.function(0x1000, 0x1100, f.info(0, 0x25, {10, 0x03, 5, 0x72, 1, 0x50}));
    // 0x1100: sub rsp, 0x40; mov [rsp+0x30], rbp - no frame of its own, its caller's rbp kept
    f.function(0x1100, 0x1200, f.info(0, 0, {9, 0x54, 0x06, 0x00, 4, 0x72}));
    // 0x1200: as the first; 0x1300: rbp kept far (0x10 by two words), the room 0x20
    f.function(0x1200, 0x1300, f.info(0, 0x25, {10, 0x03, 5, 0x72, 1, 0x50}));
    std::vector<uint64_t> stack(128);
    const auto addr = [&](size_t word) { return kTop + word * 8; };
    // 0x1100's: 8 words, rbp of 0x1200's in the 6th; its caller 0x1200
    stack[6] = addr(30), stack[8] = f.base + 0x1280;
    // 0x1200's: its rbp at word 30, 0x20 over its room's end: the room from word 26, 8 words, then rbp, the caller
    stack[34] = addr(60), stack[35] = f.base + 0x1090;
    // 0x1000's: rbp at word 60: the room from 56, 8 words, rbp at 64, the caller at 65
    stack[64] = 1, stack[65] = f.base + 0x1150;
    // 0x1100's again: room from 66: 8 words, the caller at 74
    stack[74] = 5;
    Walker w(&Fake::read, &f);
    Registers r;
    r.rip = f.base + 0x1180, r.of[4] = kTop, r.of[5] = 99;
    CHECK_EQ(told(w.walk(r, stack.data(), stack.size(), f.images(), 16)), "1100+80 1200+80 1000+90 1100+50");
    // 0x1300: push rbx; sub rsp, 0x40; lea rbx, [rsp+0x20]; mov [rsp+0x30], rbp - then more room; 0x1400: as 0x1100's,
    // rbp's place told by two words. Both keep the rbp their caller 0x1200 goes by
    f.function(0x1300, 0x1400, f.info(0, 0x23, {15, 0x54, 0x06, 0x00, 10, 0x03, 5, 0x72, 1, 0x30}));
    f.function(0x1400, 0x1500, f.info(0, 0, {9, 0x55, 0x30, 0x00, 0x00, 0x00, 4, 0x72}));
    Walker again(&Fake::read, &f);
    std::vector<uint64_t> kept(128);
    kept[18] = addr(50), kept[21] = f.base + 0x1280;  // 0x1300's room from word 12: rbp at 18, rbx at 20, the caller
    kept[54] = 1, kept[55] = f.base + 0x1480;         // 0x1200's: its rbp at word 50
    kept[62] = addr(80), kept[64] = f.base + 0x1280;  // 0x1400's room from word 56
    kept[84] = 1, kept[85] = f.base + 0x3000;
    r.rip = f.base + 0x1380, r.of[5] = 99, r.of[3] = addr(16);
    CHECK_EQ(told(again.walk(r, kept.data(), kept.size(), f.images(), 5)), "1300+80 1200+80 1400+80 1200+80 0+3000");
    // a frame register that leads back inwards: no further
    kept[18] = addr(10), kept[15] = f.base + 0x1480;
    CHECK_EQ(told(again.walk(r, kept.data(), kept.size(), f.images(), 5)), "1300+80 1200+80");
    // stopped before the frame register is set: by the stack's top
    std::vector<uint64_t> early(16);
    early[8] = 3, early[9] = f.base + 0x1150, early[18 - 8] = 0;
    r.rip = f.base + 0x1007, r.of[5] = 99;
    CHECK_EQ(told(w.walk(r, early.data(), early.size(), f.images(), 2)), "1000+7 1100+50");
}

TEST(callers64_of_a_function_in_pieces) {
    Fake f;
    // 0x1000: push rbx; sub rsp, 0x20; a piece of it at 0x3000 that has kept rsi besides goes on with it
    const uint32_t first = f.info(0, 0, {5, 0x32, 1, 0x30});
    f.function(0x1000, 0x1100, first);
    f.function(0x2000, 0x2100, f.info(0, 0, {1, 0x50}));
    f.function(0x3000, 0x3100, f.info(4, 0, {5, 0x64, 0x03, 0x00}, {0x1000, 0x1100, first}));
    std::vector<uint64_t> stack(64);
    stack[5] = f.base + 0x2050, stack[7] = f.base + 0x1080;
    stack[13] = 0;
    Walker w(&Fake::read, &f);
    Registers r;
    r.rip = f.base + 0x3002, r.of[4] = kTop;  // at the piece's own beginning: the whole of the first done nevertheless
    CHECK_EQ(told(w.walk(r, stack.data(), stack.size(), f.images(), 16)), "3000+2 2000+50 1000+80");
}

TEST(callers64_stop_where_nothing_is_known) {
    Fake f;
    f.function(0x1000, 0x1100, f.info(0, 0, {5, 0x32, 1, 0x30}));
    f.function(0x2000, 0x2100, 0x7FFE);           // its info past the image
    f.function(0x3000, 0x3100, f.info(0, 0, {5, 0x11, 8, 0}));  // cut short
    f.function(0x3100, 0x3200, f.info(0, 0, {5, 0x0A}));        // the system's own way in
    std::vector<uint64_t> stack(64, f.base + 0x1080);
    const auto images = f.images();
    Walker w(&Fake::read, &f);
    Registers r;
    r.of[4] = kTop;
    for (uint32_t at : {0x2050u, 0x3050u, 0x3150u}) {
        r.rip = f.base + at;
        CHECK_EQ(w.walk(r, stack.data(), stack.size(), images, 16).size(), 1u);
    }
    r.rip = 0x1234;  // in no image
    CHECK(w.walk(r, stack.data(), stack.size(), images, 16).empty());
    Fake none;  // no table at all: each place a leaf's
    none.base = 0x180000000ull;
    std::vector<uint64_t> two = {none.base + 0x1010, none.base + 0x1020, 0};
    Walker other(&Fake::read, &none);
    r.rip = none.base + 0x1000;
    CHECK_EQ(other.walk(r, two.data(), two.size(), none.images(), 16).size(), 3u);
    Fake old;  // a 32-bit one's headers: nothing of it read as a table
    old.bytes[0x99] = 0x01;
    old.function(0x1000, 0x1100, old.info(0, 0, {5, 0x32}));
    Walker third(&Fake::read, &old);
    r.rip = old.base + 0x1080;
    std::vector<uint64_t> one = {0};
    const auto calls = third.walk(r, one.data(), 1, old.images(), 16);
    CHECK_EQ(calls.size(), 1u);
    if (calls.size()) CHECK_EQ(calls[0].function, 0u);
}
