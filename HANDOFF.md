# Handoff: open work on Minkowski Kart

State of 29 December 2026. Three sessions worked on the game at the same time and are paused.
This file lists what they were doing, for a session that carries on from a clone of this repository.
Delete it when the work is finished.

**The unfinished code is on this branch, `wip/asteroid-black-hole`, not on `main`.** One commit each, oldest first:

1. Asteroid (2a, 2b, 2c). Its texts and its range in `data/powerup.xml` are in the next commit.
2. Black hole ring (3a), finished and tested.
3. This file.
4. Swallowed karts (3b): **never compiled, and does not compile yet**. To build or play the rest,
   check out the commit before it.

Below, "not committed" and "on the original computer" were written before this branch was made;
"patch A" / `ring.patch` is commit 2, "patch B" / `swallow.patch` is commit 4, `asteroid.patch` is commit 1.

## Overview

| # | Task | Status |
|---|---|---|
| 1a | Cockpit, standard and drone cameras (key C) | Done, commit `635532cd` |
| 1b | One Einstein starts the race, his lights, rescues on Möbius Trip | Done, commit `deca9b24`; some checks left |
| 2a | Asteroid: aim | Written and tested, on this branch; measure again, because its numbers changed since |
| 2b | Asteroid: bigger entrance and impact, stars wait for the light | Written, compiles, not verified |
| 2c | Asteroid: random visible spot if nobody is in range | Written, **looks broken** |
| 3a | Black hole: thrown, chosen spin, ring held by a magnet | Done and tested, on this branch |
| 3b | Black hole: swallowed karts freeze outside, fall in inside, freed after 4 s | Started, never compiled |

## To do, in this order

1. Check out this branch, build the commit before the last one, and check that it runs.
2. Asteroid: fix the random spot (2c), look at the pictures (2b), measure the hit rate (2a), and check that a
   target is never thrown through a wall or off the road. Details: "Asteroid", sections 3 and 6.
3. Black hole: finish 3b. Details: "Black hole", "B: what is left, in order".
4. Correct the texts: the asteroid and black hole cards in `docs/physics.html`, `CHANGELOG.md`, `README.md`,
   `help3.stkgui` and the demo texts in `tutorial_world.cpp`.
5. Checks that are left for the finished work (1a, 1b): split screen, online, arenas, restart.
6. Run `tools/test-gameplay-regressions.ps1` and `--unit-testing`, then ask the user to play it.

## Rules

- Only one game at a time, always with `--no-sound`, and windows on monitor 1, not 2.
- Commit and push only when the user asks.
- 2b, 3a and 3b change what is sent online: clients and servers with and without them can't play together.
- The Metal shaders are ported by hand and don't have the changes of 3a.
- Files that both 2 and 3 change: `data/powerup.xml`, `CHANGELOG.md`, `docs/physics.html`. 1b and 3a both
  change `race_gui_base.*`.

---

## Handoff: Einstein at the start, and Hawking rescues on Möbius Trip

### What the user asked for
1. "make Einstein start the race for everyone and not just be in front of the player."
2. "on Mobius trip, there's some bugs with hawking rescue, sending players back to the start of the race or the wrong orientation."
3. Later, about the wrong light colours found on the way: "with the light colors i thought it just rotated his plaque ether way fix the bug".
4. "Commit the working tree changes with a sensible message." Only this session's changes were committed, because two other sessions had uncommitted work in the same folder.

### Status
All of it is written and committed on `main` as `deca9b24`
("One Einstein starts the race for all, and fix rescues on Möbius Trip").
Nothing of this session is uncommitted. There is no code left to write for these requests.

### Design

#### One Einstein (`src/states_screens/race_gui_base.{cpp,hpp}`, `src/graphics/referee.{cpp,hpp}`)
- `RaceGUIBase::reset()` first sets the old place next to each kart, `setStartScale(1)`, then calls
  the new `placeRefereeAheadOfGrid()`. That returns false, and so keeps the old place, unless the
  world is a `LinearWorld` with a `DriveGraph` and karts.
- The first row is the kart furthest along the forward axis of kart 0. `grid_length` is the distance
  from the first to the last kart along that axis.
