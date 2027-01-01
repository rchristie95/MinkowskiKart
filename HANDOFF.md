# Handoff: open work on Minkowski Kart

State of 30 December 2026, branch `steam-polish`: the work for a free release on Steam (Windows, split screen, LAN).
The game is finished as far as it can be tested on one computer. What is new is in `CHANGELOG.md`, the way to the release
is in `steam/CHECKLIST.md`. Delete this file when the points below are done.

## Test it on another Windows computer

Needs Git and about 10 GB of free space. In PowerShell:

```powershell
git clone --depth 1 -b steam-polish https://github.com/rchristie95/MinkowskiKart
cd MinkowskiKart
powershell -ExecutionPolicy Bypass -File setup_cmake.ps1
powershell -ExecutionPolicy Bypass -File setup_dependencies.ps1

$tc = "$PWD/.build-tools/llvm-mingw/llvm-mingw-20260407-msvcrt-x86_64".Replace('\','/')
$cmake = "$PWD/.build-tools/cmake/cmake-4.3.1-windows-x86_64/bin/cmake.exe"
$env:PATH = "$tc/bin;$tc/python/bin;$env:PATH"
& $cmake -S . -B build -G Ninja "-DCMAKE_MAKE_PROGRAM=$PWD/.build-tools/ninja/ninja.exe" -DLLVM_ARCH=x86_64 "-DLLVM_PREFIX=$tc" "-DCMAKE_TOOLCHAIN_FILE=$PWD/cmake/Toolchain-llvm-mingw.cmake" -DCHECK_ASSETS=OFF -DUSE_WIIUSE=OFF -DCMAKE_BUILD_TYPE=RelWithDebInfo
& $cmake --build build --parallel --target supertuxkart

$env:SUPERTUXKART_DATADIR = "$PWD"
./build/bin/MinkowskiKart.exe
```

In an existing checkout: `git fetch`, `git switch steam-polish`, `git pull`, then build again. Old programs lack the new
code, so build before you judge the tracks. In a new PowerShell window, set `SUPERTUXKART_DATADIR` again before the start.

New since the last handoff, all on the first page of the track selection:

- **Karticle Kollider** (2 laps): the CERN accelerators up to the LHC. Look at: the detectors, the bend at the beam dump, the
  frame rate in OpenGL.
- **Double Slit** (3 laps): at the slits a mirror kart of you comes out of the other one, drives forward and knocks others
  out. Is it clear what happens, and does it ever hit you?
- **Wormhole** (2 laps): mountains and a rainy city at night, joined by two wormholes. The worlds are complete
  and 1 km above each other, and the passage is a third place. `src/tracks/wormhole_passage.cpp` moves karts and items between
  them by a shift that nobody sees. The other world is drawn in the mouths and
  inside by `src/graphics/track_wormhole.cpp` from still pictures, so karts on the other side aren't seen. `lensTrackMouths` in
  `spacetime_effects.frag` bends the world around a mouth. After changes near a mouth, run `wormhole_views.py` to
  photograph the worlds again. The Metal shader doesn't bend the world around the mouths. Not tested in a network game. Look at: the change of light, the rain
  sound only in the city, the frame rate.
- **Penrose Descent** (3 laps): stairs that always go down, then roads up the walls. Do the stairs look like stairs? Can you
  get over the side walls?
- **Calabi-Yau manifolds** (the hazard that folds up the view): new exact shape. Best seen on Gedankenring.
- **Gedankenring** (1 lap) replaces the Nürburgring: same road (OpenStreetMap, the credit must stay), new scenery and five
  thought experiments, computed for each camera from the light delay in `src/graphics/thought_experiments.cpp`. They are only
  a picture, and don't touch the race. Made by `generate_gedankenring.py`, `gedankenring_scenery.py` and `gedankenring_map.json`.
  The demos of the warp bubble and of time dilation use the real power-ups on really driven karts, at the speed of light and
  slow motion of a race: don't give them values of their own. A wave never shows a kart twice, a bubble does.
  The relativity lesson and the power-up demos of the tutorial drive here, too: test them after changes between the start and
  metre 330. The browser version still has its own Nürburgring.

Please drive each track once by hand, forwards and, except Double Slit, backwards, with sound, in Vulkan and OpenGL
(Options > Display). Nobody has done that yet: only computer drivers and pictures were checked, on one RTX 4080. Also untested:
online and LAN play on these tracks, macOS, weak computers. When something is wrong, note the track, the metres in the
display, the renderer and the graphics card.

Known: in Vulkan the road on the minimap is dark on dark, on all tracks. Wormhole is slower than Lighthouse (about 360 and 520
frames per second in Vulkan here). With the default slow light, a race on Karticle Kollider takes about 17 minutes.

## Left to do

1. **Only the owner:** the points marked "You" in `steam/CHECKLIST.md`, first of all the keys, the origin of the pictures,
   music and models, and the Steam account.
2. **Four licence texts** are missing (`licenses/README.md`). The Steam package stops without them.
3. **LAN and online:** never tested with two computers. Items are sent in a new way since the black hole ring, so all
   players need the same version.
