#pragma once
#ifdef RPCS3_UWP
#include <Windows.h>
#include <cstdint>
#include <chrono>
namespace utils
{
// Process-local high-resolution idle wait. No timer-resolution or system-wide
// scheduling changes. Unsupported devices keep the existing caller fallback.
inline bool uwp_idle_wait(std::uint32_t microseconds)
{
    struct timer_owner
    {
        HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, 0x2 /* HIGH_RESOLUTION */,
            TIMER_MODIFY_STATE | SYNCHRONIZE);
        ~timer_owner() { if (timer) CloseHandle(timer); }
    };
    static thread_local timer_owner timer;
    if (!timer.timer || !microseconds || microseconds > 50000) return false;
    LARGE_INTEGER due{};
    due.QuadPart = -static_cast<LONGLONG>(microseconds) * 10;
    if (!SetWaitableTimer(timer.timer, &due, 0, nullptr, nullptr, FALSE)) return false;
    return WaitForSingleObjectEx(timer.timer, 1000, FALSE) == WAIT_OBJECT_0;
}
// Coarse sleep followed by a bounded final spin avoids missing a vblank
// because an OS timed wait rounded past the renderer's frame deadline.
inline bool uwp_frame_wait(std::uint64_t microseconds)
{
    if (!microseconds || microseconds > 50000) return false;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::microseconds(microseconds);
    constexpr std::uint64_t final_spin_us = 1000;
    if (microseconds > final_spin_us && !uwp_idle_wait(static_cast<std::uint32_t>(microseconds-final_spin_us))) return false;
    while (std::chrono::steady_clock::now() < deadline) YieldProcessor();
    return true;
}
}
#endif
