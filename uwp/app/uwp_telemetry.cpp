// Fork-local diagnostics for the Xbox port.
//
// This fork never uploads telemetry, logs, game identifiers, console identifiers or performance
// reports to the parent developer's server. The callback surface remains available so the UWP shell
// and emulator core do not need platform-specific conditionals. All normal emulator diagnostics are
// already written to the local RPCS3 and Mesa logs.

#include "stdafx.h"
#include "uwp_telemetry.h"
#include "uwp_telemetry_scrub.h"
#include "Utilities/Config.h"
#include "util/logs.hpp"

LOG_CHANNEL(tel_log, "Telemetry");

namespace uwp_telemetry
{
	namespace
	{
		#include "uwp_telemetry_roots.inc"

		struct telemetry_cfg : cfg::node
		{
			cfg::_bool enabled{this, "Local diagnostics", false};
		};

		telemetry_cfg g_cfg_tel;
		std::string g_install_id;
		consent g_consent = consent::no;
	}

		void init(const std::string& local_dir)
		{
			(void)local_dir;
			g_install_id.clear();
		g_consent = consent::no;
		g_cfg_tel.enabled.from_string("false");
		tel_log.notice("Fork telemetry uploads are disabled; diagnostics remain local");
	}

	std::string_view tls_roots()
	{
		// The certificate bundle is shared with the independent GitHub release update checker.
		return {s_telemetry_roots, sizeof(s_telemetry_roots) - 1};
	}

	const std::string& install_id()
	{
		return g_install_id;
	}

	consent get_consent()
	{
		return g_consent;
	}

	void set_consent(bool yes)
	{
		// Keep the legacy setting harmless for old configuration files. Neither value enables network
			// activity in this fork.
			g_consent = consent::no;
			g_cfg_tel.enabled.from_string("false");
			tel_log.notice("Fork telemetry uploads remain disabled (requested state: %s)", yes ? "on" : "off");
	}

	cfg::_bool& setting()
	{
		return g_cfg_tel.enabled;
	}

	void on_game_started()
	{
	}

	void on_game_stopped()
	{
	}

	void on_suspend()
	{
	}

	void on_resume()
	{
	}

	void on_fatal(std::string_view)
	{
	}

	std::string consent_title()
	{
		return "Fork diagnostics";
	}

	std::string consent_text()
	{
		return "This fork does not upload telemetry or logs. Emulator diagnostics remain in the local app storage.";
	}
}