4. **Other computers:** weak laptops, AMD and Intel graphics, a Steam Deck, several gamepads. The automatic choice of the
   graphics level is only tested on an RTX 4080.
5. **Metal (macOS):** its shaders are ported by hand and never ran. The black hole ring, the view from the inside, and the
   images at the horizon are missing there. The lens strength is ported, but not tried.
6. **Sounds:** made by `tools/generate_sfx.py` and measured, but nobody has listened to all of them in a race.
7. **Translations** of December 2026 are by an AI. Somebody who speaks the language should look through the menus.
8. The default laps make races of about 3.5 km, cups 2 km (`tools/set-default-laps.py`). Slow light makes some races longer
   than others. Check with players if the lengths are right.

## Rules

- Only one game at a time, always with `--no-sound`, and windows on monitor 1, not 2.
- Commit and push only when the user asks.
- **Don't add smoothing or delay** to the standard camera.

## Decisions

- The 4 seconds of a black hole (for each kart in it) are seconds of the displayed clock. Offline that is less time in the simulation, see
  `SwallowedAnimation::getTimeScale()`.
- A black hole and the karts in it are drawn as they were when their light was emitted (`getSeenLens`, `FrozenKart`).
- Asteroids don't collide with each other, because two for the same kart come out of the same place.
- Frozen karts are red even if the true colors of light are turned off.

- A fast camera sees everything ahead smaller. Vertices are moved one by one, so this needs no care. But effects that
  are drawn into the finished picture have to move their rim as well as their centre (`getSeenRadius` in `sp_base.cpp`),
  else they seem to grow with the speed.

- The tracks of SuperTuxKart are gone, with all textures, library objects and music that only they used. They are in git
  up to commit 921d164e. Names of files can be put together in the code ("icon-" + item in `item_manager.cpp`), so look
  for "Cannot find texture" in the log after you remove a texture. Soccer and the egg hunt show up again if an add-on
  has a field or eggs (`TrackManager::hasSoccerFields`, `hasTracksWithEggs`).
- The name of the OpenGL renderer is `--render-driver=opengl`. Any other name silently starts Vulkan.

## Test results

- `tools/test-gameplay-regressions.ps1` and `--unit-testing` pass. No crash in any run.
- Asteroid, two karts on four tracks: 13 of 13 first shots hit directly. The other 4 were second shots at a kart that
  was just thrown away. Eight karts that all fire at once: 45 of 53 landed within the blast radius (12 m).
- After the exit was moved up to 22 m and the fall made slower: with two karts on three tracks 18 of 24 hit directly and
  23 landed within 12 m; eight karts that all fire at once: 38 of 50 within 12 m. If the exit is moved higher, also
  move it further away (`MEET_BETA` in `asteroid.cpp`), else it is above the picture of the driver behind.
- Asteroid without a target: wormhole, asteroid and impact are seen, also behind (`MK_TEST_LOOK_BACK=1`). If the
  driver still accelerates after the start, the light of a shot backwards takes very long to arrive.
- Black hole: races, battle, soccer, follow the leader, split screen (OpenGL), Möbius Trip and the demo. All karts of
  one black hole get out in the same tick, never inside each other.
- Einstein at the start in split screen and in an arena, and the rescue on Möbius Trip.
- Collisions (`KartKartCollision` in `physics.cpp`): a heavier class knocks out a lighter one from 3 m/s of closing speed
  (how long is `IMPACT_DURATION` in `explosion_animation.cpp`: shorter if it is only one class heavier), else
  both are pushed apart once, from 1.5 m/s. 12 mixed karts for 100 s: 1 to 4 knocks and 4 to 7 pushes per race
  (`MK_LOG_BALANCE=1` logs `knock` and `push`). Not compared with players yet.
- The four new tracks, 8 computer drivers, 2 laps, levels 1 and 3, also with wormholes all the time: at most 0.19 rescues per
  kart and lap, no crash in Vulkan, OpenGL and split screen.
- The older tracks with their default laps, 8 computer drivers, level 1: every race ends, the first kart after 2.4 to 4 minutes.

## Speed

2880x1779, Ultra, RTX 4080, before and after this branch: forest 60 and 121 frames per second. With render scale 2, Lighthouse:
125 and 224. The largest gain in the forest came from the clock of Irrlicht on Windows, which moved the thread to another
processor core at each query (`os.cpp`). `MK_GPU_TIMES=1` logs the time of each pass on the graphics card.

## How to test

`python tools/parallel-test.py sync NAME`, `build NAME`, then
`run NAME LABEL SECONDS K=V ... -- -N --track=mobius_track --numkarts=8 --laps=3 --no-sound`. Useful variables:
`MK_TEST_AI_PLAYER=1`, `MK_GIVE_POWERUP=black-hole`, `MK_AI_FIRE=5`, `MK_TEST_SPIN=0.9`, `MK_AUTO_SHOT=6,0.25`,
`MK_TEST_PLAYERS=2`, `MK_TEST_LOOK_BACK=1`, `MK_TEST_RESCUE=5`. The demo: `--powerup-demo=black-hole`.