- `scale = min(2 + 0.09 * grid_length, 4)`, `ahead = 6 + 1.5 * scale` metres along successor 0 of the
  drive graph, `HEIGHT = 2.4` m above the road (ray cast from 2 m above to 5 m below the node).
- All entries of `m_referee_pos`, `m_referee_rotation` and the new `m_referee_up` get the same value.
  `preRenderCallback` moves him along `m_referee_up`, not along the normal of the camera's kart.
- `Referee::getGridRotation()` is the start rotation without the turn towards a kart beside him.
  `Referee::setStartScale(factor)` multiplies the scale of `referee.xml`.
- HEIGHT was 1.6 at first; then the text "Set!" hid his lights from the back row on straight roads.

#### Lights (`Referee::selectReadySetGo`)
The plaque doesn't turn. The texture `traffic_light.png` (red, amber, green from the top) is shifted.
The separate light board shows the lowest third without a shift, so its offset is
`((rsg + 1) % 3) * 0.333`. The old model without a board keeps `rsg * 0.333`.
Before: green, red, amber. Now: red, amber, green.

#### Rescue on Möbius Trip
The driveline has 1536 nodes in two tours; node n and n + 768 are at the same place with opposite normals.
- `DriveGraph::getOppositeNode(n)`: that other node, or `UNKNOWN_SECTOR` on all other tracks
  (centres within 1 m and dot of the normals < -0.9). `getNodesBetween(a, b)`: shorter way round the loop.
- `DriveGraph::computeChecklineRequirements`: checklines of both tours coincide, and the first match
  was always taken. So nodes from 31.5 to 121.5 degrees of the first tour needed checkline 4, and a
  rescue there went back to the start line. Now the test points are raised 2 m along the normal, and
  a `CT_NEW_LAP` line counts as the lap structure (index 0).
- `CheckLine` constructor: takes the normal of the right face; the direction from p1 to p2 tells which.
- `TrackSector::selectFace()`: chooses the node by the side of the road on which the object is. If it is
  off the road or within 0.1 m of the surface, the node nearer to the previous one is used. On this
  track the road counts up to 8 m from the middle (`MobiusSurface::ROAD_HALF_WIDTH`), not only the 5.6 m
  of the driveline.
- `TrackSector::isOnOtherFace()`: if the node is more than a quarter of the loop from the last valid
  node, the valid nodes are not updated. A rescue then returns the kart to the face where it was.
- `LinearWorld::getRescuePositionIndex`: the old swap by the up vector of the kart is removed, because
  it put karts on their roof on the other face. `getRescueTransform` builds the axes directly from the
  normal and the direction to the next node, not with `shortestArcQuat`, which is unstable upside down.
- `stk-assets/tracks/mobius_track/scene.xml`: the 8 check lines now have a half width of 8.5, not 5.6.
  Same in `BlenderConversionScripts/generate_mobius_track.py` (`CHECK_LINE_HALF_WIDTH`). Keep both in step.

#### Computer drivers (`src/karts/controller/ai_base_controller.cpp`)
`crashed()` clears `m_collision_ticks` when it sets `m_stuck`, so one bump on landing doesn't cause the next rescue.

### Files
Only this session's: `referee.*`, `ai_base_controller.cpp`, `linear_world.cpp`, `check_line.cpp`,
`drive_graph.*`, `track_sector.*`, the Möbius `scene.xml` and its generator.
Shared: in `race_gui_base.*` everything about the referee is ours, `drawBlackHoleSpin` and the include of
`items/black_hole.hpp` belong to the black hole session. In `CHANGELOG.md`, "Unreleased", ours are the four
lines on Einstein, his lights, Möbius Trip rescues and stuck computer drivers.

### Tested (Windows)
- Forced rescues of computer karts, many thrown into the air first. Old code: 57 of 170 landed more than
  12 m away, mostly at the start line. New code with the wide check lines: about 3,700, all back on the
  right stretch of road; the few beyond 12 m were karts that were high in the air.
- `tools/test-gameplay-regressions.ps1`: unit tests and all four races passed.
- Without graphics: 2 laps with 8 karts on `mobius_track`, 1 lap with 6 karts on `nurburgring_gp` and
  `lighthouse`; all karts finished.
