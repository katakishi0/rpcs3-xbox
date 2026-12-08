#include "Emu/RSX/D3D12/D3D12StreamingHeap.h"
#include "Emu/RSX/D3D12/D3D12UwpPresentation.h"
#include "Emu/RSX/D3D12/d3dx12.h"
#include <winrt/base.h>
#include <vector>
#include <cstdio>
#include <stdexcept>
using Microsoft::WRL::ComPtr;
int main()
{
    auto [device, queue] = d3d12::create_uwp_device();
    std::vector<ComPtr<ID3D12Resource>> retained;
    d3d12::streaming_heap upload;
    upload.init(device.Get(), 1024, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
    upload.set_retainer([&](ComPtr<ID3D12Resource> old) { retained.push_back(std::move(old)); });
    const auto first = upload.alloc<256>(512);
    auto* before = upload.map<unsigned>(first);
    *before = 0x12345678;
    upload.unmap();
    if (upload.map<unsigned>(first) != before) throw std::runtime_error("Upload mapping not persistent");
    upload.unmap();
    ComPtr<ID3D12Resource> readback;
    const CD3DX12_HEAP_PROPERTIES heap(D3D12_HEAP_TYPE_READBACK);
    const auto desc = CD3DX12_RESOURCE_DESC::Buffer(8);
    winrt::check_hresult(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc,
        D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(readback.GetAddressOf())));
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> commands;
    winrt::check_hresult(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(allocator.GetAddressOf())));
    winrt::check_hresult(device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, allocator.Get(), nullptr, IID_PPV_ARGS(commands.GetAddressOf())));
    commands->CopyBufferRegion(readback.Get(), 0, upload.get_heap(), first, 4);
    const auto second = upload.alloc<256>(4096);
    *upload.map<unsigned>(second) = 0x9abcdef0;
    upload.unmap();
    if (retained.empty()) throw std::runtime_error("Old upload generation not retained");
    commands->CopyBufferRegion(readback.Get(), 4, upload.get_heap(), second, 4);
    winrt::check_hresult(commands->Close());
    ID3D12CommandList* lists[]{commands.Get()}; queue->ExecuteCommandLists(1, lists);
    ComPtr<ID3D12Fence> fence;
    winrt::check_hresult(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(fence.GetAddressOf())));
    winrt::handle event(CreateEventExW(nullptr, nullptr, 0, SYNCHRONIZE | EVENT_MODIFY_STATE));
    if (!event) winrt::throw_last_error();
    winrt::check_hresult(fence->SetEventOnCompletion(1, event.get()));
    winrt::check_hresult(queue->Signal(fence.Get(), 1));
    while (fence->GetCompletedValue() < 1)
    {
        if (WaitForSingleObjectEx(event.get(), 1000, FALSE) == WAIT_FAILED) winrt::throw_last_error();
        winrt::check_hresult(device->GetDeviceRemovedReason());
    }
    unsigned* words = nullptr;
    const D3D12_RANGE range{0,8}; winrt::check_hresult(readback->Map(0, &range, reinterpret_cast<void**>(&words)));
    if (words[0] != 0x12345678 || words[1] != 0x9abcdef0) throw std::runtime_error("GPU upload generation data mismatch");
    const D3D12_RANGE written{0,0}; readback->Unmap(0, &written);
    upload.reset_completed(); retained.clear();
    std::puts("D3D12_STREAMING_UPLOAD_PASS: persistent_mapping=pass growth=pass old_generation_gpu_copy=pass");
}
