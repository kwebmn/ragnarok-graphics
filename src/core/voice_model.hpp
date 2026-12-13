#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace uagfx::voicemodel {

// 3.0.26-beta.16 (the owner 13.12: «А, но только если мы активируем эту опцию в настройках и там предлагаем скачать
// модель»): the chat's microphone's models, downloaded when the player asks (Alt+O) into layout::kVoice - Whisper
// small (OpenAI's, MIT; ggml's quantised q5_1 by whisper.cpp) and Silero's speech detector (MIT). From this project's
// GitHub at a fixed commit (Whisper's in two pieces: GitHub keeps no file of 100 MB), else from Hugging Face at a fixed
// revision; each file checked by its SHA-256 before it takes its name.
struct Piece {
    const char* host;
    const char* path;
    uint64_t at;    // the file's bytes [at, at + size) are this piece
    uint64_t size;
};

struct File {
    const char* name;
    uint64_t size;
    const char* sha256;
    std::vector<Piece> pieces;  // GitHub's
    std::vector<Piece> mirror;  // Hugging Face's: the whole file
};

const std::vector<File>& files();
uint64_t totalSize();
// The bytes from `have` on: the piece holding byte `have` and the offset in it; false - all there
bool pieceFor(const std::vector<Piece>& list, uint64_t have, Piece& piece, uint64_t& from);
// Each file whole by its size (`sizeOf` a file's name -> its size there, -1 none)
bool ready(const std::function<int64_t(const std::string& name)>& sizeOf);
// The download's share in whole per cent: 100 only when all are there
int percent(uint64_t done, uint64_t total);
constexpr const char* kPart = ".part";  // a file while it comes

}  // namespace uagfx::voicemodel
