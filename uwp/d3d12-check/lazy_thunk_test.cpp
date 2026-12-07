#include <cstddef>
#include <cstdio>

// Parsed by the same generator as the application's real lazy imports.
#if 0
X(K32, uwp_test_thunk, ignored)
#endif

struct lazy_desc { const void* dll; const char* name; void* fallback; void* target; };
static_assert(offsetof(lazy_desc, target) == 24);
extern "C" {
lazy_desc uwp_lazy_uwp_test_thunk{};
double uwp_test_thunk(int, double, int, double, int, double, int, double);
}
static int resolutions = 0;
static double target(int a, double b, int c, double d, int e, double f, int g, double h)
{
    return a + b * 2 + c * 3 + d * 4 + e * 5 + f * 6 + g * 7 + h * 8;
}
extern "C" void* uwp_lazy_resolve(lazy_desc* desc)
{
    ++resolutions;
    return desc->target = reinterpret_cast<void*>(&target);
}
int main()
{
    for (int n = 0; n < 100; ++n)
        if (uwp_test_thunk(n, 2.5, 3, 4.5, 5, 6.5, 7, 8.5) != target(n, 2.5, 3, 4.5, 5, 6.5, 7, 8.5)) return 1;
    if (resolutions != 1) return 2;
    std::puts("UWP_LAZY_THUNK_PASS: first-call resolution, cached path, integer/FP registers and stack arguments");
}
