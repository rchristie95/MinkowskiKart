# Which files belong into a package of Minkowski Kart, and the checks of the result.
# Used by build-steam-package.ps1, ..\package.ps1 and .github\workflows\windows.yml.
# It only defines functions. Works with Windows PowerShell 5.1 and PowerShell 7.

$ErrorActionPreference = "Stop"

# DLLs that may be in a package, and the word with which licenses\THIRD-PARTY.txt
# must name them. A DLL that is not in this list stops the packaging.
$script:KnownDlls = [ordered]@{
    "OpenAL32.dll"           = "OpenAL"
    "SDL2.dll"               = "SDL"
    "libastcenc.dll"         = "astc"
    "libc++.dll"             = "libc\+\+"
    "libcurl.dll"            = "curl"
    "libfreetype.dll"        = "FreeType"
    "libgcc_s_dw2-1.dll"     = "GCC"
    "libgcc_s_seh-1.dll"     = "GCC"
    "libharfbuzz.dll"        = "HarfBuzz"
    "libjpeg-62.dll"         = "libjpeg"
    "libmbedcrypto.dll"      = "Mbed ?TLS"
    "libmbedtls.dll"         = "Mbed ?TLS"
    "libmbedx509.dll"        = "Mbed ?TLS"
    "libogg.dll"             = "ogg"
    "libopenglrecorder.dll"  = "openglrecorder"
    "libpng16.dll"           = "libpng"
    "libsamplerate-0.dll"    = "libsamplerate"
    "libshaderc_shared.dll"  = "shaderc"
    "libsqlite3.dll"         = "SQLite"
    "libstdc++-6.dll"        = "GCC"
    "libturbojpeg.dll"       = "libjpeg"
    "libunwind.dll"          = "libunwind"
    "libvorbis.dll"          = "vorbis"
    "libvorbisenc.dll"       = "vorbis"
    "libvorbisfile.dll"      = "vorbis"
    "libvpx.dll"             = "vpx"
    "libwinpthread-1.dll"    = "winpthread"
    "libz.dll"               = "zlib"
    "libzlib.dll"            = "zlib"
    "shaderc.dll"            = "shaderc"
}

# Files of the repository that the game does not read
$script:LeaveOut = @(
    '\.(blend|blend1|xcf|psd|py|sh|php|pot|plist|icns|log|pdb|obj|mtl|desktop)$'
    '(^|/)(manifest|[^/]*_manifest|[^/]*_cache)\.json$'
    '(^|/)\.git(attributes|ignore)$'
    '(^|/)(stdout|stderr)\.'
    '^data/gamerzilla/'
    '^data/shaders/ge_metal/'
    '^data/[^/]*metainfo\.xml$'
    # Languages with less than about 40 % of the texts
    '^data/po/(bn|et|fa|fr_CA|ga|hi|hr|is|jbo|ka|krl|kw|ky|la|lv|oc|os|sq|vi)\.po$'
    '^stk-assets/SVN-CONFIG$'
    '\.md$'
)
# Licence and credit files are always kept, whatever their name ends with
$script:AlwaysKeep = '(licen[cs]e|copying|credits|attribution)[^/]*(?<!\.(php|py|sh))$'

# Must never be in a package, also if somebody puts it there by hand
$script:Forbidden = @(
    '\.(pdb|blend|blend1|xcf|psd|py|php|sh|log|dmp|tmp\d*|keystore|jks|pem\.key|key|p12|pfx|env)$'
    '_test\.exe$'
    '(^|/)steam_api(64)?\.dll$'
    '(^|/)(steam_appid\.txt|config\.vdf|ssfn[^/]*)$'
    '(^|/)(msvcp|vcruntime)\d+[^/]*\.dll$'
    '(^|/)\.(git|codex|claude)(/|$)'
    '(^|/)minkowskikart-upload-credentials(/|$)'
)

