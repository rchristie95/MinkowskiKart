param(
    [string]$Executable = "$PSScriptRoot/../build/bin/MinkowskiKart.exe",
    [int]$RaceSeconds = 12
)

$ErrorActionPreference = 'Stop'
$testRepo = (Resolve-Path "$PSScriptRoot/..").Path
$testExe = (Resolve-Path -LiteralPath $Executable).Path
$testRoot = Join-Path $testRepo 'build/gameplay-regressions'
New-Item -ItemType Directory -Force -Path $testRoot | Out-Null
$savedProfile = $env:SUPERTUXKART_SAVEDIR
$savedPowerup = $env:MK_GIVE_POWERUP

function Invoke-GameCheck([string]$Name, [string[]]$GameArguments, [string]$Powerup) {
    $caseRoot = Join-Path $testRoot $Name
    New-Item -ItemType Directory -Force -Path $caseRoot | Out-Null
    $env:SUPERTUXKART_SAVEDIR = $caseRoot
    $env:MK_GIVE_POWERUP = $Powerup
    $gameLog = Join-Path $caseRoot 'game.log'
    $argsForGame = @('--no-graphics', '--no-sound', '--stdout=game.log',
        "--stdout-dir=`"$caseRoot`"") + $GameArguments
    $game = Start-Process -FilePath $testExe -WorkingDirectory $testRepo `
        -ArgumentList $argsForGame -WindowStyle Hidden -PassThru `
        -RedirectStandardOutput (Join-Path $caseRoot 'console.log') `
        -RedirectStandardError (Join-Path $caseRoot 'stderr.log')
    # Windows PowerShell only keeps the exit code if the handle was read.
    $null = $game.Handle
    try {
        if (!$game.WaitForExit(120000)) {
            throw "$Name did not finish within 120 seconds. See $gameLog"
        }
        $game.WaitForExit()
        if ($game.ExitCode -ne 0) {
            throw "$Name failed with exit code $($game.ExitCode). See $gameLog"
        }
        $output = Get-Content -LiteralPath $gameLog -Raw
        if ($output -match '\[fatal\s*\]|Invalid parameter|Not all assets found') {
            throw "$Name reported a runtime failure. See $gameLog"
        }
        return $output
    }
    finally {
        if (!$game.HasExited) {
            $game.Kill()
            $game.WaitForExit()
        }
        $game.Dispose()
    }
}

try {
    $unitOutput = Invoke-GameCheck 'unit' @('--unit-testing') ''
    if ($unitOutput -notmatch 'Testing successful') {
        throw 'The unit suite did not reach its success marker.'
    }
    Write-Output 'Built-in unit tests passed.'

    foreach ($powerup in @('', 'time-dilation', 'wormhole', 'anti-karticle')) {
        $caseName = if ($powerup) { $powerup } else { 'normal-race' }
        $raceOutput = Invoke-GameCheck $caseName @(
            "--profile-time=$RaceSeconds", '--track=mobius_track', '--numkarts=4'
        ) $powerup
        $clockRows = [regex]::Matches($raceOutput,
            'RelativityProfile.*kart=(\d+) coordinate=([\d.]+) proper=([\d.]+) race=([\d.]+) distance=([\d.]+) contracted=([\d.]+)')
        if ($clockRows.Count -ne 4) {
            throw "$caseName did not report all four kart clocks."
        }
        foreach ($row in $clockRows) {
            $coordinate = [double]::Parse($row.Groups[2].Value, [cultureinfo]::InvariantCulture)
            $proper = [double]::Parse($row.Groups[3].Value, [cultureinfo]::InvariantCulture)
            $race = [double]::Parse($row.Groups[4].Value, [cultureinfo]::InvariantCulture)
            $distance = [double]::Parse($row.Groups[5].Value, [cultureinfo]::InvariantCulture)
            $contracted = [double]::Parse($row.Groups[6].Value, [cultureinfo]::InvariantCulture)
            if ($distance -le 0 -or $contracted -le 0 -or $contracted -ge $distance) {
                throw "$caseName has inconsistent distances: $($row.Value)"
            }
            if ([Math]::Abs($coordinate - $race) -gt 0.04 -or
                $proper -lt 0 -or $proper -gt $coordinate + 0.001) {
                throw "$caseName has inconsistent clocks: $($row.Value)"
            }
        }
        Write-Output "$caseName simulation and clock checks passed."
    }
    Write-Output "Logs: $testRoot"
}
finally {
    $env:SUPERTUXKART_SAVEDIR = $savedProfile
    $env:MK_GIVE_POWERUP = $savedPowerup
}
