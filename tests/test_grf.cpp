#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "core/grf/grf.hpp"
#include "fail_alloc.hpp"
#include "miniz.h"
#include "test.hpp"

using uagfx::grf::Archive;

namespace {

std::string tempPath() {
    char name[] = "/tmp/uagfx-grf-XXXXXX";
    const int fd = mkstemp(name);
    if (fd >= 0) close(fd);
    std::remove(name);  // the archive is created by open()
    return name;
}

std::vector<uint8_t> bytes(size_t n, uint8_t seed) {
    std::vector<uint8_t> v(n);
    for (size_t i = 0; i < n; ++i) v[i] = uint8_t(seed + i * 7 + (i >> 5));
    return v;
}

}  // namespace

TEST(grf_archive_keeps_what_was_added_across_opens) {
    const std::string path = tempPath();
    std::string error;
    {
        Archive a;
        CHECK(a.open(path, true, error));
        CHECK_EQ(a.count(), size_t(0));
        CHECK(a.append({{"ai\\one", bytes(1000, 1)}, {"ai\\two", bytes(70000, 2)}}, error));
    }
    {
        Archive a;
        CHECK(a.open(path, false, error));
        CHECK_EQ(a.count(), size_t(2));
        std::vector<uint8_t> out;
        CHECK(a.read("ai\\two", out, error) && out == bytes(70000, 2));
        CHECK(a.append({{"ai\\three", bytes(5, 3)}, {"ai\\one", bytes(9, 4)}}, error));  // a name again: the new data
    }
    {
        Archive a;
        CHECK(a.open(path, false, error));
        CHECK_EQ(a.count(), size_t(3));
        std::vector<uint8_t> out;
        CHECK(a.read("ai\\one", out, error) && out == bytes(9, 4));
        CHECK(a.read("ai\\two", out, error) && out == bytes(70000, 2));
        CHECK(a.read("ai\\three", out, error) && out == bytes(5, 3));
        CHECK(!a.read("ai\\four", out, error));
    }
    std::remove(path.c_str());
}

TEST(grf_archive_survives_data_written_without_its_table) {
    // A crash after new files' data but before the new table and header: the archive opens as it was.
    const std::string path = tempPath();
    std::string error;
    {
        Archive a;
        CHECK(a.open(path, true, error));
        CHECK(a.append({{"ai\\kept", bytes(300, 5)}}, error));
    }
    FILE* f = std::fopen(path.c_str(), "ab");
    const std::vector<uint8_t> junk = bytes(4096, 9);
    std::fwrite(junk.data(), 1, junk.size(), f);
    std::fclose(f);
    Archive a;
    CHECK(a.open(path, false, error));
    std::vector<uint8_t> out;
    CHECK(a.read("ai\\kept", out, error) && out == bytes(300, 5));
    std::remove(path.c_str());
}

TEST(grf_archive_refuses_what_is_not_one) {
    const std::string path = tempPath();
    FILE* f = std::fopen(path.c_str(), "wb");
    std::fputs("not a grf at all, just text that is long enough to fill a header", f);
    std::fclose(f);
    Archive a;
    std::string error;
    CHECK(!a.open(path, true, error));
    CHECK(!error.empty());
    std::remove(path.c_str());
}

