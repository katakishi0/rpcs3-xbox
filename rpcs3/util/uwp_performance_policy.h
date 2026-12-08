#pragma once
#ifdef RPCS3_UWP
#include <Windows.h>
namespace utils
{
// Keep emulation timing independent of Windows' occlusion/EcoQoS heuristics.
// Only this process is affected; the previous OS policy is restored on stop.
class uwp_performance_policy
{
    PROCESS_POWER_THROTTLING_STATE previous{};
    bool active = false;
    bool timers = false;
public:
    uwp_performance_policy() = default;
    uwp_performance_policy(const uwp_performance_policy&) = delete;
    uwp_performance_policy& operator=(const uwp_performance_policy&) = delete;
    ~uwp_performance_policy() { reset(); }
    bool enable() noexcept
    {
        if (active) return true;
        previous = {};
        previous.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
        if (!GetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &previous, sizeof(previous))) return false;
        auto desired = previous;
        constexpr ULONG execution = 0x1; // PROCESS_POWER_THROTTLING_EXECUTION_SPEED
        constexpr ULONG ignore_resolution = 0x4; // Windows 11 IGNORE_TIMER_RESOLUTION
        desired.ControlMask |= execution | ignore_resolution;
        desired.StateMask &= ~(execution | ignore_resolution);
        if (SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &desired, sizeof(desired)))
        {
            active = timers = true;
            return true;
        }
        // Older supported systems may not implement the Windows 11 timer bit.
        desired = previous;
        desired.ControlMask |= execution;
        desired.StateMask &= ~execution;
        active = !!SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &desired, sizeof(desired));
        timers = false;
        return active;
    }
    bool honors_timer_resolution() const noexcept { return active && timers; }
    void reset() noexcept
    {
        if (active) SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &previous, sizeof(previous));
        active = timers = false;
    }
};
}
#endif
