<#
.SYNOPSIS
    Makes MinkowskiKart-windows.zip. Right-click -> Run with PowerShell.

.DESCRIPTION
    Uses the same list of files and the same checks as the package for Steam
    (steam\build-steam-package.ps1): only files that git knows, only the DLLs that the
    game needs, all licence texts and SOURCE.txt with the source of the build.

.PARAMETER BuildFolder
    Folder of the build. Without it: build-dev, or build if there is no build-dev.

.PARAMETER Release
    For a ZIP that others get: stops if the program has no version, if files were
    changed since the commit, or if the commit has no tag or is not on GitHub.
    Without it, the ZIP is made for a test, and SOURCE.txt says so.

.EXAMPLE
    .\package.ps1 -BuildFolder build-steam -Release
#>
param(
    [string] $BuildFolder = "",
    [switch] $Release
)

$ErrorActionPreference = "Stop"

$projectRoot = Split-Path -Parent $MyInvocation.MyCommand.Path
$stageDir    = Join-Path $projectRoot "_package_staging"
$zipOut      = Join-Path $projectRoot "MinkowskiKart-windows.zip"

function Stop-WithMessage([string]$Text)
{
    Write-Host ""
    Write-Host "ERROR: $Text" -ForegroundColor Red
    Read-Host "Press Enter to exit"
    exit 1
}

Write-Host ""
Write-Host "================================================" -ForegroundColor Cyan
Write-Host "  Minkowski Kart - package for Windows" -ForegroundColor Cyan
Write-Host "================================================" -ForegroundColor Cyan
Write-Host ""

if (-not $BuildFolder)
{
    foreach ($name in @("build-dev", "build"))
    {
        $folder = Join-Path $projectRoot $name
        if (Test-Path (Join-Path $folder "bin\MinkowskiKart.exe")) { $BuildFolder = $folder; break }
    }
    if (-not $BuildFolder)
    {
        Stop-WithMessage "There is no build-dev\bin\MinkowskiKart.exe. Build the project first."
    }
}

try
{
    . (Join-Path $projectRoot "steam\package-files.ps1")
    & (Join-Path $projectRoot "steam\build-steam-package.ps1") -BuildFolder $BuildFolder `
        -OutDir $stageDir -TestBuild:(-not $Release)

    # Only Steam reads this one
    Remove-Item -LiteralPath (Join-Path $stageDir "installscript.vdf")

    # The program finds data and stk-assets next to it, so the launcher only helps
    # people and install.ps1 who know it from earlier versions
    @'
@echo off
cd /d "%~dp0"
start "" "MinkowskiKart.exe"
'@ | Set-Content (Join-Path $stageDir "MinkowskiKart.bat") -Encoding ASCII
    Write-ZipNote $stageDir "MinkowskiKart.exe"

    Write-Host ""
    Write-Host "Creating the ZIP file (this may take several minutes)..." -ForegroundColor Yellow
    if (Test-Path $zipOut) { Remove-Item $zipOut }
    # Old versions of .NET write "\" between folders, which only Windows understands
    [AppContext]::SetSwitch("Switch.System.IO.Compression.ZipFile.UseBackslash", $false)
    Add-Type -Assembly "System.IO.Compression.FileSystem"
    [System.IO.Compression.ZipFile]::CreateFromDirectory($stageDir, $zipOut,
        [System.IO.Compression.CompressionLevel]::Optimal, $false)
    Remove-Item $stageDir -Recurse -Force
}
catch { Stop-WithMessage "$_" }

$sizeMB = [math]::Round((Get-Item $zipOut).Length / 1MB, 0)
Write-Host ""
Write-Host "================================================" -ForegroundColor Green
Write-Host "  Package ready: MinkowskiKart-windows.zip ($sizeMB MB)" -ForegroundColor Green
if ($Release)
{
    Write-Host ""
    Write-Host "  To publish it on GitHub:" -ForegroundColor White
    Write-Host "    1. Go to https://github.com/rchristie95/MinkowskiKart/releases"
    Write-Host "    2. Open the release of the tag that SOURCE.txt names"
    Write-Host "    3. Add MinkowskiKart-windows.zip"
}
else
{
    Write-Host "  This is a test build. Use -Release for a ZIP to publish." -ForegroundColor Yellow
}
Write-Host "================================================" -ForegroundColor Green
Write-Host ""
Read-Host "Press Enter to exit"