TEST(grf_copy_keeps_the_chosen_entries_and_drops_old_tables) {
    // The settings app deletes pictures of upscaled.grf: a new archive with the rest, their data as stored; the file
    // tables every append left behind go too. Empty entries (0.12's tags) survive both.
    const std::string path = tempPath(), copy = tempPath();
    std::string error;
    {
        Archive a;
        CHECK(a.open(path, true, error));
        for (int i = 0; i < 6; ++i)
            CHECK(a.append({{"ai\\p" + std::to_string(i), bytes(20000, uint8_t(i))},
                            {"ai\\@t" + std::to_string(i), {}}},
                           error));
    }
    uint64_t before = 0;
    {
        Archive a;
        CHECK(a.open(path, false, error));
        before = a.bytes();
        CHECK(a.find("ai\\@t3") && a.find("ai\\@t3")->size == 0);
        std::FILE* out = std::fopen(copy.c_str(), "wb");
        CHECK(a.copyTo(out, [](const std::string& n) { return n != "ai\\p1" && n != "ai\\p4"; }, error));
        std::fclose(out);
    }
    Archive b;
    CHECK(b.open(std::fopen(copy.c_str(), "rb"), false, error));
    CHECK_EQ(b.count(), size_t(10));
    CHECK(!b.find("ai\\p1") && !b.find("ai\\p4"));
    std::vector<uint8_t> out;
    for (int i : {0, 2, 3, 5})
        CHECK(b.read("ai\\p" + std::to_string(i), out, error) && out == bytes(20000, uint8_t(i)));
    CHECK(b.find("ai\\@t1") && b.find("ai\\@t1")->size == 0);
    CHECK(b.bytes() < before);
    b.close();
    // Nothing kept: still a valid, empty archive.
    {
        Archive a;
        CHECK(a.open(path, false, error));
        std::FILE* o = std::fopen(copy.c_str(), "wb");
        CHECK(a.copyTo(o, [](const std::string&) { return false; }, error));
        std::fclose(o);
    }
    Archive e;
    CHECK(e.open(copy, false, error));
    CHECK_EQ(e.count(), size_t(0));
    CHECK(!b.open(static_cast<std::FILE*>(nullptr), false, error));
    std::remove(path.c_str());
    std::remove(copy.c_str());
}

TEST(grf_open_like_reads_without_its_own_table) {
    // 2.3: a second reader of the same archive shares its table (a reading thread each, one table read)
    const std::string path = tempPath();
    const char* name = path.c_str();
    std::string error;
    {
        Archive a;
        CHECK(a.open(name, true, error));
        CHECK(a.append({{"data\\a.txt", std::vector<uint8_t>{'h', 'i'}}}, error));
    }
    auto first = std::make_unique<Archive>();
    CHECK(first->open(name, false, error));
    Archive second;
    CHECK(second.openLike(*first, error));
    first.reset();
    std::vector<uint8_t> out;
    CHECK(second.read("data\\a.txt", out, error) && out == (std::vector<uint8_t>{'h', 'i'}));
    CHECK_EQ(second.count(), size_t(1));
    Archive closed;
    CHECK(!second.openLike(closed, error));  // an archive not open: false, and the second is closed
    CHECK(!second.isOpen());
    std::remove(name);
}

TEST(grf_open_to_read_asks_no_write_access) {
    // 2.3.1: the game opens its archives sharing them for reading alone (uaRO.exe 0x510b50: FILE_SHARE_READ) - a
    // handle of ours that could write, held while uaRO Studio read the archives, kept the game from opening them
    // ("Unable to load table class_tab.txt"). A game's archive is read with no write access asked for.
    const std::string path = tempPath();
    std::string error;
    {
        Archive a;
        CHECK(a.open(path, true, error));
        CHECK(a.writable());
        CHECK(a.append({{"data\\class_tab.txt", bytes(10, 7)}}, error));
    }
    Archive r;
    CHECK(r.openToRead(path, error));
    CHECK(!r.writable());
    std::vector<uint8_t> out;
    CHECK(r.read("data\\class_tab.txt", out, error) && out == bytes(10, 7));
    CHECK(!r.append({{"data\\more.txt", bytes(3, 1)}}, error));  // not for writing
    Archive none;
    CHECK(!none.openToRead(path + ".none", error));
    std::remove(path.c_str());
}

// 3.0.18-beta.187 (the tester: Wind Walk's buff «вчора оранжевим, зараз сірим»): uaRO.exe asks for
// «effect\ICON06.tga», the archive holds «icon06.tga» - the game's own reader finds it whatever the letters' case, so
// does ours (the buffs' column reads by it while the game's files are busy, a map loading). The Korean names' second
// bytes (cp949: 0x41-0x5A among them) are not letters: «\xb0\x41» and «\xb0\x61» stay two names.
TEST(grf_finds_a_name_whatever_its_letters_case) {
    const std::string path = tempPath();
    std::string error;
    {
        Archive a;
        CHECK(a.open(path, true, error));
        CHECK(a.append({{"data\\texture\\effect\\icon06.tga", bytes(40, 1)},
                        {"data\\texture\\\xb0\x41.bmp", bytes(8, 2)},
                        {"data\\texture\\\xb0\x61.bmp", bytes(8, 3)}},
                       error));
    }
    Archive r;
    CHECK(r.openToRead(path, error));
    std::vector<uint8_t> out;
    CHECK(r.find("data\\texture\\effect\\ICON06.tga") != nullptr);
    CHECK(r.read("data\\texture\\effect\\ICON06.tga", out, error) && out == bytes(40, 1));
    CHECK(r.read("DATA\\Texture\\Effect\\Icon06.TGA", out, error) && out == bytes(40, 1));
    CHECK(r.read("data\\texture\\\xb0\x41.bmp", out, error) && out == bytes(8, 2));
    CHECK(r.read("data\\texture\\\xb0\x61.bmp", out, error) && out == bytes(8, 3));
    CHECK(r.find("data\\texture\\\xb0\x42.bmp") == nullptr);
    CHECK(r.find("data\\texture\\effect\\icon07.tga") == nullptr);
    std::remove(path.c_str());
}

