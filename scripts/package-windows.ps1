# Builds the Windows release artifacts into dist\:
#   yapr-<version>-windows-x64-portable.zip  (always)
#   yapr-<version>-windows-x64-setup.exe     (if Inno Setup's ISCC is found)
#
# Expects an up-to-date MSVC Release build in build\ made against Qt's
# official MSVC build (scripts/fetch-qt-windows.py). Releases must not use
# MinGW Qt: every MinGW build of QtPdf (MSYS2's included) corrupts the heap
# decoding JPEG 2000 images, crashing on scanned PDFs. See
# .github/workflows/pdf-engine.yml.
#
#   .\scripts\package-windows.ps1 -QtDir C:\Qt\qt
param(
    [Parameter(Mandatory)] [string]$QtDir,
    [string]$BuildDir
)

$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent $PSScriptRoot
if (-not $BuildDir) { $BuildDir = Join-Path $repoRoot 'build' }

# Version comes from CMakeLists.txt, the single source of truth.
$version = (Select-String -Path "$repoRoot\CMakeLists.txt" -Pattern '^\s*VERSION\s+(\d+\.\d+\.\d+)').Matches[0].Groups[1].Value

$exe = Join-Path $BuildDir 'yapr.exe'
if (-not (Test-Path $exe)) { throw "$exe not found - build first" }
$windeployqt = Join-Path $QtDir 'bin\windeployqt.exe'
if (-not (Test-Path $windeployqt)) { throw "windeployqt not found in $QtDir\bin" }

# Refuse a MinGW build: it would ship the JPEG 2000 crash.
if (Test-Path (Join-Path $QtDir 'bin\libstdc++-6.dll')) { throw "$QtDir is a MinGW Qt; use the MSVC build" }

$appDir = Join-Path $repoRoot 'dist\yapr'
if (Test-Path $appDir) { Remove-Item $appDir -Recurse -Force }
New-Item -ItemType Directory -Path $appDir | Out-Null
Copy-Item $exe $appDir

# Qt DLLs and plugins. windeployqt writes warnings to stderr, which
# PowerShell 5.1 treats as fatal under 'Stop', so judge by exit code.
$ErrorActionPreference = 'Continue'
& $windeployqt --release --no-translations --no-compiler-runtime `
    --no-system-d3d-compiler --no-system-dxc-compiler --no-opengl-sw (Join-Path $appDir 'yapr.exe') 2>&1 | ForEach-Object { "$_" }
$ErrorActionPreference = 'Stop'
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed (exit $LASTEXITCODE)" }

# MSVC runtime, deployed app-local so users need no VC++ redistributable.
$redist = $env:VCToolsRedistDir
if (-not $redist) {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    $redist = Get-ChildItem "$vs\VC\Redist\MSVC" -Directory | Where-Object Name -match '^\d' |
              Sort-Object { [version]$_.Name } | Select-Object -Last 1 -ExpandProperty FullName
}
$crt = Get-ChildItem (Join-Path $redist 'x64') -Directory -Filter 'Microsoft.VC*.CRT' | Select-Object -First 1
if (-not $crt) { throw "MSVC runtime not found under $redist" }
Copy-Item (Join-Path $crt.FullName '*.dll') $appDir
Write-Host "app folder ready: $appDir"

$distRoot = Join-Path $repoRoot 'dist'

# Portable zip: same files plus a "portable" marker, which makes yapr keep
# its settings in a data\ folder beside the exe instead of %APPDATA%.
$staging = Join-Path $distRoot 'portable-staging'
if (Test-Path $staging) { Remove-Item $staging -Recurse -Force }
New-Item -ItemType Directory -Path $staging | Out-Null
Copy-Item $appDir (Join-Path $staging 'yapr') -Recurse
Set-Content -Path (Join-Path $staging 'yapr\portable') -Value 'Settings are stored in the data folder next to yapr.exe. Delete this file to use the normal per-user location.' -Encoding ascii
$zipPath = Join-Path $distRoot "yapr-$version-windows-x64-portable.zip"
if (Test-Path $zipPath) { Remove-Item $zipPath -Force }
Compress-Archive -Path (Join-Path $staging 'yapr') -DestinationPath $zipPath
Remove-Item $staging -Recurse -Force
Write-Host "portable zip ready: $zipPath"

# Installer, when Inno Setup is available.
$iscc = @(
    (Get-Command iscc -ErrorAction SilentlyContinue).Source,
    "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe",
    "$env:ProgramFiles\Inno Setup 6\ISCC.exe",
    "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe"
) | Where-Object { $_ -and (Test-Path $_) } | Select-Object -First 1
if ($iscc) {
    & $iscc /Q "/DAppVersion=$version" "/DSourceDir=$appDir" "/DOutputDir=$distRoot" `
        (Join-Path $repoRoot 'packaging\windows\yapr.iss')
    if ($LASTEXITCODE -ne 0) { throw "ISCC failed (exit $LASTEXITCODE)" }
    Write-Host "installer ready: $(Join-Path $distRoot "yapr-$version-windows-x64-setup.exe")"
} else {
    Write-Host 'Inno Setup (ISCC) not found - skipping installer.'
}