# ----------------------------------------------------------------------------
# Runs git and returns its output lines
function Invoke-RepoGit([string]$RepoRoot, [string[]]$Arguments)
{
    $old = [Console]::OutputEncoding
    [Console]::OutputEncoding = New-Object Text.UTF8Encoding $false
    try     { $lines = & git -C $RepoRoot -c core.quotepath=off @Arguments }
    finally { [Console]::OutputEncoding = $old }
    if ($LASTEXITCODE -ne 0) { throw "git $($Arguments -join ' ') failed." }
    return @($lines | Where-Object { $_ })
}

# ----------------------------------------------------------------------------
# The files of data, stk-assets and licenses that belong into a package. Only files
# that git knows count, so pictures or logs lying around are never shipped.
function Get-GameFileList([string]$RepoRoot)
{
    $all = Invoke-RepoGit $RepoRoot @("ls-files", "--", "data", "stk-assets", "licenses")
    foreach ($file in $all)
    {
        $skip = $false
        if ($file -notmatch '^licenses/' -and $file -notmatch $script:AlwaysKeep)
        {
            foreach ($pattern in $script:LeaveOut)
            {
                if ($file -match $pattern) { $skip = $true; break }
            }
        }
        if (-not $skip) { $file }
    }
}

# ----------------------------------------------------------------------------
# Copies data, stk-assets, licenses and the texts of the main folder. Returns the
# files that git knows, but that are not in the working folder.
function Copy-GameFiles([string]$RepoRoot, [string]$Destination, [string]$Version)
{
    $missing = @()
    $folders = @{}
    $files = @(Get-GameFileList $RepoRoot) + @("COPYING", "ATTRIBUTION.md")
    foreach ($file in $files)
    {
        $from = Join-Path $RepoRoot $file
        if (-not [IO.File]::Exists($from)) { $missing += $file; continue }
        $to = Join-Path $Destination $file
        $folder = Split-Path -Parent $to
        if (-not $folders.ContainsKey($folder))
        {
            [void][IO.Directory]::CreateDirectory($folder)
            $folders[$folder] = $true
        }
        [IO.File]::Copy($from, $to, $true)
    }

    # The game only accepts a data folder with a file that has the name of its version
    $marker = Join-Path $Destination "data\supertuxkart.git"
    if ($Version -ne "git")
    {
        Move-Item -LiteralPath $marker `
            -Destination (Join-Path $Destination "data\supertuxkart.$Version") -Force
    }
    return $missing
}

# ----------------------------------------------------------------------------
# The names of the DLLs that a program or DLL loads at its start
function Get-DllImports([string]$Path)
{
    $b = [IO.File]::ReadAllBytes($Path)
    $pe = [BitConverter]::ToInt32($b, 0x3c)
    if ([BitConverter]::ToUInt32($b, $pe) -ne 0x4550) { throw "$Path is not a program." }
    $sections = [BitConverter]::ToUInt16($b, $pe + 6)
    $opt = $pe + 24
    $table = $opt + [BitConverter]::ToUInt16($b, $pe + 20)
    # 64 bit programs have a longer header
    $dirs = $opt + 96
    if ([BitConverter]::ToUInt16($b, $opt) -eq 0x20b) { $dirs = $opt + 112 }

    $offset = {
        param([long]$rva)
        for ($i = 0; $i -lt $sections; $i++)
        {
            $s = $table + 40 * $i
            $start = [long][BitConverter]::ToUInt32($b, $s + 12)
            $size = [Math]::Max([BitConverter]::ToUInt32($b, $s + 8),
                                [BitConverter]::ToUInt32($b, $s + 16))
            if ($rva -ge $start -and $rva -lt $start + $size)
            {
                return $rva - $start + [BitConverter]::ToUInt32($b, $s + 20)
            }
        }
        return -1
    }

    # Normal imports are directory 1, delayed ones directory 13
    foreach ($kind in @(@(1, 20, 12), @(13, 32, 4)))
    {
        $rva = [BitConverter]::ToUInt32($b, $dirs + 8 * $kind[0])
        if ($rva -eq 0) { continue }
        for ($pos = & $offset $rva; $pos -ge 0; $pos += $kind[1])
        {
            $name = [BitConverter]::ToUInt32($b, $pos + $kind[2])
            if ($name -eq 0) { break }
            $from = & $offset $name
            $to = [Array]::IndexOf($b, [byte]0, [int]$from)
            [Text.Encoding]::ASCII.GetString($b, $from, $to - $from)
        }
    }
}

# ----------------------------------------------------------------------------
# Follows the imports of the program. Returns the DLLs of the build folder that it
# needs, and those that come with the Visual C++ runtime. Fails if one is missing.
function Get-NeededDlls([string]$BinFolder, [string]$Program = "MinkowskiKart.exe")
{
    $needed = @{}
    $runtime = @{}
    $queue = New-Object Collections.Queue
    $queue.Enqueue($Program)
    while ($queue.Count -gt 0)
    {
        $user = $queue.Dequeue()
        foreach ($name in (Get-DllImports (Join-Path $BinFolder $user)))
        {
            if ($needed.ContainsKey($name) -or $runtime.ContainsKey($name)) { continue }
            $known = @($script:KnownDlls.Keys | Where-Object { $_ -eq $name })
            if ($name -match '^(msvcp|vcruntime|concrt)\d+')
            {
                $runtime[$name] = $user
            }
            elseif (Test-Path -LiteralPath (Join-Path $BinFolder $name))
            {
                if ($known.Count -eq 0)
                {
                    throw ("$user needs $name, which is not in the list of " +
                           "steam\package-files.ps1. Add it there and add its licence " +
                           "to licenses\THIRD-PARTY.txt.")
                }
                $needed[$name] = $user
                $queue.Enqueue($name)
            }
            elseif ($known.Count -gt 0)
            {
                throw "$user needs $name, but it is not in $BinFolder."
            }
            elseif ($name -notmatch '^(api|ext)-ms-' -and
                -not (Test-Path -LiteralPath (Join-Path $env:SystemRoot "System32\$name")))
            {
                throw "$user needs $name, which is neither in $BinFolder nor in Windows."
            }
        }
    }
    return [pscustomobject]@{
        Needed  = @($needed.Keys | Sort-Object)
        Runtime = @($runtime.Keys | Sort-Object)
    }
}

# ----------------------------------------------------------------------------
# Tells which source belongs to the package, as the GPL and the LGPL ask for
function Write-SourceNote([string]$Destination, [string]$Version, [string]$Tag,
                          [string]$Commit, [string]$Remark)
{
    $home_page = "https://github.com/rchristie95/MinkowskiKart"
    if ($Tag) { $tree = $Tag } else { $tree = $Commit; $Tag = "(none)" }
    $text = @"
Minkowski Kart: source code of this build
=========================================

Version: $Version
Tag:     $Tag
Commit:  $Commit
Source:  $home_page/tree/$tree

Minkowski Kart is free software under the GNU General Public License, version 3 or
later, and comes without any warranty. It is a modified version of SuperTuxKart
(https://github.com/supertuxkart/stk-code). The page above has the complete source of
this build, with the build scripts, and costs nothing. It stays there for as long as
this build is offered.

Texts of all licences: COPYING, ATTRIBUTION.md and the folder licenses.

Libraries that come as DLLs are from https://github.com/supertuxkart/dependencies, only
libc++.dll and libunwind.dll, if they are here, from
https://github.com/mstorsjo/llvm-mingw.
OpenAL32.dll is OpenAL Soft (GNU LGPL, https://github.com/kcat/openal-soft). You may
replace it with your own build of the library. licenses/THIRD-PARTY.txt has the
versions, licences and sources of all of them.
"@
    if ($Remark) { $text += "`n`n$Remark" }
    $text = ($text -replace "`r", "") -replace "`n", "`r`n"
    [IO.File]::WriteAllText((Join-Path $Destination "SOURCE.txt"), $text + "`r`n",
                            (New-Object Text.ASCIIEncoding))
}

# ----------------------------------------------------------------------------
# Help for people who get the game as a ZIP. Steam installs the runtime by itself.
function Write-ZipNote([string]$Destination, [string]$Program)
{
    $text = @"
Minkowski Kart for Windows 10 and 11
====================================

1. Unpack the whole ZIP file into a folder of your own.
2. Start $Program.

If Windows says that MSVCP140.dll or VCRUNTIME140.dll is missing, install the
"Microsoft Visual C++ Redistributable" (x64) from Microsoft:
https://aka.ms/vs/17/release/vc_redist.x64.exe

Source code: SOURCE.txt. Licences: COPYING, ATTRIBUTION.md and the folder licenses.
"@
    $text = ($text -replace "`r", "") -replace "`n", "`r`n"
    [IO.File]::WriteAllText((Join-Path $Destination "START HERE.txt"), $text + "`r`n",
                            (New-Object Text.ASCIIEncoding))
}

# ----------------------------------------------------------------------------
# Checks a finished folder. Returns a list of problems, which is empty if all is well.
function Get-PackageProblems([string]$Folder, [string]$Version, [string[]]$Dlls)
{
    $problems = @()
    $root = (Resolve-Path -LiteralPath $Folder).ProviderPath.TrimEnd('\')
    $files = @([IO.Directory]::GetFiles($root, "*", "AllDirectories") |
               ForEach-Object { $_.Substring($root.Length + 1).Replace('\', '/') })

    foreach ($file in $files)
    {
        foreach ($pattern in $script:Forbidden)
        {
            if ($file -match $pattern) { $problems += "Must not be in a package: $file"; break }
        }
    }

    $required = @(
        "COPYING", "ATTRIBUTION.md", "SOURCE.txt", "licenses/THIRD-PARTY.txt",
        "data/CREDITS", "data/stk_config.xml", "data/supertuxkart.$Version",
        "data/ttf/LICENSE", "data/gui/icons/licenses.txt",
        # Steam does not copy empty folders, but the game stops without this one
        "data/replay/.gitkeep",
        "stk-assets/licenses.txt", "stk-assets/models/licenses.txt",
        "stk-assets/music/licenses.txt", "stk-assets/sfx/licenses.txt",
        "stk-assets/textures/licenses.txt",
        "stk-assets/tracks/mobius_track/track.xml", "stk-assets/tracks/tutorial/track.xml",
        "stk-assets/tracks/gedankenring/track.xml"
    )
    foreach ($file in $required)
    {
        if ($files -notcontains $file) { $problems += "Missing: $file" }
    }

    # The game stops at its start if one of these folders is in neither place. They
    # are the names in FileManager::resetSubdir().
    foreach ($folder in @("challenges", "gfx", "grandprix", "gui/icons", "gui/screens",
        "gui/dialogs", "library", "models", "music", "replay", "tracks", "sfx", "skins",
        "shaders", "textures", "ttf", "po"))
    {
        $pattern = "^(data|stk-assets)/$folder/"
        if (@($files -match $pattern).Count -eq 0) { $problems += "Missing folder: $folder" }
    }

    # Exactly the karts of the game, and none of SuperTuxKart that were taken out
    $list = Join-Path $root "data\official_karts.xml"
    if (Test-Path -LiteralPath $list)
    {
        $official = @(([xml](Get-Content -LiteralPath $list -Raw)).karts.kart |
                      ForEach-Object { $_.name })
        $found = @(Get-ChildItem (Join-Path $root "stk-assets\karts") -Directory |
                   ForEach-Object { $_.Name })
        foreach ($kart in $official)
        {
            if ($found -notcontains $kart) { $problems += "Missing kart: $kart" }
        }
        foreach ($kart in $found)
        {
            if ($official -notcontains $kart) { $problems += "Unknown kart: $kart" }
        }
    }
    else { $problems += "Missing: data/official_karts.xml" }

    # Each DLL must be named in the list of licences
    $third = Join-Path $root "licenses\THIRD-PARTY.txt"
    if (Test-Path -LiteralPath $third)
    {
        $text = Get-Content -LiteralPath $third -Raw
        foreach ($dll in $Dlls)
        {
            $word = $script:KnownDlls[$dll]
            if (-not $word -or $text -notmatch $word)
            {
                $problems += "licenses/THIRD-PARTY.txt does not name the library of $dll"
            }
        }
    }
    return $problems
}

# ----------------------------------------------------------------------------
# The licence texts in licenses that a package with these DLLs needs, but doesn't have
function Get-MissingLicenceTexts([string]$Folder, [string[]]$Dlls)
{
    $texts = @("GPL-2.0.txt", "Apache-2.0.txt", "MPL-2.0.txt", "OFL-1.1.txt",
               "CC0-1.0.txt", "CC-BY-3.0.txt", "CC-BY-4.0.txt", "CC-BY-SA-3.0.html",
               "CC-BY-SA-4.0.html", "Unicode-ICU.txt", "OpenRelativity-MIT.txt",
               # The map data of the track Nuerburgring GP
               "ODbL-1.0.txt")
    $of_dll = @{
        "OpenAL32.dll"          = @("LGPL-2.0.txt", "components/openal-soft-BSD-3Clause.txt")
        "SDL2.dll"              = @("components/sdl2.txt")
        "libastcenc.dll"        = @("components/astc-encoder.txt")
        "libc++.dll"            = @("components/llvm.txt")
        "libcurl.dll"           = @("components/curl.txt")
        "libfreetype.dll"       = @("components/freetype.txt", "components/freetype-FTL.txt")
        "libgcc_s_dw2-1.dll"    = @("GCC-RUNTIME-EXCEPTION-3.1.txt")
        "libgcc_s_seh-1.dll"    = @("GCC-RUNTIME-EXCEPTION-3.1.txt")
        "libharfbuzz.dll"       = @("components/harfbuzz.txt")
        "libjpeg-62.dll"        = @("components/libjpeg-turbo.txt")
        "libogg.dll"            = @("components/libogg.txt")
        "libopenglrecorder.dll" = @("components/libopenglrecorder.txt")
        "libpng16.dll"          = @("components/libpng.txt")
        "libsamplerate-0.dll"   = @("components/libsamplerate.txt")
        "libshaderc_shared.dll" = @("components/shaderc.txt", "components/glslang.txt",
                                    "components/spirv-tools.txt")
        "libstdc++-6.dll"       = @("GCC-RUNTIME-EXCEPTION-3.1.txt")
        "libturbojpeg.dll"      = @("components/libjpeg-turbo.txt")
        "libunwind.dll"         = @("components/llvm.txt")
        "libvorbis.dll"         = @("components/libvorbis.txt")
        "libvpx.dll"            = @("components/libvpx.txt", "components/libvpx-PATENTS.txt")
        "libwinpthread-1.dll"   = @("components/winpthreads.txt")
        "libz.dll"              = @("components/zlib-README.txt")
        "libzlib.dll"           = @("components/zlib-README.txt")
        "shaderc.dll"           = @("components/shaderc.txt", "components/glslang.txt",
                                    "components/spirv-tools.txt")
    }
    foreach ($dll in $Dlls) { if ($of_dll.ContainsKey($dll)) { $texts += $of_dll[$dll] } }
    foreach ($text in ($texts | Sort-Object -Unique))
    {
        if (-not (Test-Path -LiteralPath (Join-Path $Folder "licenses/$text"))) { $text }
    }
}

# ----------------------------------------------------------------------------
# Text files and programs that name a folder of somebody's computer. It is not dangerous,
# but often has the name of a person in it.
function Get-FilesWithPrivatePaths([string]$Folder)
{
    Get-ChildItem -LiteralPath $Folder -Recurse -File |
        Where-Object { $_.Extension -match '^\.(exe|txt|xml|music|as|json|stkgui|html|)$' } |
        Where-Object { [IO.File]::ReadAllText($_.FullName) -match '[A-Za-z]:[\\/]+Users[\\/]' } |
        ForEach-Object { $_.FullName }
}

# ----------------------------------------------------------------------------
# Number of files and size in MB of a folder
function Get-FolderSize([string]$Folder)
{
    $sum = Get-ChildItem -LiteralPath $Folder -Recurse -File -Force |
        Measure-Object -Property Length -Sum
    return [pscustomobject]@{ Files = $sum.Count; MB = [Math]::Round($sum.Sum / 1MB, 1) }
}