// 3.0.19-beta.44 (R-XHRKGN: 1.9 s stood still at the first wings - the HD data.grf's table read, then its names
// folded, on the game's thread): the names folded ahead (foldNames, on a thread of its own) are shared by the archives
// opened like it - each finds a name whatever its letters' case, the first gone or not
TEST(grf_open_like_shares_its_folded_names) {
    const std::string path = tempPath();
    std::string error;
    {
        Archive a;
        CHECK(a.open(path, true, error));
        CHECK(a.append({{"data\\sprite\\Body.act", bytes(12, 4)}, {"data\\sprite\\head.spr", bytes(6, 5)}}, error));
    }
    auto master = std::make_unique<Archive>();
    CHECK(master->openToRead(path, error));
    master->foldNames();
    Archive reader;
    CHECK(reader.openLike(*master, error));
    master.reset();
    std::vector<uint8_t> out;
    CHECK(reader.read("DATA\\SPRITE\\body.ACT", out, error) && out == bytes(12, 4));
    CHECK(reader.read("data/sprite/HEAD.spr", out, error) && out == bytes(6, 5));
    CHECK(reader.find("data\\sprite\\none.act") == nullptr);
    Archive early;  // opened like one not folded yet: folds its own
    Archive plain;
    CHECK(plain.openToRead(path, error));
    CHECK(early.openLike(plain, error));
    CHECK(early.find("Data\\Sprite\\BODY.act") != nullptr);
    std::remove(path.c_str());
}

// 3.0.27-beta.70 (F167): a file read in two halves - its bytes as they are stored, inflated by whoever has them
TEST(grf_a_file_in_two_halves) {
    const std::string path = tempPath();
    std::string error;
    {
        Archive a;
        CHECK(a.open(path, true, error));
        CHECK(a.append({{"ai\\one", bytes(1000, 1)}, {"ai\\two", bytes(70000, 2)}}, error));
        Archive::Stored one, two;
        CHECK(a.fetch("ai\\one", one, error) && a.fetch("ai\\two", two, error));
        CHECK(one.name == "ai\\one" && two.entry.size == 70000 && two.bytes.size() < 70000);
        std::vector<uint8_t> out;
        CHECK(Archive::unpack(two, out, error) && out == bytes(70000, 2));  // in any order, the archive not asked
        CHECK(Archive::unpack(one, out, error) && out == bytes(1000, 1));
        CHECK(!a.fetch("ai\\three", one, error) && error.find("ai\\three") != std::string::npos);
        // damaged: told, with its name
        for (const int how : {0, 1, 2}) {
            Archive::Stored bad = two;
            if (how == 0) bad.bytes[bad.bytes.size() / 2] ^= 0xFF;
            if (how == 1) bad.bytes.resize(bad.entry.compressed - 1);  // cut short
            if (how == 2) bad.entry.size += 1;
            error.clear();
            CHECK(!Archive::unpack(bad, out, error) && error.find("ai\\two") != std::string::npos);
        }
    }
    std::remove(path.c_str());
}

