[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Artifacts,
    [Parameter(Mandatory)][ValidatePattern('^\d+\.\d+\.\d+$')][string]$Version,
    [Parameter(Mandatory)][string]$OutputDir,
    [switch]$TestInstall
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$source = (Resolve-Path -LiteralPath $Artifacts).ProviderPath
$appName = 'Liberty SFZ Reborn'
$exeName = "$appName.exe"
$bundleName = "$appName.vst3"
$appSource = Join-Path $source "Standalone\$exeName"
$bundleSource = Join-Path $source "VST3\$bundleName"
$moduleSource = Join-Path $bundleSource "Contents\x86_64-win\$bundleName"
foreach ($path in @($appSource, $moduleSource)) {
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
        throw "Missing compiled binary: $path"
    }
}

$command = Get-Command 'ISCC.exe' -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
if ($command) {
    $compiler = $command.Source
} else {
    $compiler = Join-Path ${env:ProgramFiles(x86)} 'Inno Setup 6\ISCC.exe'
    if (-not (Test-Path -LiteralPath $compiler -PathType Leaf)) {
        throw 'Install Inno Setup 6.3 or later and add ISCC.exe to PATH.'
    }
}

$output = (New-Item -ItemType Directory -Force -Path $OutputDir).FullName
& $compiler "/DArtifacts=$source" "/DProductVersion=$Version" "/O$output" (Join-Path $PSScriptRoot 'windows.iss')
if ($LASTEXITCODE -ne 0) { throw "ISCC exited with code $LASTEXITCODE" }
$setup = Join-Path $output "Liberty-SFZ-Reborn-$Version-Windows-x64-Setup.exe"
if (-not (Test-Path -LiteralPath $setup -PathType Leaf)) { throw "Missing installer: $setup" }
Write-Host "Built $setup"
if (-not $TestInstall) { return }

if ($env:RUNNER_ENVIRONMENT -ne 'github-hosted' -or $env:RUNNER_OS -ne 'Windows' -or -not [Environment]::Is64BitProcess) {
    throw 'TestInstall requires a disposable GitHub-hosted Windows x64 runner.'
}
$appDir = Join-Path $env:ProgramFiles "Liberty Music Software\$appName"
$installedBundle = Join-Path $env:CommonProgramFiles "VST3\$bundleName"
$uninstallKey = 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\com.libertymusicsoftware.sfzreborn_is1'
foreach ($path in @($appDir, $installedBundle, $uninstallKey)) {
    if (Test-Path -LiteralPath $path) { throw "Installation test needs a fresh runner: $path already exists." }
}

function Invoke-SilentSetup([string]$FilePath) {
    $process = Start-Process -FilePath $FilePath -ArgumentList '/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART','/SP-' -Wait -PassThru
    if ($process.ExitCode -ne 0) { throw "$FilePath exited with code $($process.ExitCode)" }
}

function Assert-SameContent([string]$Original, [string]$Installed) {
    if ((Get-FileHash -LiteralPath $Original).Hash -ne (Get-FileHash -LiteralPath $Installed).Hash) {
        throw "Installed content differs from the native build: $Installed"
    }
}

$preset = Join-Path $appDir 'CI-user-preset.reborn'
Invoke-SilentSetup $setup
try {
    if ((Get-ItemPropertyValue -LiteralPath $uninstallKey -Name DisplayVersion) -ne $Version) {
        throw 'The Windows uninstall entry has the wrong version.'
    }
    $installedApp = Join-Path $appDir $exeName
    Assert-SameContent $appSource $installedApp
    Add-Type -Namespace Reborn.Installer -Name IconCheck -MemberDefinition @'
[System.Runtime.InteropServices.DllImport("shell32.dll", ExactSpelling = true, CharSet = System.Runtime.InteropServices.CharSet.Unicode)]
public static extern uint ExtractIconExW(string file, int index, System.IntPtr large, System.IntPtr small, uint count);
'@
    $icons = [Reborn.Installer.IconCheck]::ExtractIconExW($installedApp, -1, [IntPtr]::Zero, [IntPtr]::Zero, 0)
    if ($icons -eq 0 -or $icons -eq [uint32]::MaxValue) {
        throw 'The installed standalone player has no Windows icon resource.'
    }
    foreach ($file in Get-ChildItem -LiteralPath $bundleSource -Recurse -File -Force) {
        $relative = $file.FullName.Substring($bundleSource.Length + 1)
        Assert-SameContent $file.FullName (Join-Path $installedBundle $relative)
    }
    [IO.File]::WriteAllText($preset, 'User data survives uninstall')
} finally {
    Invoke-SilentSetup (Join-Path $appDir 'unins000.exe')
}

foreach ($path in @((Join-Path $appDir $exeName), $installedBundle, $uninstallKey)) {
    if (Test-Path -LiteralPath $path) { throw "Uninstall left a product component: $path" }
}
if ([IO.File]::ReadAllText($preset) -ne 'User data survives uninstall') {
    throw 'Uninstall changed the user preset.'
}
Remove-Item -LiteralPath $preset
Write-Host 'Windows installer verified: VST3 and Standalone installed byte-for-byte, uninstalled, and user preset preserved.'
