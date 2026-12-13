#include "core/voice_model.hpp"

#include <string>
#include "test.hpp"

using namespace uagfx::voicemodel;

// 3.0.26-beta.16: the two models - Whisper's (in two pieces on GitHub: a file there is under 100 MB) and Silero's
TEST(voice_model_files_are_pinned) {
    const std::vector<File>& f = files();
    CHECK_EQ(f.size(), size_t(2));
    CHECK_EQ(std::string(f[0].name), std::string("ggml-small-q5_1.bin"));
    CHECK_EQ(f[0].size, uint64_t(190085487));
    CHECK_EQ(std::string(f[0].sha256), std::string("ae85e4a935d7a567bd102fe55afc16bb595bdb618e11b2fc7591bc08120411bb"));
    CHECK_EQ(std::string(f[1].name), std::string("ggml-silero-v6.2.0.bin"));
    CHECK_EQ(f[1].size, uint64_t(885098));
    CHECK_EQ(totalSize(), uint64_t(190085487 + 885098));
    for (const File& file : f) {
        uint64_t covered = 0;
        for (const Piece& p : file.pieces) {
            CHECK_EQ(p.at, covered);  // the pieces one after another, the whole file
            CHECK(p.size < 100ull * 1024 * 1024);
            covered += p.size;
        }
        CHECK_EQ(covered, file.size);
        CHECK_EQ(file.mirror.size(), size_t(1));
        CHECK_EQ(file.mirror[0].size, file.size);
    }
}

// The bytes from `have` on: the piece holding byte `have` and where in it
TEST(voice_model_resumes_inside_its_piece) {
    const File& w = files()[0];
    Piece p;
    uint64_t from = 0;
    CHECK(pieceFor(w.pieces, 0, p, from));
    CHECK_EQ(p.at, uint64_t(0));
    CHECK_EQ(from, uint64_t(0));
    CHECK(pieceFor(w.pieces, 1000, p, from));
    CHECK_EQ(from, uint64_t(1000));
    const uint64_t second = w.pieces[1].at;
    CHECK(pieceFor(w.pieces, second + 5, p, from));
    CHECK_EQ(p.at, second);
    CHECK_EQ(from, uint64_t(5));
    CHECK(!pieceFor(w.pieces, w.size, p, from));  // all there
    CHECK(pieceFor(w.mirror, second + 5, p, from));
    CHECK_EQ(from, second + 5);
}

// The models in place: each file whole (its size); a part file is no model
TEST(voice_model_ready_by_sizes) {
    CHECK(ready([](const std::string& name) -> int64_t {
        return name == "ggml-small-q5_1.bin" ? 190085487 : name == "ggml-silero-v6.2.0.bin" ? 885098 : -1;
    }));
    CHECK(!ready([](const std::string& name) -> int64_t {
        return name == "ggml-small-q5_1.bin" ? 100 : name == "ggml-silero-v6.2.0.bin" ? 885098 : -1;
    }));
    CHECK(!ready([](const std::string&) -> int64_t { return -1; }));
}

// The download's share: the files' bytes there of all of them
TEST(voice_model_share_of_bytes) {
    CHECK_EQ(percent(0, totalSize()), 0);
    CHECK_EQ(percent(totalSize() / 2 + 1, totalSize()), 50);  // whole per cent, rounded down
    CHECK_EQ(percent(totalSize(), totalSize()), 100);
    CHECK_EQ(percent(totalSize() - 1, totalSize()), 99);  // 100 only when all are there
    CHECK_EQ(percent(5, 0), 0);
}
