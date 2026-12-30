# Plan: four new tracks, built in parallel

State of 30 December 2026: approved by the owner, with a budget of 1,000 Meshy credits. Lengths and slopes of tracks 1 to 3 come from `draw_sketches.py`; those of track 4 are targets.

| | Track | Lap | Engine changes | Main risk |
|---|---|---|---|---|
| 1 | Karticle Kollider | 1.76 km | none expected | three flyovers with 6 m between the roads |
| 2 | Double Slit | 1.05 km | small: an antikart from the other slit | fair and stable with 8 karts, also online |
| 3 | Wormhole | 1.8 km | none if separate sky domes work | one sky, sun and fog per track |
| 4 | Penrose Descent | about 1.1 km | small: tilted gravity | karts must stay on the road where floor turns into wall |

## 1. Karticle Kollider

**Idea:** one lap is the life of a proton.

**Layout**
- LINAC (start straight, 18 m up) > Booster > PS > flyover > SPS > LHC point 2 > clockwise to point 1 > ramp back up to the LINAC.
- LHC and SPS have the real shape, at 1 : 32.6, from OpenStreetMap (`cern_osm.json`). The SPS is moved 17 m inwards so that both roads fit beside each other at point 1.
- The PS and the Booster are enlarged. At this scale the real PS would have a radius of 3 m.
- Each ring drops 6 m and crosses under itself. Tightest corner 17 m radius, steepest slope 11 %.

**On the road**

| Place | What happens |
|---|---|
| Points 1, 2, 5, 8 | Detector halls of ATLAS, ALICE, CMS and LHCb: drive through the middle of the detector |
| Point 4 | Radio cavities: a row of zippers |
| Points 3 and 7 | Collimators: the road narrows |
| Point 6 | Beam dump: who misses the bend goes down the dump tunnel and is rescued |
| Arcs | Blue dipole magnets, a beam pipe, glowing bunches of the other beam coming towards you (light only, no collision) |

**Scenery:** concrete tunnel, cable trays, blue magnets, four detectors (each its own shape), control room at the start. No CERN logo.

**Done when:** all three crossings work for karts and items, and the OpenStreetMap credit is in the licence file.

## 2. Double Slit

**Idea:** you go through one slit, and your antikart goes through the other.

**Layout:** start > climb to the source > fork > wall with two slits > interference hall (about 64 m wide) > downhill esses. Tightest corner 37 m radius, steepest slope 8 %.

**The antikart**
- Crossing a slit creates your colour-inverted antikart at the other slit. It drives **forward** and steers as your mirror image.
- It knocks out the first other kart that it hits, and is then gone. Shields stop it. It also ends at the end of the hall.
- After 2 seconds it can hit you too, as the power-up does today. The best boost is in the middle, where your two paths meet.
- At most one per kart and lap. Computer drivers get one as well. They choose their slit at random, which the game already does at forks.

**Fringes:** the bright stripes are zippers, the dark ones slow you down a little. Their place is calculated from the two slits.

**Engine:** a start in forward direction from a given place in `anti_karticle.hpp`, and a check line that triggers it. It has to work with rewinds, so it is made on the server like other projectiles.

**Scenery:** a dark optics laboratory at giant scale: laser source, lenses, mirrors, a brass wall with the slits, a glowing screen.

**Done when:** 8 karts pass together without a crash, knock-outs happen but not to everybody, and split screen works.

## 3. Wormhole

**Idea:** two worlds, and two throats between them.

**World A, idyllic mountain circuit:** in the manner of the Nürburgring, not a copy of it. Forest, meadows, a castle on a hill, red and white kerbs, a fast crest, a banked concrete hairpin, morning light.

**World B, cyberpunk dystopia:** the mood of *Ghost in the Shell* with own designs, signs and characters. A canal street with a wet market below, a skyway 9 m above it, towers, holograms, cables, rain.

