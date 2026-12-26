// 3.0.27-beta.73 (F176; core/heap_rooms, core/first_use): the game's textures in shared pieces of the card's memory -
// each with memory of its own took the system 0.5 ms of the renderer's thread, and there are hundreds of them a map.
// 3.0.27-beta.74: their AI pictures and their reliefs likewise
#include <windows.h>

#include <d3d12.h>

#include <algorithm>
#include <cstring>
#include <utility>
#include <vector>

#include "core/first_use.hpp"
#include "win/gpu/impl.hpp"
#include "win/log.hpp"

namespace uagfx::gpu {

namespace {
const char* const kRowNames[] = {"the game's textures", "their AI pictures", "their reliefs"};
constexpr int kEmptySeconds = 10;  // a map left empties its heaps; the next one's AI pictures come in 1-5 s after it
uint64_t heapBytes(const heaprooms::Rooms& of) { return uint64_t(of.size()) * heaprooms::kBlock; }
}  // namespace

// 3.0.27-beta.74: a heap is so many of the row's commonest pictures, nothing of it over. In 16 MB, as the game's own
// have, there are two of the AI's of 1024x1024 (5.4 MB) and a third of it empty: of 330 pictures of the game's sizes
// made four times as large - 1.5 GB - 0.6 more
void Renderer::Impl::sizeRooms() {
    const auto of = [this](int count, int side, DXGI_FORMAT format, D3D12_RESOURCE_FLAGS flags) {
        int levels = 1;
        while (side >> levels) ++levels;
        const D3D12_RESOURCE_DESC d = texture2D(side, side, levels, format, flags, 1);
        return heaprooms::Rooms(heaprooms::blocksOf(device->GetResourceAllocationInfo(0, 1, &d).SizeInBytes, count));
    };
    roomRows[kRowAi].rooms = of(6, 1024, DXGI_FORMAT_B8G8R8A8_UNORM, D3D12_RESOURCE_FLAG_NONE);
    roomRows[kRowReliefs].rooms = of(12, materialSide, DXGI_FORMAT_R8G8B8A8_UNORM,
                                     D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET);
}

bool Renderer::Impl::openRoomHeap(uint8_t row) {
    static_assert(sizeof kRowNames / sizeof *kRowNames == kRows, "a name for each row");
    RoomRow& of = roomRows[row];
    D3D12_HEAP_DESC d{};
    d.SizeInBytes = heapBytes(of.rooms);
    d.Properties.Type = D3D12_HEAP_TYPE_DEFAULT;
    d.Alignment = D3D12_DEFAULT_RESOURCE_PLACEMENT_ALIGNMENT;
    d.Flags = row == kRowReliefs ? D3D12_HEAP_FLAG_ALLOW_ONLY_RT_DS_TEXTURES
                                 : D3D12_HEAP_FLAG_ALLOW_ONLY_NON_RT_DS_TEXTURES;
    ID3D12Heap* made = nullptr;
    const HRESULT hr = device->CreateHeap(&d, __uuidof(ID3D12Heap), reinterpret_cast<void**>(&made));
    if (FAILED(hr) || !made) {
        LOG_INFO("the card's memory: no piece of %.0f MB for %s (0x%08lX) - each with memory of its own till the next "
                 "map", double(d.SizeInBytes) / 1048576.0, kRowNames[row], static_cast<unsigned long>(hr));
        of.none = true;
        return false;
    }
    const size_t number = size_t(of.rooms.open());
    if (number >= of.heaps.size()) of.heaps.resize(number + 1);
    of.heaps[number] = made;
    return true;
}

ID3D12Resource* Renderer::Impl::placedTexture(uint8_t row, const D3D12_RESOURCE_DESC& d, D3D12_RESOURCE_STATES state,
                                              Place& place) {
    RoomRow& of = roomRows[row];
    if (of.none) return nullptr;
    const D3D12_RESOURCE_ALLOCATION_INFO need = device->GetResourceAllocationInfo(0, 1, &d);
    if (need.SizeInBytes >= heaprooms::kAlone || need.Alignment > heaprooms::kBlock) return nullptr;  // (~0: none such)
    heaprooms::Room at = of.rooms.take(need.SizeInBytes);
    if (!at && openRoomHeap(row)) at = of.rooms.take(need.SizeInBytes);
    if (!at) return nullptr;
    ID3D12Resource* r = nullptr;
    const HRESULT hr = device->CreatePlacedResource(of.heaps[size_t(at.heap)], at.at(), &d, state, nullptr,
                                                    __uuidof(ID3D12Resource), reinterpret_cast<void**>(&r));
    if (FAILED(hr) || !r) {
        of.rooms.give(at);
        return nullptr;
    }
    static_cast<heaprooms::Room&>(place) = at;
    place.row = row;
    return r;
}

ID3D12Resource* Renderer::Impl::pictureTexture(uint8_t row, const D3D12_RESOURCE_DESC& d,
                                               D3D12_RESOURCE_STATES state, Place& place) {
    ID3D12Resource* r = placedTexture(row, d, state, place);
    if (!r) {
        D3D12_HEAP_PROPERTIES heap{};
        heap.Type = D3D12_HEAP_TYPE_DEFAULT;
        const HRESULT hr = device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &d, state, nullptr,
                                                           __uuidof(ID3D12Resource), reinterpret_cast<void**>(&r));
        return SUCCEEDED(hr) ? r : nullptr;
    }
    flushDraws();  // the draws gathered so far go before it
    if (place.used) {
        D3D12_RESOURCE_BARRIER b{};
        b.Type = D3D12_RESOURCE_BARRIER_TYPE_ALIASING;  // the memory its own from here on in the list
        b.Aliasing.pResourceAfter = r;
        list->ResourceBarrier(1, &b);
    }
    if (d.Flags & D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET) list->DiscardResource(r, nullptr);  // so its life begins
    return r;
}

