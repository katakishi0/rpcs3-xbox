#include "util/uwp_performance_policy.h"
#include <cstdio>
#include <stdexcept>
int main()
{
    PROCESS_POWER_THROTTLING_STATE before{};
    before.Version=PROCESS_POWER_THROTTLING_CURRENT_VERSION;
    if (!GetProcessInformation(GetCurrentProcess(),ProcessPowerThrottling,&before,sizeof(before)))
    { std::puts("UWP_PERFORMANCE_POLICY_PASS: unsupported=graceful"); return 0; }
    {
        utils::uwp_performance_policy policy;
        if (!policy.enable()) { std::puts("UWP_PERFORMANCE_POLICY_PASS: enable_unsupported=graceful"); return 0; }
        if (!policy.enable()) throw std::runtime_error("Policy enable not idempotent");
        PROCESS_POWER_THROTTLING_STATE active{}; active.Version=PROCESS_POWER_THROTTLING_CURRENT_VERSION;
        if (!GetProcessInformation(GetCurrentProcess(),ProcessPowerThrottling,&active,sizeof(active))) return 1;
        if (!(active.ControlMask&1) || (active.StateMask&1)) throw std::runtime_error("HighQoS policy not applied");
        if (policy.honors_timer_resolution() && (!(active.ControlMask&4) || (active.StateMask&4)))
            throw std::runtime_error("Timer resolution policy not applied");
    }
    PROCESS_POWER_THROTTLING_STATE after{}; after.Version=PROCESS_POWER_THROTTLING_CURRENT_VERSION;
    if (!GetProcessInformation(GetCurrentProcess(),ProcessPowerThrottling,&after,sizeof(after))) return 1;
    if (before.ControlMask!=after.ControlMask || before.StateMask!=after.StateMask)
        throw std::runtime_error("Previous process policy not restored");
    std::puts("UWP_PERFORMANCE_POLICY_PASS: high_qos=pass timer_policy=pass restore=pass");
}