TEST(grf_an_archive_cut_short_under_its_reader) {
    const std::string path = tempPath();
    std::string error;
    std::vector<uint8_t> noise(70000);  // does not pack: more than a file's buffer holds
    uint32_t x = 1;
    for (uint8_t& b : noise) x = x * 1664525u + 1013904223u, b = uint8_t(x >> 24);
    {
        Archive a;
        CHECK(a.open(path, true, error));
        CHECK(a.append({{"ai\\noise", noise}}, error));
        Archive::Stored stored;
        std::vector<uint8_t> out;
        CHECK(a.fetch("ai\\noise", stored, error) && stored.bytes.size() > 60000);
        CHECK(::truncate(path.c_str(), 30000) == 0);  // by another program, open here
        error.clear();
        CHECK(!a.fetch("ai\\noise", stored, error) && error.find("ai\\noise") != std::string::npos);
        error.clear();
        CHECK(!a.read("ai\\noise", out, error) && error.find("ai\\noise") != std::string::npos);
    }
    std::remove(path.c_str());
}

namespace {

void put32(std::vector<uint8_t>& b, uint32_t v) {
    for (int i = 0; i < 4; ++i) b.push_back(uint8_t(v >> (8 * i)));
}

// An archive of one entry with these sizes written, its data four bytes; the table's own sizes as given (0: the true)
std::string oddArchive(uint32_t compressed, uint32_t aligned, uint32_t size, uint32_t offset, uint32_t tablePacked = 0,
                       uint32_t tableSize = 0) {
    std::vector<uint8_t> table = {'a', 0};
    put32(table, compressed);
    put32(table, aligned);
    put32(table, size);
    table.push_back(1);
    put32(table, offset);
    mz_ulong n = mz_compressBound(mz_ulong(table.size()));
    std::vector<uint8_t> z(n);
    mz_compress(z.data(), &n, table.data(), mz_ulong(table.size()));
    z.resize(n);
    std::vector<uint8_t> f(46, 0);
    const char magic[] = "Master of Magic";
    for (int i = 0; i < 15; ++i) f[size_t(i)] = uint8_t(magic[i]);
    f[30] = 4;               // the table after the data
    f[42] = 0, f[43] = 2;    // version 0x200
    f.insert(f.end(), {1, 2, 3, 4});
    put32(f, tablePacked ? tablePacked : uint32_t(n));
    put32(f, tableSize ? tableSize : uint32_t(table.size()));
    f.insert(f.end(), z.begin(), z.end());
    const std::string path = tempPath();
    FILE* out = std::fopen(path.c_str(), "wb");
    std::fwrite(f.data(), 1, f.size(), out);
    std::fclose(out);
    return path;
}

// What came of it with no more than 1 MB at once to be had: 0 refused, 1 read, 2 asked for more
int withLittleMemory(const std::string& path) {
    const t::LimitAllocations little(1 << 20);
    Archive a;
    std::string error;
    try {
        std::vector<uint8_t> out;
        return a.open(path, false, error) && a.read("a", out, error) ? 1 : 0;
    } catch (const std::bad_alloc&) {
        return 2;
    }
}

}  // namespace

// 3.0.29-beta.43 (the code audit 31.12): sizes written in a damaged archive asked for up to 4 GB
TEST(grf_a_damaged_archives_sizes_take_no_memory) {
    struct {
        uint32_t compressed, aligned, size, offset, tablePacked, tableSize;
    } const odd[] = {
        {4, 4, 10, 0, 0xF0000000u, 0},         // the table's stream longer than the file
        {4, 4, 10, 0, 0, 0xF0000000u},         // the table larger than any stream so short gives
        {4, 0xF0000000u, 10, 0, 0, 0},         // an entry's data past the file's end
        {4, 4, 10, 0xFFFFFFF0u, 0, 0},         // its place past it
        {4, 4, 0xF0000000u, 0, 0, 0},          // an entry larger than its stream gives
    };
    for (const auto& o : odd) {
        const std::string path = oddArchive(o.compressed, o.aligned, o.size, o.offset, o.tablePacked, o.tableSize);
        CHECK_EQ(withLittleMemory(path), 0);
        std::remove(path.c_str());
    }
}

TEST(grf_the_most_a_stream_can_give_is_read) {  // 1032 bytes a byte: an even picture, all of one colour
    const std::string path = tempPath();
    std::string error;
    const std::vector<uint8_t> even(4 << 20, 7);
    Archive a;
    CHECK(a.open(path, true, error) && a.append({{"even", even}}, error));
    std::vector<uint8_t> out;
    CHECK(a.read("even", out, error) && out == even);
    std::remove(path.c_str());
}
