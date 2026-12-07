#include "Emu/RSX/D3D12/D3D12GuestPages.h"
#include <map>
#include <cstdio>
#include <stdexcept>
int main()
{
    using P = d3d12::guest_protection;
    std::map<unsigned, P> memory;
    unsigned calls = 0;
    d3d12::guest_pages pages([&](unsigned address, unsigned long long bytes, P mode)
    {
        ++calls;
        for (unsigned long long offset = 0; offset < bytes; offset += 4096) memory[address + unsigned(offset)] = mode;
    });
    const auto require = [](bool ok) { if (!ok) throw std::runtime_error("Guest page protection mismatch"); };
    pages.set(1, 0x1000, 4096 * 1024, P::readonly, false);
    require(calls == 1 && memory.size() == 1024);
    pages.set(1, 0x1000, 4096 * 1024, P::readonly, false);
    require(calls == 1);
    pages.set(2, 0x2000, 4096, P::inaccessible, true);
    require(memory[0x2000] == P::inaccessible);
    pages.remove(1);
    require(memory[0x1000] == P::writable && memory[0x2000] == P::inaccessible && memory[0x3000] == P::writable);
    pages.set(3, 0x2fff, 2, P::readonly, false);
    require(memory[0x2000] == P::inaccessible && memory[0x3000] == P::readonly);
    require(pages.surface_hits(0x2000, 1).size() == 1);
    pages.remove(2);
    require(memory[0x2000] == P::readonly);
    pages.set(3, 0x5000, 4096, P::readonly, false);
    require(memory[0x2000] == P::writable && memory[0x3000] == P::writable && memory[0x5000] == P::readonly);
    pages.clear();
    for (const auto& [address, mode] : memory) require(mode == P::writable);
    std::puts("D3D12_GUEST_PAGES_PASS batching=1024 overlap=preserved idempotent=pass relocation=pass");
}
