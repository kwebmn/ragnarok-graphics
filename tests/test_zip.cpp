#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <vector>

#include "core/zip.hpp"
#include "fail_alloc.hpp"
#include "test.hpp"
#include "zip_fixture.hpp"

using namespace uagfx;

namespace {

std::string zipPath() {
    char name[] = "/tmp/uagfx-zip-XXXXXX";
    const int fd = mkstemp(name);
    if (fd >= 0) close(fd);
    return name;
}

using fixture::Item;
using fixture::makeZip;

}  // namespace

TEST(zip_reads_the_entries_it_keeps) {
    // 0.25: the client's data.zip holds its maps (data/<map>.rsw): read by name, stored or deflated.
    std::vector<uint8_t> big(5000);
    for (size_t i = 0; i < big.size(); ++i) big[i] = uint8_t(i % 7);
    const std::vector<Item> items = {{"data/Prontera.rsw", {1, 2, 3, 4}, false},
                                     {"data/comodo.rsw", big, true},
                                     {"texture/x.bmp", {9}, false}};
    const std::vector<uint8_t> bytes = makeZip(items);
    const std::string path = zipPath();
    std::FILE* f = std::fopen(path.c_str(), "wb");
    std::fwrite(bytes.data(), 1, bytes.size(), f);
    std::fclose(f);
    zip::Index z;
    std::string error;
    const auto maps = [](const std::string& n) { return n.size() > 4 && n.compare(n.size() - 4, 4, ".rsw") == 0; };
    CHECK(z.open(path, maps, error));
    CHECK_EQ(z.count(), size_t(2));
    CHECK(z.has("data\\prontera.rsw"));  // names in lower case with backslashes
    CHECK(!z.has("texture\\x.bmp"));     // not kept
    std::vector<uint8_t> out;
    CHECK(z.read("data\\prontera.rsw", out, error));
    CHECK(out == items[0].data);
    CHECK(z.read("data\\comodo.rsw", out, error));
    CHECK(out == big);
    CHECK(!z.read("data\\nowhere.rsw", out, error));
    std::remove(path.c_str());
    CHECK(zip::normalName("Data/Sub/Map.RSW") == "data\\sub\\map.rsw");
}

TEST(zip_refuses_what_is_not_a_zip) {
    const std::string path = zipPath();
    std::FILE* f = std::fopen(path.c_str(), "wb");
    std::fputs("not a zip at all", f);
    std::fclose(f);
    zip::Index z;
    std::string error;
    CHECK(!z.open(path, [](const std::string&) { return true; }, error));
    CHECK(!error.empty());
    std::remove(path.c_str());
}

// 2.10: an archive in memory - the setup's appended package, the installer's downloads read with readFile.
TEST(zip_reads_an_archive_in_memory) {
    zip::Index z;
    std::string error;
    CHECK(z.openBytes(fixture::zipBytes({fixture::item("uaro-graphics/ddraw.dll", "stored bytes"),
                                         fixture::item("uaro-graphics/version.txt", std::string(3000, 'v'), true)}),
                      [](const std::string&) { return true; }, error));
    CHECK_EQ(z.count(), size_t(2));
    std::vector<uint8_t> out;
    CHECK(z.read("uaro-graphics\\ddraw.dll", out, error));
    CHECK(std::string(out.begin(), out.end()) == "stored bytes");
    CHECK(z.read("uaro-graphics\\version.txt", out, error));
    CHECK(std::string(out.begin(), out.end()) == std::string(3000, 'v'));
    const std::string whole = fixture::zipBytes({fixture::item("a.txt", "a")});
    zip::Index cut;
    CHECK(!cut.openBytes(whole.substr(0, whole.size() - 10), [](const std::string&) { return true; }, error));
}

// 3.0.11-beta.76: the entries a filter does not keep, each told with its place (the AI pack's sprites' compact table,
// win/pack_pictures), and read again by that place
TEST(zip_tells_the_rest_and_reads_by_place) {
    const std::vector<Item> items = {{"ui/24x24/aa.webp", {1, 2, 3}, false},
                                     {"sprites/64x64/bb.webp", {4, 5, 6, 7}, false},
                                     {"sprites/32x32/cc.webp", {8}, true}};
    const std::vector<uint8_t> bytes = makeZip(items);
    const std::string path = zipPath();
    std::FILE* f = std::fopen(path.c_str(), "wb");
    std::fwrite(bytes.data(), 1, bytes.size(), f);
    std::fclose(f);
    zip::Index z;
    std::string error;
    std::vector<std::pair<std::string, zip::Place>> rest;
    CHECK(z.open(path, [](const std::string& n) { return n.rfind("ui\\", 0) == 0; }, error,
                 [&](const std::string& n, const zip::Place& p) { rest.emplace_back(n, p); }));
    CHECK_EQ(z.count(), size_t(1));
    CHECK_EQ(rest.size(), size_t(2));
    std::vector<uint8_t> out;
    for (const auto& [name, place] : rest) {
        CHECK(z.read(place, out, error));
        CHECK(out == (name == "sprites\\64x64\\bb.webp" ? items[1].data : items[2].data));
    }
    std::remove(path.c_str());
}

