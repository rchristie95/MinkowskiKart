<#
.SYNOPSIS
    Sends steam\content to Steam with steamcmd. Without -Publish it is only a preview.

.DESCRIPTION
    A preview builds the list of files and checks the settings, but uploads nothing.
    With -Publish the build is uploaded. Players don't get it by that: you choose the
    build for the branch "default" on the Steamworks website.

    steamcmd itself asks for the password and the Steam Guard code. This script never
    asks for them, never sees them and never saves them. Don't write them into a file
    or behind a command.

.PARAMETER AppId
    Number of the app from Steamworks.

.PARAMETER DepotId
    Number of the Windows depot from Steamworks, mostly the AppID plus 1.

.PARAMETER Account
    Name of the Steam account that may upload builds.

.PARAMETER SteamCmd
    Path of steamcmd.exe. In the Steamworks SDK: tools\ContentBuilder\builder\steamcmd.exe

.PARAMETER Branch
    Branch that gets the build at once, for example "test". It must exist on the website.
    Without it, the build is uploaded, but no branch gets it.

.PARAMETER Publish
    Really upload.

.EXAMPLE
    .\steam\upload.ps1 -AppId 1234560 -DepotId 1234561 -Account myname -SteamCmd C:\steamcmd\steamcmd.exe

.EXAMPLE
    .\steam\upload.ps1 -AppId 1234560 -DepotId 1234561 -Account myname -SteamCmd C:\steamcmd\steamcmd.exe -Branch test -Publish
#>
param(
    [Parameter(Mandatory = $true)] [ValidatePattern('^\d+$')]             [string] $AppId,
    [Parameter(Mandatory = $true)] [ValidatePattern('^\d+$')]             [string] $DepotId,
    [Parameter(Mandatory = $true)] [ValidatePattern('^[A-Za-z0-9_.-]+$')] [string] $Account,
    [Parameter(Mandatory = $true)] [string] $SteamCmd,
    [ValidatePattern('^[A-Za-z0-9_.-]*$')] [string] $Branch = "",
    [switch] $Publish
)

$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "package-files.ps1")

if (-not (Test-Path -LiteralPath $SteamCmd -PathType Leaf))
{
    throw "steamcmd.exe is not at $SteamCmd. It is part of the Steamworks SDK."
}
if ($Branch -eq "default")
{
    throw "Steam does not let a script set the branch `"default`". Do it on the website."
}
if ($Branch -and -not $Publish)
{
    Write-Host "This is a preview, so the branch $Branch stays as it is." -ForegroundColor Yellow
}

# ---- Check the files again, because they may be older than the scripts
$content = Join-Path $PSScriptRoot "content"
$source = Join-Path $content "SOURCE.txt"
if (-not (Test-Path -LiteralPath $source))
{
    throw "There is no package in $content. Run build-steam-package.ps1 first."
}
$note = Get-Content -LiteralPath $source -Raw
if ($note -match '(?m)^Version:\s*(\S+)') { $version = $Matches[1] } else { throw "No version in $source." }
if ($note -match '(?m)^Tag:\s*(\S+)')     { $tag = $Matches[1] }     else { throw "No tag in $source." }
if ($note -match '(?m)^Commit:\s*(\S+)')  { $commit = $Matches[1] }  else { throw "No commit in $source." }
$test = $note -match 'TEST BUILD'
if ($Publish -and ($test -or $version -eq "git" -or $tag -eq "(none)"))
{
    throw "steam\content is a test build. Only a preview is possible."
}
$dlls = @(Get-ChildItem -LiteralPath $content -Filter *.dll | ForEach-Object { $_.Name })
$problems = @(Get-PackageProblems $content $version $dlls)
if ($problems.Count -gt 0)
{
    $problems | ForEach-Object { Write-Host "  $_" -ForegroundColor Red }
    throw "The package is not complete. Run build-steam-package.ps1 again."
}

# ---- Fill in the templates. The results are not in git.
if ($Publish) { $preview = "0" } else { $preview = "1"; $Branch = "" }
$values = @{
    "@APPID@"   = $AppId
    "@DEPOTID@" = $DepotId
    "@DESC@"    = "$version $($commit.Substring(0, 8))"
    "@PREVIEW@" = $preview
    "@BRANCH@"  = $Branch
}
foreach ($name in @("app_build.vdf", "depot_build_windows.vdf"))
{
    $text = [IO.File]::ReadAllText((Join-Path $PSScriptRoot "app_build\$name.template"))
    foreach ($key in $values.Keys) { $text = $text.Replace($key, $values[$key]) }
    [IO.File]::WriteAllText((Join-Path $PSScriptRoot $name), $text)
}
[void][IO.Directory]::CreateDirectory((Join-Path $PSScriptRoot "output"))

$size = Get-FolderSize $content
Write-Host ""
Write-Host "App $AppId, depot $DepotId, account $Account"
Write-Host "Version $version, tag $tag, commit $commit"
Write-Host "$($size.Files) files, $($size.MB) MB"
if ($Publish)
{
    Write-Host "This UPLOADS the build." -ForegroundColor Yellow
    if ($Branch) { Write-Host "The branch $Branch gets it at once." -ForegroundColor Yellow }
    if ((Read-Host "Type yes to go on") -ne "yes") { Write-Host "Nothing was done."; exit 1 }
}
else { Write-Host "Preview: nothing is uploaded." -ForegroundColor Green }
Write-Host "steamcmd now asks for the password and the Steam Guard code itself."
Write-Host ""

$script_file = Join-Path $PSScriptRoot "app_build.vdf"
& $SteamCmd +login $Account +run_app_build $script_file +quit
if ($LASTEXITCODE -ne 0)
{
    throw "steamcmd ended with error $LASTEXITCODE. The logs are in steam\output."
}
Write-Host ""
if ($Publish)
{
    Write-Host "Uploaded. Make a backup of its folder in steam\symbols now." `
        -ForegroundColor Green
}
else { Write-Host "The preview ran without an error. The list of files is in steam\output." -ForegroundColor Green }
