<#
.SYNOPSIS
    Puts the files for Steam into steam\content.

.DESCRIPTION
    Takes the program and the DLLs that it really needs from a build folder, and the
    game data from the files that git knows. Writes SOURCE.txt with tag and commit,
    checks the result and prints its size. Keeps the symbols of a release in
    steam\symbols. It uploads nothing, see upload.ps1.

    It stops if
      - the program was built without -DSTK_RELEASE_VERSION (its version is "git"),
      - the commit has no tag, or files were changed since the commit,
      - a licence text, a kart or another required file is missing,
      - there is a file that must not be shipped.

.PARAMETER BuildFolder
    Folder of the build, or its folder bin with MinkowskiKart.exe.

.PARAMETER Tag
    Tag of the source of this build. Without it, the tag of the current commit is used.

.PARAMETER OutDir
    Where the files go. Everything in this folder is deleted first.

.PARAMETER TestBuild
    For trying out: also accepts a program without version, changed files and a commit
    without tag. upload.ps1 refuses to publish such a folder.

.EXAMPLE
    .\steam\build-steam-package.ps1 -BuildFolder build-steam

.EXAMPLE
    .\steam\build-steam-package.ps1 -BuildFolder build-dev -TestBuild
#>
param(
    [Parameter(Mandatory = $true)] [string] $BuildFolder,
    [string] $Tag = "",
    [string] $OutDir = "",
    [switch] $TestBuild
)

$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "package-files.ps1")
$repo = Split-Path -Parent $PSScriptRoot
if (-not $OutDir) { $OutDir = Join-Path $PSScriptRoot "content" }
$OutDir = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutDir)

# In a test build, problems are only printed
$script:Remarks = @()
function Stop-OrRemark([string]$Text)
{
    if (-not $TestBuild) { throw $Text }
    Write-Host "  Test build: $Text" -ForegroundColor Yellow
    $script:Remarks += $Text
}

# ---- The program
$bin = (Resolve-Path -LiteralPath $BuildFolder).ProviderPath
if (-not (Test-Path -LiteralPath (Join-Path $bin "MinkowskiKart.exe")))
{
    $bin = Join-Path $bin "bin"
}
$exe = Join-Path $bin "MinkowskiKart.exe"
if (-not (Test-Path -LiteralPath $exe)) { throw "MinkowskiKart.exe is not in $BuildFolder." }

$version = "$((Get-Item -LiteralPath $exe).VersionInfo.ProductVersion)".Trim()
if (-not $version)
{
    Stop-OrRemark ("The program has no version information. Build it again with the " +
                   "current CMakeLists.txt.")
    $version = "git"
}
elseif ($version -eq "git")
{
    Stop-OrRemark "The program has the version `"git`". Build it with -DSTK_RELEASE_VERSION=..."
}
elseif ($version -notmatch '^[A-Za-z0-9][A-Za-z0-9._-]*$')
{
    throw "The version `"$version`" can't be used as the name of a file."
}
Write-Host "Program: $exe" -ForegroundColor Cyan
Write-Host "Version: $version" -ForegroundColor Cyan

# ---- The source that belongs to it
$commit = @(Invoke-RepoGit $repo @("rev-parse", "HEAD"))[0]
$tags = @(Invoke-RepoGit $repo @("tag", "--points-at", "HEAD") |
          Where-Object { $_ -ne "preview" })
if ($Tag)
{
    if ($tags -notcontains $Tag) { Stop-OrRemark "The tag $Tag is not on the current commit." }
}
elseif ($tags.Count -eq 0) { Stop-OrRemark "The current commit has no tag." }
elseif ($tags -contains $version) { $Tag = $version }
elseif ($tags.Count -eq 1) { $Tag = $tags[0] }
else { throw "The current commit has several tags ($($tags -join ', ')). Choose one with -Tag." }

$changed = @(Invoke-RepoGit $repo @("status", "--porcelain", "--", "data", "stk-assets",
    "licenses", "src", "lib", "cmake", "windows", "tools/windows_installer",
    "CMakeLists.txt", "sources.cmake", "COPYING", "ATTRIBUTION.md"))
