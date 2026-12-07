#include "Emu/RSX/D3D12/D3D12UwpPresentation.h"
#include "Emu/RSX/D3D12/d3dx12.h"
#include <winrt/base.h>
#include <cstdio>
#include <stdexcept>

using Microsoft::WRL::ComPtr;

int main()
{
    try
    {
        auto [device, queue] = d3d12::create_uwp_device();
        unsigned frames = 0;
        for (const auto dimensions : {std::pair{1u, 1u}, std::pair{17u, 3u}, std::pair{257u, 5u}, std::pair{17u, 3u}, std::pair{1u, 1u}})
        {
            const auto width = dimensions.first;
            const auto height = dimensions.second;
            const auto desc = CD3DX12_RESOURCE_DESC::Tex2D(DXGI_FORMAT_R8G8B8A8_UNORM,
                width, height, 1, 1, 1, 0, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET);
            const CD3DX12_HEAP_PROPERTIES heap(D3D12_HEAP_TYPE_DEFAULT);
            ComPtr<ID3D12Resource> image;
            winrt::check_hresult(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc,
                D3D12_RESOURCE_STATE_RENDER_TARGET, nullptr, IID_PPV_ARGS(image.GetAddressOf())));
            const D3D12_DESCRIPTOR_HEAP_DESC view_desc{D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 1};
            ComPtr<ID3D12DescriptorHeap> views;
            winrt::check_hresult(device->CreateDescriptorHeap(&view_desc, IID_PPV_ARGS(views.GetAddressOf())));
            const auto view = views->GetCPUDescriptorHandleForHeapStart();
            device->CreateRenderTargetView(image.Get(), nullptr, view);
            ComPtr<ID3D12CommandAllocator> allocator;
            ComPtr<ID3D12GraphicsCommandList> commands;
            winrt::check_hresult(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(allocator.GetAddressOf())));
            winrt::check_hresult(device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, allocator.Get(), nullptr,
                IID_PPV_ARGS(commands.GetAddressOf())));
            const float color[]{0.25f, 0.5f, 0.75f, 1.f};
            commands->ClearRenderTargetView(view, color, 0, nullptr);
            const auto barrier = CD3DX12_RESOURCE_BARRIER::Transition(image.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET,
                D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            commands->ResourceBarrier(1, &barrier);
            winrt::check_hresult(commands->Close());
            ID3D12CommandList* lists[]{commands.Get()};
            queue->ExecuteCommandLists(1, lists);
            // The production presentation function must wait for earlier work on
            // this queue, strip the SDK row padding and restore the resource state.
            ComPtr<ID3D12CommandQueue> other_queue;
            const D3D12_COMMAND_QUEUE_DESC queue_desc{D3D12_COMMAND_LIST_TYPE_DIRECT};
            winrt::check_hresult(device->CreateCommandQueue(&queue_desc, IID_PPV_ARGS(other_queue.GetAddressOf())));
            for (unsigned repeat = 0; repeat < 4; ++repeat)
            {
                auto frame = d3d12::readback_uwp_frame(device.Get(), repeat < 2 ? queue.Get() : other_queue.Get(), image.Get());
                if (frame.width != width || frame.height != height || frame.pixels.size() != std::size_t(width) * height * 4)
                    throw std::runtime_error("Invalid frame dimensions/pitch");
                for (std::size_t i = 0; i < frame.pixels.size(); i += 4)
                    if (frame.pixels[i] != 191 || frame.pixels[i+1] != 128 || frame.pixels[i+2] != 64 || frame.pixels[i+3] != 255)
                        throw std::runtime_error("Incorrect RGBA to BGRA conversion or row padding");
                ++frames;
            }
        }
        if (frames != 20) throw std::runtime_error("Unexpected frame callback count");
        std::puts("D3D12_PRESENTATION_PASS: 20 frames, grow/shrink sizes, queue changes, BGRA conversion, padded rows, queue synchronization, repeat readback");
        return 0;
    }
    catch (const winrt::hresult_error& e)
    {
        std::fprintf(stderr, "D3D12 presentation failed: 0x%08x\n", unsigned(e.code().value));
    }
    catch (const std::exception& e)
    {
        std::fprintf(stderr, "%s\n", e.what());
    }
    return 1;
}
