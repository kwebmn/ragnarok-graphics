#include "voice/download.hpp"

#include <windows.h>
#include <winhttp.h>

#include <vector>

#include "core/sha256.hpp"
#include "core/voice_model.hpp"

namespace uagfx::voice {
namespace {

std::wstring wide(const std::string& s) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), int(s.size()), nullptr, 0);
    std::wstring w(size_t(n > 0 ? n : 0), L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), int(s.size()), &w[0], n);
    return w;
}

int64_t sizeOf(const std::wstring& path) {
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &a)) return -1;
    return int64_t((uint64_t(a.nFileSizeHigh) << 32) | a.nFileSizeLow);
}

struct Handles {
    HINTERNET session = nullptr, connect = nullptr, request = nullptr;
    ~Handles() {
        if (request) WinHttpCloseHandle(request);
        if (connect) WinHttpCloseHandle(connect);
        if (session) WinHttpCloseHandle(session);
    }
};

// One piece's bytes from `from` on, appended to `file` (`have` the file's size, moved on as they come); false - the
// source failed (what went wrong in `error`), whatever came is kept
bool fetch(const voicemodel::Piece& p, uint64_t from, HANDLE file, uint64_t& have, uint64_t before, uint64_t total,
           const std::function<void(uint64_t, uint64_t)>& progress, std::string& error) {
    Handles h;
    h.session = WinHttpOpen(L"uaRO Graphics (uaro-voice)", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
                            WINHTTP_NO_PROXY_BYPASS, 0);
    if (h.session) WinHttpSetTimeouts(h.session, 15000, 15000, 30000, 60000);
    h.connect = h.session ? WinHttpConnect(h.session, wide(p.host).c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0) : nullptr;
    h.request = h.connect ? WinHttpOpenRequest(h.connect, L"GET", wide(p.path).c_str(), nullptr, WINHTTP_NO_REFERER,
                                               WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)
                          : nullptr;
    if (!h.request) {
        error = std::string(p.host) + ": no connection (" + std::to_string(GetLastError()) + ")";
        return false;
    }
    const std::wstring range = L"Range: bytes=" + std::to_wstring(from) + L"-" + std::to_wstring(p.size - 1);
    if (!WinHttpSendRequest(h.request, range.c_str(), DWORD(-1), WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(h.request, nullptr)) {
        error = std::string(p.host) + ": no answer (" + std::to_string(GetLastError()) + ")";
        return false;
    }
    DWORD status = 0, len = sizeof status;
    WinHttpQueryHeaders(h.request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                        &status, &len, WINHTTP_NO_HEADER_INDEX);
    if (status != 206 && status != 200) {
        error = std::string(p.host) + ": HTTP " + std::to_string(status);
        return false;
    }
    uint64_t skip = status == 200 ? from : 0;  // the whole piece came: what is here already skipped
    const uint64_t want = p.size - from;
    uint64_t got = 0;
    std::vector<char> buf(256 * 1024);
    DWORD last = GetTickCount();
    while (got < want) {
        DWORD n = 0;
        if (!WinHttpReadData(h.request, buf.data(), DWORD(buf.size()), &n)) {
            error = std::string(p.host) + ": broken off (" + std::to_string(GetLastError()) + ")";
            return false;
        }
        if (n == 0) break;
        const char* at = buf.data();
        if (skip) {
            const DWORD s = DWORD(skip < n ? skip : n);
            skip -= s;
            at += s;
            n -= s;
        }
        if (n > want - got) n = DWORD(want - got);
        DWORD written = 0;
        if (n && (!WriteFile(file, at, n, &written, nullptr) || written != n)) {
            error = "cannot write the model (" + std::to_string(GetLastError()) + ") - the disk full?";
            return false;
        }
        got += n;
        have += n;
        if (GetTickCount() - last >= 250) {
            last = GetTickCount();
            progress(before + have, total);
        }
    }
    if (got < want) {
        error = std::string(p.host) + ": ended early";
        return false;
    }
    return true;
}

bool hashOk(const std::wstring& path, const char* sha) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    sha256::Hasher h;
    std::vector<char> buf(1024 * 1024);
    DWORD n = 0;
    while (ReadFile(f, buf.data(), DWORD(buf.size()), &n, nullptr) && n > 0) h.add(buf.data(), n);
    CloseHandle(f);
    return h.hex() == sha;
}

}  // namespace

bool downloadModels(const std::wstring& folder, const std::function<void(uint64_t, uint64_t)>& progress,
                    std::string& error) {
    CreateDirectoryW(folder.c_str(), nullptr);
    const uint64_t total = voicemodel::totalSize();
    uint64_t before = 0;  // the files done
    for (const voicemodel::File& f : voicemodel::files()) {
        const std::wstring final = folder + L"\\" + wide(f.name), part = final + wide(voicemodel::kPart);
        if (sizeOf(final) == int64_t(f.size)) {
            before += f.size;
            continue;
        }
        int64_t there = sizeOf(part);
        if (there > int64_t(f.size)) {
            DeleteFileW(part.c_str());
            there = -1;
        }
        HANDLE file = CreateFileW(part.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, 0, nullptr);
        if (file == INVALID_HANDLE_VALUE) {
            error = "cannot make the model's file (" + std::to_string(GetLastError()) + ")";
            return false;
        }
        LARGE_INTEGER end{};
        SetFilePointerEx(file, end, nullptr, FILE_END);
        uint64_t have = there > 0 ? uint64_t(there) : 0;
        // GitHub's pieces first; a source that gives nothing - the other one, six such failures in a row at most
        std::string why;
        const std::vector<voicemodel::Piece>* lists[2] = {&f.pieces, &f.mirror};
        int source = 0, failures = 0;
        while (have < f.size && failures < 6) {
            voicemodel::Piece p{};
            uint64_t from = 0;
            if (!voicemodel::pieceFor(*lists[source], have, p, from)) break;
            const uint64_t was = have;
            if (fetch(p, from, file, have, before, total, progress, why) || have > was) {
                failures = 0;  // a piece done, or some of it: on from where it is
                continue;
            }
            ++failures;
            source = 1 - source;
            Sleep(1000);
        }
        CloseHandle(file);
        if (have < f.size) {
            error = why.empty() ? "the download stopped" : why;
            return false;
        }
        progress(before + have, total);
        if (!hashOk(part, f.sha256)) {
            DeleteFileW(part.c_str());
            error = std::string(f.name) + " came damaged (its SHA-256 differs) - try again";
            return false;
        }
        if (!MoveFileExW(part.c_str(), final.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            error = "cannot name the model (" + std::to_string(GetLastError()) + ")";
            return false;
        }
        before += f.size;
    }
    progress(total, total);
    return true;
}

}  // namespace uagfx::voice
