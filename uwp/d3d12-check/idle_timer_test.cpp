#include "util/uwp_idle_wait.h"
#include <chrono>
#include <cstdio>
#include <stdexcept>
#include <initializer_list>
int main()
{
    if (utils::uwp_idle_wait(0) || utils::uwp_idle_wait(50001)) return 1;
    for (unsigned delay : {500u, 1500u, 5000u})
    {
        const auto start=std::chrono::steady_clock::now();
        if (utils::uwp_frame_wait(delay) && std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count() < delay)
            throw std::runtime_error("Frame pacing returned before deadline");
    }
    unsigned supported = 0;
    double sum = 0;
    for (unsigned i = 0; i < 64; ++i)
    {
        const auto start = std::chrono::steady_clock::now();
        if (!utils::uwp_idle_wait(200)) continue;
        const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now()-start).count();
        if (us < 150) throw std::runtime_error("Idle timer returned before its deadline");
        sum += us; ++supported;
    }
    std::printf("UWP_IDLE_TIMER_PASS: high_resolution_waits=%u mean_us=%.1f fallback=%u\n", supported, supported ? sum/supported : 0, !supported);
}