- Pictures of the start on `mobius_track` (1 and 12 karts) and `lighthouse` (1 and 8) with Vulkan, and on
  `mobius_track` with OpenGL. OpenGL and the lights were seen at HEIGHT 1.6; 2.4 was seen with Vulkan only.
- These runs used the shared folder, with the work of the other two sessions in it. Of the commit alone,
  only the seven changed .cpp files were checked, for syntax.

### Not tested or not certain
- Online play, split screen, arenas (the old place next to the kart), follow the leader, and a race restart.
- The repeated rescue of a computer driver was seen in one race (69 rescues instead of about 21) and never
  again, also before the fix. The cause is inferred from the code.
- A kart put on the wrong face was found by reading the code; the tests of the old code didn't show it.
- Check lines and progress on this track changed, so clients and servers with and without the commit may
  disagree about them. Not examined.

### Left to do
Nothing is required. Useful checks, in this order:
1. Build a clean clone and run `tools/test-gameplay-regressions.ps1`. Expected: all pass.
2. Start: `MK_AUTO_SHOT=0.2,0.8`, arguments `-N --track=lighthouse --numkarts=8 --no-sound`. Expected: one
   Einstein ahead of the grid, red, amber, green, not hidden by the text.
3. Split screen: the same with `MK_TEST_PLAYERS=2 --numkarts=5` (without `--ai=`). Expected: both see the same one.
4. Rescue: `MK_TEST_AI_PLAYER=1 MK_TEST_RESCUE=5`, `--track=mobius_track`. Expected: the kart returns to where
   it was, upright and facing along the road, also in the first 100 m.
5. An arena, a restart from the pause menu, and an online race.

### Temporary code and assets
No test code is left in the source; `grep -rnE "TMPRES|TMPWHY|MK_TMP" src` should find nothing of this session.
The forced rescues of all karts used such code, which was removed; `MK_TEST_RESCUE` only rescues players.
No new assets or generator scripts.

---

## Handoff: asteroid aim, asteroid spectacle, camera switch

Everything under "Asteroid" is **not committed**. `asteroid.patch` (based on `deca9b24`) and the
working tree with it are on the original computer. Nothing here needs new assets or generator scripts.

### 1. Camera switch: done and committed (`635532cd`)

User's words: "affixed to a stick 1 meter up and 2 meters behind the driver in standard mode",
"rigid also means aligned with the kart", "add a camera toggle to switch between modes and add a
cockpit drivers view, standard and drone chase".
- Key C (`PA_CHANGE_VIEW`, saved as "changeCamera") cycles cockpit -> standard -> drone.
- Standard is rigid: 2 m back, 1 m up, no smoothing. **Don't add smoothing or delay**: the user
  first picked "too shaky", then withdrew it ("camera is much better now").
- Not tested: split screen, online, `tools/test-gameplay-regressions.ps1`.

### 2. Asteroid: what the user asked for

1. "it should almost always hit one car in front or one car behind if im holding B at the time".
2. "the wormhole should open up well in front of the target, as this is how it manages to hit the
   car front despite traveling subluminally".
3. "I wanted them to be heading towards the carts in front, from in front of those carts" (head-on,
   not dropping onto them from behind).
4. "make it aim behind if player is in first".
5. "its not cinematic enough sometimes i dont even see it happen just the kart beyond light range
   gets starred". I proposed four steps and the user said "do items 1-4":
   (1) only targets in visual range, (2) stars wait for the light of the hit, (3) bigger entrance,
   (4) stronger impact. An optional picture-in-picture hit camera was offered and **not** chosen.
6. "if none is in range just randomly fire it near the edge of visual range but so i can see the
   whole thing".

| Requirement | Status |
|---|---|
| 1-4 aim | written, uncommitted, **tested, works** (before the changes for 5 and 6) |
| 5 (1)-(4) spectacle | written, uncommitted, compiles and links, **not verified** |
| 6 random visible spot | written, uncommitted, **looks broken**, see "First thing to fix" |

### 3. First thing to fix

