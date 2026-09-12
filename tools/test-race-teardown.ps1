param(
    [string]$Executable = "$PSScriptRoot/../build/bin/MinkowskiKart.exe"
)

$ErrorActionPreference = 'Stop'
$testRepo = (Resolve-Path "$PSScriptRoot/..").Path
$testExe = (Resolve-Path -LiteralPath $Executable).Path
$testRoot = Join-Path $testRepo 'build/followup-validation/teardown'
New-Item -ItemType Directory -Force -Path $testRoot | Out-Null
$savedPowerup = $env:MK_GIVE_POWERUP
$savedFire = $env:MK_AI_FIRE
$savedThrow = $env:MK_TEST_THROW_AFTER_RACE_SECONDS
$game = $null
try {
    $env:MK_GIVE_POWERUP = 'black-hole'
    $env:MK_AI_FIRE = '1'
    $env:MK_TEST_THROW_AFTER_RACE_SECONDS = '12'
    # Keep graphics and audio enabled: the original failure was in a live
    # projectile's audio/render cleanup after a renderer exception.
    $game = Start-Process -FilePath $testExe -WorkingDirectory $testRepo `
        -ArgumentList @('--profile-time=30', '--track=mobius_track',
            '--numkarts=8', '--seed=42', '--fullscreen',
            '--screensize=1920x1080', '--stdout=game.log',
            "--stdout-dir=`"$testRoot`"", '--no-console-log') -PassThru `
        -RedirectStandardOutput (Join-Path $testRoot 'console.log') `
        -RedirectStandardError (Join-Path $testRoot 'stderr.log')
    $null = $game.Handle
    if (!$game.WaitForExit(180000)) {
        throw 'Teardown test timed out.'
    }
    $game.WaitForExit()
    $output = Get-Content -LiteralPath (Join-Path $testRoot 'game.log') -Raw
    if ($game.ExitCode -ne 1 -or
        $output -notmatch 'Injecting exception with [1-9][0-9]* live black holes' -or
        $output -notmatch 'Exception caught : Injected race teardown test' -or
        $output -match 'StackTrace|Access violation|\[fatal\s*\]|VkResult -4') {
        throw "Teardown regression failed (exit $($game.ExitCode)). Logs: $testRoot"
    }
    "PASS: live black-hole exception teardown exited with expected code 1." |
        Tee-Object -FilePath (Join-Path $testRoot 'result.txt')
    Write-Output "Logs: $testRoot"
}
finally {
    if ($game) {
        if (!$game.HasExited) {
            $game.Kill()
            $game.WaitForExit()
        }
        $game.Dispose()
    }
    $env:MK_GIVE_POWERUP = $savedPowerup
    $env:MK_AI_FIRE = $savedFire
    $env:MK_TEST_THROW_AFTER_RACE_SECONDS = $savedThrow
}
