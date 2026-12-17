param(
    [Parameter(Mandatory = $true)][string]$Asi,
    [Parameter(Mandatory = $true)][string]$Loader,
    [string]$Out
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$header = Get-Content -Raw (Join-Path $root 'src/plugin/Menu.h')
if ($header -notmatch '#define\s+FABLEMENU_VERSION\s+"([^"\s]+)') {
    throw 'FABLEMENU_VERSION not found'
}
if (-not $Out) { $Out = Join-Path $root "dist/FableMenu-$($Matches[1]).zip" }

$files = @(
    @{ Name = 'FableMenu.asi'; Path = $Asi }
    @{ Name = 'dinput8.dll'; Path = $Loader }
    @{ Name = 'FableMenu/FableMenu.example.ini'; Path = (Join-Path $root 'data/FableMenu.ini') }
    @{ Name = 'FableMenu/licenses/lua.txt'; Path = (Join-Path $root 'src/lua/LICENSE') }
    @{ Name = 'FableMenu/licenses/golos-text.txt'; Path = (Join-Path $root 'src/gui/fonts/OFL-GolosText.txt') }
    @{ Name = 'FableMenu/licenses/alegreya.txt'; Path = (Join-Path $root 'src/gui/fonts/OFL-Alegreya.txt') }
)
foreach ($file in Get-ChildItem (Join-Path $root 'data') -File -Filter '*.csv' | Sort-Object Name) {
    $files += @{ Name = "FableMenu/data/$($file.Name)"; Path = $file.FullName }
}
foreach ($file in Get-ChildItem (Join-Path $root 'data/scripts/examples') -File -Filter '*.lua' | Sort-Object Name) {
    $files += @{ Name = "FableMenu/scripts/examples/$($file.Name)"; Path = $file.FullName }
    # the editor takes an example back to this copy
    $files += @{ Name = "FableMenu/data/scripts/examples/$($file.Name)"; Path = $file.FullName }
}
$themes = Join-Path $root 'data/themes'
if (Test-Path $themes) {
    foreach ($file in Get-ChildItem $themes -Recurse -File | Sort-Object FullName) {
        $name = $file.FullName.Substring((Get-Item $themes).FullName.Length + 1).Replace('\', '/')
        # where the files come from is for the repository
        if ($name -ne 'SOURCES.txt') {
            $files += @{ Name = "FableMenu/themes/$name"; Path = $file.FullName }
        }
    }
}
foreach ($language in Get-ChildItem (Join-Path $root 'lang') -Directory | Sort-Object Name) {
    foreach ($file in Get-ChildItem $language.FullName -File | Where-Object { $_.Extension -in '.ini', '.csv' } | Sort-Object Name) {
        $files += @{ Name = "FableMenu/lang/$($language.Name)/$($file.Name)"; Path = $file.FullName }
    }
}
foreach ($file in $files) {
    if (-not (Test-Path -LiteralPath $file.Path -PathType Leaf)) { throw "Missing file: $($file.Path)" }
}

Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
$output = [System.IO.Path]::GetFullPath($Out)
$directory = [System.IO.Path]::GetDirectoryName($output)
[System.IO.Directory]::CreateDirectory($directory) | Out-Null
$stream = [System.IO.File]::Open($output, [System.IO.FileMode]::Create)
try {
    $zip = [System.IO.Compression.ZipArchive]::new($stream, [System.IO.Compression.ZipArchiveMode]::Create)
    try {
        foreach ($file in $files) {
            [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile(
                $zip, (Resolve-Path -LiteralPath $file.Path).Path, $file.Name,
                [System.IO.Compression.CompressionLevel]::Optimal) | Out-Null
        }
    } finally { $zip.Dispose() }
} finally { $stream.Dispose() }
Write-Output $output