One race alone on `hacienda` (nobody to aim at) ran without a crash, but **none of its 25 pictures
shows a wormhole, asteroid or impact**, although shots were used up.
Likely cause, from reading the code, **not confirmed**: `Asteroid::findRandomExit()` doesn't limit the height
of the mouth to the bounding box of the track. `findExit()` does ("Nothing can be outside of the
track": height <= max.y - 1 - below.y), and `Flyable::updateAndDelete()` removes projectiles outside
of that box. On hacienda the limit is about 9.6 m, and EXIT_HEIGHT is now 12.
Fix: share that limit between both functions. Then log the chosen place as for "MOUTH" (that line
is only printed with a target) and look at pictures again. If it still isn't seen, check the
distance: the place is `drive + 30..45 m` ahead, and `drive` alone is about 27 m at top speed.

### 4. Design

All in `src/items/asteroid.cpp`; c is the local speed of light, `up` the normal of the road.

Aim
- `onFireFlyable()`: backwards = look back key. In a `LinearWorld`, a kart in place 1 that doesn't
  look back tries `findTarget(owner, true, range)` first. Otherwise `findTarget(owner, backwards, range)`.
  Range = `max-distance` of the asteroid in `data/powerup.xml` (90 originally, now 50).
- `search()`: opens when light from the shot reaches the target or after `MAX_OPEN_TIME` 0.3 s (the
  shot goes through the wormhole). The old rule waited for light alone, which hardly catches up with a
  fast kart; that was the original bug. While the target is in a kart animation (just hit by something
  else) it waits, at most `MAX_WAIT_TIME` 3 s.
- `findExit()`: fall speed `FALL_BETA` 0.65 c, speed along the road `MEET_BETA` 0.45 c **towards** the
  target. Lead = v * WAIT_TIME + (v + 0.45 c) * height / (0.65 c), so they meet head-on.
  Total about 0.79 c. Lower exits in tunnels and below bridges.
- `followTarget()`: each step keeps the fall speed and turns the rest to where the target will be.
  `limitFall()` keeps it below 0.99 c.
- `canReach()` is only for computer drivers: closer than `AI_DISTANCE` 50.
- Tested values were FALL 0.55, MEET 0.6, EXIT_HEIGHT 10, WAIT_TIME 0.15, range 1000. The present
  ones (0.65, 0.45, 12, 0.4, 50) are for the spectacle, so **the hit rate must be measured again**.

Random spot (`findRandomExit()`): 30-45 m ahead of where the owner will be when it lands, 0.4 times
that if backwards. Comes closer in steps of 4 m until rays from the predicted eye to the landing place
and to the mouth are free. The number comes from tick and kart id, so all computers agree online.

Spectacle
- `src/graphics/stars.*`: `showFor()` stores place and time; the stars stay hidden and their time
  doesn't run until `SP::isEventSeen()`. This applies to all hits.
- `src/graphics/mini_wormhole.*`: radius is a parameter (up to 4 m, was 1.8), opens in 0.3 s, and
  `addRoadGlow()` draws a ring where the asteroid will land (6 -> 2 m, blue -> orange).
- `AsteroidImpact` (in asteroid.cpp): `updateGlow()` = shock ring to 24 m in 0.8 s and flash (0.4 times
  with `reduce-flashing`), `spawnRocks()` = 9 pieces of `asteroid-meshy.spm`.
- `CameraNormal::shakeAll(position, 70)`: up to 0.035 rad, decays at 4.5/s, only in the relativity camera.
- `src/karts/explosion_animation.*`: `throwBack()` moves the target up to 8 m back while it is in the
  air; `findLanding()` checks walls, slope and reset materials. Saved as bit 1 of the flag byte, so
  clients and servers with and without this can't play together.
- `DRAWN_SCALE` 1.8 for the rock; longer and larger particles in `data/gfx/asteroid_{plasma,smoke}.xml`.

### 5. Files

Only mine (all in the patch): `src/items/asteroid.*`, `src/graphics/stars.*`,
`src/graphics/mini_wormhole.*`, `src/karts/explosion_animation.*`,
`src/graphics/camera/camera_normal.*`, `data/gfx/asteroid_plasma.xml`, `data/gfx/asteroid_smoke.xml`.

Shared files, mine is only:
- `data/powerup.xml`: `max-distance="50"` in the asteroid item. The rest is the black hole session's.
- `CHANGELOG.md`: the "Asteroids nearly always hit ..." line under "Unreleased". **Out of date**: it says
  "from far away".
- `docs/physics.html`: the "Asteroid" card. **Out of date**: exit 12 units up, range 50, random spot.

No temporary code of mine is left. The "MOUTH" and "LANDING" log lines only appear when
`MK_GIVE_POWERUP` is set and can stay.

### 6. What is left, in order

1. Fix the random spot (section 3).
2. Check the pictures: wormhole, ring on the road, rock with trail, impact, stars after the impact.
   Vulkan and OpenGL (`--render-driver=opengl`).
3. Measure the hit rate again. Two karts give clean results; with more, all fire at once and hit each
   other's targets.
4. Check that the target is thrown back, and never through a wall or off the road, also on `mobius_track`.
5. Correct the changelog line and the physics card. Check the texts in `help3.stkgui` and
   `getDemoText()` in `tutorial_world.cpp` (coordinate with the black hole work).
6. Ask the user to play it, then commit.

How to test (from `build/bin`, one game at a time, always with `--no-sound`):
environment `MK_TEST_AI_PLAYER=1 MK_GIVE_POWERUP=asteroid MK_AI_FIRE=5`, for pictures also
`MK_AUTO_SHOT=14,0.35`, and `SUPERTUXKART_SAVEDIR` set to a new folder; then
`MinkowskiKart -N --track=hacienda --numkarts=2 --laps=5 --no-sound`. `--numkarts=1` tests the random spot.
In `config-0.10/stdout.log`: "MOUTH from place P forwards|backwards ... X ahead" and "LANDING ... direct hit
0|1, Z ahead of it". Good is: direct hit 1 and Z about +1 (the front), and place 1 is always backwards.

### 7. Test results so far (aim only, before the changes for 5 and 6)

- Old version: 5 of 7 hit, 2 directly, up to 23 m off.
- Last two-kart races on `mobius_track` and `scotland`: 9 of 10 direct hits, all nine on the front
  (0.9-1.2 m ahead of the kart's centre), several at 0.96 c. All first-place shots went backwards.
  The tenth landed 38 m away; the reason is unknown.
- Not tested: battle arenas, online, split screen, everything in requirements 5 and 6 except
  "it builds, and one race alone doesn't crash".

### 8. Traps

- `Flyable` already has a member `getRoadAhead()`; the helper here is called `findRoadAhead()`.
- Two asteroids fired in the same tick at the same target come out of the same place and destroy each other.
- The Windows build copies DLLs into `build/bin` and fails with "Permission denied" while a game runs from
  there, after the program itself was linked.
- "wideToUtf32 error: Invalid UTF-16" (40 lines) at exit is older than the spectacle changes. Not looked into.
- Frame rate on the test laptop (Iris Xe, full resolution) was about 12 fps before this work; the
  effect of the new graphics on it was not measured.

---

## Handoff: black hole (session "blackhole")

Two parts, called A and B below:

- **A "ring"**: finished and tested, but its code is not committed.
- **B "swallowed"**: unfinished; its code was never compiled and is not committed. It goes on top of A.

`ring.patch` (A), `swallow.patch` (B) and the working tree with A are on the original computer.
Where the text says "the patch", it means these. To build A again: replace `laser_dish.*` with
`black_hole_ring.*`, and `build_laser_dish.py` with `build_black_hole_ring.py` (needs numpy and Pillow, no
Blender), which writes `mk_ring.png/.spm`, `mk_ring_boom.spm`, `mk_ring_magnet.spm` and `mk_ring_beam.png/.spm` to
`stk-assets/models`; then delete the `mk_dish*` models. New source files need a new CMake configure.

A changes the uniform buffer, so shaders and executable must match: rebuild before you play.

### What the user asked for

1. "i liked the mechanics of the black hole previously without the laser pushing it and the player just
   throwing it. but i think the laser making it is cool could we use a shorter boom and perhaps a ring like
   this to make it" (with a picture of a ring in orbit). **Done (A).**
2. "I should also be able to choose the spin. So if you press space once, it builds the black hole. And I have
   bar ... oscillating from left to right, with the center corresponding to no rotation. And when you press
   space again, it picks the current bar position ... there should be no kerr effect, and just a Schwarzschild
   black hole. Left is left spinning, and the black hole curves to the left. With the appropriate kerr effect,
   and the same goes for the right." **Done (A).**
3. "remove the cube parts of the ring and make it smooth so its not a direct reference copy", then
   "actually make it look more industrial looking", then "looks great". **Done (A).**
4. "let the ring be magnetically confined by the boom and fall into the black hole when its fired, the boom
   then retracts". **Done (A).**
5. "name a better fate then being knocked an outsider should just see them redshifted and frozen on the horizon
   and and the impacted kart should see itself fall in along with any other karts that fall in the black hole,
   they should be freed at zero velocity when the BH evaporates. tell me what you think the should see in both
   cases". I described the design below. **Started (B).**
6. Choice of the user for 5: "About 4 seconds": the hole evaporates 4 seconds after its first catch. **In B.**
7. "make their track time rapidly increase aswell but reset it after it evaporates to swallow time +4".
   **Written in B, untested.**
8. "i approve of your recommendations and suggested rules" (the design below is agreed; don't ask again).

Rules of the user for testing: only one game executable at a time (it slows the PC), always `--no-sound`,
windows on monitor 1 and never on 2. Commit and push only when the user asks.

### A: how it works (all numbers are in the patch)

- `src/items/black_hole.*`: held in the ring -> `release()` -> `launch()`. `CHARGE_TIME` 0.5 s, `SWING_TIME`
  2.4 s, thrown by itself after `MAX_SWINGS` 3. Spin -1 = left = counterclockwise from above, +1 = right,
  exactly 0 for the middle 14% on each side (`NO_SPIN_PART`). The way curves by `CURVE_RATE` 0.9 rad/s times
  `exp(-age / CURVE_TIME 1.5 s)`; `FRAME_DRAGGING` 0.6 pulls karts sideways. `LIFE_TIME` 20 s, the last
  `EVAPORATION_TIME` 0.8 s shrinks. Its owner is safe for `OWNER_SAFE_TIME` 4 s. It passes through teammates;
  a shield loses time and protects for 1.2 s.
- State for rewind/network: flags byte (1 released, 2 backwards), then spin int8, release ticks u16, speed
  float, or the time in the ring as float. So clients and servers with and without it can't play together.
- `src/karts/black_hole_ring.*` (replaces `laser_dish.*`): only visual. Boom, magnet, ring with two lasers. Online
  it waits up to `WAIT_TIME` 1 s for the server to confirm the hole (`m_waits`).
- `kart_gfx.*` owns the ring, `powerup.cpp` fires it (newProjectile first, then showBlackHoleRing).
- Bar: `RaceGUIBase::drawBlackHoleSpin`, data from `BlackHole::getSpinBar`.
- AI presses again when `isAimed()`: `arena_ai.cpp`, `skidding_ai.cpp`, `test_ai.cpp`.
- Rendering: `m_black_hole_spins[4]` = [spin, disk phase, 0, 0] at the end of the camera UBO, in `camera.glsl`,
  `header.txt`, `ge_vulkan_camera_scene_node.hpp`, `sp_base.cpp` (`SP_EFFECT_UBO_FLOAT_COUNT` + 16, tail index 704),
  `fixed_pipeline_renderer.cpp`, `tonemap.frag`. Shadow, disk and dragging are in
  `data/shaders/utils/spacetime_effects.frag`, shared by Vulkan and OpenGL.
- The Metal shaders (`data/shaders/ge_metal`) are ported by hand and were **not** updated.

Documentation edits of A (uncommitted in the shared checkout, not in the patch): the black hole sentence of the
power-up paragraph in `README.md`; the "Black hole" card in `docs/physics.html`; one line in
`PARALLEL_TESTING.md` (`MK_TEST_SPIN=-0.9`: the spin that computer drivers choose, from -1 to 1); and this line
under "Unreleased" in `CHANGELOG.md`:

> - Black holes are thrown again, and you choose their spin. The first press of the fire key makes one: two lasers in a ring, which floats in the magnet of a short boom, squeeze light until it becomes a black hole. A bar then swings from left to right, and the second press throws the black hole with the spin that the bar shows, and the ring falls into it. In the middle it has no spin and flies straight, a Schwarzschild black hole. To the left or right it is a Kerr black hole: its way curves to that side, it drags karts and light around itself, and its disk and shadow look accordingly. If you don't press again, it is thrown after three swings. It rolls on after a hit, as it did before 2.3. Online, clients and servers with and without this change can't play together.

(The sentence "It rolls on after a hit" becomes wrong with B.)

Which files are mine: every file named in patch A, the deleted files, the six `mk_ring*` files and the
documentation edits above. Of the files that others also changed, only the hunks in patch A are mine:
`data/powerup.xml` (black hole entry; the asteroid line isn't mine), `kart.cpp`, `skidding_ai.cpp`,
`race_gui_base.*`, `sp_base.*`, `tutorial_world.cpp`, `CHANGELOG.md`, `docs/physics.html`.

#### Tested (A)

- Left, right and no spin on Vulkan, right on OpenGL: heading 85->56 degrees to the left, 92->118 to the right,
  straight without spin.
- 8 karts, 4 karts looking back, split screen with 2 players, 8 karts on OpenGL, tutorial demo on Vulkan and OpenGL.
- Teardown with an injected exception while 13 holes were alive: expected exit code 1.
- `test-gameplay-regressions.ps1`: passed before and after the merge. The real build started and ran a short race.
- `--unit-testing` with Vulkan says "Testing successful" but then crashes at exit in a static destructor of
  `ge_vulkan_command_loader.cpp`. I did not change that file; whether it crashed before A is **not known**.
- Not tested: online play, rewind, Metal.
- Known: a thrown hole can bounce off a kart back to the thrower. B fixes it (the hole stops at the first catch).

### B: the agreed design

**From the outside:** a swallowed kart slows down near the horizon and never crosses it. It gets flat against the
edge of the shadow and stays, wheels and driver stopped, orange, then deep red and dark, but a faint red glow
remains (a deliberate cheat). Each kart freezes where it went in. Without spin the images stay, with spin they are
dragged around in its direction. They are only light: no collisions.

**For the driver inside:** no wall at the horizon, the own clock is normal. The black shadow grows until it is about
half of the view. The outside is squeezed into a bright band, bluer along the band and redder away from it, and it
swirls with spin. The own kart is stretched along the fall and squeezed from the sides. Karts that fell in earlier
look frozen at the horizon until the driver has crossed it too, then they are seen ahead, falling as well. Later ones
appear behind. The displayed track time runs faster and faster.

**Evaporation:** images brighten from red to normal in the blue Hawking flash. All karts reappear side by side at zero
speed, facing along the track, invulnerable for a short time. The track time shows the real time again, which is the
time of the first catch + 4 s (only the display changes, never the race clock or results).

**Rules:** the hole stops at its first catch and evaporates 4 s later; karts that fall in later get out at the same
moment; shields and teammates work as now; the owner can be swallowed after the first four seconds.

#### B: what is written (patch B, never compiled or run)

- `src/karts/swallowed_animation.*`: new animation `KAT_SWALLOWED = 3`. Holds centre, radius, spin, end ticks, slot
  and release place, and saves all of it. Contains the image and camera mathematics: `getOutsideImage`,
  `getInsideImage`, `updateCamera`, `getFallView`, `getOutsideTime` (track time + 3 * (exp(2.1 t) - 1)).
- `black_hole.*`: `m_catch_ticks`, `CATCH_TIME` 4 s, `getLifeTime`, `setLifespan`, `swallow`; flag 4 in the saved
  state followed by the catch ticks as u16; at rest and without contact response after the first catch; `isSolid` is
  false then, or another projectile would destroy it while karts are inside.
- `abstract_kart.*` `isSwallowed`, `kart_rewinder.cpp` recreates it, `kart.cpp` speed 0, sound paused, lapse 1.
- `race_gui.cpp` track time on the dashboard and, with one camera, on the timer. `race_gui_base.cpp` small red icon.

Known faults in it: `m_catch_up` (the up direction at the catch) is used in `BlackHole::swallow` but **not declared**
in the header. Declare it as btVector3 and also save and restore it, because a kart can fall in after a rewind.
`getUp` reads the body's gravity, which is 0 after the catch.

#### B: what is left, in order

1. Fix the above and make it compile. Check the logic without graphics.
2. **Camera:** in `CameraNormal::update`, before everything else that depends on the mode, call
   `SwallowedAnimation::updateCamera` for a swallowed kart if the inside view can be drawn (relativity on and
   `hasDopplerPass()` in `sp_base.cpp`); otherwise stand still and look at the hole. Set the up vector and near value.
   Afterwards set `m_rc_initialized = false`, and reset near value and up vector.
3. **Images:** at the end of `SP::updateRelativityKartVelocities`, for each swallowed kart, replace its entry in
   `g_kart_images`: `m_change` = wanted matrix * inverse(relative transformation of the root), `m_velocity` 0,
   `m_centre` = its position, `m_doppler` = colour, and erase its extra images. Use the inside image if the camera's
   kart is in the same hole, otherwise the outside image with delay = distance / c (it returns false while older light
   is still arriving: then keep the normal image). Trap: instance data stores rotation + scale, no shear, so
   scale only along the kart's own axes (the patch does).
4. **Outside, shader:** the lens treats everything less than 10 radii in front of the hole as background, so it would
   hide the frozen images. Plan: `BlackHole::updateGraphics` passes the up direction to `setBlackHoleLens` once karts are
   inside; send it octahedral-encoded in the free z, w of `m_black_hole_spins` (z + 2, so z > 0.5 is the flag);
   `blackHoleSurfaceVisibility` returns 0 for pixels less than 1.7 radii from the centre and higher than 0.8 radii below it.
5. **Inside, shader:** add `vec4 m_fall[2]` at the end of the UBO (same places as `m_black_hole_spins`):
   [direction in the world, angle], [strength, swirl, flash, inner distance]. New function in `spacetime_effects.frag`,
   called first in `displace_color.frag` and `tonemap.frag`: pixels nearer than the inner distance (1.68) are karts in the
   hole and stay as they are; inside the angle it is black; outside, with b = angle from the edge, sample the scene
   at theta - 0.65 * strength * exp(-b / 0.28), turned by swirl * exp(-b / 0.5), mirrored at the borders of the view, and
   not from pixels of the karts; blue and bright near the edge, red and dark above. Leave out the lens of that hole for
   this camera in `buildRelativityUBOTail`. The flash also has to fade for about 0.5 s after the release.
6. **Checks** (one game at a time, `--no-sound`). `MK_GIVE_POWERUP=black-hole` also logs throws and catches. Useful:
   `MK_AUTO_SHOT=6,1.5 MK_AI_FIRE=2 MK_TEST_AI_PLAYER=1 MK_TEST_SPIN=-0.9 ... --windowed --render-driver=vulkan -N
   --track=lighthouse --numkarts=8 --laps=3`; `MK_TEST_PLAYERS=2` for split screen (one player inside, one outside);
   `MK_TEST_LOOK_BACK=1`; `--relativity-lesson` for the tutorial demo; `--render-driver=opengl` for OpenGL;
   `--track=mobius_track` for a road that is upside down. Expect: all karts of one hole are free in the same tick, at
   speed 0, on the road, not inside each other; the hole doesn't move after the first catch; the track time jumps back to
   the real one. Then run `test-gameplay-regressions.ps1` and `--unit-testing`.
7. **Texts:** README, physics page, changelog ("It rolls on after a hit" is wrong then), help3.stkgui, and the demo text in
   `tutorial_world.cpp` (`getDemoText`; the demo waits for animations and lasts 10 s, which may be too short).

### Temporary or debug code

None that must come out. `MK_TEST_SPIN` and the log lines under `MK_GIVE_POWERUP` are meant to stay, like the other
debug variables of the game.
