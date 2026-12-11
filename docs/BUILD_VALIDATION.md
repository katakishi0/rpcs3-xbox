# UWP build validation

This document records what each validation stage proves. A successful GitHub Actions job is not evidence that an Xbox has started RPCS3 or executed a game; those claims require logs from a real Xbox in Developer Mode.

## Local checks completed

- Branch: `feature/xbox-uwp-recon`
- Privacy commit: `56d28b2ae`
- `scripts/validate-privacy.sh`: passed
- Host scrub test: `0 of 18 failed`
- `git diff --check`: passed
- Linux syntax-only check of `uwp/app/uwp_telemetry.cpp`: passed

The local sandbox is Ubuntu ARM64 and cannot produce or sign a Windows UWP package. It therefore cannot validate MSVC, Windows SDK, MakeAppx, SignTool, WinUI deployment, or Xbox behavior.

## GitHub Actions evidence

The manual workflow `.github/workflows/build-uwp.yml` has two stages:

1. `native-d3d12-check` configures and runs the standalone D3D12 checks on `windows-2022`.
2. `full-uwp-msix`, when explicitly enabled and supplied with a signed UWP CRT package URL, builds the native D3D12 UWP executable with LLVM and FFmpeg, creates a short-lived CI certificate, packages with `package-msvc.ps1`, verifies the CMS signature, and uploads the `.msix` and `.cer` artifacts.

Record the following for every successful run:

- workflow run URL and commit SHA;
- artifact names and SHA-256 hashes;
- signer subject and certificate thumbprint;
- whether the import checker and package audit passed;
- whether the package was installed through Xbox Device Portal.

The CI certificate is intentionally temporary and must not be reused as a release identity. For a user-installable Developer Mode package, import the uploaded `.cer` into the Xbox certificate store as required by Device Portal, then upload the `.msix` and its dependencies. Keep the certificate and package from the same workflow run.

## Xbox validation sequence

After installation, collect logs in this order:

1. package install success and app launch;
2. shell/XAML startup and renderer selection;
3. firmware or XMB boot;
4. one known-compatible game boot;
5. sustained gameplay and suspend/resume;
6. only then performance and optimization measurements.

Do not report a stage as passed without its corresponding Device Portal or console log. In particular, a signed MSIX proves packaging and signature integrity, not startup, GPU initialization, game compatibility, or stable gameplay.