**Look of the city (the owner's two reference pictures):**
- *Street level, wet daylight:* narrow canyon of stained concrete flats with air conditioners and plants, elevated concrete roads overhead, dozens of hanging signs in red, yellow, teal and green, tangled cables, a chunky yellow tram-boat.
- *Skyway, night:* a sea of dark towers with tiny lit windows, giant holograms between them (spheres, wireframe shapes, figures), pink and cyan neon walls, streams of traffic.
- They show the mood only. No sign, character, vehicle or building is copied. The signs carry own jokes about physics.

**The throats**
- First choice: real tunnels, with a sky dome around each world. The road, light and items then need nothing new.
- Sun and fog are the same for the whole track. World B gets its darkness from its dome, dark materials and own lights. If that isn't enough, a light setting per world is added to the engine.
- This is tested with grey boxes before any scenery is made.

**To correct in the draft:** a slope of 33 % (goal: 15 % at most) and a corner of 15 m radius (goal: 18 m).

**Done when:** neither world can be seen from the other except through a throat, and the frame rate is not worse than on Lighthouse.

## 4. Penrose Descent

**Idea:** a staircase that goes down all the way round and ends where it began.

**How the staircase works**
- It is a closed square of about 420 m. Every step goes down, and every tread rises a little.
- Gravity is tilted by the same angle, so for driver and camera the treads are level and the stairs only go down.
- With 3 m treads and 4° that is 140 steps of 21 cm: 29 m down per lap, without getting lower. It pushes karts with 0.7 m/s². Driven in reverse, it is always uphill.
- Karts roll on a smooth ramp under the steps, so they don't shake.

**The rest of the lap:** the stairs are left just before they close. The road then climbs a wall, crosses to the next wall and comes back to the floor. These are three directions of gravity at right angles. The other rooms are always in view, with other karts driving on "walls".
- The engine can already pull karts towards the road (`has-gravity`, `kart.cpp`). Only the tilt is new.
- Bends between floor and wall only curve inwards, with 18 m radius or more. On an outer edge of that radius karts would lift off above 13 m/s.

**Scenery:** own architecture in pale stone with ink-like hatching, arches, balconies, Penrose tiling on the floors, impossible triangles as gates.

**Picture you sent:** Escher's *Relativity* is still protected by copyright in most countries. The track uses the idea of several gravities and Penrose's staircase, not his composition, figures or drawings.

**Done when:** karts, items, rescue and camera work on all three directions, in both driving directions.

## Working in parallel

**Before the four start (one step, by one session)**
1. Branch `new-tracks` from `steam-polish`. The Steam release stays as it is until you merge.
2. A shared module with the road, mesh, texture and XML writers of the Lorentz Ring generator, and a check for slopes, gaps and quads.
3. `tools/parallel-test.py` made to work from a worktree.

**Then four sessions,** each with its own worktree and branch:

| Session | Owns |
|---|---|
| Kollider | its track folder and generator |
| Slit | its track folder and generator, `src/items/anti_karticle.hpp`, `projectile_manager.*`, `src/tracks/check_*` |
| Wormhole | its track folder and generator, sky and light code if needed |
| Penrose | its track folder and generator, gravity in `kart.cpp`, `world.cpp`, `material.*` |

**Shared by all, one after the other**
- Games: one at a time, as `HANDOFF.md` says, without sound, on monitor 1.
- Builds: two at a time, with the queue that `parallel-test.py` already has.
- Blender: there is one open window, so one session at a time. Roads and buildings come from Python and don't need it.

**Stages of each track**
1. Grey road that can be driven, with start grid, check lines, items and minimap.
2. Computer drivers: 8 karts, 2 laps, levels 1 and 3, with `tools/measure-tracks.py`.
3. Special feature.
4. Scenery, light, music from the existing songs, preview picture.
5. Checks below, then a commit on its own branch.

**Checks for every track**
- At most 0.5 rescues per kart and lap (the limit in `measure-tracks.py`), and every race ends.
- Pictures in Vulkan and OpenGL, checked by eye. Split screen. Metal can't be tested here.
- `tools/test-gameplay-regressions.ps1` and `--unit-testing` pass, also after all four are merged.
- Licence file, `ATTRIBUTION.md` and `steam/ai_disclosure.md` are up to date.

**At the end:** merge the four into `new-tracks` and run the checks again. Nothing is pushed or merged into `steam-polish` or `main` without your word.

## Cost

Meshy, at 15 credits for a textured prop. You have 1,692 credits.

| Track | Props | Credits |
|---|---|---|
| Kollider | 8: detectors, magnet, cavity, control desk | 120 |
| Double Slit | 4: laser, lens, mirror, detector | 60 |
| Wormhole | 14: castle, trees, houses, towers, signs, market stall | 210 |
| Penrose | 4: statue, plant, lamp, door | 60 |
| **Together** | **30** | **450** |

The owner allows up to 1,000: Wormhole 430, Kollider 250, Double Slit 120, Penrose 120, reserve 80. Without credits, the same props are made in Blender and Python and look simpler.

## Risks

- **Usage limit:** four sessions use up the plan's 5-hour limit faster. If it is reached, they stop until it resets.
- **Online play** can't be tested with one computer, which matters most for the antikart.
- **Uncommitted work** on `steam-polish`: a branch made now doesn't contain it. The Lorentz Ring generator is one of those files.
