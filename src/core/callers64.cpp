#include "core/callers64.hpp"

#include <algorithm>
#include <cstring>

namespace uagfx::callers64 {

namespace {
constexpr uint32_t kMostFunctions = 1u << 20;
constexpr int kMostPieces = 32;  // a function in pieces, one going on with the other

uint32_t u32At(const uint8_t* p) {
    uint32_t v = 0;
    std::memcpy(&v, p, 4);
    return v;
}
}  // namespace

Walker::Image& Walker::imageOf(const stackscan::Module& m) {
    const auto made = images_.try_emplace(m.name + "@" + std::to_string(m.base));
    Image& image = made.first->second;
    if (!made.second) return image;
    uint8_t dos[64], pe[24 + 112 + 32];  // to the end of its table of tables' fourth: the exceptions'
    if (!bytesAt(m.base, dos, sizeof dos) || dos[0] != 'M' || dos[1] != 'Z') return image;
    if (!bytesAt(m.base + u32At(dos + 60), pe, sizeof pe) || std::memcmp(pe, "PE\0\0", 4) != 0) return image;
    if (pe[24] != 0x0B || pe[25] != 0x02) return image;  // a 64-bit one's
    const uint32_t at = u32At(pe + 24 + 112 + 24), size = u32At(pe + 24 + 112 + 28);
    const uint32_t count = std::min(size / 12, kMostFunctions);
    std::vector<uint8_t> raw(size_t(count) * 12);
    if (!count || !bytesAt(m.base + at, raw.data(), raw.size())) return image;
    image.functions.resize(count);
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t* p = raw.data() + size_t(i) * 12;
        image.functions[i] = {u32At(p), u32At(p + 4), u32At(p + 8)};
    }
    return image;
}

const Walker::Frame& Walker::frameOf(Image& image, uint64_t base, uint32_t info) {
    const auto made = image.frames.try_emplace(info);
    Frame& f = made.first->second;
    if (!made.second) return f;
    uint8_t head[4], codes[2 * 256 + 12] = {};
    if (!bytesAt(base + info, head, sizeof head)) return f;
    const size_t count = head[2], rest = (count + 1) / 2 * 4;
    const bool more = (head[0] >> 3) & 4;
    if (!bytesAt(base + info + 4, codes, more ? rest + 12 : count * 2)) return f;
    f.frame = head[3] & 15, f.offset = uint32_t(head[3] >> 4) * 16;
    if (more) f.rest = {u32At(codes + rest), u32At(codes + rest + 4), u32At(codes + rest + 8)};
    static constexpr uint8_t kSlots[16] = {1, 2, 1, 1, 2, 3, 2, 3, 2, 3, 1, 1, 1, 1, 1, 1};
    for (size_t i = 0; i < count;) {
        const uint8_t* c = codes + i * 2;
        const int did = c[1] & 15, with = c[1] >> 4;
        const size_t slots = did == 1 && with ? 3 : kSlots[did];
        if (i + slots > count) return f;  // cut short: not known
        const uint32_t next = slots > 1 ? uint32_t(c[2] | c[3] << 8) : 0, wide = slots > 2 ? u32At(c + 2) : 0;
        Step s;
        s.after = c[0], s.which = uint8_t(with);
        if (did == 0) s.did = Did::Pushed;
        if (did == 1) s.did = Did::Took, s.bytes = with ? wide : next * 8;
        if (did == 2) s.did = Did::Took, s.bytes = uint32_t(with) * 8 + 8;
        if (did == 3) s.did = Did::SetFrame;
        if (did == 4) s.did = Did::Saved, s.bytes = next * 8;
        if (did == 5) s.did = Did::Saved, s.bytes = wide;
        if (did == 10) return f;  // the system's own way in: nothing past it is a caller
        f.steps.push_back(s);
        i += slots;
    }
    f.known = true;
    return f;
}

std::vector<Caller> Walker::walk(Registers r, const uint64_t* words, size_t count,
                                 const std::vector<stackscan::Module>& images, size_t most) {
    std::vector<Caller> out;
    uint64_t& top = r.of[4];
    const uint64_t low = top;
    const auto word = [&](uint64_t at, uint64_t& v) {
        if (at < low || (at - low) % 8 || (at - low) / 8 >= count) return false;
        v = words[(at - low) / 8];
        return true;
    };
    while (out.size() < most) {
        size_t m = 0;
        while (m < images.size() && (r.rip < images[m].base || r.rip - images[m].base >= images[m].size)) ++m;
        if (m == images.size()) break;
        const uint64_t base = images[m].base;
        const uint32_t place = uint32_t(r.rip - base);
        Image& image = imageOf(images[m]);
        auto f = std::upper_bound(image.functions.begin(), image.functions.end(), place,
                                  [](uint32_t at, const Function& of) { return at < of.begin; });
        const bool in = f != image.functions.begin() && place < (--f)->end;
        out.push_back({int(m), in ? f->begin : 0, place});
        const uint64_t was = top;
        if (in) {  // one of no table moves nothing: its caller's place lies at the top
            uint32_t begin = f->begin, info = f->info;
            uint64_t frame = 0;
            for (int piece = 0; info && piece < kMostPieces; ++piece) {
                const Frame& u = frameOf(image, base, info);
                if (!u.known) return out;
                // of the piece it stands in: what is done by there; of the ones that goes on with: all, far behind it
                const auto done = [&](const Step& s) { return s.after <= place - begin; };
                if (piece == 0) {
                    const bool set = std::any_of(u.steps.begin(), u.steps.end(), [&](const Step& s) {
                        return s.did == Did::SetFrame && done(s);
                    });
                    frame = set ? r.of[u.frame] - u.offset : top;
                }
                for (const Step& s : u.steps) {
                    if (!done(s)) continue;
                    if (s.did == Did::Pushed) word(top, r.of[s.which]), top += 8;
                    if (s.did == Did::Took) top += s.bytes;
                    if (s.did == Did::SetFrame) top = r.of[u.frame] - u.offset;
                    if (s.did == Did::Saved) word(frame + s.bytes, r.of[s.which]);
                }
                begin = u.rest.begin, info = u.rest.info;
            }
        }
        if (!word(top, r.rip)) break;
        top += 8;
        if (top <= was) break;  // a register's place not to be trusted: no way outwards
    }
    return out;
}

}  // namespace uagfx::callers64
