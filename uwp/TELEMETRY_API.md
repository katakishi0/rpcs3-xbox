# Fork telemetry policy

This fork does not implement a telemetry upload API.

`uwp/app/uwp_telemetry.cpp` retains the callback surface used by the UWP shell and emulator core, but all callbacks are local-only. The fork does not send events, logs, game identifiers, console identifiers, performance reports, crash reports, or anonymous installation identifiers to the parent developer's server or any other telemetry endpoint.

Normal emulator diagnostics remain in the app's local storage:

- `LocalState/rpcs3/RPCS3.log`
- `LocalState/rpcs3/RPCS3.prev.log`
- `LocalState/mesa.log`
- `LocalState/memory.log`

`uwp/app/uwp_telemetry_scrub.cpp` and its host test remain available for local diagnostic tooling. They do not imply that an upload path exists.

The release update checker is a separate feature. It reads GitHub release metadata from the URL documented in `uwp/app/uwp_update.cpp`. It does not send telemetry or diagnostic data.
