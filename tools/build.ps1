# Builds FableMenu.asi into build\<Configuration>\.
# Finds MSBuild through vswhere; if the requested toolset is not installed,
# falls back to the newest one that is.
param(
    [string]$Configuration = "Release",
    [string]$Toolset = "v145"
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot

$vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere)) {
    Write-Error "vswhere.exe not found, install Visual Studio Build Tools"
}

$vsPath = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild -property installationPath
if (-not $vsPath) {
    Write-Error "No Visual Studio installation with MSBuild found"
}

$msbuild = Join-Path $vsPath "MSBuild\Current\Bin\MSBuild.exe"
if (-not (Test-Path $msbuild)) {
    Write-Error "MSBuild.exe not found in $vsPath"
}

$toolsets = Get-ChildItem (Join-Path $vsPath "MSBuild\Microsoft\VC\*\Platforms\Win32\PlatformToolsets\*") -Directory -ErrorAction SilentlyContinue |
    Where-Object { $_.Name -match '^v\d+$' } |
    Select-Object -ExpandProperty Name -Unique |
    Sort-Object { [int]$_.Substring(1) }

$extra = @()
if ($toolsets -notcontains $Toolset) {
    if (-not $toolsets) {
        Write-Error "No C++ toolsets for Win32 found in $vsPath"
    }
    $fallback = $toolsets[-1]
    Write-Host "Toolset $Toolset is not installed, using $fallback"
    $extra += "/p:PlatformToolset=$fallback"
}

& $msbuild (Join-Path $root "FableMenu.sln") /p:Configuration=$Configuration /p:Platform=x86 /m /v:minimal /nologo @extra
exit $LASTEXITCODE
