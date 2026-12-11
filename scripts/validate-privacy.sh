#!/usr/bin/env bash
set -euo pipefail

repo_root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$repo_root"

forbidden_regex='rpcs3\.emelinhabibovic\.de|/api/v1/|Send logs to the developer|TelemetryIdText'
if rg -n "$forbidden_regex" uwp/app uwp/README.md README.md; then
    echo "privacy validation failed: parent telemetry references remain in active source or documentation" >&2
    exit 1
fi

out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
c++ -std=c++20 -I uwp/app \
    uwp/app/uwp_telemetry_scrub.cpp \
    uwp/app/test/telemetry_scrub_test.cpp \
    -o "$out/telemetry_scrub_test" 2>/dev/null
"$out/telemetry_scrub_test"

echo "privacy validation passed"