std::string Renderer::Impl::roomWords() const {
    std::string all = "in shared pieces of the card's memory";
    for (int row = 0; row < kRows; ++row) {
        const heaprooms::Rooms& r = roomRows[row].rooms;
        all += std::string(row ? ", " : " ") + kRowNames[row] + " " + std::to_string(r.heaps()) + " (" +
               std::to_string(uint64_t(r.blocks()) * heaprooms::kBlock >> 20) + " of " +
               std::to_string(uint64_t(r.heaps()) * heapBytes(r) >> 20) + " MB)";
    }
    return all;
}

void Renderer::Impl::settleMade(const FrameRecord& record) {
    if (madeOver.empty()) return;
    std::vector<D3D12_RESOURCE_BARRIER> barriers;
    for (const firstuse::Made& m : madeOver) {
        const auto it = textures.find(m.id);
        if (it == textures.end()) continue;
        D3D12_RESOURCE_BARRIER b{};
        b.Type = D3D12_RESOURCE_BARRIER_TYPE_ALIASING;
        b.Aliasing.pResourceAfter = it->second.resource;
        barriers.push_back(b);
    }
    if (!barriers.empty()) list->ResourceBarrier(UINT(barriers.size()), barriers.data());
    for (uint32_t id : firstuse::toClear(madeOver, record)) {
        const auto it = textures.find(id);
        if (it != textures.end()) clearTexels(it->second);
    }
    madeOver.clear();
}

void Renderer::Impl::clearTexels(Texture& t) {
    transition(t.resource, t.state, D3D12_RESOURCE_STATE_COPY_DEST);
    for (int level = 0; level < t.levels; ++level) {
        const UINT w = UINT(std::max(1, t.width >> level)), h = UINT(std::max(1, t.height >> level));
        const UINT pitch = (w * 4 + D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1) / D3D12_TEXTURE_DATA_PITCH_ALIGNMENT *
                           D3D12_TEXTURE_DATA_PITCH_ALIGNMENT;
        const Upload up = allocUpload(UINT64(pitch) * h, D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT);
        if (!up.cpu) return;  // no room (told in the log): as it is
        std::memset(up.cpu, 0, size_t(pitch) * h);
        D3D12_TEXTURE_COPY_LOCATION src{}, dst{};
        src.pResource = slots[slot].upload;
        src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        src.PlacedFootprint.Offset = up.offset;
        src.PlacedFootprint.Footprint = {DXGI_FORMAT_B8G8R8A8_UNORM, w, h, 1, pitch};
        dst.pResource = t.resource;
        dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        dst.SubresourceIndex = UINT(level);
        list->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
    }
    transition(t.resource, t.state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);  // its own texels come after these
}

void Renderer::Impl::closeRooms() {
    const ULONGLONG now = GetTickCount64();
    if (now - roomsSeen < 1000) return;
    roomsSeen = now;
    std::vector<IUnknown*> heaps;
    uint64_t bytes = 0;
    for (RoomRow& of : roomRows)  // one of the game's own kept in any case
        for (int h : of.rooms.close(&of == &roomRows[kRowGame] ? 1 : 0, kEmptySeconds)) {
            heaps.push_back(std::exchange(of.heaps[size_t(h)], nullptr));
            bytes += heapBytes(of.rooms);
        }
    if (heaps.empty()) return;
    LOG_INFO("the card's memory: %zu shared piece(s), %.0f MB, empty for %d s - back to the system", heaps.size(),
             double(bytes) / 1048576.0, kEmptySeconds);
    letGo.give(heaps);  // after the textures that were in them, as those go
}

}  // namespace uagfx::gpu
