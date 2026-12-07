#Requires -Version 5.1
param(
    [Parameter(Mandatory)][string]$PackagePath,
    [string]$CertificatePath,
    [string]$BuildDirectory,
    [string]$ComponentBuildDirectory,
    [string]$OutputDirectory,
    [ValidateSet('All','Package','Startup','Components')][string]$Mode = 'All',
    [ValidateRange(1,20)][int]$Repetitions = 2,
    [ValidateRange(1,600)][int]$TimeoutSeconds = 120,
    [ValidateRange(30,7200)][int]$BuildTimeoutSeconds = 900,
    [string]$CdbPath,
    [string]$Python = 'python',
    [switch]$SkipBuild
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$package = (Resolve-Path -LiteralPath $PackagePath).Path
if (!$CertificatePath) { $CertificatePath = [IO.Path]::ChangeExtension($package, '.cer') }
if (!$BuildDirectory) { $BuildDirectory = Join-Path $repo 'build-native-d3d12\core' }
if (!$ComponentBuildDirectory) { $ComponentBuildDirectory = Join-Path $repo 'build-native-d3d12\check' }
if (!$OutputDirectory) { $OutputDirectory = Join-Path $repo 'build-native-d3d12\diagnostics' }
$powerShellExe = (Get-Process -Id $PID).Path
$arguments = @((Join-Path $PSScriptRoot 'diagnostics\rpcs3_xbox.py'),
    '--package', $package, '--certificate', [IO.Path]::GetFullPath($CertificatePath),
    '--build', [IO.Path]::GetFullPath($BuildDirectory),
    '--components', [IO.Path]::GetFullPath($ComponentBuildDirectory),
    '--output', [IO.Path]::GetFullPath($OutputDirectory), '--powershell', $powerShellExe,
    '--mode', $Mode, '--repetitions', "$Repetitions", '--timeout', "$TimeoutSeconds",
    '--build-timeout', "$BuildTimeoutSeconds")

if ($Mode -in @('All','Startup')) {
    if (!$CdbPath) {
        $onPath = Get-Command cdb.exe -ErrorAction SilentlyContinue
        if ($onPath) { $CdbPath = $onPath.Source }
        if (!$CdbPath) {
            $sdkDebugger = "${env:ProgramFiles(x86)}\Windows Kits\10\Debuggers\x64\cdb.exe"
            if (Test-Path -LiteralPath $sdkDebugger) { $CdbPath = $sdkDebugger }
        }
        if (!$CdbPath) {
            # Read-only discovery; no package is installed or activated.
            $debuggerPackage = Get-AppxPackage -Name Microsoft.WinDbg -ErrorAction SilentlyContinue | Select-Object -First 1
            if ($debuggerPackage) { $CdbPath = Join-Path $debuggerPackage.InstallLocation 'amd64\cdb.exe' }
        }
    }
    if ($CdbPath) { $arguments += @('--cdb', $CdbPath) }
}
if ($SkipBuild) { $arguments += '--skip-build' }
elseif ($Mode -in @('All','Components')) {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path -LiteralPath $vswhere) {
        $vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if ($vs) { $arguments += @('--vcvars', (Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat')) }
    }
    foreach ($tool in @('cmake','ninja')) {
        $command = Get-Command "$tool.exe" -ErrorAction SilentlyContinue
        $toolPath = if ($command) { $command.Source } else { $null }
        if (!$toolPath -and $tool -eq 'cmake') { $toolPath = "$env:ProgramFiles\CMake\bin\cmake.exe" }
        if (!$toolPath -and $tool -eq 'ninja') { $toolPath = 'C:\Ninja\ninja.exe' }
        if ($toolPath -and (Test-Path -LiteralPath $toolPath)) { $arguments += @("--$tool", $toolPath) }
    }
}
& $Python @arguments
exit $LASTEXITCODE
