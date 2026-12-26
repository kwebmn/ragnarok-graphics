// 3.0.27-beta.73 (F176; core/heap_rooms, core/first_use): the game's textures in shared pieces of the card's memory -
// each with memory of its own took the system 0.5 ms of the renderer's thread, and there are hundreds of them a map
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

bool Renderer::Impl::openRoomHeap() {
    D3D12_HEAP_DESC d{};
    d.SizeInBytes = uint64_t(heaprooms::kBlocks) * heaprooms::kBlock;
    d.Properties.Type = D3D12_HEAP_TYPE_DEFAULT;
    d.Alignment = D3D12_DEFAULT_RESOURCE_PLACEMENT_ALIGNMENT;
    d.Flags = D3D12_HEAP_FLAG_ALLOW_ONLY_NON_RT_DS_TEXTURES;
    ID3D12Heap* made = nullptr;
    const HRESULT hr = device->CreateHeap(&d, __uuidof(ID3D12Heap), reinterpret_cast<void**>(&made));
    if (FAILED(hr) || !made) {
        LOG_INFO("the game's textures: no piece of %.0f MB of the card's memory for them (0x%08lX) - each with memory "
                 "of its own till the next map", double(d.SizeInBytes) / 1048576.0, static_cast<unsigned long>(hr));
        noRooms = true;
        return false;
    }
    const size_t number = size_t(rooms.open());
    if (number >= roomHeaps.size()) roomHeaps.resize(number + 1);
    roomHeaps[number] = made;
    return true;
}

ID3D12Resource* Renderer::Impl::roomTexture(int width, int height, int levels, heaprooms::Room& room) {
    if (noRooms) return nullptr;
    const D3D12_RESOURCE_DESC d =
        texture2D(width, height, levels, DXGI_FORMAT_B8G8R8A8_UNORM, D3D12_RESOURCE_FLAG_NONE, 1);
    const D3D12_RESOURCE_ALLOCATION_INFO need = device->GetResourceAllocationInfo(0, 1, &d);
    if (need.SizeInBytes >= heaprooms::kAlone || need.Alignment > heaprooms::kBlock) return nullptr;  // (~0: none such)
    heaprooms::Room at = rooms.take(need.SizeInBytes);
    if (!at && openRoomHeap()) at = rooms.take(need.SizeInBytes);
    if (!at) return nullptr;
    ID3D12Resource* r = nullptr;
    const HRESULT hr = device->CreatePlacedResource(roomHeaps[size_t(at.heap)], at.at(), &d,
                                                    D3D12_RESOURCE_STATE_COPY_DEST, nullptr, __uuidof(ID3D12Resource),
                                                    reinterpret_cast<void**>(&r));
    if (FAILED(hr) || !r) {
        rooms.give(at);
        return nullptr;
    }
    room = at;
    return r;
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
    std::vector<IUnknown*> heaps;
    for (int h : rooms.close(1)) heaps.push_back(std::exchange(roomHeaps[size_t(h)], nullptr));  // one for the next map
    if (!heaps.empty()) letGo.give(heaps);  // after the textures that were in them, as those go
}

}  // namespace uagfx::gpu