// 3.0.24-beta.58 (the real horizon's cache key): an entry's size once inflated, without reading it
TEST(zip_tells_an_entry_size) {
    zip::Index z;
    std::string error;
    CHECK(z.openBytes(fixture::zipBytes({fixture::item("data/a.gnd", std::string(3000, 'g'), true)}),
                      [](const std::string&) { return true; }, error));
    uint64_t size = 0;
    CHECK(z.sizeOf("data\\a.gnd", size));
    CHECK_EQ(size, uint64_t(3000));
    CHECK(!z.sizeOf("data\\b.gnd", size));
}

namespace {

// An archive of one entry, «a.bin» of 200 bytes deflated, one field of its directory changed: `bytes` of `v` at `at`
std::string odd(size_t at, uint32_t v, int bytes) {
    std::string z = fixture::zipBytes({fixture::item("a.bin", std::string(200, 'x'), true)});
    const size_t dir = z.rfind("PK\x01\x02");
    for (int i = 0; i < bytes; ++i) z[dir + at + size_t(i)] = char(uint8_t(v >> (8 * i)));
    return z;
}

// 0 refused, 1 read, 2 asked for more than 1 MB at once
int withLittleMemory(const std::string& archive) {
    const t::LimitAllocations little(1 << 20);
    zip::Index z;
    std::string error;
    std::vector<uint8_t> out;
    try {
        const bool open = z.openBytes(archive, [](const std::string&) { return true; }, error);
        return open && z.read("a.bin", out, error) ? 1 : 0;
    } catch (const std::bad_alloc&) {
        return 2;
    }
}

}  // namespace

// 3.0.29-beta.43 (the code audit 31.12): the sizes of a damaged archive against what it has
TEST(zip_a_damaged_archives_sizes_take_no_memory) {
    CHECK_EQ(withLittleMemory(odd(24, 200, 4)), 1);
    CHECK_EQ(withLittleMemory(odd(20, 200u << 20, 4)), 0);  // its data longer than the archive
    CHECK_EQ(withLittleMemory(odd(24, 200u << 20, 4)), 0);  // larger than its data gives
}

TEST(zip_a_damaged_extra_field_is_read_no_further_than_it_goes) {
    // zip64's field of 65535 bytes in an entry whose extra fields are 4: its sizes stood in the bytes after it
    std::string z = fixture::zipBytes({fixture::item("a.bin", "text")});
    const size_t dir = z.rfind("PK\x01\x02"), end = z.rfind("PK\x05\x06");
    z.insert(end, std::string("\x01\x00\xff\xff", 4));
    z[dir + 30] = 4;                                          // the extra fields' length
    for (int i = 0; i < 4; ++i) z[dir + 24 + size_t(i)] = char(0xFF);  // «its size in the extra field»
    z[end + 4 + 12] = char(z[end + 4 + 12] + 4);              // the directory's length
    zip::Index index;
    std::string error;
    CHECK(index.openBytes(z, [](const std::string&) { return true; }, error));
    uint64_t size = 0;
    CHECK(index.sizeOf("a.bin", size) && size == 0xFFFFFFFFull);  // not known: refused when it is read
}

TEST(zip_a_name_that_stays_in_its_folder) {
    for (const char* good : {"a.txt", "data\\texture\\a.bmp", "uaro-graphics\\dlss\\x.dll", "a..b\\c", "..a", ".x\\y"})
        CHECK(zip::staysInside(good));
    for (const char* bad : {"", "..", "..\\a", "a\\..\\..\\b", "a\\..", "\\a", "\\\\server\\a", "c:\\a", "c:a",
                            "a.txt:b", "a\\.. \\b", "a\\\\b", ". \\a"})
        CHECK(!zip::staysInside(bad));
}
