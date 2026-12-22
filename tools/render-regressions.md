# Mobius Trip rendering follow-up

Test branch: `codex/gameplay-review-fixes`.

## Changes

- Displacement render passes now synchronize attachment writes with subsequent
  shader samples and previous-frame reads with the next clear/write. External
  deferred-pass dependencies cover the whole image because displacement and SSR
  sample outside the current pixel's framebuffer region. Frames still share
  attachments on one graphics queue; queue order alone is not a memory barrier.
- HiZ and ambient-occlusion viewport resource replacement waits for submitted GPU
  work before destroying the old images, pipelines and descriptors. This wait is
  only on replacement, not on every frame.
- A failed frame fence wait now reports its actual Vulkan error instead of
  proceeding to reset/record/submit more work after device loss.
- Exception shutdown clears live projectiles and relativistic effects before
  stopping audio and destroying dependent managers. Caught errors return exit
  code 1 rather than reporting success.
- Leaderboard labels reserve padded bounds and suppress colliding lower-ranked
  labels while continuing to draw every icon. Special titles take precedence
  over ordinary text in the same slot.

## Rejected kart change

Exempting the followed kart from relativity warping made it clip into the warped
track. That experiment was reverted after user feedback. The final build keeps
the original kart/track warp, including its strong high-beta stretching. This is
not a claim that stretching has been reduced. A future reduction must preserve
kart/road alignment and use a validated spacetime transformation.

## Reproducible checks

Run from the repository root after compiling:

```powershell
& tools/test-gameplay-regressions.ps1
& tools/test-race-teardown.ps1
```

The teardown check enables graphics and sound, grants black holes to every AI,
forces firing, and injects an exception after 12 race seconds. It requires a
positive live-black-hole count, the expected exception marker and exit code 1,
and rejects a secondary crash or device-loss report. The exception hook is
restricted to explicit profile runs with `MK_TEST_THROW_AFTER_RACE_SECONDS` set.

For normal fullscreen AI rendering:

```powershell
& build/bin/MinkowskiKart.exe --profile-time=180 --track=mobius_track --numkarts=8 --fullscreen --screensize=1920x1080 --seed=42
```

For a black-hole stress run, use seed 77 and 120 seconds with `MK_GIVE_POWERUP`
set to `black-hole` and `MK_AI_FIRE` set to `1` for that child process. Clear or
restore those environment variables afterward.

## Validation on this machine

Windows RelWithDebInfo build, Intel Iris Xe Vulkan renderer, graphics and audio
enabled. SSAO and SSR were enabled in the current game configuration.

- Build passed.
- Built-in unit tests and all four gameplay/clock cases passed.
- Injected exception with nine live black holes passed; clean exit code 1.
- Normal 180-second fullscreen run passed with exit code 0, all eight kart clock
  summaries and no fatal, exception, stack trace or device-loss report.
- Black-hole-heavy 120-second fullscreen run (seed 77, forced AI firing) passed
  with exit code 0, all eight kart clock summaries and no fatal, exception,
  stack trace or device-loss report. Screens inspected at approximately 0:14
  and 1:22 showed active effects and readable labels.
- Sampled normal-race screens at approximately 0:08, 0:49, 1:49 and 2:21 showed
  the original warp and readable leaderboard labels. This was periodic visual
  inspection, not continuous frame capture.

Detailed local logs are under `build/followup-validation/` (ignored by Git).
The viewport replacement paths were reviewed in code; a forced in-race viewport
resize has not been separately exercised. Khronos validation layers are not
installed on this machine, so these runs do not constitute synchronization
validation or proof that every possible device-loss cause is eliminated.