if ($changed.Count -gt 0)
{
    $changed | Select-Object -First 10 | ForEach-Object { Write-Host "    $_" }
    Stop-OrRemark ("$($changed.Count) files are changed or new since the commit. The source " +
                   "of a release must be exactly the commit.")
}
if (@(Invoke-RepoGit $repo @("branch", "--remotes", "--contains", "HEAD")).Count -eq 0)
{
    Stop-OrRemark "The commit is not on GitHub yet. Push the branch and the tag first."
}

# ---- Collect the files
$dlls = Get-NeededDlls $bin
Write-Host "Copying to $OutDir ..." -ForegroundColor Cyan
if (Test-Path -LiteralPath $OutDir)
{
    # Never empty a folder that this script did not make
    $own = Test-Path -LiteralPath (Join-Path $OutDir "SOURCE.txt")
    if (-not $own -and @(Get-ChildItem -LiteralPath $OutDir -Force).Count -gt 0)
    {
        throw "$OutDir is not empty and not a package. Choose another folder."
    }
    Remove-Item -LiteralPath $OutDir -Recurse -Force
}
[void][IO.Directory]::CreateDirectory($OutDir)

# First, so that a run that stops halfway can be cleaned up by the next one. Until the
# end it calls itself a test build, because upload.ps1 refuses to publish those.
Write-SourceNote $OutDir $version $Tag $commit `
    "TEST BUILD, not for publishing. The package script did not get to its end."

Copy-Item -LiteralPath $exe -Destination $OutDir
foreach ($dll in $dlls.Needed)
{
    Copy-Item -LiteralPath (Join-Path $bin $dll) -Destination $OutDir
}
$missing = @(Copy-GameFiles $repo $OutDir $version)
if ($missing.Count -gt 0)
{
    $missing | Select-Object -First 10 | ForEach-Object { Write-Host "    $_" }
    Stop-OrRemark "$($missing.Count) files that git knows are not in the working folder."
}
Copy-Item -LiteralPath (Join-Path $PSScriptRoot "app_build\installscript.vdf") `
    -Destination $OutDir

# ---- Check them
$problems = @(Get-PackageProblems $OutDir $version $dlls.Needed)
if ($problems.Count -gt 0)
{
    Write-Host ""
    Write-Host "The package is not complete:" -ForegroundColor Red
    $problems | ForEach-Object { Write-Host "  $_" -ForegroundColor Red }
    throw "$($problems.Count) problems. The folder $OutDir must not be uploaded."
}
$texts = @(Get-MissingLicenceTexts $OutDir $dlls.Needed)
if ($texts.Count -gt 0)
{
    Stop-OrRemark ("These licence texts are missing in the folder licenses: " +
                   "$($texts -join ', '). licenses\README.md says where to get them.")
}
foreach ($file in (Get-FilesWithPrivatePaths $OutDir))
{
    Write-Host "  Names a folder of your computer: $file" -ForegroundColor Yellow
}
$remark = ""
if ($TestBuild)
{
    $remark = "TEST BUILD, not for publishing. " + ($script:Remarks -join " ")
}
Write-SourceNote $OutDir $version $Tag $commit $remark

$size = Get-FolderSize $OutDir
Write-Host ""
Write-Host "Ready: $OutDir" -ForegroundColor Green
Write-Host "  $($size.Files) files, $($size.MB) MB, version $version, tag $Tag, commit $commit"
Write-Host "  DLLs: $($dlls.Needed -join ', ')"
if ($dlls.Runtime.Count -gt 0)
{
    Write-Host ("  Needs $($dlls.Runtime -join ', '): `"Visual C++ Redist 2015-2022`" must be " +
                "ticked in Steamworks.") -ForegroundColor Yellow
}

# ---- Crash reports can only be read with the program and symbols of the same build
$pdb = Join-Path $bin "MinkowskiKart.pdb"
if (-not (Test-Path -LiteralPath $pdb))
{
    Write-Host "  There is no MinkowskiKart.pdb, so crash reports will be hard to read." `
        -ForegroundColor Yellow
}
elseif (-not $TestBuild)
{
    $keep = Join-Path $PSScriptRoot "symbols\$version-$($commit.Substring(0, 8))"
    [void][IO.Directory]::CreateDirectory($keep)
    Copy-Item -LiteralPath $exe, $pdb -Destination $keep -Force
    Write-Host "  Symbols for crash reports: $keep (see steam\SYMBOLS.md)"
}
