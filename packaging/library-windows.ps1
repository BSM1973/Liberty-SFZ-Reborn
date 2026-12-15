[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Pack,
    [Parameter(Mandatory)][string]$OutputDir,
    [switch]$TestInstall,
    [switch]$TestUninstall
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
if ($TestInstall -and $TestUninstall) { throw 'Run the install and uninstall tests in separate steps.' }
if (($TestInstall -or $TestUninstall) -and (
        $env:RUNNER_ENVIRONMENT -ne 'github-hosted' -or $env:RUNNER_OS -ne 'Windows' -or
        -not [Environment]::Is64BitProcess)) {
    throw 'Install/uninstall tests require a disposable GitHub-hosted Windows x64 runner.'
}

$source = (Resolve-Path -LiteralPath $Pack).ProviderPath
$stage = $null
try {
    $payloadArgs = @($source)
    if (-not $TestUninstall) {
        $stage = Join-Path ([IO.Path]::GetTempPath()) ("Liberty-payload-" + [Guid]::NewGuid().ToString('N'))
        $payloadArgs += @('--stage', $stage)
    }
    $json = & python (Join-Path $PSScriptRoot 'library_payload.py') @payloadArgs
    if ($LASTEXITCODE -ne 0) { throw 'Invalid library payload.' }
    if ($stage) { $source = $stage }
    $metadata = $json | ConvertFrom-Json
    $id = $metadata.id
    $version = $metadata.version
    $baseName = "Liberty-SFZ-Reborn-$id-$version-Windows-Setup"
    $root = Join-Path $env:ProgramData 'Liberty Music Software\Liberty SFZ Reborn\Libraries'
    $library = Join-Path $root $id
    $uninstallDir = Join-Path $env:ProgramFiles "Liberty Music Software\Liberty SFZ Reborn Libraries\$id"
    $registry = "HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\com.libertymusicsoftware.sfzreborn.library.${id}_is1"

    function Invoke-Silent([string]$Executable) {
        $result = Start-Process -FilePath $Executable -ArgumentList '/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART','/SP-' -Wait -PassThru
        if ($result.ExitCode -ne 0) { throw "$Executable exited with code $($result.ExitCode)" }
    }

    if ($TestUninstall) {
        if (-not (Test-Path -LiteralPath $registry)) { throw "Missing installed pack: $id" }
        $other = Join-Path $root ("CI-other-" + [Guid]::NewGuid().ToString('N'))
        $documents = [Environment]::GetFolderPath('MyDocuments', 'DoNotVerify')
        [IO.Directory]::CreateDirectory($documents) | Out-Null
        $preset = Join-Path $documents ("Liberty-preset-" + [Guid]::NewGuid().ToString('N') + '.reborn')
        [IO.Directory]::CreateDirectory($other) | Out-Null
        $siblingFile = Join-Path $other 'sentinel.txt'
        try {
            [IO.File]::WriteAllText($siblingFile, 'Other library')
            [IO.File]::WriteAllText($preset, 'User preset')
            Invoke-Silent (Join-Path $uninstallDir 'unins000.exe')
            if ((Test-Path -LiteralPath $registry) -or (Test-Path -LiteralPath (Join-Path $library 'manifest.json'))) {
                throw 'Uninstall left the pack registered.'
            }
            foreach ($file in Get-ChildItem -LiteralPath $source -Recurse -File) {
                $relative = $file.FullName.Substring($source.Length + 1)
                if (Test-Path -LiteralPath (Join-Path $library $relative)) { throw "Uninstall left $relative" }
            }
            if ([IO.File]::ReadAllText($siblingFile) -ne 'Other library' -or [IO.File]::ReadAllText($preset) -ne 'User preset') {
                throw 'Uninstall changed another library or user preset.'
            }
        } finally {
            if (Test-Path -LiteralPath $preset) { Remove-Item -LiteralPath $preset }
            if (Test-Path -LiteralPath $siblingFile) { Remove-Item -LiteralPath $siblingFile }
            if (Test-Path -LiteralPath $other) { Remove-Item -LiteralPath $other }
        }
        Write-Host "Verified independent library uninstall: $id"
        return
    }

    $iscc = Get-Command ISCC.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($iscc) { $compiler = $iscc.Source }
    else { $compiler = Join-Path ${env:ProgramFiles(x86)} 'Inno Setup 6\ISCC.exe' }
    if (-not (Test-Path -LiteralPath $compiler -PathType Leaf)) { throw 'Install Inno Setup 6.3 or later and add ISCC.exe to PATH.' }
    $output = (New-Item -ItemType Directory -Force -Path $OutputDir).FullName
    # The human name is used as display text, including accents and Inno's literal brace escape.
    $displayName = $metadata.name.Replace('{','{{')
    $flags = @("/DPackSource=$source", "/DPackId=$id", "/DPackVersion=$version", "/DPackName=$displayName", "/O$output")
    $size = (Get-ChildItem -LiteralPath $source -Recurse -File | Measure-Object -Property Length -Sum).Sum
    if ($size -gt 1500000000) { $flags += '/DSplitPayload' }
    & $compiler @flags (Join-Path $PSScriptRoot 'library-windows.iss')
    if ($LASTEXITCODE -ne 0) { throw "ISCC exited with code $LASTEXITCODE" }
    $setup = Join-Path $output "$baseName.exe"
    if (-not (Test-Path -LiteralPath $setup -PathType Leaf)) { throw "Missing installer: $setup" }
    Write-Host "Built $setup"
    if (-not $TestInstall) { return }
    foreach ($path in @($library, $uninstallDir, $registry)) {
        if (Test-Path -LiteralPath $path) { throw "Test requires a clean library destination: $path" }
    }
    Invoke-Silent $setup
    if ((Get-ItemPropertyValue -LiteralPath $registry -Name DisplayVersion) -ne $version) { throw 'Wrong installed version.' }
    foreach ($file in Get-ChildItem -LiteralPath $source -Recurse -File) {
        $relative = $file.FullName.Substring($source.Length + 1)
        if ((Get-FileHash -LiteralPath $file.FullName).Hash -ne (Get-FileHash -LiteralPath (Join-Path $library $relative)).Hash) {
            throw "Installed library file differs: $relative"
        }
    }
    Write-Host "Library installed and verified: $library"
} finally {
    if ($stage -and (Test-Path -LiteralPath $stage)) {
        Remove-Item -Recurse -Force -LiteralPath $stage
    }
}
