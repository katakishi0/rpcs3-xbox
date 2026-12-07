#include "D3D12UwpPresentation.h"
#include "d3dx12.h"
#include <winrt/base.h>
#include <stdexcept>

using Microsoft::WRL::ComPtr;

namespace d3d12
{
std::pair<ComPtr<ID3D12Device>, ComPtr<ID3D12CommandQueue>> create_uwp_device()
{
    ComPtr<ID3D12Device> device;
    winrt::check_hresult(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(device.GetAddressOf())));
    const D3D12_COMMAND_QUEUE_DESC desc{D3D12_COMMAND_LIST_TYPE_DIRECT};
    ComPtr<ID3D12CommandQueue> queue;
    winrt::check_hresult(device->CreateCommandQueue(&desc, IID_PPV_ARGS(queue.GetAddressOf())));
    return {std::move(device), std::move(queue)};
}

namespace
{
struct readback_context
{
    ComPtr<ID3D12Device> device;
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<ID3D12Resource> staging;
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> commands;
    ComPtr<ID3D12Fence> fence;
    winrt::handle event;
    UINT64 capacity = 0, serial = 0;
    void prepare(ID3D12Device* owner, ID3D12CommandQueue* producer, UINT64 bytes)
    {
        if (device.Get() != owner || queue.Get() != producer)
        {
            staging.Reset(); commands.Reset(); allocator.Reset(); fence.Reset(); event.close();
            device = owner; queue = producer; capacity = serial = 0;
            winrt::check_hresult(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(allocator.GetAddressOf())));
            winrt::check_hresult(device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, allocator.Get(), nullptr, IID_PPV_ARGS(commands.GetAddressOf())));
            winrt::check_hresult(commands->Close());
            winrt::check_hresult(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(fence.GetAddressOf())));
            event.attach(CreateEventExW(nullptr, nullptr, 0, EVENT_MODIFY_STATE | SYNCHRONIZE));
            if (!event) winrt::throw_last_error();
        }
        // Every previous call waited for this queue's fence before returning.
        // Reusing this allocator and staging allocation cannot race GPU writes.
        if (capacity < bytes)
        {
            staging.Reset();
            const CD3DX12_HEAP_PROPERTIES heap(D3D12_HEAP_TYPE_READBACK);
            const auto buffer = CD3DX12_RESOURCE_DESC::Buffer(bytes);
            winrt::check_hresult(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &buffer,
                D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(staging.GetAddressOf())));
            capacity = bytes;
        }
        winrt::check_hresult(allocator->Reset());
        winrt::check_hresult(commands->Reset(allocator.Get(), nullptr));
    }
};
}

cpu_frame readback_uwp_frame(ID3D12Device* device, ID3D12CommandQueue* queue, ID3D12Resource* image)
{
    const auto desc = image->GetDesc();
    // The existing XAML shell consumes SDR BGRA8. Other output encodings need
    // a color-aware GPU presentation path before they can be enabled here.
    if (desc.Format != DXGI_FORMAT_R8G8B8A8_UNORM) throw std::invalid_argument("UWP presentation requires SDR RGBA8");
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};
    UINT rows = 0;
    UINT64 row_bytes = 0, total_bytes = 0;
    device->GetCopyableFootprints(&desc, 0, 1, 0, &footprint, &rows, &row_bytes, &total_bytes);
    thread_local readback_context context;
    context.prepare(device, queue, total_bytes);
    auto& staging = context.staging;
    auto& commands = context.commands;
    auto transition = CD3DX12_RESOURCE_BARRIER::Transition(image, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_SOURCE);
    commands->ResourceBarrier(1, &transition);
    const CD3DX12_TEXTURE_COPY_LOCATION source(image, 0), destination(staging.Get(), footprint);
    commands->CopyTextureRegion(&destination, 0, 0, 0, &source, nullptr);
    transition = CD3DX12_RESOURCE_BARRIER::Transition(image, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    commands->ResourceBarrier(1, &transition);
    winrt::check_hresult(commands->Close());
    ID3D12CommandList* lists[]{commands.Get()};
    queue->ExecuteCommandLists(1, lists);
    auto& fence = context.fence;
    const UINT64 serial = ++context.serial;
    winrt::check_hresult(queue->Signal(fence.Get(), serial));
    if (fence->GetCompletedValue() < serial)
        winrt::check_hresult(fence->SetEventOnCompletion(serial, context.event.get()));
    while (fence->GetCompletedValue() < serial)
    {
        if (WaitForSingleObjectEx(context.event.get(), 1000, FALSE) == WAIT_FAILED) winrt::throw_last_error();
        winrt::check_hresult(device->GetDeviceRemovedReason());
    }
    winrt::check_hresult(device->GetDeviceRemovedReason());
    void* mapped = nullptr;
    const CD3DX12_RANGE read_range(0, total_bytes);
    winrt::check_hresult(staging->Map(0, &read_range, &mapped));
    const std::uint32_t width = static_cast<std::uint32_t>(desc.Width);
    std::vector<std::uint8_t> pixels(std::size_t(width) * rows * 4);
    for (UINT y = 0; y < rows; ++y)
    {
        const auto* src = static_cast<const std::uint8_t*>(mapped) + footprint.Offset + std::size_t(y) * footprint.Footprint.RowPitch;
        auto* dst = pixels.data() + std::size_t(y) * width * 4;
        for (std::uint32_t x = 0; x < width; ++x)
        {
            dst[x * 4] = src[x * 4 + 2];
            dst[x * 4 + 1] = src[x * 4 + 1];
            dst[x * 4 + 2] = src[x * 4];
            dst[x * 4 + 3] = src[x * 4 + 3];
        }
    }
    const CD3DX12_RANGE written(0, 0);
    staging->Unmap(0, &written);
    return {std::move(pixels), width, rows};
}
}
