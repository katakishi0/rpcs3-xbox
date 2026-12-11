#pragma once

// Fork-local diagnostics. The callback surface remains for compatibility with the UWP shell and
// emulator core, but this fork never uploads telemetry, logs, game identifiers, console identifiers
// or performance reports. Normal emulator logs remain in local app storage.

#include <string>
#include <string_view>

namespace cfg
{
	class _bool;
}

namespace uwp_telemetry
{
	enum class consent
	{
		unknown,
		yes, // retained for compatibility; this fork never enables uploads
		no,
	};

		// Emulator thread, once the local log file is set up.
	void init(const std::string& local_dir);

		// Always empty in this fork. Kept for compatibility with existing UI state structures.
	const std::string& install_id();
	consent get_consent();
		// Retained for compatibility. Both values keep network diagnostics disabled.
	void set_consent(bool yes);

		// Legacy setting retained for old configuration files; it is always false.
	cfg::_bool& setting();

	// Emulator callbacks (Emu.on_run / on_stop): a game, homebrew or the XMB started or stopped.
	void on_game_started();
	void on_game_stopped();
	// UI thread: the app was suspended (Xbox Home) or resumed. A run that is suspended and never
	// resumed was ended by the system or the user, which the next start reports as an exit, not a crash.
	void on_suspend();
	void on_resume();
	// A fatal log line or report_fatal_error. Safe to call from the log listener: only queues work.
	void on_fatal(std::string_view text);

		// Root certificates used by the independent GitHub release update checker.
	std::string_view tls_roots();

		// Legacy strings retained for ABI/source compatibility; the fork no longer shows a prompt.
	std::string consent_title();
	std::string consent_text();
}
