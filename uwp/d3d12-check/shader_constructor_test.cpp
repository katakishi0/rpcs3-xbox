#include <d3dcompiler.h>
#include <wrl/client.h>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include "Emu/RSX/D3D12/D3D12ShaderSplat.h"
#include "Emu/RSX/D3D12/D3D12FragmentBuiltins.h"

static bool compiles(const std::string& source)
{
    Microsoft::WRL::ComPtr<ID3DBlob> code, errors;
    const auto hr = D3DCompile(source.data(), source.size(), "constructor-test", nullptr, nullptr,
        "main", "ps_5_0", 0, 0, &code, &errors);
    if (FAILED(hr) && errors) std::cerr << static_cast<const char*>(errors->GetBufferPointer());
    return SUCCEEDED(hr);
}

int main(int argc, char** argv)
{
    const std::string original = R"(
float scalar(float a, float b) { return a+b; }
float4 main(float4 p:SV_Position):SV_Target {
    float4 a = float4(asfloat(asuint(p.x)));
    float4 b = float4(scalar(p.y, p.z));
    float4 c = float4(float4(p));
    int2 i = int2((int)p.w);
    uint3 u = uint3((uint)p.x);
    bool2 flags = bool2(p.y > 0);
    return float4((a+b+c).xy, i.x+u.z, flags.y ? 1. : 0.);
})";
    const auto converted = d3d12::cast_single_argument_vectors(original);
    // Nested function commas must not suppress a scalar cast; the outer
    // four-component constructor must remain a constructor.
    if (converted.find("((float4)(scalar(p.y, p.z)))") == std::string::npos ||
        converted.find("return float4((a+b+c).xy, i.x+u.z,") == std::string::npos ||
        !compiles(converted)) return 1;
    if (d3d12::cast_single_argument_vectors("myfloat4(x)") != "myfloat4(x)") return 2;
    if (d3d12::cast_single_argument_vectors(converted) != converted) return 3;
    if (argc > 1)
    {
        std::ifstream input(argv[1], std::ios::binary);
        if (!input) return 4;
        const std::string captured{std::istreambuf_iterator<char>(input), {}};
        const std::string helpers = (captured.find("void _kill(") == std::string::npos ? std::string(d3d12::fragment_discard) : "") +
            (captured.find("float4 srgb_to_linear(") == std::string::npos ? std::string(d3d12::fragment_color_conversion) : "");
        const auto lighting = captured.find("float4 _builtin_lif(") == std::string::npos ? std::string(d3d12::rsx_lighting) : "";
        if (!compiles(helpers + lighting +
            d3d12::cast_single_argument_vectors(captured))) return 5;
    }
    std::cout << "D3D12_SHADER_CONSTRUCTOR_PASS\n";
}
