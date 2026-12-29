# Handoff: open work on Minkowski Kart

State of 30 December 2026, branch `wip/asteroid-black-hole`. The asteroid (2a, 2b, 2c), the black hole ring (3a)
and the swallowed karts (3b) are written and tested on Windows. The long version of this list, with the design and
its reasons, is in the git history (commit `433407a7`). Delete this file when the points below are done.

## Left to do

1. **The user plays it**, then commit and merge.
2. **Online:** never tested, because it needs two games at the same time. 2b, 3a and 3b change what is sent, so clients
   and servers with and without them can't play together. Look at: a kart that falls in after a rewind, all karts
   of a black hole free in the same tick, a target that is thrown back.
3. **Metal (macOS):** its shaders are ported by hand. They only have the red color of frozen karts. The ring, the view
   from the inside and the images at the horizon (`displace_color.frag`, `camera.glsl`, `spacetime_effects.frag`) are missing,
   and nothing was run there.
4. Not looked at: a restart from the pause menu, frozen karts with the true colors of light turned on, and without
   advanced lighting (there a black hole is only a sphere).

## Rules

- Only one game at a time, always with `--no-sound`, and windows on monitor 1, not 2.
- Commit and push only when the user asks.
- **Don't add smoothing or delay** to the standard camera.

## Decisions

- The 4 seconds of a black hole are seconds of the displayed clock. Offline that is less time in the simulation, see
  `SwallowedAnimation::getTimeScale()`.
- A black hole and the karts in it are drawn as they were when their light was emitted (`getSeenLens`, `FrozenKart`).
- Asteroids don't collide with each other, because two for the same kart come out of the same place.
- Frozen karts are red even if the true colors of light are turned off.

## Test results

- `tools/test-gameplay-regressions.ps1` and `--unit-testing` pass. No crash in any run.
- Asteroid, two karts on four tracks: 13 of 13 first shots hit directly. The other 4 were second shots at a kart that
  was just thrown away. Eight karts that all fire at once: 45 of 53 landed within the blast radius (12 m).
- Asteroid without a target: wormhole, asteroid and impact are seen, also behind (`MK_TEST_LOOK_BACK=1`). If the
  driver still accelerates after the start, the light of a shot backwards takes very long to arrive.
- Black hole: races, battle, soccer, follow the leader, split screen (OpenGL), Möbius Trip and the demo. All karts of
  one black hole get out in the same tick, never inside each other.
- Einstein at the start in split screen and in an arena, and the rescue on Möbius Trip.

## How to test

`python tools/parallel-test.py sync NAME`, `build NAME`, then
`run NAME LABEL SECONDS K=V ... -- -N --track=lighthouse --numkarts=8 --laps=3 --no-sound`. Useful variables:
`MK_TEST_AI_PLAYER=1`, `MK_GIVE_POWERUP=black-hole`, `MK_AI_FIRE=5`, `MK_TEST_SPIN=0.9`, `MK_AUTO_SHOT=6,0.25`,
`MK_TEST_PLAYERS=2`, `MK_TEST_LOOK_BACK=1`, `MK_TEST_RESCUE=5`. The demo: `--powerup-demo=black-hole`.
