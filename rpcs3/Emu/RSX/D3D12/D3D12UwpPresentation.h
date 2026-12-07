#pragma once

#include <d3d12.h>
#include <wrl/client.h>
#include <utility>

#include <cstdint>
#include <vector>

namespace d3d12
{
std::pair<Microsoft::WRL::ComPtr<ID3D12Device>, Microsoft::WRL::ComPtr<ID3D12CommandQueue>> create_uwp_device();
struct cpu_frame
{
    std::vector<std::uint8_t> pixels;
    std::uint32_t width, height;
};
cpu_frame readback_uwp_frame(ID3D12Device* device, ID3D12CommandQueue* queue, ID3D12Resource* image);
}
